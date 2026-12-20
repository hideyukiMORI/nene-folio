/* #1518 / ADR0137 decision 4: the agenda collected from task list notes, its groups and order, and
 * its dates in words. Core only; today is given, never read from a clock. */
#include "allocation_probe.h"
#include "bookmark_list.h"
#include "diagram_calendar.h"
#include "json_writer.h"
#include "note_text.h"
#include "task_agenda.h"
#include "task_agenda_when.h"
#include "task_counts.h"
#include "unit_tests.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t day_of(int year, int month, int day)
{
    int32_t out = 0;
    require(diagram_calendar_day((struct diagram_date){year, month, day}, &out),
            "the fixture's day exists");
    return out;
}

static struct note_text *_Nonnull agenda_note(const char *_Nonnull source)
{
    struct note_text *value = nullptr;
    require(note_text_create(source, strlen(source), &value) == NOTE_TEXT_ACCEPTED,
            "agenda note fixture is valid");
    return value;
}

static struct task_date dated(enum task_date_kind kind, int32_t first, int32_t last)
{
    return (struct task_date){
        .kind = kind, .first_day = first, .last_day = last, .first_minute = 0, .last_minute = 0};
}

static enum task_agenda_group group(enum task_state state, struct task_date date, int32_t today)
{
    enum task_agenda_group out = TASK_AGENDA_LATER;
    require(task_agenda_group_of(state, date, today, &out), "a task that is not done has a group");
    return out;
}

static void verify_groups(void)
{
    int32_t today = day_of(2026, 12, 19);
    enum task_agenda_group kept = TASK_AGENDA_WEEK;
    require(
        !task_agenda_group_of(TASK_STATE_DONE, dated(TASK_DATE_DAY, today, today), today, &kept) &&
            kept == TASK_AGENDA_WEEK,
        "a done task is in no group and out is unchanged");
    require(group(TASK_STATE_ON_HOLD, dated(TASK_DATE_DAY, today - 3, today - 3), today) ==
                TASK_AGENDA_ON_HOLD,
            "on hold wins over an overdue date");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_NONE, 0, 0), today) ==
                TASK_AGENDA_UNDATED,
            "no date");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY, today - 1, today - 1), today) ==
                TASK_AGENDA_OVERDUE,
            "yesterday is overdue");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_TIME, today, today), today) ==
                TASK_AGENDA_TODAY,
            "a time today is today's, even when the time has passed");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY, today + 1, today + 1), today) ==
                TASK_AGENDA_WEEK,
            "tomorrow is within 7 days");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY, today + 7, today + 7), today) ==
                TASK_AGENDA_WEEK,
            "the 7th day after today is within 7 days");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY, today + 8, today + 8), today) ==
                TASK_AGENDA_LATER,
            "the 8th day is later");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY_RANGE, today - 2, today), today) ==
                TASK_AGENDA_TODAY,
            "a range ending today is today's");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY_RANGE, today - 2, today + 3),
                  today) == TASK_AGENDA_TODAY,
            "a range with today inside is today's");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY_RANGE, today - 5, today - 1),
                  today) == TASK_AGENDA_OVERDUE,
            "a range whose end has passed is overdue");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY_RANGE, today + 6, today + 20),
                  today) == TASK_AGENDA_WEEK,
            "a range that starts within 7 days is placed by its start");
    require(group(TASK_STATE_IN_PROGRESS, dated(TASK_DATE_DAY_RANGE, today + 9, today + 20),
                  today) == TASK_AGENDA_LATER,
            "a range that starts after 7 days is later");
    int32_t new_year_eve = day_of(2026, 12, 28);
    require(group(TASK_STATE_IN_PROGRESS,
                  dated(TASK_DATE_DAY, day_of(2027, 1, 4), day_of(2027, 1, 4)),
                  new_year_eve) == TASK_AGENDA_WEEK &&
                group(TASK_STATE_IN_PROGRESS,
                      dated(TASK_DATE_DAY, day_of(2027, 1, 5), day_of(2027, 1, 5)),
                      new_year_eve) == TASK_AGENDA_LATER,
            "the 7 days run across the year's end");
    int32_t january_end = day_of(2027, 1, 31);
    require(group(TASK_STATE_IN_PROGRESS,
                  dated(TASK_DATE_DAY, day_of(2027, 2, 7), day_of(2027, 2, 7)),
                  january_end) == TASK_AGENDA_WEEK,
            "and across a month's end");
}

static void verify_leap_year(void)
{
    int32_t leap = day_of(2028, 2, 27);
    require(group(TASK_STATE_IN_PROGRESS,
                  dated(TASK_DATE_DAY, day_of(2028, 3, 5), day_of(2028, 3, 5)),
                  leap) == TASK_AGENDA_WEEK &&
                group(TASK_STATE_IN_PROGRESS,
                      dated(TASK_DATE_DAY, day_of(2028, 3, 6), day_of(2028, 3, 6)),
                      leap) == TASK_AGENDA_LATER &&
                group(TASK_STATE_IN_PROGRESS,
                      dated(TASK_DATE_DAY, day_of(2028, 2, 29), day_of(2028, 2, 29)),
                      leap) == TASK_AGENDA_WEEK,
            "and across 2028-02-29: the 7th day after 2/27 is 3/5");
}

