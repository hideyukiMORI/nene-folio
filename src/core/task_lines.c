/* #1521 / ADR0137: the task lines of one note. The list items come from the source map the reading
 * view's traversal fills (ADR0116), so a task is wherever the reading view draws a list item; the
 * RTF written on the way is thrown away. */
#include "task_lines.h"
#include "diagram_calendar.h"
#include "folio_contrast.h"
#include "folio_language.h"
#include "markdown_blocks.h"
#include "markdown_media.h"
#include "markdown_source_map.h"
#include "note_metadata.h"
#include "note_source.h"
#include "note_text.h"
#include "persisted_size_limit.h"
#include "replace_edit.h"
#include "text_buffer.h"
#include <stdlib.h>

constexpr size_t done_word_length = 17; /* @done(YYYY-MM-DD) */

struct task_lines
{
    const struct note_text *_Nonnull text;
    size_t count;
    struct
    {
        struct task_line line;
        size_t number;
    } *_Nullable entries;
};

static enum task_lines_outcome traversal_outcome(enum markdown_rtf_outcome outcome)
{
    switch (outcome)
    {
    case MARKDOWN_RTF_CONVERTED:
        return TASK_LINES_READY;
    case MARKDOWN_RTF_OUT_OF_MEMORY:
        return TASK_LINES_OUT_OF_MEMORY;
    case MARKDOWN_RTF_INVALID_INPUT:
        return TASK_LINES_UNREADABLE;
    }
    return TASK_LINES_UNREADABLE;
}

/* The reading view's traversal, for its source map only. */
static enum task_lines_outcome traverse(const struct note_text *_Nonnull text,
                                        struct markdown_source_map *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable scratch = nullptr;
    struct markdown_media *_Nullable media = nullptr;
    struct markdown_source_map *_Nullable map = nullptr;
    enum markdown_rtf_outcome outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    if (text_buffer_create(&scratch) == TEXT_BUFFER_ACCEPTED &&
        markdown_media_create(note_text_bytes(text), &media) == IMAGE_READY &&
        markdown_source_map_create(&map) == MARKDOWN_RTF_CONVERTED)
        outcome = markdown_blocks_render(
            (struct markdown_render){scratch, media, 22, nullptr}, text,
            (struct markdown_blocks_options){
                .language = FOLIO_LANGUAGE_EN, .contrast = FOLIO_CONTRAST_STANDARD, .map = map});
    /* The drawn text is thrown away, but a failure to grow it is still a failure (#1517: every
     * allocation that fails is reported, as the collection's tests require). */
    if (outcome == MARKDOWN_RTF_CONVERTED && text_buffer_finish(scratch) != TEXT_BUFFER_ACCEPTED)
        outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    text_buffer_destroy(scratch);
    markdown_media_destroy(media);
    if (outcome != MARKDOWN_RTF_CONVERTED)
    {
        markdown_source_map_destroy(map);
        return traversal_outcome(outcome);
    }
    *out = map;
    return TASK_LINES_READY;
}

/* Counts the line breaks from *cursor up to `at` (LF, CRLF and a lone CR are one each). The
 * paragraphs of the source map come in source order, so `at` never goes back. */
static size_t line_number(const char *_Nonnull source, size_t *_Nonnull cursor,
                          size_t *_Nonnull number, size_t at)
{
    for (; *cursor < at; ++*cursor)
        if (source[*cursor] == '\n' || (source[*cursor] == '\r' && source[*cursor + 1] != '\n'))
            ++*number;
    return *number;
}

static enum task_line_outcome task_at(const char *_Nonnull source,
                                      struct markdown_source_entry entry,
                                      struct task_line *_Nonnull out)
{
    if (entry.kind != MARKDOWN_SOURCE_PARAGRAPH || entry.item == markdown_source_none)
        return TASK_LINE_NOT_TASK;
    return task_line_read(source, (struct note_byte_span){entry.item, entry.end}, out);
}

/* The number of task lines, or false when one could not be read for want of memory. */
static bool count_tasks(const char *_Nonnull source, const struct markdown_source_map *_Nonnull map,
                        size_t *_Nonnull count)
{
    struct task_line line;
    for (size_t index = 0; index < markdown_source_map_count(map); ++index)
        switch (task_at(source, markdown_source_map_at(map, index), &line))
        {
        case TASK_LINE_FOUND:
            ++*count;
            break;
        case TASK_LINE_NOT_TASK:
            break;
        case TASK_LINE_OUT_OF_MEMORY:
            return false;
        }
    return true;
}

