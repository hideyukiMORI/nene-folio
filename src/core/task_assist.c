/* #1609 / ADR0137 decision 16: the candidates at the caret. Whether the line is a task is asked of
 * task_line (the one reader of decision 2); only the list item's mark before the box is found here,
 * because one line being typed has no source map yet. */
#include "task_assist.h"
#include "bounded_text.h"
#include "diagram_calendar.h"
#include "task_date_text.h"
#include "task_line.h"

constexpr size_t ordered_digits = 9; /* CommonMark 5.2: an ordered list's number */
constexpr int saturday = 5;          /* diagram_calendar_weekday */
constexpr int monday = 0;

static const enum task_assist_choice states[] = {
    TASK_ASSIST_CHOICE_IN_PROGRESS, TASK_ASSIST_CHOICE_ON_HOLD, TASK_ASSIST_CHOICE_DONE};
static const enum task_assist_choice days[] = {
    TASK_ASSIST_CHOICE_TODAY,       TASK_ASSIST_CHOICE_TOMORROW, TASK_ASSIST_CHOICE_WEEKEND,
    TASK_ASSIST_CHOICE_NEXT_MONDAY, TASK_ASSIST_CHOICE_PICK,     TASK_ASSIST_CHOICE_TIME,
    TASK_ASSIST_CHOICE_RANGE};

static bool space_or_tab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* U+3000 IDEOGRAPHIC SPACE, a blank for task_line too. */
static bool ideographic_space(const char *_Nonnull bytes)
{
    return (unsigned char)bytes[0] == 0xe3 && (unsigned char)bytes[1] == 0x80 &&
           (unsigned char)bytes[2] == 0x80;
}

/* U+FF20 FULLWIDTH COMMERCIAL AT, what a Japanese IME commits for the `@` key (#1611). */
static bool fullwidth_at(const char *_Nonnull bytes)
{
    return (unsigned char)bytes[0] == 0xef && (unsigned char)bytes[1] == 0xbc &&
           (unsigned char)bytes[2] == 0xa0;
}

/* The bytes of the `@` (1) or the `＠` (3) that ends at the caret; 0 without one. */
static size_t sign_before(const struct task_assist_request *_Nonnull request)
{
    if (request->line[request->caret - 1] == '@')
        return 1;
    return request->caret >= 3 && fullwidth_at(request->line + request->caret - 3) ? 3 : 0;
}

/* Past the indentation and the block quote marks a list item's mark may follow. */
static size_t mark_start(const struct task_assist_request *_Nonnull request)
{
    size_t at = 0;
    while (at < request->length && (space_or_tab(request->line[at]) || request->line[at] == '>'))
        ++at;
    return at;
}

/* Where the list item's mark at `at` ends; `at` itself without one. */
static size_t mark_end(const struct task_assist_request *_Nonnull request, size_t at)
{
    if (at == request->length)
        return at;
    char first = request->line[at];
    if (first == '-' || first == '*' || first == '+')
        return at + 1;
    size_t end = at;
    while (end < request->length && request->line[end] >= '0' && request->line[end] <= '9')
        ++end;
    if (end == at || end - at > ordered_digits || end == request->length)
        return at;
    return request->line[end] == '.' || request->line[end] == ')' ? end + 1 : at;
}

/* Where a list item's text starts on the line: after the mark and its blanks. */
static bool item_start(const struct task_assist_request *_Nonnull request, size_t *_Nonnull out)
{
    size_t mark = mark_start(request);
    size_t blank = mark_end(request, mark);
    size_t at = blank;
    while (at < request->length && space_or_tab(request->line[at]))
        ++at;
    if (blank == mark || at == blank)
        return false;
    *out = at;
    return true;
}

/* The sign (`@`, or `＠` of `sign` bytes) before the caret starts a word and the word ends at the
 * caret. `floor` is where the task's text starts. The sign is at or after it: task_line read the
 * four bytes of the box before it, none of which is a sign's, and before the box there is only the
 * list item's mark. */
static bool word_opened(const struct task_assist_request *_Nonnull request, size_t floor,
                        size_t sign)
{
    const char *_Nonnull line = request->line;
    size_t at = request->caret - sign;
    if (!space_or_tab(line[at - 1]) && !(at - floor >= 3 && ideographic_space(line + at - 3)))
        return false;
    size_t rest = request->length - request->caret;
    return rest == 0 || space_or_tab(line[request->caret]) ||
           (rest >= 3 && ideographic_space(line + request->caret));
}