static struct task_agenda_entry entry(enum task_agenda_group in, struct task_date date, size_t note,
                                      size_t line)
{
    return (struct task_agenda_entry){.group = in,
                                      .state = TASK_STATE_IN_PROGRESS,
                                      .date = date,
                                      .note = note,
                                      .line = line,
                                      .text = "",
                                      .place = ""};
}

static struct task_date at_time(int32_t day, int first, int last, enum task_date_kind kind)
{
    return (struct task_date){.kind = kind,
                              .first_day = day,
                              .last_day = day,
                              .first_minute = first,
                              .last_minute = last};
}

static void verify_order(void)
{
    int32_t today = day_of(2026, 12, 19);
    struct task_date all_day = dated(TASK_DATE_DAY, today + 2, today + 2);
    struct task_agenda_entry morning =
        entry(TASK_AGENDA_WEEK, at_time(today + 2, 9 * 60, 0, TASK_DATE_TIME), 3, 9);
    struct task_agenda_entry noon =
        entry(TASK_AGENDA_WEEK, at_time(today + 2, 12 * 60, 13 * 60, TASK_DATE_TIME_RANGE), 0, 1);
    struct task_agenda_entry noon_longer =
        entry(TASK_AGENDA_WEEK, at_time(today + 2, 12 * 60, 14 * 60, TASK_DATE_TIME_RANGE), 0, 1);
    struct task_agenda_entry whole = entry(TASK_AGENDA_WEEK, all_day, 0, 1);
    struct task_agenda_entry next_day =
        entry(TASK_AGENDA_WEEK, at_time(today + 3, 8 * 60, 0, TASK_DATE_TIME), 0, 1);
    require(task_agenda_before(&morning, &noon, today) &&
                !task_agenda_before(&noon, &morning, today),
            "on one day, the earlier time first, whatever the note");
    require(task_agenda_before(&noon, &noon_longer, today), "then the earlier end");
    require(task_agenda_before(&noon, &whole, today) && !task_agenda_before(&whole, &noon, today),
            "a task with a time before an all-day one");
    require(task_agenda_before(&whole, &next_day, today), "days before times");
    struct task_agenda_entry first_note = entry(TASK_AGENDA_WEEK, all_day, 1, 20);
    struct task_agenda_entry second_note = entry(TASK_AGENDA_WEEK, all_day, 2, 3);
    struct task_agenda_entry later_line = entry(TASK_AGENDA_WEEK, all_day, 2, 4);
    require(task_agenda_before(&first_note, &second_note, today) &&
                task_agenda_before(&second_note, &later_line, today) &&
                !task_agenda_before(&later_line, &second_note, today),
            "ties go by the notes' order, then the lines' order");
    struct task_agenda_entry overdue_old =
        entry(TASK_AGENDA_OVERDUE, dated(TASK_DATE_DAY_RANGE, today - 9, today - 4), 5, 1);
    struct task_agenda_entry overdue_new =
        entry(TASK_AGENDA_OVERDUE, dated(TASK_DATE_DAY, today - 6, today - 6), 0, 1);
    require(task_agenda_before(&overdue_new, &overdue_old, today),
            "an overdue range is placed by its last day");
    struct task_agenda_entry today_range =
        entry(TASK_AGENDA_TODAY, dated(TASK_DATE_DAY_RANGE, today - 3, today + 2), 4, 1);
    struct task_agenda_entry today_timed =
        entry(TASK_AGENDA_TODAY, at_time(today, 10 * 60, 0, TASK_DATE_TIME), 6, 1);
    require(task_agenda_before(&today_timed, &today_range, today),
            "a range in today's group is an all-day task of today");
    require(task_agenda_before(&overdue_old, &today_range, today) &&
                task_agenda_before(&today_range, &whole, today),
            "groups in their order");
    struct task_agenda_entry held_timed =
        entry(TASK_AGENDA_ON_HOLD, at_time(today, 8 * 60, 0, TASK_DATE_TIME), 2, 1);
    struct task_agenda_entry held_plain =
        entry(TASK_AGENDA_ON_HOLD, dated(TASK_DATE_NONE, 0, 0), 1, 1);
    require(task_agenda_before(&held_plain, &held_timed, today),
            "on hold goes by the notes' order only");
    struct task_agenda_entry undated_one =
        entry(TASK_AGENDA_UNDATED, dated(TASK_DATE_NONE, 0, 0), 0, 7);
    struct task_agenda_entry undated_two =
        entry(TASK_AGENDA_UNDATED, dated(TASK_DATE_NONE, 0, 0), 0, 8);
    require(task_agenda_before(&undated_one, &undated_two, today) &&
                !task_agenda_before(&undated_one, &undated_one, today),
            "undated by line; an entry is not before itself");
}

