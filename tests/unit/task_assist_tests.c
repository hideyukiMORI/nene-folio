/* #1609 / ADR0137 decisions 15 and 16: the candidates at the caret, the `@…` words they put in and
 * the small month's grid. Core only; nothing reads a clock or a locale (today and the week's first
 * day are given). */
#include "allocation_probe.h"
#include "bounded_text.h"
#include "diagram_calendar.h"
#include "month_text.h"
#include "task_assist.h"
#include "task_assist_row.h"
#include "task_date_text.h"
#include "task_guide.h"
#include "task_line.h"
#include "task_month.h"
#include "task_month_pick.h"
#include "unit_tests.h"
#include "weekday_text.h"
#include <stdint.h>
#include <string.h>

constexpr size_t line_capacity = 128;

static int32_t day_of(int year, int month, int day)
{
    int32_t number = 0;
    require(diagram_calendar_day((struct diagram_date){year, month, day}, &number),
            "the fixture's day exists");
    return number;
}

static struct task_assist offer_at(const char *_Nonnull line, size_t caret, int32_t today)
{
    struct task_assist_request request = {line, strlen(line), caret, today};
    struct task_assist offer = {.kind = TASK_ASSIST_KIND_DATE, .count = 99};
    require(task_assist_offer(&request, &offer) == TASK_ASSIST_READY, "the caret's place is read");
    return offer;
}

/* The offer with the caret at the line's end. */
static struct task_assist offer_of(const char *_Nonnull line, int32_t today)
{
    return offer_at(line, strlen(line), today);
}

static bool nothing(struct task_assist offer)
{
    return offer.kind == TASK_ASSIST_KIND_NONE && offer.count == 0 && offer.replace.start == 0 &&
           offer.replace.end == 0;
}

/* `line` with the offer's range replaced by the item's text, then `tail`. */
static void put(const char *_Nonnull line, const struct task_assist *_Nonnull offer, size_t index,
                char out[_Nonnull static line_capacity])
{
    size_t text = strlen(offer->items[index].text);
    size_t rest = strlen(line) - offer->replace.end;
    require(offer->replace.start + text + rest < line_capacity, "the fixture's line fits");
    memcpy(out, line, offer->replace.start);
    memcpy(out + offer->replace.start, offer->items[index].text, text);
    memcpy(out + offer->replace.start + text, line + offer->replace.end, rest + 1);
}

/* What task_line reads from a line whose list item's text starts at `box`. */
static struct task_line read_back(const char *_Nonnull line, size_t box)
{
    struct task_line read = {.mark = 0};
    require(task_line_read(line, (struct note_byte_span){box, strlen(line)}, &read) ==
                TASK_LINE_FOUND,
            "the line with the candidate put in is a task");
    return read;
}

static void state_offers(void)
{
    static const char *const offered[] = {"- [",   "  - [", "\t* [",        "+ [",  "1. [",
                                          "12) [", "> - [", "123456789. [", "-  [", "-\t["};
    static const char *const texts[] = {"[ ] ", "[-] ", "[x] "};
    static const enum task_state read[] = {TASK_STATE_IN_PROGRESS, TASK_STATE_ON_HOLD,
                                           TASK_STATE_DONE};
    int32_t today = day_of(2026, 12, 16);
    for (size_t at = 0; at < sizeof offered / sizeof offered[0]; ++at)
    {
        size_t length = strlen(offered[at]);
        struct task_assist offer = offer_of(offered[at], today);
        require(offer.kind == TASK_ASSIST_KIND_STATE && offer.count == 3 &&
                    offer.replace.start == length - 1 && offer.replace.end == length,
                "a list item's mark and `[` offer the three states in place of the `[`");
        for (size_t index = 0; index < offer.count; ++index)
        {
            char line[line_capacity];
            put(offered[at], &offer, index, line);
            require(offer.items[index].choice == (enum task_assist_choice)index &&
                        offer.items[index].day == 0 &&
                        strcmp(offer.items[index].text, texts[index]) == 0,
                    "in progress, on hold, done: each with its box and a blank");
            require(read_back(line, length - 1).state == read[index],
                    "task_line reads the box that was put in as that state");
        }
    }
    static const char *const refused[] = {
        "",    "[", "-",  "- ",  "-[",  "- [ ", "- [x",          "- x",    "x - [",
        "1 [", "1", "12", "1.[", ". [", "- [[", "1234567890. [", "- [ ] a"};
    for (size_t at = 0; at < sizeof refused / sizeof refused[0]; ++at)
        require(nothing(offer_of(refused[at], today)), "any other line offers no state");
    require(nothing(offer_at("- [", 2, today)) && nothing(offer_at("- [", 0, today)) &&
                nothing(offer_at("- [", 4, today)) && nothing(offer_at("  - [ ] a", 1, today)),
            "a caret that is not at the end of the line, or past it, offers nothing");
}

static void expect_day(const struct task_assist *_Nonnull offer, size_t index,
                       enum task_assist_choice choice, struct diagram_date date)
{
    char text[task_assist_text_capacity] = "";
    int32_t day = day_of(date.year, date.month, date.day);
    require(task_date_text_day(day, text, sizeof text) == TASK_DATE_TEXT_WRITTEN,
            "the expected day has a word");
    require(index < offer->count && offer->items[index].choice == choice &&
                offer->items[index].day == day && strcmp(offer->items[index].text, text) == 0,
            "a day's candidate carries its day and the word for it");
}

