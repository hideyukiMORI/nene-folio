/* #1544 / ADR0137 decision 6: done tasks under their month in the archive. The headings and the
 * sections are the ones the reading view's traversal finds (markdown_outline); the finished body is
 * read again and compared, so nothing already in the archive can change what it is. */
#include "task_shelf.h"
#include "diagram_calendar.h"
#include "markdown_line.h"
#include "markdown_outline.h"
#include "markdown_source_map.h"
#include "note_metadata.h"
#include "note_text.h"
#include "task_tidy.h"
#include "text_buffer.h"

constexpr int months_per_year = 12;
constexpr size_t month_length = 7; /* 2026-12 */

/* Where one month's tasks go in an archive, while the archive with them is made. A month is
 * counted from year 0, so months compare as numbers. */
struct task_shelf
{
    const struct note_text *_Nonnull archive;
    const struct task_tidy *_Nonnull tidy;
    const char *_Nonnull newline;
    int today;                   /* the month of today */
    int month;                   /* the month being added */
    bool headed;                 /* the month has its heading already */
    bool listed;                 /* and its section ends in a list */
    size_t place;                /* after the last line that stays before the added ones */
    struct note_byte_span added; /* in the new body */
};

static const char *_Nonnull newline_of(enum line_ending ending)
{
    switch (ending)
    {
    case LINE_ENDING_LF:
        return "\n";
    case LINE_ENDING_CRLF:
        return "\r\n";
    }
    return "\n";
}

static enum task_tidy_outcome from_text(enum note_text_outcome outcome)
{
    switch (outcome)
    {
    case NOTE_TEXT_ACCEPTED:
        return TASK_TIDY_READY;
    case NOTE_TEXT_TOO_LARGE:
        return TASK_TIDY_TOO_LARGE;
    case NOTE_TEXT_OUT_OF_MEMORY:
        return TASK_TIDY_OUT_OF_MEMORY;
    case NOTE_TEXT_INVALID_UTF8: /* never: lines of valid notes, cut at their ends */
    case NOTE_TEXT_EMBEDDED_NUL:
        return TASK_TIDY_UNFIT;
    }
    return TASK_TIDY_UNFIT;
}

static enum task_tidy_outcome from_outline(enum markdown_rtf_outcome outcome)
{
    switch (outcome)
    {
    case MARKDOWN_RTF_CONVERTED:
        return TASK_TIDY_READY;
    case MARKDOWN_RTF_INVALID_INPUT:
        return TASK_TIDY_UNREADABLE;
    case MARKDOWN_RTF_OUT_OF_MEMORY:
        return TASK_TIDY_OUT_OF_MEMORY;
    }
    return TASK_TIDY_UNREADABLE;
}

/* Takes the buffer. */
static enum task_tidy_outcome finished(struct text_buffer *_Nonnull buffer,
                                       struct note_text *_Nullable *_Nonnull out)
{
    enum note_text_outcome made = NOTE_TEXT_OUT_OF_MEMORY;
    if (text_buffer_finish(buffer) == TEXT_BUFFER_ACCEPTED)
        made = note_text_create(text_buffer_bytes(buffer), text_buffer_length(buffer), out);
    text_buffer_destroy(buffer);
    return from_text(made);
}

enum task_tidy_outcome task_shelf_empty(enum line_ending ending,
                                        struct note_text *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable buffer = nullptr;
    if (text_buffer_create(&buffer) != TEXT_BUFFER_ACCEPTED)
        return TASK_TIDY_OUT_OF_MEMORY;
    static const char *_Nonnull const lines[] = {"---", "archive: true", "---"};
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; ++index)
    {
        text_buffer_append_text(buffer, lines[index]);
        text_buffer_append_text(buffer, newline_of(ending));
    }
    return finished(buffer, out);
}

static int month_number(int year, int month)
{
    return year * months_per_year + month - 1;
}

static int month_of(const struct task_shelf *_Nonnull shelf, struct task_tidy_item item)
{
    if (item.done.kind == TASK_DATE_NONE)
        return shelf->today;
    struct diagram_date date = diagram_calendar_date(item.done.first_day);
    return month_number(date.year, date.month);
}

static bool space_or_tab(char byte)
{
    return byte == ' ' || byte == '\t';
}

static bool digits(const char *_Nonnull bytes, size_t count, int *_Nonnull out)
{
    int value = 0;
    for (size_t index = 0; index < count; ++index)
    {
        if (bytes[index] < '0' || bytes[index] > '9')
            return false;
        value = value * 10 + (bytes[index] - '0');
    }
    *out = value;
    return true;
}