static const char first_list[] = "---\ntasks: true\n---\n"
                                 "- [ ] review   the draft @2026-12-21 again\n" /* line 4 */
                                 "- [x] sent @2026-12-18 @done(2026-12-18)\n"   /* line 5 */
                                 "- [-] waiting @2026-12-10\n"                  /* line 6 */
                                 "- [ ] call @2026-12-19T14:00-15:00\n"         /* line 7 */
                                 "- [ ] overdue @2026-12-15\n"                  /* line 8 */
                                 "plain line\n"
                                 "  - [ ] nested @2027-01-20\n"; /* line 10 */
static const char second_list[] = "---\r\ntasks: true\r\n---\r\n- [ ] someday\r\n"
                                  "- [ ] call too @2026-12-19T09:30\r\n";
static const char ordinary[] = "# Not a list\n- [ ] ignored @2026-12-19\n";

static void verify_collect(void)
{
    int32_t today = day_of(2026, 12, 19);
    struct note_text *first = agenda_note(first_list);
    struct note_text *second = agenda_note(second_list);
    struct note_text *plain = agenda_note(ordinary);
    struct task_agenda_source sources[] = {{"Work", "plan", first},
                                           {"Work", "plain", plain},
                                           {"Home", "gone", nullptr},
                                           {"Home", "todo", second}};
    struct task_agenda *agenda = nullptr;
    require(task_agenda_create(sources, 4, today, &agenda) == TASK_AGENDA_READY &&
                agenda != nullptr,
            "collect the agenda");
    require(task_agenda_today(agenda) == today && task_agenda_count(agenda) == 7 &&
                task_agenda_open(agenda) == 6 && task_agenda_held(agenda) == 1,
            "done tasks and ordinary notes are left out");
    require(task_agenda_note_count(agenda) == 2, "only the task lists are notes of the agenda");
    struct task_agenda_note plan = task_agenda_note_at(agenda, 0);
    struct task_agenda_note todo = task_agenda_note_at(agenda, 1);
    require(strcmp(plan.category, "Work") == 0 && strcmp(plan.note, "plan") == 0 &&
                plan.open == 4 && plan.held == 1 && strcmp(todo.note, "todo") == 0 &&
                todo.open == 2 && todo.held == 0,
            "each task list's counts");
    size_t found = 9;
    require(task_agenda_find(agenda, "Home", "todo", &found) && found == 1 &&
                !task_agenda_find(agenda, "Work", "plain", &found) &&
                !task_agenda_find(agenda, "Home", "plan", &found) && found == 1,
            "a note is found by both names");
    static const char *const words[] = {"overdue", "call too", "call",   "review the draft again",
                                        "nested",  "someday",  "waiting"};
    static const size_t lines[] = {8, 5, 7, 4, 10, 4, 6};
    static const enum task_agenda_group groups[] = {
        TASK_AGENDA_OVERDUE, TASK_AGENDA_TODAY,   TASK_AGENDA_TODAY,  TASK_AGENDA_WEEK,
        TASK_AGENDA_LATER,   TASK_AGENDA_UNDATED, TASK_AGENDA_ON_HOLD};
    for (size_t at = 0; at < 7; ++at)
    {
        struct task_agenda_entry got = task_agenda_at(agenda, at);
        require(strcmp(got.text, words[at]) == 0 && got.line == lines[at] &&
                    got.group == groups[at],
                "the agenda's order, words and lines");
    }
    struct task_agenda_entry nested = task_agenda_at(agenda, 4);
    require(strcmp(nested.place, "- [ ] nested @2027-01-20") == 0 && nested.note == 0,
            "the place is the whole line as a bookmark keeps it");
    require(strcmp(task_agenda_at(agenda, 5).place, "- [ ] someday") == 0,
            "the place leaves the CR out");
    require(task_agenda_group_size(agenda, TASK_AGENDA_TODAY) == 2 &&
                task_agenda_group_size(agenda, TASK_AGENDA_ON_HOLD) == 1 &&
                task_agenda_group_size(agenda, TASK_AGENDA_OVERDUE) == 1,
            "group sizes");
    task_agenda_destroy(agenda);
    task_agenda_destroy(nullptr);
    note_text_destroy(first);
    note_text_destroy(second);
    note_text_destroy(plain);
}