static void date_items(void)
{
    static const char line[] = "- [ ] buy milk @";
    int32_t wednesday = day_of(2026, 12, 16);
    struct task_assist offer = offer_of(line, wednesday);
    require(offer.kind == TASK_ASSIST_KIND_DATE && offer.count == task_assist_max_items &&
                offer.replace.start == sizeof line - 2 && offer.replace.end == sizeof line - 1,
            "an `@` that opens a word of a task offers the seven days in place of the `@`");
    expect_day(&offer, 0, TASK_ASSIST_CHOICE_TODAY, (struct diagram_date){2026, 12, 16});
    expect_day(&offer, 1, TASK_ASSIST_CHOICE_TOMORROW, (struct diagram_date){2026, 12, 17});
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2026, 12, 19});
    expect_day(&offer, 3, TASK_ASSIST_CHOICE_NEXT_MONDAY, (struct diagram_date){2026, 12, 21});
    require(strcmp(offer.items[0].text, "@2026-12-16") == 0 &&
                strcmp(offer.items[3].text, "@2026-12-21") == 0,
            "the words are written with four, two and two digits");
    require(offer.items[4].choice == TASK_ASSIST_CHOICE_PICK && offer.items[4].day == wednesday &&
                offer.items[4].text[0] == '\0' &&
                offer.items[6].choice == TASK_ASSIST_CHOICE_RANGE &&
                offer.items[6].day == wednesday && offer.items[6].text[0] == '\0',
            "picking a day or a range opens the month at today and puts nothing in");
    require(offer.items[5].choice == TASK_ASSIST_CHOICE_TIME && offer.items[5].day == wednesday &&
                strcmp(offer.items[5].text, "@2026-12-16T") == 0,
            "a time is today and the T the time is typed after");

    offer = offer_of(line, day_of(2026, 12, 18));
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2026, 12, 19});
    expect_day(&offer, 3, TASK_ASSIST_CHOICE_NEXT_MONDAY, (struct diagram_date){2026, 12, 21});
    offer = offer_of(line, day_of(2026, 12, 19));
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2026, 12, 26});
    expect_day(&offer, 3, TASK_ASSIST_CHOICE_NEXT_MONDAY, (struct diagram_date){2026, 12, 21});
    offer = offer_of(line, day_of(2026, 12, 20));
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2026, 12, 26});
    expect_day(&offer, 3, TASK_ASSIST_CHOICE_NEXT_MONDAY, (struct diagram_date){2026, 12, 21});
    offer = offer_of(line, day_of(2026, 12, 21));
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2026, 12, 26});
    expect_day(&offer, 3, TASK_ASSIST_CHOICE_NEXT_MONDAY, (struct diagram_date){2026, 12, 28});
    offer = offer_of(line, day_of(2026, 12, 31));
    expect_day(&offer, 1, TASK_ASSIST_CHOICE_TOMORROW, (struct diagram_date){2027, 1, 1});
    expect_day(&offer, 2, TASK_ASSIST_CHOICE_WEEKEND, (struct diagram_date){2027, 1, 2});
    offer = offer_of(line, day_of(2028, 2, 28));
    expect_day(&offer, 1, TASK_ASSIST_CHOICE_TOMORROW, (struct diagram_date){2028, 2, 29});
    for (int32_t today = wednesday; today < wednesday + 7; ++today)
    {
        offer = offer_of(line, today);
        int32_t weekend = offer.items[2].day;
        int32_t monday = offer.items[3].day;
        require(diagram_calendar_weekday(weekend) == 5 && weekend > today && weekend <= today + 7,
                "the weekend is the first Saturday after today");
        require(diagram_calendar_weekday(monday) == 0 && monday > today && monday <= today + 7,
                "next Monday is the first Monday after today");
    }
}

static void date_places(void)
{
    int32_t today = day_of(2026, 12, 16);
    static const char *const offered[] = {"- [ ] @",
                                          "- [ ]\t@",
                                          "- [x] a\t@",
                                          "- [-] \xe7\x89\x9b\xe4\xb9\xb3 @",
                                          "- [X] \xe7\x89\x9b\xe4\xb9\xb3\xe3\x80\x80@",
                                          "  1. [ ] a @",
                                          "> - [ ] a @",
                                          "* [ ] a b @",
                                          "+ [ ] a @2026-12-22 @"};
    for (size_t at = 0; at < sizeof offered / sizeof offered[0]; ++at)
    {
        size_t length = strlen(offered[at]);
        struct task_assist offer = offer_of(offered[at], today);
        require(offer.kind == TASK_ASSIST_KIND_DATE && offer.count == task_assist_max_items &&
                    offer.replace.start == length - 1 && offer.replace.end == length,
                "an `@` after a blank in a task's text offers the days");
    }
    require(offer_at("- [ ] a @ b", 9, today).kind == TASK_ASSIST_KIND_DATE &&
                offer_at("- [ ] a @\tb", 9, today).kind == TASK_ASSIST_KIND_DATE &&
                offer_at("- [ ] a @\xe3\x80\x80"
                         "b",
                         9, today)
                        .kind == TASK_ASSIST_KIND_DATE,
            "a blank after the caret ends the word as the line's end does");
    static const char *const refused[] = {
        "@",          " @",       "a @",        "- @",         "- a @",
        "- [y] a @",  "- [ ]@",   "- [ ] a@",   "- [ ] abc@",  "- [ ] \xe7\x89\x9b\xe4\xb9\xb3@",
        "- [ ] a.b@", "-[ ] a @", "- [ ] a @@", "x - [ ] a @", "- [ ] a \xe3\x80\x81@"};
    for (size_t at = 0; at < sizeof refused / sizeof refused[0]; ++at)
        require(nothing(offer_of(refused[at], today)),
                "an `@` inside a word or outside a task's text offers nothing");
    require(nothing(offer_at("- @ [ ] a", 3, today)) && nothing(offer_at("@ - [ ] a", 1, today)),
            "an `@` before the box offers nothing");
    require(
        nothing(offer_at("- [ ] a @b", 9, today)) && nothing(offer_at("- [ ] @abc", 7, today)) &&
            nothing(offer_at("- [ ] @\xe7\x89\x9b", 7, today)) &&
            nothing(offer_at("- [ ] a @", 7, today)) && nothing(offer_at("- [ ] a @", 8, today)),
        "text right after the caret, or a caret that is not after the `@`, offers nothing");
}

/* One candidate put into the line is read back by task_line as the day it says. */
static void candidate_reads_back(const char *_Nonnull source,
                                 const struct task_assist *_Nonnull offer, size_t index)
{
    char line[line_capacity];
    put(source, offer, index, line);
    struct task_line read = read_back(line, 2);
    struct task_assist_item item = offer->items[index];
    switch (item.choice)
    {
    case TASK_ASSIST_CHOICE_TODAY:
    case TASK_ASSIST_CHOICE_TOMORROW:
    case TASK_ASSIST_CHOICE_WEEKEND:
    case TASK_ASSIST_CHOICE_NEXT_MONDAY:
        require(read.date.kind == TASK_DATE_DAY && read.date.first_day == item.day &&
                    read.date_word.start == offer->replace.start,
                "a day's candidate is read as that whole day");
        break;
    case TASK_ASSIST_CHOICE_TIME:
        require(read.date.kind == TASK_DATE_NONE,
                "the day and T alone are plain words until the time is typed");
        require(strlen(line) + 6 < line_capacity, "the time fits");
        memcpy(line + strlen(line), "14:00", 6);
        read = read_back(line, 2);
        require(read.date.kind == TASK_DATE_TIME && read.date.first_day == item.day &&
                    read.date.first_minute == 14 * 60,
                "with the time typed after it, it is that day's time");
        break;
    case TASK_ASSIST_CHOICE_PICK:
    case TASK_ASSIST_CHOICE_RANGE:
        require(item.text[0] == '\0' && read.date.kind == TASK_DATE_NONE,
                "opening the month puts nothing in");
        break;
    case TASK_ASSIST_CHOICE_IN_PROGRESS:
    case TASK_ASSIST_CHOICE_ON_HOLD:
    case TASK_ASSIST_CHOICE_DONE:
        require(false, "a date offer has no state");
        break;
    }
}