/* The month a heading's line names: `## YYYY-MM` and nothing else. */
static bool heading_month(struct markdown_line line, int *_Nonnull out)
{
    if (markdown_line_heading(line) != 2)
        return false;
    size_t at = line.content + 2;
    size_t end = line.length;
    while (at < end && space_or_tab(line.bytes[at]))
        ++at;
    while (end > at && space_or_tab(line.bytes[end - 1]))
        --end;
    int year = 0;
    int month = 0;
    if (end - at != month_length || line.bytes[at + 4] != '-' ||
        !digits(line.bytes + at, 4, &year) || !digits(line.bytes + at + 5, 2, &month))
        return false;
    *out = month_number(year, month);
    return month >= 1 && month <= months_per_year;
}

/* Whether the block is a heading that ends a month: of the first two levels, in no list and no
 * quote. `line` is its first line. An underlined heading is always of the first two levels. */
static bool ends_section(struct markdown_source_entry entry, struct markdown_line line)
{
    struct markdown_line quote = line;
    return entry.kind == MARKDOWN_SOURCE_HEADING && entry.level == 0 &&
           !markdown_line_quote(&quote) && markdown_line_heading(line) <= 2;
}

/* After the last line before `limit` that is not blank, or where the archive's body starts. */
static size_t last_line(const struct note_text *_Nonnull text, size_t limit)
{
    size_t place = note_metadata_body(note_text_metadata(text));
    for (size_t at = place; at < limit;)
    {
        struct markdown_line line =
            markdown_line_read(note_text_bytes(text), note_text_length(text), at);
        at = line.next;
        if (!markdown_line_blank(line))
            place = at;
    }
    return place;
}

/* Where the section ends whose heading is entry `index`; tells whether it ends in a list. */
static size_t section_end(const struct task_shelf *_Nonnull shelf,
                          const struct markdown_source_map *_Nonnull map, size_t index,
                          bool *_Nonnull listed)
{
    const char *_Nonnull source = note_text_bytes(shelf->archive);
    while (++index < markdown_source_map_count(map))
    {
        struct markdown_source_entry entry = markdown_source_map_at(map, index);
        if (ends_section(entry, markdown_line_read(source, entry.end, entry.begin)))
            return entry.begin;
        if (entry.kind != MARKDOWN_SOURCE_SEPARATOR && entry.kind != MARKDOWN_SOURCE_FOOTNOTE)
            *listed = entry.level != 0;
    }
    return note_text_length(shelf->archive);
}

/* Finds the month's section, or where its heading goes: before the first older month. */
static void find_place(struct task_shelf *_Nonnull shelf,
                       const struct markdown_source_map *_Nonnull map)
{
    const char *_Nonnull source = note_text_bytes(shelf->archive);
    size_t end = note_text_length(shelf->archive);
    size_t older = end;
    for (size_t index = 0; index < markdown_source_map_count(map) && !shelf->headed; ++index)
    {
        struct markdown_source_entry entry = markdown_source_map_at(map, index);
        struct markdown_line line = markdown_line_read(source, entry.end, entry.begin);
        int month = 0;
        if (!ends_section(entry, line) || !heading_month(line, &month))
            continue;
        shelf->headed = month == shelf->month;
        if (shelf->headed)
            end = section_end(shelf, map, index, &shelf->listed);
        else if (month < shelf->month && older > entry.begin)
            older = entry.begin;
    }
    shelf->place = last_line(shelf->archive, shelf->headed ? end : older);
}

static void append_blanks(struct text_buffer *_Nonnull out, size_t count)
{
    for (; count != 0; --count)
        text_buffer_append(out, " ", 1);
}

static bool marker_byte(char byte)
{
    static const char markers[] = "-*+>.)0123456789";
    for (size_t index = 0; index + 1 < sizeof markers; ++index)
        if (markers[index] == byte)
            return true;
    return false;
}

/* Writes the blanks and list markers the line goes on with at `at`, which stood at `column`, with
 * each tab among them as wide as it was there. Returns where the text starts. */
static size_t append_start(struct markdown_line line, size_t at, size_t column,
                           struct text_buffer *_Nonnull out)
{
    while (at < line.length && (space_or_tab(line.bytes[at]) || marker_byte(line.bytes[at])))
    {
        bool tab = line.bytes[at] == '\t';
        size_t width = tab ? 4 - column % 4 : 1;
        if (tab)
            append_blanks(out, width);
        else
            text_buffer_append(out, line.bytes + at, 1);
        column += width;
        ++at;
    }
    return at;
}

