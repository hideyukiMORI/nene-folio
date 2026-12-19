/* #1521 / ADR0137 decision 2: reading the first line of a task item. The list item itself is found
 * by the one Markdown traversal (markdown_blocks through the source map); this only reads the text
 * the item starts with. Days come from the gantt's integer calendar, so only real days are read. */
#include "task_line.h"
#include "diagram_calendar.h"
#include "diagram_date.h"
#include "markdown_inline_tokens.h"
#include "markdown_span.h"
#include "markdown_view.h"
#include "text_buffer.h"
#include <stdlib.h>
#include <string.h>

constexpr size_t day_word = 11;   /* @YYYY-MM-DD */
constexpr size_t time_word = 17;  /* @YYYY-MM-DDTHH:MM, and @done(YYYY-MM-DD) */
constexpr size_t range_word = 23; /* @YYYY-MM-DDTHH:MM-HH:MM and @YYYY-MM-DD..YYYY-MM-DD */
constexpr int minutes_per_hour = 60;

static bool space_or_tab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* U+3000 IDEOGRAPHIC SPACE, which a Japanese input method types for a space. */
static bool ideographic_space(const char *_Nonnull bytes)
{
    return (unsigned char)bytes[0] == 0xe3 && (unsigned char)bytes[1] == 0x80 &&
           (unsigned char)bytes[2] == 0x80;
}

/* at is below end. */
static bool blank_at(const char *_Nonnull source, size_t at, size_t end)
{
    return space_or_tab(source[at]) || (end - at >= 3 && ideographic_space(source + at));
}

/* `floor` is where the item's text starts; the bytes before it are the mark and its blank. */
static bool blank_before(const char *_Nonnull source, size_t floor, size_t at)
{
    return space_or_tab(source[at - 1]) || (at - floor >= 3 && ideographic_space(source + at - 3));
}

static size_t word_end(const char *_Nonnull source, size_t at, size_t end)
{
    while (at < end && !blank_at(source, at, end))
        ++at;
    return at;
}

static bool number(const char *_Nonnull source, size_t at, size_t count, int *_Nonnull out)
{
    int value = 0;
    for (size_t index = at; index < at + count; ++index)
    {
        if (source[index] < '0' || source[index] > '9')
            return false;
        value = value * 10 + (source[index] - '0');
    }
    *out = value;
    return true;
}

/* YYYY-MM-DD at `at`, a day that exists. */
static bool day_at(const char *_Nonnull source, size_t at, int32_t *_Nonnull out)
{
    struct diagram_date date = {0, 0, 0};
    return number(source, at, 4, &date.year) && source[at + 4] == '-' &&
           number(source, at + 5, 2, &date.month) && source[at + 7] == '-' &&
           number(source, at + 8, 2, &date.day) && diagram_calendar_day(date, out);
}

/* HH:MM at `at`, 00:00 to 23:59. */
static bool minute_at(const char *_Nonnull source, size_t at, int *_Nonnull out)
{
    int hour = 0;
    int minute = 0;
    if (!number(source, at, 2, &hour) || source[at + 2] != ':' ||
        !number(source, at + 3, 2, &minute) || hour > 23 || minute >= minutes_per_hour)
        return false;
    *out = hour * minutes_per_hour + minute;
    return true;
}

static bool timed(const char *_Nonnull source, size_t at, size_t length,
                  struct task_date *_Nonnull out)
{
    struct task_date date = {.kind = TASK_DATE_TIME};
    if (source[at + day_word] != 'T' || !day_at(source, at + 1, &date.first_day) ||
        !minute_at(source, at + day_word + 1, &date.first_minute))
        return false;
    date.last_day = date.first_day;
    date.last_minute = date.first_minute;
    if (length == range_word)
    {
        date.kind = TASK_DATE_TIME_RANGE;
        if (source[at + time_word] != '-' ||
            !minute_at(source, at + time_word + 1, &date.last_minute) ||
            date.last_minute < date.first_minute)
            return false;
    }
    *out = date;
    return true;
}

static bool ranged(const char *_Nonnull source, size_t at, struct task_date *_Nonnull out)
{
    struct task_date date = {.kind = TASK_DATE_DAY_RANGE};
    if (source[at + day_word] != '.' || source[at + day_word + 1] != '.' ||
        !day_at(source, at + 1, &date.first_day) ||
        !day_at(source, at + day_word + 2, &date.last_day) || date.last_day < date.first_day)
        return false;
    *out = date;
    return true;
}