/* Every candidate of a week of todays, with the `@` at the line's end. */
static void line_reads_back(const char *_Nonnull line)
{
    for (int32_t today = day_of(2026, 12, 14); today < day_of(2026, 12, 21); ++today)
    {
        struct task_assist offer = offer_of(line, today);
        require(offer.count == task_assist_max_items, "all seven are offered");
        for (size_t index = 0; index < offer.count; ++index)
            candidate_reads_back(line, &offer, index);
    }
}

static void candidates_read_back(void)
{
    line_reads_back("- [ ] buy milk @");
    line_reads_back("- [-] \xe7\x89\x9b\xe4\xb9\xb3\xe3\x80\x80@");
    line_reads_back("- [x] a\t@");
    line_reads_back("- [ ] @");
    line_reads_back("- [ ] a @2026-12-01T @");
}

static void calendar_end(void)
{
    static const char line[] = "- [ ] a @";
    int32_t last = day_of(9999, 12, 31);
    struct task_assist offer = offer_of(line, last);
    require(offer.kind == TASK_ASSIST_KIND_DATE && offer.count == 4 &&
                offer.items[0].choice == TASK_ASSIST_CHOICE_TODAY &&
                strcmp(offer.items[0].text, "@9999-12-31") == 0 &&
                offer.items[1].choice == TASK_ASSIST_CHOICE_PICK &&
                offer.items[2].choice == TASK_ASSIST_CHOICE_TIME &&
                strcmp(offer.items[2].text, "@9999-12-31T") == 0 &&
                offer.items[3].choice == TASK_ASSIST_CHOICE_RANGE,
            "on the calendar's last day, the days after it are left out");
    for (int32_t today = last - 7; today < last; ++today)
    {
        offer = offer_of(line, today);
        require(offer.count >= 5 && offer.count <= task_assist_max_items &&
                    offer.items[1].choice == TASK_ASSIST_CHOICE_TOMORROW,
                "in the last week tomorrow is still offered");
        for (size_t index = 0; index < offer.count; ++index)
            require(offer.items[index].day <= last, "no candidate is after the last day");
    }
    offer = offer_of(line, day_of(1, 1, 1));
    require(offer.count == task_assist_max_items && strcmp(offer.items[0].text, "@0001-01-01") == 0,
            "the calendar's first day offers all seven, the year in four digits");
}

static bool allocation_enabled(void)
{
    struct task_assist offer = {.kind = TASK_ASSIST_KIND_NONE};
    struct task_assist_request request = {"- [ ] a @", 9, 9, 0};
    allocation_probe_fail_at(1);
    enum task_assist_outcome outcome = task_assist_offer(&request, &offer);
    allocation_probe_fail_at(0);
    return outcome == TASK_ASSIST_OUT_OF_MEMORY;
}

static void allocation_failures(void)
{
    if (!allocation_enabled())
        return;
    static const char line[] = "- [ ] `a` @";
    struct task_assist_request request = {line, sizeof line - 1, sizeof line - 1,
                                          day_of(2026, 12, 16)};
    struct task_assist offer = {.kind = TASK_ASSIST_KIND_NONE};
    allocation_probe_fail_at(0);
    require(task_assist_offer(&request, &offer) == TASK_ASSIST_READY &&
                offer.kind == TASK_ASSIST_KIND_DATE,
            "the fixture offers the days");
    size_t count = allocation_probe_calls();
    require(count > 0, "reading a task's line allocates");
    for (size_t nth = 1; nth <= count; ++nth)
    {
        struct task_assist kept = {.kind = TASK_ASSIST_KIND_STATE, .count = 77};
        allocation_probe_fail_at(nth);
        enum task_assist_outcome outcome = task_assist_offer(&request, &kept);
        allocation_probe_fail_at(0);
        require(outcome == TASK_ASSIST_OUT_OF_MEMORY && kept.kind == TASK_ASSIST_KIND_STATE &&
                    kept.count == 77,
                "every allocation failure preserves out");
    }
}

static void day_words(void)
{
    int32_t first = 0;
    int32_t last = 0;
    require(diagram_calendar_day((struct diagram_date){1, 1, 1}, &first) &&
                diagram_calendar_day((struct diagram_date){9999, 12, 31}, &last) &&
                first == diagram_calendar_first_day && last == diagram_calendar_last_day,
            "the calendar's first and last day numbers are the ones it makes");
    char text[task_date_text_range_capacity] = "kept";
    require(task_date_text_day(day_of(2026, 12, 22), text, task_date_text_day_capacity) ==
                    TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@2026-12-22") == 0,
            "a day in exactly its capacity");
    require(task_date_text_day(first, text, sizeof text) == TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@0001-01-01") == 0 &&
                task_date_text_day(last, text, sizeof text) == TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@9999-12-31") == 0 &&
                task_date_text_day(day_of(987, 3, 5), text, sizeof text) ==
                    TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@0987-03-05") == 0,
            "the first and the last day, zero-padded");
    memcpy(text, "kept", 5);
    require(task_date_text_day(last, text, task_date_text_day_capacity - 1) ==
                    TASK_DATE_TEXT_TOO_LONG &&
                task_date_text_day(last, text, 0) == TASK_DATE_TEXT_TOO_LONG &&
                task_date_text_day(first - 1, text, sizeof text) == TASK_DATE_TEXT_NOT_A_DAY &&
                task_date_text_day(last + 1, text, sizeof text) == TASK_DATE_TEXT_NOT_A_DAY &&
                task_date_text_day(-1, text, sizeof text) == TASK_DATE_TEXT_NOT_A_DAY &&
                task_date_text_day(0, text, sizeof text) == TASK_DATE_TEXT_NOT_A_DAY &&
                strcmp(text, "kept") == 0,
            "a short capacity or a day outside the calendar writes nothing");
}