/* A task list over task_lines' limit, an empty agenda and the cut of a long text. */
static void verify_edges(void)
{
    int32_t today = day_of(2026, 12, 19);
    struct task_agenda *agenda = nullptr;
    struct task_agenda_source none[1] = {{"", "", nullptr}};
    require(task_agenda_create(none, 0, today, &agenda) == TASK_AGENDA_READY &&
                task_agenda_count(agenda) == 0 && task_agenda_note_count(agenda) == 0,
            "no notes, an empty agenda");
    task_agenda_destroy(agenda);
    size_t capacity = 32 + 1100 * 8;
    char *many = malloc(capacity);
    require(many != nullptr, "fixture buffer");
    size_t length = (size_t)snprintf(many, capacity, "---\ntasks: true\n---\n");
    for (size_t at = 0; at < 1100; ++at)
        length += (size_t)snprintf(many + length, capacity - length, "- [ ] a\n");
    char long_line[400] = "---\ntasks: true\n---\n- [ ] ";
    size_t head = strlen(long_line);
    for (size_t at = 0; at < 100; ++at)
        memcpy(long_line + head + at * 3, "\xe3\x81\x82", 3); /* あ */
    long_line[head + 300] = '\0';
    struct note_text *over = agenda_note(many);
    struct note_text *wide = agenda_note(long_line);
    struct task_agenda_source sources[] = {
        {"A", "many", over}, {"A", "wide", wide}, {"A", "gone", nullptr}};
    agenda = nullptr;
    size_t found = 0;
    require(task_agenda_create(sources, 3, today, &agenda) == TASK_AGENDA_READY &&
                task_agenda_note_count(agenda) == 1 && task_agenda_count(agenda) == 1 &&
                !task_agenda_find(agenda, "A", "many", &found) && task_agenda_unread(agenda) == 2,
            "a task list over the limit is no task list with a count: it could not be read, as "
            "a note without a body");
    const char *text = task_agenda_at(agenda, 0).text;
    require(strlen(text) == 198 &&
                strlen(task_agenda_at(agenda, 0).place) <= bookmark_list_text_limit,
            "a long text is cut between characters within the bookmark's limit");
    task_agenda_destroy(agenda);
    note_text_destroy(over);
    note_text_destroy(wide);
    free(many);
}

/* #1518 review: a chosen task is found again by its note, words and line, not by its row. */
static void verify_locate(void)
{
    static const char twice[] = "---\ntasks: true\n---\n- [ ] same\n- [ ] other @2026-12-15\n"
                                "- [ ] same\n";
    struct note_text *first = agenda_note(twice);
    struct note_text *second = agenda_note(second_list);
    struct task_agenda_source sources[] = {{"Work", "plan", first}, {"Home", "todo", second}};
    struct task_agenda *agenda = nullptr;
    require(task_agenda_create(sources, 2, day_of(2026, 12, 19), &agenda) == TASK_AGENDA_READY,
            "locate fixture");
    size_t found = 99;
    struct task_agenda_mark mark = {.category = "Work", .note = "plan", .line = 6, .text = "same"};
    require(task_agenda_locate(agenda, &mark, &found) && task_agenda_at(agenda, found).line == 6,
            "of two tasks with the same words, the one on the remembered line");
    mark.line = 4;
    require(task_agenda_locate(agenda, &mark, &found) && task_agenda_at(agenda, found).line == 4,
            "and the other");
    mark.line = 9;
    require(task_agenda_locate(agenda, &mark, &found) && task_agenda_at(agenda, found).line == 6,
            "a task that moved down is the nearest with its words");
    found = 99;
    mark.text = "gone";
    require(!task_agenda_locate(agenda, &mark, &found) && found == 99,
            "words no task has: none, and out is unchanged");
    mark = (struct task_agenda_mark){.category = "Home", .note = "plan", .line = 4, .text = "same"};
    require(!task_agenda_locate(agenda, &mark, &found) && found == 99,
            "the same words in another note's names: none");
    task_agenda_destroy(agenda);
    note_text_destroy(first);
    note_text_destroy(second);
}

static bool collect_with_failure(size_t nth)
{
    struct note_text *first = agenda_note(first_list);
    struct note_text *second = agenda_note(second_list);
    struct task_agenda_source sources[] = {{"Work", "plan", first}, {"Home", "todo", second}};
    struct task_agenda *agenda = nullptr;
    allocation_probe_fail_at(nth);
    enum task_agenda_outcome outcome =
        task_agenda_create(sources, 2, day_of(2026, 12, 19), &agenda);
    allocation_probe_fail_at(0);
    bool made = outcome == TASK_AGENDA_READY;
    require(made == (agenda != nullptr), "failure preserves out");
    if (made)
        require(task_agenda_count(agenda) == 7, "the agenda after the failures is whole");
    task_agenda_destroy(agenda);
    note_text_destroy(first);
    note_text_destroy(second);
    return made;
}

/* Only the measuring build sends core's allocations to the probe (eng/coverage.py). */
static bool allocation_enabled(void)
{
    allocation_probe_fail_at(1);
    struct note_text *value = nullptr;
    enum note_text_outcome outcome = note_text_create("x", 1, &value);
    allocation_probe_fail_at(0);
    note_text_destroy(value);
    return outcome == NOTE_TEXT_OUT_OF_MEMORY;
}

static void verify_allocation(void)
{
    if (!allocation_enabled())
        return;
    size_t nth = 1;
    while (nth < 256 && !collect_with_failure(nth))
        ++nth;
    require(nth > 1 && nth < 256, "the agenda's allocations fail one at a time, then it is made");
}

static void expect_when(struct task_date date, enum task_agenda_group in,
                        enum folio_language language, const char *_Nonnull expected)
{
    struct task_agenda_when when = {
        .date = date, .group = in, .today = day_of(2026, 12, 19), .language = language};
    char out[128];
    require(task_agenda_when_format(&when, out, sizeof out) == UI_TEXT_FORMAT_READY,
            "the date is written");
    if (strcmp(out, expected) != 0)
        printf("expected [%s] got [%s]\n", expected, out);
    require(strcmp(out, expected) == 0, "the agenda's date in words");
}