/* One `@…` word of exactly `length` bytes as a date. */
static bool date_word(const char *_Nonnull source, size_t at, size_t length,
                      struct task_date *_Nonnull out)
{
    if (length == day_word)
    {
        struct task_date date = {.kind = TASK_DATE_DAY};
        if (!day_at(source, at + 1, &date.first_day))
            return false;
        date.last_day = date.first_day;
        *out = date;
        return true;
    }
    if (length == time_word)
        return timed(source, at, length, out);
    if (length != range_word)
        return false;
    return source[at + day_word] == 'T' ? timed(source, at, length, out) : ranged(source, at, out);
}

static bool done_word(const char *_Nonnull source, size_t at, size_t length,
                      struct task_date *_Nonnull out)
{
    struct task_date date = {.kind = TASK_DATE_DAY};
    if (length != time_word || memcmp(source + at, "@done(", 6) != 0 ||
        source[at + time_word - 1] != ')' || !day_at(source, at + 6, &date.first_day))
        return false;
    date.last_day = date.first_day;
    *out = date;
    return true;
}

/* The first date and the first completion day win; later ones stay ordinary text. */
static bool take_word(const char *_Nonnull source, struct note_byte_span word,
                      struct task_line *_Nonnull line)
{
    size_t length = word.end - word.start;
    if (line->date.kind == TASK_DATE_NONE && date_word(source, word.start, length, &line->date))
    {
        line->date_word = word;
        return true;
    }
    if (line->done.kind == TASK_DATE_NONE && done_word(source, word.start, length, &line->done))
    {
        line->done_word = word;
        return true;
    }
    return false;
}

/* CommonMark 2.1's ASCII punctuation, which a backslash escapes. */
static bool punctuation(char byte)
{
    static const char marks[] = "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
    for (size_t index = 0; index + 1 < sizeof marks; ++index)
        if (marks[index] == byte)
            return true;
    return false;
}

/* The `@` word that starts at `at` of the first line, or an empty span at where reading goes on:
 * past an escape, or to the next byte. `verbatim` marks the line's bytes that the reading view
 * draws as code or as an autolink (indexed from line->text.start); none of them is read. */
static struct note_byte_span word_at(const char *_Nonnull source, const bool *_Nonnull verbatim,
                                     const struct task_line *_Nonnull line, size_t at)
{
    size_t start = line->text.start;
    size_t end = line->text.end;
    if (verbatim[at - start])
        return (struct note_byte_span){at + 1, at + 1};
    if (source[at] == '\\' && at + 1 < end && punctuation(source[at + 1]))
        return (struct note_byte_span){at + 2, at + 2};
    if (source[at] != '@' || !blank_before(source, start, at))
        return (struct note_byte_span){at + 1, at + 1};
    struct note_byte_span word = {at, word_end(source, at, end)};
    for (size_t inside = word.start; inside < word.end; ++inside)
        if (verbatim[inside - start])
            return (struct note_byte_span){at + 1, at + 1};
    return word;
}

/* Where reading goes on after the byte at `at`: past a word that was read, or as word_at says. */
static size_t step(const char *_Nonnull source, const bool *_Nonnull verbatim,
                   struct task_line *_Nonnull out, size_t at)
{
    struct note_byte_span word = word_at(source, verbatim, out, at);
    if (word.start == word.end)
        return word.start;
    return take_word(source, word, out) ? word.end : at + 1;
}

static size_t line_end(const char *_Nonnull source, size_t at, size_t end)
{
    while (at < end && source[at] != '\n' && source[at] != '\r')
        ++at;
    return at;
}

/* Where the line after the one ending at `at` starts (a CRLF is one newline). */
static size_t next_line(const char *_Nonnull source, size_t at, size_t end)
{
    if (at < end && source[at] == '\r' && at + 1 < end && source[at + 1] == '\n')
        return at + 2;
    return at < end ? at + 1 : at;
}

static size_t line_count(const char *_Nonnull source, size_t at, size_t end)
{
    size_t count = 1;
    for (size_t cursor = line_end(source, at, end); cursor < end;
         cursor = line_end(source, next_line(source, cursor, end), end))
        ++count;
    return count;
}

/* #1517: which bytes of the first line the reading view draws as code or an autolink. The view is
 * the item's text from after the mark to its end, one span per line, as markdown_blocks hands the
 * paragraph to the inline renderer (a continuation line keeps its container prefix here, which
 * holds no backtick and no `<`, so the pairing is the same). */