static void range_words(void)
{
    int32_t first = day_of(2026, 12, 22);
    int32_t last = day_of(2027, 1, 3);
    char text[task_date_text_range_capacity] = "";
    require(task_date_text_range(first, last, text, sizeof text) == TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@2026-12-22..2027-01-03") == 0,
            "a range in exactly its capacity");
    char line[line_capacity] = "- [ ] trip ";
    memcpy(line + strlen(line), text, strlen(text) + 1);
    struct task_line read = read_back(line, 2);
    require(read.date.kind == TASK_DATE_DAY_RANGE && read.date.first_day == first &&
                read.date.last_day == last,
            "task_line reads the range that was written");
    require(task_date_text_range(first, first, text, task_date_text_day_capacity) ==
                    TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@2026-12-22") == 0,
            "a range of one day is the single day");
    require(task_date_text_range(diagram_calendar_first_day, diagram_calendar_last_day, text,
                                 sizeof text) == TASK_DATE_TEXT_WRITTEN &&
                strcmp(text, "@0001-01-01..9999-12-31") == 0,
            "the whole calendar");
    memcpy(text, "kept", 5);
    require(
        task_date_text_range(last, first, text, sizeof text) == TASK_DATE_TEXT_BAD_RANGE &&
            task_date_text_range(first, last, text, sizeof text - 1) == TASK_DATE_TEXT_TOO_LONG &&
            task_date_text_range(first, first, text, task_date_text_day_capacity - 1) ==
                TASK_DATE_TEXT_TOO_LONG &&
            task_date_text_range(diagram_calendar_first_day - 1, last, text, sizeof text) ==
                TASK_DATE_TEXT_NOT_A_DAY &&
            task_date_text_range(first, diagram_calendar_last_day + 1, text, sizeof text) ==
                TASK_DATE_TEXT_NOT_A_DAY &&
            strcmp(text, "kept") == 0,
        "a range that ends before it starts, does not fit or leaves the calendar writes nothing");
}

static struct task_month month_of(int year, int month, int week_start)
{
    struct task_month grid = {.year = 0};
    require(task_month_of(year, month, week_start, &grid) == TASK_MONTH_READY,
            "the fixture's month exists");
    return grid;
}

static void month_grids(void)
{
    struct task_month december = month_of(2026, 12, 0);
    require(december.year == 2026 && december.month == 12 && december.week_start == 0 &&
                december.first_day == day_of(2026, 12, 1) &&
                december.last_day == day_of(2026, 12, 31) &&
                december.first_cell == day_of(2026, 11, 30),
            "December 2026 from Monday starts on November 30");
    require(month_of(2026, 12, 6).first_cell == day_of(2026, 11, 29) &&
                month_of(2026, 12, 1).first_cell == day_of(2026, 12, 1) &&
                month_of(2026, 12, 2).first_cell == day_of(2026, 11, 25),
            "from Sunday, from the 1st's own weekday, and from the day after it");
    require(month_of(2024, 2, 0).last_day == day_of(2024, 2, 29) &&
                month_of(2026, 2, 0).last_day == day_of(2026, 2, 28) &&
                month_of(1900, 2, 0).last_day == day_of(1900, 2, 28) &&
                month_of(2000, 2, 0).last_day == day_of(2000, 2, 29) &&
                month_of(2026, 4, 0).last_day == day_of(2026, 4, 30) &&
                month_of(2026, 1, 0).last_day == day_of(2026, 1, 31),
            "the last day of months of every length");
    for (int week_start = 0; week_start < 7; ++week_start)
        for (int month = 1; month <= 12; ++month)
        {
            struct task_month grid = month_of(2027, month, week_start);
            require(diagram_calendar_weekday(grid.first_cell) == week_start &&
                        grid.first_cell <= grid.first_day && grid.first_day - grid.first_cell < 7 &&
                        grid.first_cell + task_month_cells > grid.last_day &&
                        task_month_cells == task_month_weeks * 7,
                    "six weeks from the week's first day hold the whole month");
        }
}

static void month_refusals(void)
{
    struct task_month kept = month_of(2026, 12, 0);
    struct task_month grid = kept;
    require(task_month_of(2026, 0, 0, &grid) == TASK_MONTH_NO_SUCH_MONTH &&
                task_month_of(2026, 13, 0, &grid) == TASK_MONTH_NO_SUCH_MONTH &&
                task_month_of(0, 12, 0, &grid) == TASK_MONTH_NO_SUCH_MONTH &&
                task_month_of(10000, 1, 0, &grid) == TASK_MONTH_NO_SUCH_MONTH &&
                task_month_of(2026, 12, -1, &grid) == TASK_MONTH_NO_SUCH_WEEKDAY &&
                task_month_of(2026, 12, 7, &grid) == TASK_MONTH_NO_SUCH_WEEKDAY &&
                memcmp(&grid, &kept, sizeof grid) == 0,
            "a month or a weekday that does not exist leaves out unchanged");
    struct task_month forged = kept;
    forged.week_start = 9;
    require(task_month_previous(&forged, &grid) == TASK_MONTH_NO_SUCH_WEEKDAY &&
                task_month_next(&forged, &grid) == TASK_MONTH_NO_SUCH_WEEKDAY &&
                memcmp(&grid, &kept, sizeof grid) == 0,
            "stepping keeps the same refusals");
}

static void month_steps(void)
{
    struct task_month grid = month_of(2026, 12, 6);
    require(task_month_next(&grid, &grid) == TASK_MONTH_READY && grid.year == 2027 &&
                grid.month == 1 && grid.week_start == 6 && grid.first_day == day_of(2027, 1, 1) &&
                grid.first_cell == day_of(2026, 12, 27),
            "after December comes January of the next year, in place");
    require(task_month_next(&grid, &grid) == TASK_MONTH_READY && grid.year == 2027 &&
                grid.month == 2 && grid.last_day == day_of(2027, 2, 28),
            "the next month of the same year");
    require(task_month_previous(&grid, &grid) == TASK_MONTH_READY && grid.month == 1 &&
                task_month_previous(&grid, &grid) == TASK_MONTH_READY && grid.year == 2026 &&
                grid.month == 12 && grid.week_start == 6 && grid.last_day == day_of(2026, 12, 31),
            "before January comes December of the year before");
}

