/* #1544 / ADR0137 decision 6: the done tasks that leave a task list, and the list without them.
 * Where an item begins and ends is what the reading view's traversal says (task_lines,
 * markdown_outline). Only whether a line under a done task starts like a task not done is looked
 * for in the raw source, because it has to be seen even where the view draws no task. */
#include "task_tidy.h"
#include "markdown_line.h"
#include "markdown_outline.h"
#include "note_text.h"
#include "task_lines.h"
#include "text_buffer.h"
#include <stdlib.h>

struct task_tidy
{
    struct note_text *_Nullable text;           /* absent only while being made */
    struct markdown_outline *_Nullable outline; /* of text; absent only while being made */
    size_t count;
    size_t rows;
    size_t kept;
    struct task_tidy_item *_Nullable items;
    struct note_byte_span *_Nullable spans; /* the items' lines, for markdown_outline_same */
};

static bool space_or_tab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* Past one list marker (`-`, `*`, `+`, `1.`, `1)`) at `at`, or `at` itself when there is none. */
static size_t marker_end(struct markdown_line line, size_t at)
{
    size_t end = at;
    while (end < line.length && line.bytes[end] >= '0' && line.bytes[end] <= '9')
        ++end;
    bool numbered = end > at;
    if (end == line.length)
        return at;
    char last = line.bytes[end];
    bool marker = numbered ? last == '.' || last == ')' : last == '-' || last == '*' || last == '+';
    if (!marker || (end + 1 < line.length && !space_or_tab(line.bytes[end + 1])))
        return at;
    return end + 1;
}

/* Where the line's text starts after its blanks, quote marks and list markers. */
static size_t after_markers(struct markdown_line line)
{
    size_t at = 0;
    while (at < line.length)
    {
        bool passed = space_or_tab(line.bytes[at]) || line.bytes[at] == '>';
        size_t next = passed ? at + 1 : marker_end(line, at);
        if (next == at)
            return at;
        at = next;
    }
    return at;
}

/* Whether the line starts with `[ ]` or `[-]`, whatever it is drawn as. */
static bool looks_open(struct markdown_line line)
{
    size_t at = after_markers(line);
    if (line.length - at < 3 || line.bytes[at] != '[' || line.bytes[at + 2] != ']')
        return false;
    char mark = line.bytes[at + 1];
    return (mark == ' ' || mark == '-') &&
           (line.length - at == 3 || space_or_tab(line.bytes[at + 3]));
}

/* Cuts the blank lines at the item's end off and counts the lines that are not blank. False when
 * one of them looks like a task that is not done. */
static bool trim_item(const struct note_text *_Nonnull text, struct note_byte_span *_Nonnull item,
                      size_t *_Nonnull rows)
{
    size_t end = item->start;
    for (size_t at = item->start; at < item->end;)
    {
        struct markdown_line line =
            markdown_line_read(note_text_bytes(text), note_text_length(text), at);
        at = line.next;
        if (markdown_line_blank(line))
            continue;
        if (looks_open(line))
            return false;
        end = at;
        ++*rows;
    }
    item->end = end;
    return true;
}

static size_t skip_blanks(const char *_Nonnull source, size_t at, size_t end)
{
    while (at < end && space_or_tab(source[at]))
        ++at;
    return at;
}

/* The column of the marker of the item on the line at `start` whose text starts at `bracket`. False
 * when something stands before the marker: a quote mark or another item's marker. */
static bool marker_column(const char *_Nonnull source, size_t start, size_t bracket,
                          size_t *_Nonnull out)
{
    size_t marker = skip_blanks(source, start, bracket);
    size_t column = 0;
    for (size_t at = start; at < marker; ++at)
        column += source[at] == '\t' ? 4 - column % 4 : 1;
    if (source[marker] == '>')
        return false;
    size_t end = marker;
    while (end < bracket && !space_or_tab(source[end]))
        ++end;
    *out = column;
    return skip_blanks(source, end, bracket) == bracket;
}