static void verify_when(void)
{
    int32_t friday = day_of(2026, 12, 18);
    int32_t today = day_of(2026, 12, 19);
    expect_when(dated(TASK_DATE_DAY, friday, friday), TASK_AGENDA_OVERDUE, FOLIO_LANGUAGE_JA,
                "12/18（金）");
    expect_when(dated(TASK_DATE_DAY, friday, friday), TASK_AGENDA_OVERDUE, FOLIO_LANGUAGE_EN,
                "Fri 12/18");
    expect_when(dated(TASK_DATE_DAY, friday, friday), TASK_AGENDA_OVERDUE, FOLIO_LANGUAGE_ZH_HANS,
                "12/18（周五）");
    expect_when(at_time(today, 14 * 60, 15 * 60, TASK_DATE_TIME_RANGE), TASK_AGENDA_TODAY,
                FOLIO_LANGUAGE_JA, "14:00–15:00");
    expect_when(at_time(today, 9 * 60 + 5, 0, TASK_DATE_TIME), TASK_AGENDA_TODAY, FOLIO_LANGUAGE_JA,
                "09:05");
    expect_when(dated(TASK_DATE_DAY, today, today), TASK_AGENDA_TODAY, FOLIO_LANGUAGE_JA, "終日");
    expect_when(dated(TASK_DATE_DAY, today, today), TASK_AGENDA_TODAY, FOLIO_LANGUAGE_EN,
                "All day");
    expect_when(dated(TASK_DATE_DAY_RANGE, day_of(2026, 12, 28), day_of(2026, 12, 30)),
                TASK_AGENDA_LATER, FOLIO_LANGUAGE_JA, "12/28（月）–12/30（水）");
    expect_when(dated(TASK_DATE_DAY_RANGE, day_of(2026, 12, 17), day_of(2026, 12, 20)),
                TASK_AGENDA_TODAY, FOLIO_LANGUAGE_JA, "12/17（木）–12/20（日）");
    expect_when(at_time(day_of(2026, 12, 23), 14 * 60, 0, TASK_DATE_TIME), TASK_AGENDA_WEEK,
                FOLIO_LANGUAGE_JA, "12/23（水） 14:00");
    expect_when(at_time(day_of(2026, 12, 23), 14 * 60, 15 * 60 + 30, TASK_DATE_TIME_RANGE),
                TASK_AGENDA_WEEK, FOLIO_LANGUAGE_EN, "Wed 12/23 14:00–15:30");
    expect_when(dated(TASK_DATE_DAY, day_of(2027, 1, 5), day_of(2027, 1, 5)), TASK_AGENDA_LATER,
                FOLIO_LANGUAGE_JA, "2027/1/5（火）");
    expect_when(dated(TASK_DATE_DAY, day_of(2027, 1, 5), day_of(2027, 1, 5)), TASK_AGENDA_LATER,
                FOLIO_LANGUAGE_EN, "Tue 1/5/2027");
    expect_when(dated(TASK_DATE_NONE, 0, 0), TASK_AGENDA_UNDATED, FOLIO_LANGUAGE_JA, "");
    expect_when(dated(TASK_DATE_DAY, day_of(2026, 12, 20), day_of(2026, 12, 20)),
                TASK_AGENDA_ON_HOLD, FOLIO_LANGUAGE_JA, "12/20（日）");
    struct task_agenda_when when = {.date = dated(TASK_DATE_DAY_RANGE, friday, today),
                                    .group = TASK_AGENDA_WEEK,
                                    .today = today,
                                    .language = FOLIO_LANGUAGE_JA};
    char small[8] = "x";
    require(task_agenda_when_format(&when, small, sizeof small) == UI_TEXT_FORMAT_TOO_LONG &&
                small[0] == '\0',
            "a range that does not fit writes nothing");
    when.date = at_time(friday, 60, 0, TASK_DATE_TIME);
    require(task_agenda_when_format(&when, small, 4) == UI_TEXT_FORMAT_TOO_LONG && small[0] == '\0',
            "a day and time that do not fit write nothing");
    when.group = TASK_AGENDA_TODAY;
    require(task_agenda_when_format(&when, small, 4) == UI_TEXT_FORMAT_TOO_LONG && small[0] == '\0',
            "a time that does not fit writes nothing");
    require(task_agenda_when_format(&when, small, 0) == UI_TEXT_FORMAT_TOO_LONG, "no room at all");
}

/* #1530 / ADR0137 decision 8: the kept counts. */
static struct task_agenda *_Nonnull counts_agenda(struct note_text *_Nonnull first,
                                                  struct note_text *_Nonnull second)
{
    struct task_agenda_source sources[] = {{"Work", "plan", first}, {"Home", "todo", second}};
    struct task_agenda *agenda = nullptr;
    require(task_agenda_create(sources, 2, day_of(2026, 12, 19), &agenda) == TASK_AGENDA_READY &&
                agenda != nullptr,
            "collect the counts' agenda");
    return agenda;
}