static void month_ends(void)
{
    struct task_month first = month_of(1, 1, 0);
    require(first.first_day == diagram_calendar_first_day &&
                first.first_cell == diagram_calendar_first_day,
            "0001-01-01 is a Monday: from Monday the grid starts on it");
    for (int week_start = 1; week_start < 7; ++week_start)
    {
        struct task_month grid = month_of(1, 1, week_start);
        require(grid.first_cell == diagram_calendar_first_day - (7 - week_start) &&
                    grid.first_cell >= 0 && grid.first_day == diagram_calendar_first_day,
                "from another weekday the first cells are before the calendar, not negative");
    }
    struct task_month kept = first;
    require(task_month_previous(&first, &first) == TASK_MONTH_NO_SUCH_MONTH &&
                memcmp(&first, &kept, sizeof first) == 0,
            "there is no month before 0001-01");
    struct task_month last = month_of(9999, 12, 0);
    kept = last;
    require(last.last_day == diagram_calendar_last_day &&
                last.first_cell + task_month_cells - 1 > diagram_calendar_last_day,
            "the last month's grid runs past the calendar's last day");
    require(task_month_next(&last, &last) == TASK_MONTH_NO_SUCH_MONTH &&
                memcmp(&last, &kept, sizeof last) == 0,
            "there is no month after 9999-12");
    char text[task_date_text_day_capacity] = "kept";
    require(task_date_text_day(month_of(1, 1, 3).first_cell, text, sizeof text) ==
                    TASK_DATE_TEXT_NOT_A_DAY &&
                task_date_text_day(last.first_cell + task_month_cells - 1, text, sizeof text) ==
                    TASK_DATE_TEXT_NOT_A_DAY,
            "a cell outside the calendar has no word");
}

/* #1611: the `\xef\xbc\xa0` (U+FF20) an IME commits for the `@` key asks for the days as `@` does.
 * Its three bytes are the range, so the candidate puts the half-width writing in its place. */
static void fullwidth_signs(void)
{
    int32_t today = day_of(2026, 12, 16);
    static const char *const offered[] = {"- [ ] a \xef\xbc\xa0", "- [ ] \xef\xbc\xa0",
                                          "- [x] \xe7\x89\x9b\xe4\xb9\xb3\xe3\x80\x80\xef\xbc\xa0",
                                          "> 1. [-] a\t\xef\xbc\xa0"};
    for (size_t at = 0; at < sizeof offered / sizeof offered[0]; ++at)
    {
        size_t length = strlen(offered[at]);
        struct task_assist offer = offer_of(offered[at], today);
        require(offer.kind == TASK_ASSIST_KIND_DATE && offer.count == task_assist_max_items &&
                    offer.replace.start == length - 3 && offer.replace.end == length,
                "a full-width sign after a blank in a task's text offers the days in its place");
    }
    struct task_assist offer = offer_of(offered[0], today);
    char line[line_capacity];
    put(offered[0], &offer, 0, line);
    require(strcmp(line, "- [ ] a @2026-12-16") == 0,
            "the candidate replaces the full-width sign with the half-width writing");
    require(offer_at("- [ ] a \xef\xbc\xa0 b", 11, today).kind == TASK_ASSIST_KIND_DATE,
            "a blank after the caret ends the full-width sign's word too");
    static const char *const refused[] = {
        "\xef\xbc\xa0",        "- \xef\xbc\xa0",        "- [ ]\xef\xbc\xa0",
        "- [ ] a\xef\xbc\xa0", "- [ ] a \xef\xbc\xa1",  "- [ ] a \xbc\xa0",
        "a \xef\xbc\xa0",      "- [ ] a \xef\xbc\xa0@", "- [ ] a @\xef\xbc\xa0"};
    for (size_t at = 0; at < sizeof refused / sizeof refused[0]; ++at)
        require(nothing(offer_of(refused[at], today)),
                "a full-width sign inside a word or outside a task's text offers nothing");
    require(nothing(offer_at("- [ ] a \xef\xbc\xa0"
                             "b",
                             11, today)) &&
                nothing(offer_at("- [ ] a \xef\xbc\xa0", 9, today)),
            "text right after the caret, or a caret inside the sign, offers nothing");
}

static struct task_assist_row row_of(const struct task_assist *_Nonnull offer, size_t index,
                                     enum folio_language language)
{
    struct task_assist_row row = {.choice = TASK_ASSIST_CHOICE_RANGE};
    require(task_assist_row_format(&offer->items[index], language, &row) == UI_TEXT_FORMAT_READY &&
                row.choice == offer->items[index].choice,
            "a candidate's row is made and keeps its choice");
    return row;
}

/* #1611: how the candidates read in the list. 2026-12-19 is a Saturday. */
static void row_words(void)
{
    static const char *const labels[] = {"今日（土）",    "明日（日）",  "今週末（土）",
                                         "来週の月曜",    "日付を選ぶ…", "時刻を付ける",
                                         "何日かにわたる"};
    static const char *const codes[] = {
        "2026-12-19", "2026-12-20", "2026-12-26", "2026-12-21", "", "T", ""};
    struct task_assist days = offer_of("- [ ] a @", day_of(2026, 12, 19));
    require(days.count == task_assist_max_items, "the seven days are offered");
    for (size_t index = 0; index < sizeof labels / sizeof labels[0]; ++index)
    {
        struct task_assist_row row = row_of(&days, index, FOLIO_LANGUAGE_JA);
        require(strcmp(row.label, labels[index]) == 0 && strcmp(row.code, codes[index]) == 0,
                "a day reads as its word and the weekday, with the date it puts in beside it");
    }
    require(strcmp(row_of(&days, 0, FOLIO_LANGUAGE_EN).label, "Today (Sat)") == 0 &&
                strcmp(row_of(&days, 1, FOLIO_LANGUAGE_EN).label, "Tomorrow (Sun)") == 0 &&
                strcmp(row_of(&days, 3, FOLIO_LANGUAGE_EN).label, "Next Monday") == 0 &&
                strcmp(row_of(&days, 2, FOLIO_LANGUAGE_ZH_HANS).label, "本周末（周六）") == 0,
            "the words and the weekday follow the language");
    static const char *const states[] = {"進行中", "保留", "完了"};
    static const char *const boxes[] = {"[ ]", "[-]", "[x]"};
    struct task_assist marks = offer_of("- [", day_of(2026, 12, 19));
    require(marks.count == sizeof states / sizeof states[0], "the three states are offered");
    for (size_t index = 0; index < sizeof states / sizeof states[0]; ++index)
    {
        struct task_assist_row row = row_of(&marks, index, FOLIO_LANGUAGE_JA);
        require(strcmp(row.label, states[index]) == 0 && strcmp(row.code, boxes[index]) == 0,
                "a state reads as its word, with its box without the blank beside it");
    }
    require(strcmp(row_of(&marks, 1, FOLIO_LANGUAGE_ZH_HANS).label, "暂缓") == 0 &&
                strcmp(row_of(&marks, 2, FOLIO_LANGUAGE_EN).label, "Done") == 0,
            "the states use the words the agenda and the menu use");
    require(weekday_text_id(0) == UI_TEXT_WEEKDAY_MONDAY &&
                weekday_text_id(6) == UI_TEXT_WEEKDAY_SUNDAY &&
                weekday_text_id(7) == UI_TEXT_WEEKDAY_MONDAY &&
                weekday_text_id(-1) == UI_TEXT_WEEKDAY_SUNDAY,
            "a weekday's word is found for any day number");
}