/* The outermost tasks, in source order, that are done and may go. */
static void choose(struct task_tidy *_Nonnull tidy, const struct task_lines *_Nonnull lines,
                   const struct note_text *_Nonnull text)
{
    size_t covered = 0;
    for (size_t index = 0; index < task_lines_count(lines); ++index)
    {
        struct note_byte_span item = task_lines_item(lines, index);
        struct task_line line = task_lines_at(lines, index);
        if (item.start < covered)
            continue; /* under another task: it goes or stays with that one */
        covered = item.end;
        size_t column = 0;
        size_t rows = 0;
        if (line.state != TASK_STATE_DONE ||
            !marker_column(note_text_bytes(text), item.start, line.mark - 1, &column))
            continue;
        if (!trim_item(text, &item, &rows))
        {
            ++tidy->kept; /* a task under it is not done: the confirmation says so */
            continue;
        }
        tidy->spans[tidy->count] = item;
        tidy->items[tidy->count++] =
            (struct task_tidy_item){.lines = item,
                                    .done = line.done,
                                    .level = task_lines_level(lines, index),
                                    .column = column};
        tidy->rows += rows;
    }
}

static enum task_tidy_outcome from_lines(enum task_lines_outcome outcome)
{
    switch (outcome)
    {
    case TASK_LINES_READY:
        return TASK_TIDY_READY;
    case TASK_LINES_LIMIT:
        return TASK_TIDY_LIMIT;
    case TASK_LINES_UNREADABLE:
        return TASK_TIDY_UNREADABLE;
    case TASK_LINES_OUT_OF_MEMORY:
        return TASK_TIDY_OUT_OF_MEMORY;
    }
    return TASK_TIDY_UNREADABLE;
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

static enum task_tidy_outcome fill(struct task_tidy *_Nonnull tidy,
                                   const struct task_lines *_Nonnull lines,
                                   const struct note_text *_Nonnull text)
{
    size_t count = task_lines_count(lines);
    tidy->items = calloc(count + 1, sizeof *tidy->items);
    tidy->spans = calloc(count + 1, sizeof *tidy->spans);
    if (tidy->items == nullptr || tidy->spans == nullptr)
        return TASK_TIDY_OUT_OF_MEMORY;
    choose(tidy, lines, text);
    if (tidy->count == 0)
        return TASK_TIDY_NOTHING;
    return from_outline(markdown_outline_create(text, &tidy->outline));
}

enum task_tidy_outcome task_tidy_create(const struct note_text *_Nonnull text,
                                        struct task_tidy *_Nullable *_Nonnull out)
{
    struct task_tidy *_Nullable tidy = calloc(1, sizeof *tidy);
    if (tidy == nullptr)
        return TASK_TIDY_OUT_OF_MEMORY;
    struct task_lines *_Nullable lines = nullptr;
    enum task_tidy_outcome outcome = TASK_TIDY_OUT_OF_MEMORY;
    if (note_text_copy(text, &tidy->text) == NOTE_TEXT_ACCEPTED && tidy->text != nullptr)
    {
        outcome = from_lines(task_lines_create(tidy->text, &lines));
        if (outcome == TASK_TIDY_READY && lines != nullptr)
            outcome = fill(tidy, lines, tidy->text);
    }
    task_lines_destroy(lines);
    if (outcome != TASK_TIDY_READY)
    {
        task_tidy_destroy(tidy);
        return outcome;
    }
    *out = tidy;
    return TASK_TIDY_READY;
}

size_t task_tidy_count(const struct task_tidy *_Nonnull tidy)
{
    return tidy->count;
}

size_t task_tidy_rows(const struct task_tidy *_Nonnull tidy)
{
    return tidy->rows;
}

size_t task_tidy_kept(const struct task_tidy *_Nonnull tidy)
{
    return tidy->kept;
}

struct task_tidy_item task_tidy_at(const struct task_tidy *_Nonnull tidy, size_t index)
{
    return tidy->items[index];
}

const struct note_text *_Nonnull task_tidy_text(const struct task_tidy *_Nonnull tidy)
{
    return tidy->text;
}

const struct markdown_outline *_Nonnull task_tidy_outline(const struct task_tidy *_Nonnull tidy)
{
    return tidy->outline;
}

/* Whether what is written so far ends with a blank line. */
static bool ends_blank(const struct text_buffer *_Nonnull out)
{
    const char *_Nonnull bytes = text_buffer_bytes(out);
    size_t at = text_buffer_length(out);
    size_t breaks = 0;
    while (at > 0 && breaks < 2)
    {
        --at;
        if (bytes[at] == '\n' || (bytes[at] == '\r' && bytes[at + 1] != '\n'))
            ++breaks;
        else if (bytes[at] != '\r' && !space_or_tab(bytes[at]))
            return false;
    }
    return breaks == 2;
}

/* Where the source goes on after a moved task that ended at `at`: blank lines are passed when one
 * stands before the task already. With `parted`, a blank line is written between two lines. */
static size_t join(const struct note_text *_Nonnull text, size_t at, bool parted,
                   struct text_buffer *_Nonnull out)
{
    size_t length = note_text_length(text);
    if (at >= length)
        return at;
    struct markdown_line line = markdown_line_read(note_text_bytes(text), length, at);
    if (!ends_blank(out))
    {
        if (parted && !markdown_line_blank(line))
            text_buffer_append_text(out, note_text_line_ending(text) == LINE_ENDING_CRLF ? "\r\n"
                                                                                         : "\n");
        return at;
    }
    while (at < length && markdown_line_blank(line))
    {
        at = line.next;
        line = markdown_line_read(note_text_bytes(text), length, at);
    }
    return at;
}

static enum task_tidy_outcome write_rest(const struct task_tidy *_Nonnull tidy, bool parted,
                                         struct note_text *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable buffer = nullptr;
    if (text_buffer_create(&buffer) != TEXT_BUFFER_ACCEPTED)
        return TASK_TIDY_OUT_OF_MEMORY;
    const struct note_text *_Nonnull text = task_tidy_text(tidy);
    const char *_Nonnull source = note_text_bytes(text);
    size_t at = 0;
    for (size_t index = 0; index < tidy->count; ++index)
    {
        struct note_byte_span gone = tidy->spans[index];
        text_buffer_append(buffer, source + at, gone.start - at);
        at = join(text, gone.end, parted, buffer);
    }
    text_buffer_append(buffer, source + at, note_text_length(text) - at);
    /* Lines of a valid note, and each newline put in is shorter than the task it stands for: the
     * rest is a valid note too, so only memory can be short. */
    bool made = text_buffer_finish(buffer) == TEXT_BUFFER_ACCEPTED &&
                note_text_create(text_buffer_bytes(buffer), text_buffer_length(buffer), out) ==
                    NOTE_TEXT_ACCEPTED;
    text_buffer_destroy(buffer);
    return made ? TASK_TIDY_READY : TASK_TIDY_OUT_OF_MEMORY;
}

/* Makes the rest and checks that it reads as the note did, but for the moved lines. */
static enum task_tidy_outcome checked_rest(const struct task_tidy *_Nonnull tidy, bool parted,
                                           struct note_text *_Nullable *_Nonnull out)
{
    struct note_text *_Nullable rest = nullptr;
    struct markdown_outline *_Nullable outline = nullptr;
    enum task_tidy_outcome outcome = write_rest(tidy, parted, &rest);
    if (outcome != TASK_TIDY_READY || rest == nullptr)
        return outcome;
    outcome = from_outline(markdown_outline_create(rest, &outline));
    if (outcome == TASK_TIDY_READY && outline != nullptr)
    {
        struct markdown_outline_part before = {task_tidy_outline(tidy), tidy->spans, tidy->count};
        struct markdown_outline_part after = {outline, nullptr, 0};
        outcome = markdown_outline_same(before, after) ? TASK_TIDY_READY : TASK_TIDY_UNFIT;
    }
    markdown_outline_destroy(outline);
    if (outcome != TASK_TIDY_READY)
    {
        note_text_destroy(rest);
        return outcome;
    }
    *out = rest;
    return TASK_TIDY_READY;
}

enum task_tidy_outcome task_tidy_rest(const struct task_tidy *_Nonnull tidy,
                                      struct note_text *_Nullable *_Nonnull out)
{
    enum task_tidy_outcome outcome = checked_rest(tidy, false, out);
    return outcome == TASK_TIDY_UNFIT ? checked_rest(tidy, true, out) : outcome;
}

void task_tidy_destroy(struct task_tidy *_Nullable tidy)
{
    if (tidy == nullptr)
        return;
    markdown_outline_destroy(tidy->outline);
    note_text_destroy(tidy->text);
    free(tidy->items);
    free(tidy->spans);
    free(tidy);
}