/* The line moved left by `column` columns, or by the blanks it has when they are fewer. */
static void append_moved(struct markdown_line line, size_t column, struct text_buffer *_Nonnull out)
{
    size_t at = 0;
    size_t reached = 0;
    while (reached < column && at < line.length && space_or_tab(line.bytes[at]))
        reached += line.bytes[at++] == '\t' ? 4 - reached % 4 : 1;
    if (reached > column)
        append_blanks(out, reached - column);
    /* Moved by whole tab stops, the tabs that are left keep their width. */
    if (column % 4 != 0 && reached >= column)
        at = append_start(line, at, reached, out);
    text_buffer_append(out, line.bytes + at, line.length - at);
}

static void append_item(const struct task_shelf *_Nonnull shelf, struct task_tidy_item item,
                        struct text_buffer *_Nonnull out)
{
    const struct note_text *_Nonnull text = task_tidy_text(shelf->tidy);
    for (size_t at = item.lines.start; at < item.lines.end;)
    {
        struct markdown_line line =
            markdown_line_read(note_text_bytes(text), note_text_length(text), at);
        append_moved(line, item.column, out);
        text_buffer_append_text(out, shelf->newline);
        at = line.next;
    }
}

static void append_heading(const struct task_shelf *_Nonnull shelf,
                           struct text_buffer *_Nonnull out)
{
    int year = shelf->month / months_per_year;
    int month = shelf->month % months_per_year + 1;
    char text[] = "## 0000-00";
    for (size_t index = 6; index > 2; --index)
    {
        text[index] = (char)('0' + year % 10);
        year /= 10;
    }
    text[8] = (char)('0' + month / 10);
    text[9] = (char)('0' + month % 10);
    text_buffer_append_text(out, text);
    text_buffer_append_text(out, shelf->newline);
    text_buffer_append_text(out, shelf->newline);
}

/* The archive up to the place, its last line ended, and a blank line unless a list goes on. */
static void append_before(const struct task_shelf *_Nonnull shelf, struct text_buffer *_Nonnull out)
{
    const char *_Nonnull source = note_text_bytes(shelf->archive);
    text_buffer_append(out, source, shelf->place);
    char last = shelf->place == 0 ? '\n' : source[shelf->place - 1];
    if (last != '\n' && last != '\r')
        text_buffer_append_text(out, shelf->newline);
    if (!shelf->listed)
        text_buffer_append_text(out, shelf->newline);
}

static enum task_tidy_outcome write_month(struct task_shelf *_Nonnull shelf,
                                          struct note_text *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable buffer = nullptr;
    if (text_buffer_create(&buffer) != TEXT_BUFFER_ACCEPTED)
        return TASK_TIDY_OUT_OF_MEMORY;
    append_before(shelf, buffer);
    shelf->added.start = text_buffer_length(buffer);
    if (!shelf->headed)
        append_heading(shelf, buffer);
    for (size_t index = 0; index < task_tidy_count(shelf->tidy); ++index)
    {
        struct task_tidy_item item = task_tidy_at(shelf->tidy, index);
        if (month_of(shelf, item) == shelf->month)
            append_item(shelf, item, buffer);
    }
    shelf->added.end = text_buffer_length(buffer);
    const char *_Nonnull source = note_text_bytes(shelf->archive);
    size_t length = note_text_length(shelf->archive);
    if (shelf->place < length &&
        !markdown_line_blank(markdown_line_read(source, length, shelf->place)))
        text_buffer_append_text(buffer, shelf->newline);
    text_buffer_append(buffer, source + shelf->place, length - shelf->place);
    return finished(buffer, out);
}

static bool same_shape(struct markdown_source_entry old, struct markdown_source_entry made,
                       size_t level)
{
    return made.kind == old.kind && made.level + level == old.level + 1 &&
           (made.item == markdown_source_none) == (old.item == markdown_source_none);
}

/* The blocks of one moved item follow in the new body from entry *at on: the same kinds, as deep
 * in lists below the item as they were. */
static bool item_follows(const struct task_shelf *_Nonnull shelf, struct task_tidy_item item,
                         const struct markdown_source_map *_Nonnull made, size_t *_Nonnull at)
{
    const struct markdown_source_map *_Nonnull from =
        markdown_outline_map(task_tidy_outline(shelf->tidy));
    for (size_t index = 0; index < markdown_source_map_count(from); ++index)
    {
        struct markdown_source_entry old = markdown_source_map_at(from, index);
        bool moved = old.begin >= item.lines.start && old.begin < item.lines.end &&
                     old.kind != MARKDOWN_SOURCE_SEPARATOR && old.kind != MARKDOWN_SOURCE_FOOTNOTE;
        if (!moved)
            continue;
        if (*at == markdown_source_map_count(made) ||
            !same_shape(old, markdown_source_map_at(made, *at), item.level))
            return false;
        ++*at;
    }
    return true;
}