/* #1617: the day being picked in the small month. Today is 2026-12-30, a Wednesday. */
static struct task_month_pick pick_at(int32_t day, int week_start, bool ranging)
{
    struct task_month_pick pick = {.day = 0};
    require(task_month_pick_begin(day, week_start, ranging, &pick) == TASK_MONTH_READY,
            "a day of the calendar opens its month");
    return pick;
}

static void pick_begins(void)
{
    struct task_month_pick pick = pick_at(day_of(2026, 12, 30), 6, false);
    require(pick.month.year == 2026 && pick.month.month == 12 && pick.month.week_start == 6 &&
                pick.day == day_of(2026, 12, 30) && !pick.ranging && !pick.anchored,
            "the month opens on the given day with nothing ranged");
    struct task_month_pick ranged = pick_at(day_of(2026, 12, 30), 0, true);
    require(ranged.ranging && !ranged.anchored, "a range opens without its first end");
    struct task_month_pick kept = pick;
    require(task_month_pick_begin(diagram_calendar_first_day - 1, 0, false, &pick) ==
                    TASK_MONTH_NO_SUCH_MONTH &&
                task_month_pick_begin(diagram_calendar_last_day + 1, 0, false, &pick) ==
                    TASK_MONTH_NO_SUCH_MONTH &&
                task_month_pick_begin(day_of(2026, 12, 30), 7, false, &pick) ==
                    TASK_MONTH_NO_SUCH_WEEKDAY &&
                memcmp(&pick, &kept, sizeof pick) == 0,
            "a day outside the calendar and a week start outside 0..6 open nothing");
}

static void pick_moves(void)
{
    struct task_month_pick pick = pick_at(day_of(2026, 12, 30), 0, false);
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_DAY) &&
                pick.day == day_of(2026, 12, 31) && pick.month.month == 12,
            "the next day inside the month keeps the month");
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_DAY) &&
                pick.day == day_of(2027, 1, 1) && pick.month.year == 2027 && pick.month.month == 1,
            "the next day over the month's end shows the next month");
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_PREVIOUS_DAY) &&
                pick.day == day_of(2026, 12, 31) && pick.month.year == 2026 &&
                pick.month.month == 12,
            "the previous day over the month's start shows the month before");
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_PREVIOUS_WEEK) &&
                pick.day == day_of(2026, 12, 24) &&
                task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_WEEK) &&
                task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_WEEK) &&
                pick.day == day_of(2027, 1, 7) && pick.month.month == 1,
            "a week is seven days, across months too");
    pick = pick_at(day_of(2027, 1, 31), 0, false);
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_MONTH) &&
                pick.day == day_of(2027, 2, 28) && pick.month.month == 2,
            "a month step takes the month's last day when it has no such day");
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_PREVIOUS_MONTH) &&
                pick.day == day_of(2027, 1, 28) &&
                task_month_pick_move(&pick, TASK_MONTH_STEP_PREVIOUS_MONTH) &&
                pick.day == day_of(2026, 12, 28) && pick.month.year == 2026,
            "a month step keeps the day of the month and crosses the year");
    require(task_month_pick_to(&pick, day_of(2026, 12, 3)) && pick.month.month == 12 &&
                task_month_pick_to(&pick, day_of(2027, 3, 9)) && pick.month.year == 2027 &&
                pick.month.month == 3 && pick.day == day_of(2027, 3, 9),
            "a pressed day is selected and its month is shown");
}

static void pick_ends(void)
{
    struct task_month_pick first =
        pick_at(day_of(1, 1, 1), 1, false); /* the grid starts before day 1 */
    struct task_month_pick kept = first;
    require(!task_month_pick_move(&first, TASK_MONTH_STEP_PREVIOUS_DAY) &&
                !task_month_pick_move(&first, TASK_MONTH_STEP_PREVIOUS_WEEK) &&
                !task_month_pick_move(&first, TASK_MONTH_STEP_PREVIOUS_MONTH) &&
                !task_month_pick_to(&first, diagram_calendar_first_day - 1) &&
                memcmp(&first, &kept, sizeof first) == 0,
            "nothing moves before 0001-01-01");
    struct task_month_pick last = pick_at(day_of(9999, 12, 31), 0, false);
    kept = last;
    require(!task_month_pick_move(&last, TASK_MONTH_STEP_NEXT_DAY) &&
                !task_month_pick_move(&last, TASK_MONTH_STEP_NEXT_WEEK) &&
                !task_month_pick_move(&last, TASK_MONTH_STEP_NEXT_MONTH) &&
                !task_month_pick_to(&last, diagram_calendar_last_day + 1) &&
                memcmp(&last, &kept, sizeof last) == 0,
            "nothing moves after 9999-12-31");
    require(task_month_pick_cell(&first, 0, 0).number == 0 &&
                task_month_pick_cell(&last, task_month_cells - 1, 0).number == 0 &&
                task_month_pick_cell(&last, -1, 0).number == 0 &&
                task_month_pick_cell(&last, task_month_cells, 0).number == 0,
            "a cell outside the calendar or the grid is no day");
}