static enum task_lines_outcome gather(struct task_lines *_Nonnull lines,
                                      const struct markdown_source_map *_Nonnull map)
{
    const char *_Nonnull source = note_text_bytes(lines->text);
    size_t count = 0;
    if (!count_tasks(source, map, &count))
        return TASK_LINES_OUT_OF_MEMORY;
    if (count > task_lines_max_count)
        return TASK_LINES_LIMIT;
    if (count == 0)
        return TASK_LINES_READY;
    lines->entries = calloc(count, sizeof *lines->entries);
    if (lines->entries == nullptr)
        return TASK_LINES_OUT_OF_MEMORY;
    size_t cursor = 0;
    size_t number = 1;
    for (size_t index = 0; index < markdown_source_map_count(map); ++index)
    {
        struct task_line line;
        switch (task_at(source, markdown_source_map_at(map, index), &line))
        {
        case TASK_LINE_FOUND:
            break;
        case TASK_LINE_NOT_TASK:
            continue;
        case TASK_LINE_OUT_OF_MEMORY:
            return TASK_LINES_OUT_OF_MEMORY;
        }
        lines->entries[lines->count].line = line;
        lines->entries[lines->count++].number = line_number(source, &cursor, &number, line.mark);
    }
    return TASK_LINES_READY;
}

static enum task_lines_outcome collect(struct task_lines *_Nonnull lines)
{
    struct markdown_source_map *_Nullable map = nullptr;
    enum task_lines_outcome outcome = traverse(lines->text, &map);
    if (outcome == TASK_LINES_READY)
        outcome = gather(lines, map);
    markdown_source_map_destroy(map);
    return outcome;
}

enum task_lines_outcome task_lines_create(const struct note_text *_Nonnull text,
                                          struct task_lines *_Nullable *_Nonnull out)
{
    struct task_lines *_Nullable lines = calloc(1, sizeof *lines);
    if (lines == nullptr)
        return TASK_LINES_OUT_OF_MEMORY;
    lines->text = text;
    enum task_lines_outcome outcome = TASK_LINES_READY;
    if (note_metadata_tasks(note_text_metadata(text)) == NOTE_TASKS_MARK_ON)
        outcome = collect(lines);
    if (outcome != TASK_LINES_READY)
    {
        task_lines_destroy(lines);
        return outcome;
    }
    *out = lines;
    return TASK_LINES_READY;
}

size_t task_lines_count(const struct task_lines *_Nonnull lines)
{
    return lines->count;
}

struct task_line task_lines_at(const struct task_lines *_Nonnull lines, size_t index)
{
    return lines->entries[index].line;
}

size_t task_lines_number(const struct task_lines *_Nonnull lines, size_t index)
{
    return lines->entries[index].number;
}

struct task_tally task_lines_tally(const struct task_lines *_Nonnull lines)
{
    struct task_tally tally = {0};
    for (size_t index = 0; index < lines->count; ++index)
    {
        switch (lines->entries[index].line.state)
        {
        case TASK_STATE_IN_PROGRESS:
            ++tally.open;
            break;
        case TASK_STATE_ON_HOLD:
            ++tally.held;
            break;
        case TASK_STATE_DONE:
            ++tally.done;
            break;
        }
    }
    return tally;
}

/* A state from outside is checked before it is used (C-007): a cast can make any value. */
static bool known_state(enum task_state state)
{
    switch (state)
    {
    case TASK_STATE_IN_PROGRESS:
    case TASK_STATE_ON_HOLD:
    case TASK_STATE_DONE:
        return true;
    }
    return false;
}

static char mark_of(enum task_state state)
{
    switch (state)
    {
    case TASK_STATE_IN_PROGRESS:
        return ' ';
    case TASK_STATE_ON_HOLD:
        return '-';
    case TASK_STATE_DONE:
        return 'x';
    }
    return ' ';
}

static bool ideographic_space(const char *_Nonnull bytes)
{
    return (unsigned char)bytes[0] == 0xe3 && (unsigned char)bytes[1] == 0x80 &&
           (unsigned char)bytes[2] == 0x80;
}

/* The width of the blank (a space, a tab or U+3000) that ends at `at`, never reaching before
 * `floor`; 0 when there is none. */
static size_t blank_before(const char *_Nonnull source, size_t floor, size_t at)
{
    if (at > floor && (source[at - 1] == ' ' || source[at - 1] == '\t'))
        return 1;
    return at - floor >= 3 && ideographic_space(source + at - 3) ? 3 : 0;
}

/* After the line's last word: trailing blanks (a hard break's two spaces) stay after it. */
static size_t after_last_word(const char *_Nonnull source, struct note_byte_span text)
{
    size_t at = text.end;
    for (size_t blank = blank_before(source, text.start, at); blank != 0;
         blank = blank_before(source, text.start, at))
        at -= blank;
    return at;
}

/* Done adds today only when the line has no `@done(…)`, so a day written by hand stays. */
static bool adds_done(const struct task_line *_Nonnull line, enum task_state wanted)
{
    return wanted == TASK_STATE_DONE && line->done.kind == TASK_DATE_NONE;
}

/* #1517 review: back to in progress or on hold, every `@done(…)` of the line goes. */
static bool strips_done(const struct task_line *_Nonnull line, enum task_state wanted)
{
    return wanted != TASK_STATE_DONE && line->done.kind != TASK_DATE_NONE;
}

/* What changes after the mark: an empty span where `@done(…)` goes in, the line's text that is
 * written again without its `@done(…)` words, or nothing (an empty span right after the mark). */