static enum task_counts_outcome counts_parse(const char *_Nonnull text)
{
    struct task_counts *counts = nullptr;
    enum task_counts_outcome outcome = task_counts_parse(text, strlen(text), "D", &counts);
    require((outcome == TASK_COUNTS_READY) == (counts != nullptr), "failure preserves out");
    task_counts_destroy(counts);
    return outcome;
}

/* The counts of an agenda, written and read back the same; only notes with tasks in progress. */
static void verify_counts_round_trip(void)
{
    struct note_text *first = agenda_note(first_list);
    struct note_text *second = agenda_note(second_list);
    struct task_agenda *agenda = counts_agenda(first, second);
    struct task_counts *counts = nullptr;
    require(task_counts_from_agenda(agenda, &counts) == TASK_COUNTS_READY &&
                task_counts_count(counts) == 2,
            "the agenda's task lists with tasks in progress");
    size_t open = 0;
    require(task_counts_find(counts, "Work", "plan", &open) && open == 4 &&
                task_counts_find(counts, "Home", "todo", &open) && open == 2,
            "each list's tasks in progress");
    open = 99;
    require(!task_counts_find(counts, "Home", "plan", &open) && open == 99,
            "a note is found by both names; out is unchanged otherwise");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "writer");
    task_counts_write(counts, "D", writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "the counts are written");
    const char *written = json_writer_text(writer);
    const char *plan = strstr(written, "\"plan\"");
    const char *todo = strstr(written, "\"todo\"");
    require(strncmp(written, "{\n", 2) == 0 && strstr(written, "\"version\": 1") != nullptr &&
                plan != nullptr && todo != nullptr && plan < todo &&
                strstr(written, "\"open\": 4") != nullptr &&
                strstr(written, "\"open\": 2") != nullptr,
            "in the version 1 form, in the lists' order");
    struct task_counts *read = nullptr;
    require(task_counts_parse(json_writer_text(writer), json_writer_length(writer), "D", &read) ==
                    TASK_COUNTS_READY &&
                task_counts_equal(counts, read),
            "and read back the same");
    json_writer_destroy(writer);
    struct task_counts *other = nullptr;
    static const char changed[] =
        "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"Work\",\"note\":\"plan\","
        "\"open\":3},"
        "{\"category\":\"Home\",\"note\":\"todo\",\"open\":2}],\"archives\":[]}";
    require(task_counts_parse(changed, sizeof changed - 1, "D", &other) == TASK_COUNTS_READY &&
                !task_counts_equal(counts, other),
            "a changed count is not equal");
    task_counts_destroy(other);
    other = nullptr;
    require(task_counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[],\"archives\":[]}", 49,
                              "D", &other) == TASK_COUNTS_READY &&
                task_counts_count(other) == 0 && !task_counts_equal(counts, other),
            "no notes is counts too, and not equal");
    task_counts_destroy(other);
    task_counts_destroy(read);
    task_counts_destroy(counts);
    task_agenda_destroy(agenda);
    note_text_destroy(first);
    note_text_destroy(second);
}

/* Review of #1543: a file kept for other notes, or that does not say whose it is, is no counts. */
static void verify_counts_of_other_data(void)
{
    require(counts_parse("{\"version\":1,\"data\":\"d\",\"notes\":[],\"archives\":[]}") ==
                    TASK_COUNTS_OTHER_DATA &&
                counts_parse("{\"version\":1,\"data\":\"D2\",\"notes\":[],\"archives\":[]}") ==
                    TASK_COUNTS_OTHER_DATA,
            "the notes of another folder: compared byte for byte");
    require(counts_parse("{\"version\":1,\"notes\":[],\"archives\":[]}") == TASK_COUNTS_MALFORMED &&
                counts_parse("{\"version\":1,\"data\":1,\"notes\":[],\"archives\":[]}") ==
                    TASK_COUNTS_MALFORMED,
            "a file that does not say whose the names are");
}