/* 1..7: the days from today to the next day of that weekday, never today itself. */
static int32_t days_until(int32_t today, int weekday)
{
    return (weekday - diagram_calendar_weekday(today) + 6) % 7 + 1;
}

/* A day's item: `@YYYY-MM-DD` and what follows it. False for a day the calendar does not have. */
static bool dated(int32_t day, const char *_Nonnull suffix, struct task_assist_item *_Nonnull item)
{
    item->day = day;
    if (task_date_text_day(day, item->text, sizeof item->text) != TASK_DATE_TEXT_WRITTEN)
        return false;
    bounded_text_append(item->text, sizeof item->text, suffix);
    return true;
}

static bool worded(const char *_Nonnull text, struct task_assist_item *_Nonnull item)
{
    bounded_text_copy(item->text, sizeof item->text, text);
    return true;
}

/* Fills the item of its choice; false when the choice has no day to offer. */
static bool item_of(int32_t today, struct task_assist_item *_Nonnull item)
{
    switch (item->choice)
    {
    case TASK_ASSIST_CHOICE_IN_PROGRESS:
        return worded("[ ] ", item);
    case TASK_ASSIST_CHOICE_ON_HOLD:
        return worded("[-] ", item);
    case TASK_ASSIST_CHOICE_DONE:
        return worded("[x] ", item);
    case TASK_ASSIST_CHOICE_TODAY:
        return dated(today, "", item);
    case TASK_ASSIST_CHOICE_TOMORROW:
        return dated(today + 1, "", item);
    case TASK_ASSIST_CHOICE_WEEKEND:
        return dated(today + days_until(today, saturday), "", item);
    case TASK_ASSIST_CHOICE_NEXT_MONDAY:
        return dated(today + days_until(today, monday), "", item);
    case TASK_ASSIST_CHOICE_TIME:
        return dated(today, "T", item);
    case TASK_ASSIST_CHOICE_PICK:
    case TASK_ASSIST_CHOICE_RANGE:
        break;
    }
    item->day = today;
    return true;
}

static void fill(struct task_assist *_Nonnull offer,
                 const enum task_assist_choice *_Nonnull choices, size_t count, int32_t today)
{
    for (size_t index = 0; index < count; ++index)
    {
        struct task_assist_item item = {.choice = choices[index]};
        if (item_of(today, &item))
            offer->items[offer->count++] = item;
    }
}

/* The days, when the sign of `sign` bytes before the caret opens a word of a task's text. `box` is
 * where the list item's text starts. */
static enum task_assist_outcome date_offer(const struct task_assist_request *_Nonnull request,
                                           size_t box, size_t sign,
                                           struct task_assist *_Nonnull out)
{
    struct task_assist offer = {.kind = TASK_ASSIST_KIND_NONE};
    struct task_line read = {.mark = 0};
    switch (task_line_read(request->line, (struct note_byte_span){box, request->length}, &read))
    {
    case TASK_LINE_FOUND:
        break;
    case TASK_LINE_NOT_TASK:
        *out = offer;
        return TASK_ASSIST_READY;
    case TASK_LINE_OUT_OF_MEMORY:
        return TASK_ASSIST_OUT_OF_MEMORY;
    }
    if (word_opened(request, read.text.start, sign))
    {
        offer.kind = TASK_ASSIST_KIND_DATE;
        offer.replace = (struct note_byte_span){request->caret - sign, request->caret};
        fill(&offer, days, sizeof days / sizeof days[0], request->today);
    }
    *out = offer;
    return TASK_ASSIST_READY;
}

bool task_assist_item_text(const char *_Nonnull line, size_t length, size_t *_Nonnull out)
{
    struct task_assist_request request = {.line = line, .length = length, .caret = 0, .today = 0};
    return item_start(&request, out);
}

enum task_assist_outcome task_assist_offer(const struct task_assist_request *_Nonnull request,
                                           struct task_assist *_Nonnull out)
{
    struct task_assist offer = {.kind = TASK_ASSIST_KIND_NONE};
    size_t caret = request->caret;
    size_t box = 0;
    if (caret > request->length || !item_start(request, &box) || box >= caret)
    {
        *out = offer;
        return TASK_ASSIST_READY;
    }
    size_t sign = sign_before(request);
    if (sign != 0)
        return date_offer(request, box, sign, out);
    if (caret == request->length && box + 1 == caret && request->line[box] == '[')
    {
        offer.kind = TASK_ASSIST_KIND_STATE;
        offer.replace = (struct note_byte_span){box, caret};
        fill(&offer, states, sizeof states / sizeof states[0], request->today);
    }
    *out = offer;
    return TASK_ASSIST_READY;
}