static struct note_byte_span after_mark(const char *_Nonnull source,
                                        const struct task_line *_Nonnull line,
                                        enum task_state wanted)
{
    if (adds_done(line, wanted))
    {
        size_t at = after_last_word(source, line->text);
        return (struct note_byte_span){at, at};
    }
    if (strips_done(line, wanted))
        return line->text;
    return (struct note_byte_span){line->mark + 1, line->mark + 1};
}

static void append_number(struct text_buffer *_Nonnull patch, int value, size_t digits)
{
    char text[4] = {0, 0, 0, 0};
    for (size_t index = digits; index != 0; --index)
    {
        text[index - 1] = (char)('0' + value % 10);
        value /= 10;
    }
    text_buffer_append(patch, text, digits);
}

static void append_done(struct text_buffer *_Nonnull patch, struct diagram_date today)
{
    text_buffer_append_text(patch, "@done(");
    append_number(patch, today.year, 4);
    text_buffer_append_text(patch, "-");
    append_number(patch, today.month, 2);
    text_buffer_append_text(patch, "-");
    append_number(patch, today.day, 2);
    text_buffer_append_text(patch, ")");
}

static enum task_change_outcome native_change(const char *_Nonnull source,
                                              struct note_byte_span range,
                                              const struct text_buffer *_Nonnull patch,
                                              struct replace_edit *_Nullable *_Nonnull out)
{
    struct note_search_span span = {note_source_units(source, range.start, NOTE_SOURCE_PARAGRAPH),
                                    note_source_units(source, range.end, NOTE_SOURCE_PARAGRAPH)};
    const char *_Nonnull bytes = text_buffer_bytes(patch);
    size_t length = text_buffer_length(patch);
    struct replace_edit *_Nullable edit = nullptr;
    if (replace_edit_create(span, note_source_units(bytes, length, NOTE_SOURCE_PARAGRAPH), &edit) !=
        REPLACE_EDIT_READY)
        return TASK_CHANGE_OUT_OF_MEMORY;
    replace_edit_append_source(edit, bytes, length);
    *out = edit;
    return TASK_CHANGE_READY;
}

/* Writes what follows the mark's byte, changed, and returns where the replaced bytes end: after
 * what after_mark cuts, or after the last `@done(…)` taken out. 0 for want of memory (the mark's
 * byte is always replaced, so the end is never 0). */
static size_t write_after_mark(const char *_Nonnull source, const struct task_line *_Nonnull line,
                               struct task_change change, struct text_buffer *_Nonnull patch)
{
    struct note_byte_span cut = after_mark(source, line, change.state);
    text_buffer_append(patch, source + line->mark + 1, cut.start - line->mark - 1);
    if (adds_done(line, change.state))
    {
        text_buffer_append_text(patch, cut.start > line->text.start ? " " : "");
        append_done(patch, change.today);
    }
    if (!strips_done(line, change.state))
        return cut.end;
    size_t end = 0;
    return task_line_strip_done(source, line, patch, &end) == TASK_LINE_FOUND ? end : 0;
}

/* The replacement runs from the mark to the end of what changes after it, so it is one edit. */
static enum task_change_outcome change_line(const struct note_text *_Nonnull text,
                                            const struct task_line *_Nonnull line,
                                            struct task_change change,
                                            struct replace_edit *_Nullable *_Nonnull out)
{
    const char *_Nonnull source = note_text_bytes(text);
    struct note_byte_span cut = after_mark(source, line, change.state);
    bool spaced = cut.start > line->text.start;
    size_t added = adds_done(line, change.state) ? done_word_length + (spaced ? 1 : 0) : 0;
    if (note_text_file_length(text) > persisted_size_limit - added)
        return TASK_CHANGE_LIMIT;
    char mark = mark_of(change.state);
    struct text_buffer *_Nullable patch = nullptr;
    if (text_buffer_create(&patch) != TEXT_BUFFER_ACCEPTED)
        return TASK_CHANGE_OUT_OF_MEMORY;
    text_buffer_append(patch, &mark, 1);
    size_t end = write_after_mark(source, line, change, patch);
    enum task_change_outcome outcome = TASK_CHANGE_OUT_OF_MEMORY;
    if (end != 0 && text_buffer_finish(patch) == TEXT_BUFFER_ACCEPTED)
        outcome = native_change(source, (struct note_byte_span){line->mark, end}, patch, out);
    text_buffer_destroy(patch);
    return outcome;
}

enum task_change_outcome task_lines_change(const struct task_lines *_Nonnull lines, size_t index,
                                           struct task_change change,
                                           struct replace_edit *_Nullable *_Nonnull out)
{
    int32_t today = 0;
    if (index >= lines->count || !known_state(change.state) ||
        !diagram_calendar_day(change.today, &today))
        return TASK_CHANGE_INVALID;
    const struct task_line *_Nonnull line = &lines->entries[index].line;
    if (line->state == change.state)
        return TASK_CHANGE_UNCHANGED;
    return change_line(lines->text, line, change, out);
}

void task_lines_destroy(struct task_lines *_Nullable lines)
{
    if (lines == nullptr)
        return;
    free(lines->entries);
    free(lines);
}