/* A file that is not the form is no counts, with its own outcome. */
static void verify_counts_refused(void)
{
    require(counts_parse("") == TASK_COUNTS_MALFORMED &&
                counts_parse("[]") == TASK_COUNTS_MALFORMED,
            "not the form");
    require(counts_parse("{\"version\":2,\"notes\":[],\"archives\":[]}") ==
                TASK_COUNTS_NEWER_VERSION,
            "a later version");
    require(counts_parse("{\"version\":0,\"notes\":[],\"archives\":[]}") == TASK_COUNTS_MALFORMED,
            "version 0");
    require(counts_parse("{\"notes\":[],\"version\":1}") == TASK_COUNTS_MALFORMED,
            "the keys in another order");
    require(
        counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":\"b\","
                     "\"open\":0}],\"archives\":[]}") == TASK_COUNTS_MALFORMED,
        "a count of 0 is never written");
    require(
        counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":\"b\","
                     "\"open\":1025}],\"archives\":[]}") == TASK_COUNTS_MALFORMED,
        "more than a note's task limit");
    require(
        counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"\",\"note\":\"b\","
                     "\"open\":1}],\"archives\":[]}") == TASK_COUNTS_MALFORMED,
        "an empty name");
    require(
        counts_parse(
            "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\\u0000\",\"note\":\"b\","
            "\"open\":1}],\"archives\":[]}") == TASK_COUNTS_MALFORMED,
        "a name holding NUL");
    require(counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":"
                         "\"b\",\"open\":1},"
                         "{\"category\":\"a\",\"note\":\"b\",\"open\":2}],\"archives\":[]}") ==
                TASK_COUNTS_MALFORMED,
            "a note twice");
    require(counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":"
                         "\"b\",\"open\":1}],"
                         "\"archives\":[]} x") == TASK_COUNTS_MALFORMED,
            "anything after the document");
    char name[task_counts_name_limit + 2];
    memset(name, 'n', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    char text[task_counts_name_limit + 96];
    require(snprintf(text, sizeof text,
                     "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":\"%s\","
                     "\"open\":1}],"
                     "\"archives\":[]}",
                     name) > 0 &&
                counts_parse(text) == TASK_COUNTS_MALFORMED,
            "a name longer than the limit");
    name[task_counts_name_limit] = '\0';
    require(snprintf(text, sizeof text,
                     "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"a\",\"note\":\"%s\","
                     "\"open\":1}],"
                     "\"archives\":[]}",
                     name) > 0 &&
                counts_parse(text) == TASK_COUNTS_READY,
            "a name at the limit");
}

/* Past the limits: too many bytes, too many notes. */
static void verify_counts_too_large(void)
{
    struct task_counts *counts = nullptr;
    require(task_counts_parse("{}", task_counts_file_limit + 1, "D", &counts) ==
                    TASK_COUNTS_TOO_LARGE &&
                counts == nullptr,
            "a file past the byte limit is not read");
    size_t capacity = 64 + (task_counts_limit + 1) * 48;
    char *text = malloc(capacity);
    require(text != nullptr, "the long fixture");
    size_t length = (size_t)snprintf(text, capacity, "{\"version\":1,\"data\":\"D\",\"notes\":[");
    for (size_t at = 0; at <= task_counts_limit; ++at)
        length += (size_t)snprintf(text + length, capacity - length,
                                   "%s{\"category\":\"c\",\"note\":\"n%zu\",\"open\":1}",
                                   at == 0 ? "" : ",", at);
    length += (size_t)snprintf(text + length, capacity - length, "],\"archives\":[]}");
    require(counts_parse(text) == TASK_COUNTS_TOO_LARGE, "more notes than the limit");
    free(text);
}

static struct task_counts *_Nonnull counts_of(const char *_Nonnull text)
{
    struct task_counts *counts = nullptr;
    require(task_counts_parse(text, strlen(text), "D", &counts) == TASK_COUNTS_READY &&
                counts != nullptr,
            "the counts fixture");
    return counts;
}

static struct task_counts *_Nonnull counts_with(const struct task_counts *_Nonnull counts,
                                                const char *_Nonnull category,
                                                const char *_Nonnull note, size_t open)
{
    struct task_counts *made = nullptr;
    require(task_counts_with_note(
                counts,
                &(struct task_count_entry){.category = category, .note = note, .open = open},
                &made) == TASK_COUNTS_READY &&
                made != nullptr,
            "one note's count changed");
    return made;
}

/* Review of #1534: one note's count is replaced in its place, left out at 0, added after the
 * others; past the limits nothing is made. */