static void pick_accepts(void)
{
    int32_t first = -1;
    int32_t last = -1;
    struct task_month_pick pick = pick_at(day_of(2026, 12, 22), 0, false);
    require(task_month_pick_accept(&pick, &first, &last) == TASK_MONTH_ANSWER_CHOSEN &&
                first == day_of(2026, 12, 22) && last == first,
            "a single day is chosen at once");
    task_month_pick_mark(&pick);
    require(pick.ranging && pick.anchored && pick.anchor == day_of(2026, 12, 22),
            "the mark makes the selected day the range's first end");
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_WEEK) &&
                task_month_pick_accept(&pick, &first, &last) == TASK_MONTH_ANSWER_CHOSEN &&
                first == day_of(2026, 12, 22) && last == day_of(2026, 12, 29),
            "the range runs from the first end to the selected day");
    require(task_month_pick_to(&pick, day_of(2026, 12, 18)) &&
                task_month_pick_accept(&pick, &first, &last) == TASK_MONTH_ANSWER_CHOSEN &&
                first == day_of(2026, 12, 18) && last == day_of(2026, 12, 22),
            "an end picked before the first end is the range's start");
    task_month_pick_mark(&pick);
    require(!pick.ranging && !pick.anchored &&
                task_month_pick_accept(&pick, &first, &last) == TASK_MONTH_ANSWER_CHOSEN &&
                first == day_of(2026, 12, 18) && last == first,
            "the mark on a range gives it up for a single day");
    struct task_month_pick asked = pick_at(day_of(2026, 12, 30), 0, true);
    first = -1;
    last = -1;
    require(task_month_pick_accept(&asked, &first, &last) == TASK_MONTH_ANSWER_STARTED &&
                first == -1 && last == -1 && asked.anchored && asked.anchor == day_of(2026, 12, 30),
            "a range that was asked for takes its first end before anything is chosen");
    require(task_month_pick_move(&asked, TASK_MONTH_STEP_NEXT_DAY) &&
                task_month_pick_accept(&asked, &first, &last) == TASK_MONTH_ANSWER_CHOSEN &&
                first == day_of(2026, 12, 30) && last == day_of(2026, 12, 31),
            "the second accept chooses the range");
}

static void pick_cells(void)
{
    int32_t today = day_of(2026, 12, 30);
    struct task_month_pick pick =
        pick_at(day_of(2026, 12, 22), 0, false); /* the grid starts 11-30 */
    struct task_month_cell before = task_month_pick_cell(&pick, 0, today);
    require(before.number == 30 && before.outside && !before.today && !before.selected &&
                !before.ranged && !before.anchor && before.day == day_of(2026, 11, 30),
            "the first cell is a day of the month before");
    struct task_month_cell selected = task_month_pick_cell(&pick, 22, today);
    require(selected.number == 22 && !selected.outside && selected.selected && !selected.ranged,
            "the selected day's cell says so");
    struct task_month_cell now = task_month_pick_cell(&pick, 30, today);
    require(now.number == 30 && now.today && !now.selected, "today's cell says so");
    require(task_month_pick_cell(&pick, 41, today).outside &&
                task_month_pick_cell(&pick, 41, today).number == 10,
            "the last cell is a day of the month after");
    task_month_pick_mark(&pick);
    require(task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_DAY) &&
                task_month_pick_move(&pick, TASK_MONTH_STEP_NEXT_DAY),
            "the selected day moves away from the first end");
    struct task_month_cell anchor = task_month_pick_cell(&pick, 22, today);
    struct task_month_cell middle = task_month_pick_cell(&pick, 23, today);
    struct task_month_cell end = task_month_pick_cell(&pick, 24, today);
    require(anchor.anchor && anchor.ranged && !anchor.selected && middle.ranged && !middle.anchor &&
                end.ranged && end.selected && !task_month_pick_cell(&pick, 21, today).ranged &&
                !task_month_pick_cell(&pick, 25, today).ranged,
            "the range covers the first end through the selected day");
    require(task_month_pick_to(&pick, day_of(2026, 12, 20)) &&
                task_month_pick_cell(&pick, 20, today).ranged &&
                task_month_pick_cell(&pick, 21, today).ranged &&
                task_month_pick_cell(&pick, 22, today).anchor &&
                !task_month_pick_cell(&pick, 23, today).ranged,
            "the range also runs backwards from the first end");
}

static void month_names(void)
{
    require(month_text_id(1) == UI_TEXT_MONTH_JANUARY &&
                month_text_id(12) == UI_TEXT_MONTH_DECEMBER &&
                month_text_id(13) == UI_TEXT_MONTH_JANUARY &&
                month_text_id(0) == UI_TEXT_MONTH_DECEMBER,
            "a month's name is found for any month number");
}

/* #1622: the guide's samples. */
static bool sample_is(enum task_guide_sample sample, int32_t today, const char *_Nonnull expected)
{
    char text[task_guide_text_capacity] = "kept";
    return task_guide_sample_text(sample, today, text, sizeof text) == TASK_GUIDE_READY &&
           strcmp(text, expected) == 0;
}

static void guide_samples(void)
{
    int32_t today = day_of(2026, 12, 30);
    require(sample_is(TASK_GUIDE_SAMPLE_IN_PROGRESS, today, "- [ ] ") &&
                sample_is(TASK_GUIDE_SAMPLE_ON_HOLD, today, "- [-] ") &&
                sample_is(TASK_GUIDE_SAMPLE_DONE, today, "- [x] "),
            "the three states are shown as a list item's box");
    require(sample_is(TASK_GUIDE_SAMPLE_DAY, today, "@2026-12-30") &&
                sample_is(TASK_GUIDE_SAMPLE_TIME, today, "@2026-12-30T14:00") &&
                sample_is(TASK_GUIDE_SAMPLE_SPAN, today, "@2026-12-30T14:00-15:00") &&
                sample_is(TASK_GUIDE_SAMPLE_RANGE, today, "@2026-12-30..2027-01-03"),
            "the four dates carry today, and the range ends four days after it");
    char small[8] = "kept";
    require(task_guide_sample_text(TASK_GUIDE_SAMPLE_DAY, today, small, sizeof small) ==
                    TASK_GUIDE_TOO_LONG &&
                task_guide_sample_text(TASK_GUIDE_SAMPLE_DONE, today, small, 6) ==
                    TASK_GUIDE_TOO_LONG &&
                strcmp(small, "kept") == 0,
            "a sample that does not fit is not written");
    int32_t last = day_of(9999, 12, 31);
    require(task_guide_sample_text(TASK_GUIDE_SAMPLE_RANGE, last, small, sizeof small) ==
                    TASK_GUIDE_NO_SUCH_DAY &&
                task_guide_sample_text(TASK_GUIDE_SAMPLE_DAY, last + 1, small, sizeof small) ==
                    TASK_GUIDE_NO_SUCH_DAY &&
                strcmp(small, "kept") == 0,
            "a day outside the calendar has no sample");
    require((size_t)TASK_GUIDE_SAMPLE_RANGE + 1 == task_guide_sample_count &&
                (size_t)TASK_GUIDE_SAMPLE_DAY == task_guide_state_count,
            "the counts follow the samples");
}