static enum task_line_outcome verbatim_bytes(const char *_Nonnull source,
                                             struct note_byte_span text, size_t item_end,
                                             bool *_Nullable *_Nonnull out)
{
    size_t count = line_count(source, text.start, item_end);
    struct markdown_span *_Nullable spans = calloc(count, sizeof *spans);
    bool *_Nullable marks = calloc(text.end - text.start + 1, sizeof *marks);
    if (spans == nullptr || marks == nullptr)
    {
        free(spans);
        free(marks);
        return TASK_LINE_OUT_OF_MEMORY;
    }
    size_t offset = 0;
    size_t start = text.start;
    for (size_t index = 0; index < count; ++index)
    {
        size_t end = line_end(source, start, item_end);
        spans[index] = (struct markdown_span){source + start, end - start, offset};
        offset += end - start + 1;
        start = next_line(source, end, item_end);
    }
    struct markdown_view view = {.spans = spans, .count = count, .length = offset - 1};
    enum markdown_rtf_outcome paired =
        markdown_inline_tokens_verbatim(view, marks, text.end - text.start);
    free(spans);
    if (paired == MARKDOWN_RTF_OUT_OF_MEMORY)
    {
        free(marks);
        return TASK_LINE_OUT_OF_MEMORY;
    }
    *out = marks;
    return TASK_LINE_FOUND;
}

static bool state_of(char mark, enum task_state *_Nonnull out)
{
    switch (mark)
    {
    case ' ':
        *out = TASK_STATE_IN_PROGRESS;
        return true;
    case '-':
        *out = TASK_STATE_ON_HOLD;
        return true;
    case 'x':
    case 'X':
        *out = TASK_STATE_DONE;
        return true;
    }
    return false;
}

enum task_line_outcome task_line_read(const char *_Nonnull source, struct note_byte_span item,
                                      struct task_line *_Nonnull out)
{
    size_t end = line_end(source, item.start, item.end);
    struct task_line line = {.mark = item.start + 1};
    /* The same shape the reading view draws a check for (markdown_blocks), plus `[-]`. */
    if (end - item.start < 4 || source[item.start] != '[' || source[item.start + 2] != ']' ||
        !space_or_tab(source[item.start + 3]) || !state_of(source[item.start + 1], &line.state))
        return TASK_LINE_NOT_TASK;
    line.text = (struct note_byte_span){item.start + 4, end};
    line.item_end = item.end;
    line.date_word = line.done_word = (struct note_byte_span){end, end};
    bool *_Nullable verbatim = nullptr;
    if (verbatim_bytes(source, line.text, item.end, &verbatim) != TASK_LINE_FOUND)
        return TASK_LINE_OUT_OF_MEMORY;
    for (size_t at = line.text.start; at < end;)
        at = step(source, verbatim, &line, at);
    free(verbatim);
    *out = line;
    return TASK_LINE_FOUND;
}

/* The width of the blank (a space, a tab or U+3000) that ends at `at`, never reaching before
 * `floor`; 0 when there is none. */
static size_t blank_width_before(const char *_Nonnull source, size_t floor, size_t at)
{
    if (at > floor && space_or_tab(source[at - 1]))
        return 1;
    return at - floor >= 3 && ideographic_space(source + at - 3) ? 3 : 0;
}

/* The width of the blank that starts at `at`, never reaching `end`. */
static size_t blank_width_after(const char *_Nonnull source, size_t at, size_t end)
{
    if (at < end && space_or_tab(source[at]))
        return 1;
    return end - at >= 3 && ideographic_space(source + at) ? 3 : 0;
}

/* What a `@done(…)` word takes away with it: the blank before it, or the one after it when nothing
 * is kept before it (the blank before that one belongs to the mark). `written` is where the bytes
 * not yet copied or taken away start. */
static struct note_byte_span done_cut(const char *_Nonnull source, size_t written,
                                      struct note_byte_span word, size_t end)
{
    if (word.start == written)
        return (struct note_byte_span){word.start,
                                       word.end + blank_width_after(source, word.end, end)};
    return (struct note_byte_span){word.start - blank_width_before(source, written, word.start),
                                   word.end};
}

enum task_line_outcome task_line_strip_done(const char *_Nonnull source,
                                            const struct task_line *_Nonnull line,
                                            struct text_buffer *_Nonnull patch,
                                            size_t *_Nonnull end)
{
    bool *_Nullable verbatim = nullptr;
    if (verbatim_bytes(source, line->text, line->item_end, &verbatim) != TASK_LINE_FOUND)
        return TASK_LINE_OUT_OF_MEMORY;
    size_t written = line->text.start;
    struct task_date day = {.kind = TASK_DATE_NONE};
    for (size_t at = line->text.start; at < line->text.end;)
    {
        struct note_byte_span word = word_at(source, verbatim, line, at);
        at = word.end;
        if (word.start == word.end || !done_word(source, word.start, word.end - word.start, &day))
            continue;
        struct note_byte_span cut = done_cut(source, written, word, line->text.end);
        text_buffer_append(patch, source + written, cut.start - written);
        written = cut.end;
        at = cut.end;
    }
    *end = written;
    free(verbatim);
    return TASK_LINE_FOUND;
}