static void verify_counts_with_note(void)
{
    struct task_counts *base =
        counts_of("{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"Work\",\"note\":"
                  "\"plan\",\"open\":4},"
                  "{\"category\":\"Home\",\"note\":\"todo\",\"open\":2}],\"archives\":[]}");
    size_t open = 0;
    struct task_counts *made = counts_with(base, "Work", "plan", 1);
    require(task_counts_count(made) == 2 && strcmp(task_counts_at(made, 0).note, "plan") == 0 &&
                task_counts_at(made, 0).open == 1 &&
                task_counts_find(made, "Home", "todo", &open) && open == 2,
            "a kept note's count is replaced in its place");
    task_counts_destroy(made);
    made = counts_with(base, "Home", "todo", 0);
    require(task_counts_count(made) == 1 && !task_counts_find(made, "Home", "todo", &open),
            "a note with none in progress is left out");
    task_counts_destroy(made);
    made = counts_with(base, "Home", "plan", 3);
    require(task_counts_count(made) == 3 && strcmp(task_counts_at(made, 2).category, "Home") == 0 &&
                strcmp(task_counts_at(made, 2).note, "plan") == 0 &&
                task_counts_at(made, 2).open == 3,
            "a note not kept is added after the others");
    task_counts_destroy(made);
    made = counts_with(base, "Home", "plan", 0);
    require(task_counts_equal(base, made), "a note not kept with none in progress changes nothing");
    task_counts_destroy(made);
    char name[task_counts_name_limit + 2];
    memset(name, 'n', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    made = base;
    require(task_counts_with_note(
                base, &(struct task_count_entry){.category = "Home", .note = name, .open = 1},
                &made) == TASK_COUNTS_TOO_LARGE &&
                made == base,
            "a name the form cannot hold makes nothing");
    task_counts_destroy(base);
    size_t capacity = 64 + task_counts_limit * 48;
    char *text = malloc(capacity);
    require(text != nullptr, "the long fixture");
    size_t length = (size_t)snprintf(text, capacity, "{\"version\":1,\"data\":\"D\",\"notes\":[");
    for (size_t at = 0; at < task_counts_limit; ++at)
        length += (size_t)snprintf(text + length, capacity - length,
                                   "%s{\"category\":\"c\",\"note\":\"n%zu\",\"open\":1}",
                                   at == 0 ? "" : ",", at);
    (void)snprintf(text + length, capacity - length, "],\"archives\":[]}");
    struct task_counts *full = counts_of(text);
    free(text);
    made = full;
    require(task_counts_with_note(
                full, &(struct task_count_entry){.category = "c", .note = "new", .open = 1},
                &made) == TASK_COUNTS_TOO_LARGE &&
                made == full,
            "one note more than the limit makes nothing");
    made = counts_with(full, "c", "n0", 9);
    require(task_counts_count(made) == task_counts_limit, "a kept note is replaced at the limit");
    task_counts_destroy(made);
    task_counts_destroy(full);
    require(task_counts_with_archives(nullptr, nullptr, &made) == TASK_COUNTS_READY &&
                made != nullptr && task_counts_count(made) == 0,
            "the empty counts");
    task_counts_destroy(made);
}

static bool counts_with_failure(size_t nth)
{
    struct note_text *first = agenda_note(first_list);
    struct note_text *second = agenda_note(second_list);
    struct task_agenda *agenda = counts_agenda(first, second);
    static const char text[] =
        "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"Work\",\"note\":\"plan\","
        "\"open\":4}],\"archives\":[]}";
    struct task_counts *made = nullptr;
    struct task_counts *read = nullptr;
    allocation_probe_fail_at(nth);
    enum task_counts_outcome from = task_counts_from_agenda(agenda, &made);
    allocation_probe_fail_at(0);
    allocation_probe_fail_at(nth);
    enum task_counts_outcome parsed = task_counts_parse(text, sizeof text - 1, "D", &read);
    allocation_probe_fail_at(0);
    struct task_counts *changed = nullptr;
    struct task_counts *none = nullptr;
    enum task_counts_outcome with = TASK_COUNTS_OUT_OF_MEMORY;
    enum task_counts_outcome empty = TASK_COUNTS_OUT_OF_MEMORY;
    if (read != nullptr)
    {
        allocation_probe_fail_at(nth);
        with = task_counts_with_note(
            read, &(struct task_count_entry){.category = "Home", .note = "todo", .open = 2},
            &changed);
        allocation_probe_fail_at(0);
        allocation_probe_fail_at(nth);
        empty = task_counts_with_archives(nullptr, nullptr, &none);
        allocation_probe_fail_at(0);
    }
    require((with == TASK_COUNTS_READY) == (changed != nullptr) &&
                (empty == TASK_COUNTS_READY) == (none != nullptr) &&
                (with == TASK_COUNTS_READY || with == TASK_COUNTS_OUT_OF_MEMORY) &&
                (empty == TASK_COUNTS_READY || empty == TASK_COUNTS_OUT_OF_MEMORY),
            "a failure to change the counts preserves out");
    task_counts_destroy(changed);
    task_counts_destroy(none);
    require((from == TASK_COUNTS_READY || from == TASK_COUNTS_OUT_OF_MEMORY) &&
                (parsed == TASK_COUNTS_READY || parsed == TASK_COUNTS_OUT_OF_MEMORY) &&
                (from == TASK_COUNTS_READY) == (made != nullptr) &&
                (parsed == TASK_COUNTS_READY) == (read != nullptr),
            "a typed allocation failure preserves out");
    bool done = from == TASK_COUNTS_READY && parsed == TASK_COUNTS_READY &&
                with == TASK_COUNTS_READY && empty == TASK_COUNTS_READY;
    task_counts_destroy(made);
    task_counts_destroy(read);
    task_agenda_destroy(agenda);
    note_text_destroy(first);
    note_text_destroy(second);
    return done;
}

static void verify_counts_allocation(void)
{
    if (!allocation_enabled())
        return;
    size_t nth = 1;
    while (nth < 64 && !counts_with_failure(nth))
        ++nth;
    require(nth > 1 && nth < 64, "the counts' allocations fail one at a time, then they are made");
}

void run_task_agenda_tests(void)
{
    verify_groups();
    verify_leap_year();
    verify_order();
    verify_collect();
    verify_edges();
    verify_locate();
    verify_allocation();
    verify_when();
    verify_counts_round_trip();
    verify_counts_refused();
    verify_counts_of_other_data();
    verify_counts_too_large();
    verify_counts_with_note();
    verify_counts_allocation();
}