/* The line after the sample is put in with the caret at `caret`. */
static bool guide_puts(const char *_Nonnull line, size_t caret, enum task_guide_sample sample,
                       const char *_Nonnull expected)
{
    struct task_guide_edit edit = {.replace = {99, 99}, .text = "kept"};
    struct task_assist_request place = {line, strlen(line), caret, day_of(2026, 12, 30)};
    if (task_guide_put(&place, sample, &edit) != TASK_GUIDE_READY ||
        edit.replace.start != edit.replace.end || edit.replace.start > strlen(line))
        return false;
    char made[line_capacity * 2] = "";
    memcpy(made, line, edit.replace.start);
    made[edit.replace.start] = '\0';
    (void)bounded_text_append(made, sizeof made, edit.text);
    (void)bounded_text_append(made, sizeof made, line + edit.replace.start);
    return strcmp(made, expected) == 0;
}

static void guide_states(void)
{
    require(guide_puts("", 0, TASK_GUIDE_SAMPLE_IN_PROGRESS, "- [ ] ") &&
                guide_puts("buy milk", 3, TASK_GUIDE_SAMPLE_ON_HOLD, "- [-] buy milk") &&
                guide_puts("  > note", 8, TASK_GUIDE_SAMPLE_DONE, "  > - [x] note"),
            "a state goes to the head of a plain line, after the indentation and the quote");
    require(guide_puts("- buy milk", 0, TASK_GUIDE_SAMPLE_IN_PROGRESS, "- [ ] buy milk") &&
                guide_puts("  12. call", 4, TASK_GUIDE_SAMPLE_ON_HOLD, "  12. [-] call") &&
                guide_puts("* ", 2, TASK_GUIDE_SAMPLE_DONE, "* [x] "),
            "a list item without a box gets only the box");
    struct task_guide_edit edit = {.replace = {99, 99}, .text = "kept"};
    const char *boxed[] = {"- [ ] one", "- [x] one", "1) [-] one", "  - [ ]", "- [?] one"};
    for (size_t at = 0; at < sizeof boxed / sizeof boxed[0]; ++at)
    {
        struct task_assist_request place = {boxed[at], strlen(boxed[at]), 0, day_of(2026, 12, 30)};
        require(task_guide_put(&place, TASK_GUIDE_SAMPLE_DONE, &edit) == TASK_GUIDE_ALREADY_TASK &&
                    edit.replace.start == 99 && strcmp(edit.text, "kept") == 0,
                "a line whose item has a box gets no state and out is kept");
    }
    require(guide_puts("- [link](x) one", 0, TASK_GUIDE_SAMPLE_IN_PROGRESS,
                       "- [ ] [link](x) one") &&
                guide_puts("- [ab] one", 0, TASK_GUIDE_SAMPLE_IN_PROGRESS, "- [ ] [ab] one") &&
                guide_puts("-plain", 0, TASK_GUIDE_SAMPLE_IN_PROGRESS, "- [ ] -plain"),
            "brackets that are no box, and a dash that is no mark, are text");
}

static void guide_dates(void)
{
    require(guide_puts("- [ ] one", 9, TASK_GUIDE_SAMPLE_DAY, "- [ ] one @2026-12-30") &&
                guide_puts("- [ ] one ", 10, TASK_GUIDE_SAMPLE_TIME,
                           "- [ ] one @2026-12-30T14:00") &&
                guide_puts("- [ ] one two", 9, TASK_GUIDE_SAMPLE_DAY,
                           "- [ ] one @2026-12-30 two") &&
                guide_puts("- [ ] one two", 10, TASK_GUIDE_SAMPLE_SPAN,
                           "- [ ] one @2026-12-30T14:00-15:00 two") &&
                guide_puts("- [ ] onetwo", 9, TASK_GUIDE_SAMPLE_RANGE,
                           "- [ ] one @2026-12-30..2027-01-03 two"),
            "a date goes to the caret with a blank on each side where there is none");
    require(guide_puts("- [ ] \xe4\xb8\x80\xe3\x80\x80", 12, TASK_GUIDE_SAMPLE_DAY,
                       "- [ ] \xe4\xb8\x80\xe3\x80\x80@2026-12-30") &&
                guide_puts("- [ ] \xe3\x80\x80\xe4\xb8\x80", 6, TASK_GUIDE_SAMPLE_DAY,
                           "- [ ] @2026-12-30\xe3\x80\x80\xe4\xb8\x80") &&
                guide_puts("- [ ] \xe4\xb8\x80", 9, TASK_GUIDE_SAMPLE_DAY,
                           "- [ ] \xe4\xb8\x80 @2026-12-30"),
            "U+3000 is a blank, and other wide letters are not");
    require(guide_puts("- [ ] one", 0, TASK_GUIDE_SAMPLE_DAY, "- [ ] one @2026-12-30") &&
                guide_puts("  - [ ] one", 5, TASK_GUIDE_SAMPLE_DAY, "  - [ ] one @2026-12-30") &&
                guide_puts("- one", 1, TASK_GUIDE_SAMPLE_DAY, "- one @2026-12-30") &&
                guide_puts("- [ ] one", 6, TASK_GUIDE_SAMPLE_DAY, "- [ ] @2026-12-30 one"),
            "a caret before a list item's text puts the date at the line's end");
    require(guide_puts("plain", 0, TASK_GUIDE_SAMPLE_DAY, "@2026-12-30 plain") &&
                guide_puts("", 0, TASK_GUIDE_SAMPLE_DAY, "@2026-12-30") &&
                guide_puts("plain", 99, TASK_GUIDE_SAMPLE_DAY, "plain @2026-12-30"),
            "a plain line takes the date at the caret, and a caret past the line is its end");
    struct task_guide_edit edit = {.replace = {99, 99}, .text = "kept"};
    struct task_assist_request late = {"- [ ] one", 9, 9, day_of(9999, 12, 30)};
    require(task_guide_put(&late, TASK_GUIDE_SAMPLE_RANGE, &edit) == TASK_GUIDE_NO_SUCH_DAY &&
                edit.replace.start == 99 && strcmp(edit.text, "kept") == 0,
            "a range past the calendar's end is not put in and out is kept");
}

void run_task_assist_tests(void)
{
    guide_samples();
    guide_states();
    guide_dates();
    state_offers();
    date_items();
    date_places();
    fullwidth_signs();
    row_words();
    candidates_read_back();
    calendar_end();
    allocation_failures();
    day_words();
    range_words();
    month_grids();
    month_refusals();
    month_steps();
    month_ends();
    pick_begins();
    pick_moves();
    pick_ends();
    pick_accepts();
    pick_cells();
    month_names();
}
