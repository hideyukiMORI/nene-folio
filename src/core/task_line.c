/* #1521 / ADR0137 decision 2: reading the first line of a task item. The list item itself is found
 * by the one Markdown traversal (markdown_blocks through the source map); this only reads the text
 * the item starts with. Days come from the gantt's integer calendar, so only real days are read. */
#include "task_line.h"
#include "diagram_calendar.h"
#include "diagram_date.h"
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

static size_t run_end(const char *_Nonnull source, size_t at, size_t end)
{
    while (at < end && source[at] == '`')
        ++at;
    return at;
}

/* CommonMark 6.1: a backtick run opens code that the next run of the same length closes, on this
 * line or a later one of the paragraph. Without one the run is ordinary text. */
static size_t after_code(const char *_Nonnull source, size_t at, size_t end)
{
    size_t open = run_end(source, at, end);
    size_t length = open - at;
    for (size_t look = open; look < end;)
    {
        if (source[look] != '`')
        {
            ++look;
            continue;
        }
        size_t close = run_end(source, look, end);
        if (close - look == length)
            return close;
        look = close;
    }
    return open;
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

/* Where reading goes on after the byte at `at`: past an escape, past inline code, past a word
 * that was read, or to the next byte. */
static size_t step(const char *_Nonnull source, struct note_byte_span line, size_t end,
                   struct task_line *_Nonnull out)
{
    size_t at = line.start;
    if (source[at] == '\\' && at + 1 < line.end && punctuation(source[at + 1]))
        return at + 2;
    if (source[at] == '`')
        return after_code(source, at, end);
    if (source[at] != '@' || !blank_before(source, out->text.start, at))
        return at + 1;
    struct note_byte_span word = {at, word_end(source, at, line.end)};
    return take_word(source, word, out) ? word.end : at + 1;
}

static size_t line_end(const char *_Nonnull source, size_t at, size_t end)
{
    while (at < end && source[at] != '\n' && source[at] != '\r')
        ++at;
    return at;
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
    line.date_word = line.done_word = (struct note_byte_span){end, end};
    for (size_t at = line.text.start; at < end;)
        at = step(source, (struct note_byte_span){at, end}, item.end, &line);
    *out = line;
    return TASK_LINE_FOUND;
}