/* The moved items of the month follow from entry *at on. */
static bool month_follows(const struct task_shelf *_Nonnull shelf,
                          const struct markdown_source_map *_Nonnull made, size_t *_Nonnull at)
{
    for (size_t index = 0; index < task_tidy_count(shelf->tidy); ++index)
    {
        struct task_tidy_item item = task_tidy_at(shelf->tidy, index);
        if (month_of(shelf, item) == shelf->month && !item_follows(shelf, item, made, at))
            return false;
    }
    return true;
}

/* Everything added reads as it did in the source, and no other block came of it. */
static bool added_follows(const struct task_shelf *_Nonnull shelf,
                          const struct markdown_source_map *_Nonnull made)
{
    size_t count = markdown_source_map_count(made);
    size_t at = 0;
    while (at < count && markdown_source_map_at(made, at).begin < shelf->added.start)
        ++at;
    if (!shelf->headed && at < count)
    {
        if (markdown_source_map_at(made, at).kind != MARKDOWN_SOURCE_HEADING)
            return false;
        ++at;
    }
    if (!month_follows(shelf, made, &at))
        return false;
    return at == count || markdown_source_map_at(made, at).begin >= shelf->added.end ||
           markdown_source_map_at(made, at).kind == MARKDOWN_SOURCE_SEPARATOR;
}

/* Reads the new body again: what was there and what was added must both be what they were. */
static enum task_tidy_outcome checked(const struct task_shelf *_Nonnull shelf,
                                      const struct markdown_outline *_Nonnull before,
                                      const struct note_text *_Nonnull made)
{
    struct markdown_outline *_Nullable after = nullptr;
    enum task_tidy_outcome outcome = from_outline(markdown_outline_create(made, &after));
    if (outcome != TASK_TIDY_READY || after == nullptr)
        return outcome;
    struct markdown_outline_part old = {before, nullptr, 0};
    struct markdown_outline_part kept = {after, &shelf->added, 1};
    bool same =
        markdown_outline_same(old, kept) && added_follows(shelf, markdown_outline_map(after));
    markdown_outline_destroy(after);
    return same ? TASK_TIDY_READY : TASK_TIDY_UNFIT;
}

/* shelf (a copy: each month finds its own place) with its month added. */
static enum task_tidy_outcome add_month(struct task_shelf shelf,
                                        struct note_text *_Nullable *_Nonnull out)
{
    struct markdown_outline *_Nullable before = nullptr;
    enum task_tidy_outcome outcome = from_outline(markdown_outline_create(shelf.archive, &before));
    if (outcome != TASK_TIDY_READY || before == nullptr)
        return outcome;
    find_place(&shelf, markdown_outline_map(before));
    struct note_text *_Nullable made = nullptr;
    outcome = write_month(&shelf, &made);
    if (outcome == TASK_TIDY_READY && made != nullptr)
        outcome = checked(&shelf, before, made);
    markdown_outline_destroy(before);
    if (outcome != TASK_TIDY_READY)
    {
        note_text_destroy(made);
        return outcome;
    }
    *out = made;
    return TASK_TIDY_READY;
}

/* Whether an item before `index` is of the same month: then the month is added already. */
static bool month_added(const struct task_shelf *_Nonnull shelf, size_t index)
{
    int month = month_of(shelf, task_tidy_at(shelf->tidy, index));
    for (size_t before = 0; before < index; ++before)
        if (month_of(shelf, task_tidy_at(shelf->tidy, before)) == month)
            return true;
    return false;
}

enum task_tidy_outcome task_shelf_add(const struct note_text *_Nonnull archive,
                                      const struct task_tidy *_Nonnull tidy,
                                      struct diagram_date today,
                                      struct note_text *_Nullable *_Nonnull out)
{
    struct task_shelf shelf = {.archive = archive,
                               .tidy = tidy,
                               .newline = newline_of(note_text_line_ending(archive)),
                               .today = month_number(today.year, today.month)};
    struct note_text *_Nullable last = nullptr;
    for (size_t index = 0; index < task_tidy_count(tidy); ++index)
    {
        if (month_added(&shelf, index))
            continue;
        shelf.month = month_of(&shelf, task_tidy_at(tidy, index));
        struct note_text *_Nullable made = nullptr;
        enum task_tidy_outcome outcome = add_month(shelf, &made);
        note_text_destroy(last);
        if (outcome != TASK_TIDY_READY || made == nullptr)
            return outcome;
        last = made;
        shelf.archive = made;
    }
    *out = last;
    return TASK_TIDY_READY;
}
