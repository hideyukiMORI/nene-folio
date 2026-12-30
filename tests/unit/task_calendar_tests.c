/* #1520 / ADR0137 decision 15: the calendar's list, the small month's marks and the summary, read
 * from a collected agenda. Core only; today and the day are given, never read from a clock. */
#include "allocation_probe.h"
#include "diagram_calendar.h"
#include "note_text.h"
#include "task_agenda.h"
#include "task_calendar.h"
#include "unit_tests.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int32_t day_of(int year, int month, int day)
{
    int32_t out = 0;
    require(diagram_calendar_day((struct diagram_date){year, month, day}, &out),
            "the fixture's day exists");
    return out;
}

static const char work_list[] = "---\ntasks: true\n---\n"
                                "- [ ] meeting @2026-12-24T10:00\n"             /* line 4 */
                                "- [ ] draft @2026-12-24\n"                     /* line 5 */
                                "- [-] invoice @2026-12-24\n"                   /* line 6 */
                                "- [ ] late @2026-12-18\n"                      /* line 7 */
                                "- [x] shipped @2026-12-16 @done(2026-12-17)\n" /* line 8 */
                                "- [x] cleaned @done(2026-12-24)\n"             /* line 9 */
                                "- [x] nothing\n"                               /* line 10 */
                                "- [ ] table\n"                                 /* line 11 */
                                "- [-] waiting\n"                               /* line 12 */
                                "- [ ] big clean @2026-12-28..2026-12-30\n"     /* line 13 */
                                "- [ ] old range @2026-12-10..2026-12-12\n";    /* line 14 */
static const char home_list[] = "---\ntasks: true\n---\n- [ ] early @2026-12-24T09:00\n";

struct calendar_case
{
    struct note_text *_Nullable work;
    struct note_text *_Nullable home;
    struct task_agenda *_Nullable agenda;
};

static struct calendar_case open_case(void)
{
    struct calendar_case made = {.work = nullptr, .home = nullptr, .agenda = nullptr};
    require(note_text_create(work_list, strlen(work_list), &made.work) == NOTE_TEXT_ACCEPTED &&
                note_text_create(home_list, strlen(home_list), &made.home) == NOTE_TEXT_ACCEPTED,
            "the calendar's notes are valid");
    struct task_agenda_source sources[] = {{"Work", "plan", made.work},
                                           {"Home", "todo", made.home}};
    require(task_agenda_create(sources, 2, day_of(2026, 12, 19), &made.agenda) ==
                    TASK_AGENDA_READY &&
                made.agenda != nullptr,
            "the calendar's agenda is collected");
    return made;
}

static void close_case(struct calendar_case *_Nonnull made)
{
    task_agenda_destroy(made->agenda);
    note_text_destroy(made->work);
    note_text_destroy(made->home);
}

static void verify_done(void)
{
    struct calendar_case made = open_case();
    require(task_agenda_count(made.agenda) == 9 && task_agenda_done_count(made.agenda) == 2,
            "a done task with a day is kept beside the rows, one without a day is not");
    struct task_agenda_done shipped = task_agenda_done_at(made.agenda, 0);
    struct task_agenda_done cleaned = task_agenda_done_at(made.agenda, 1);
    require(shipped.date.kind == TASK_DATE_DAY && shipped.date.first_day == day_of(2026, 12, 16) &&
                shipped.line == 8 && shipped.note == 0 && strcmp(shipped.text, "shipped") == 0,
            "a done task with a date is kept on its date, not on the day it was done");
    require(cleaned.date.kind == TASK_DATE_DAY && cleaned.date.first_day == day_of(2026, 12, 24) &&
                cleaned.line == 9 && strcmp(cleaned.text, "cleaned") == 0 &&
                strstr(cleaned.place, "cleaned") != nullptr,
            "a done task without a date is kept on the day it was done");
    close_case(&made);
}

static const char *_Nonnull row_text(const struct task_agenda *_Nonnull agenda,
                                     struct task_calendar_row row)
{
    return row.kind == TASK_CALENDAR_ROW_DONE ? task_agenda_done_at(agenda, row.index).text
                                              : task_agenda_at(agenda, row.index).text;
}

static void expect_heading(const struct task_calendar *_Nonnull calendar, size_t at, int32_t first,
                           struct task_calendar_row wanted)
{
    struct task_calendar_row row = task_calendar_at(calendar, at);
    require(row.kind == wanted.kind && row.count == wanted.count && row.first_day == first &&
                row.last_day == first + (wanted.last_day - wanted.first_day),
            "the heading's days and count");
}

static void expect_task(const struct calendar_case *_Nonnull made,
                        const struct task_calendar *_Nonnull calendar, size_t at,
                        const char *_Nonnull text)
{
    struct task_calendar_row row = task_calendar_at(calendar, at);
    bool done = strcmp(text, "cleaned") == 0 || strcmp(text, "shipped") == 0;
    require(row.kind == (done ? TASK_CALENDAR_ROW_DONE : TASK_CALENDAR_ROW_TASK) &&
                strcmp(row_text(made->agenda, row), text) == 0,
            "the calendar's task row");
}

static void verify_list(void)
{
    struct calendar_case made = open_case();
    int32_t day = day_of(2026, 12, 24);
    struct task_calendar *calendar = nullptr;
    require(task_calendar_create(made.agenda, day, &calendar) == TASK_CALENDAR_READY &&
                calendar != nullptr && task_calendar_day(calendar) == day,
            "the list from the 24th");
    require(task_calendar_count(calendar) == 11, "two dated headings, the undated one, 8 tasks");
    expect_heading(calendar, 0, day,
                   (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_DAYS, .count = 5});
    expect_task(&made, calendar, 1, "early");   /* 09:00, the second note */
    expect_task(&made, calendar, 2, "meeting"); /* 10:00 */
    expect_task(&made, calendar, 3, "draft");   /* all day, in progress */
    expect_task(&made, calendar, 4, "invoice"); /* all day, on hold */
    expect_task(&made, calendar, 5, "cleaned"); /* done ones last */
    expect_heading(
        calendar, 6, day_of(2026, 12, 28),
        (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_DAYS, .count = 1, .last_day = 2});
    expect_task(&made, calendar, 7, "big clean");
    expect_heading(calendar, 8, 0,
                   (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_UNDATED, .count = 2});
    expect_task(&made, calendar, 9, "table");
    expect_task(&made, calendar, 10, "waiting");
    task_calendar_destroy(calendar);
    close_case(&made);
}

static void verify_list_days(void)
{
    struct calendar_case made = open_case();
    struct task_calendar *calendar = nullptr;
    require(task_calendar_create(made.agenda, day_of(2026, 12, 11), &calendar) ==
                TASK_CALENDAR_READY,
            "the list from a day inside an earlier range");
    expect_heading(
        calendar, 0, day_of(2026, 12, 10),
        (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_DAYS, .count = 1, .last_day = 2});
    expect_task(&made, calendar, 1, "old range"); /* it still runs on the 11th */
    expect_task(&made, calendar, 3, "shipped");
    expect_task(&made, calendar, 5, "late");
    require(task_calendar_count(calendar) == 17, "every later task follows");
    task_calendar_destroy(calendar);
    require(task_calendar_create(made.agenda, day_of(2026, 12, 31), &calendar) ==
                    TASK_CALENDAR_READY &&
                task_calendar_count(calendar) == 3 &&
                task_calendar_at(calendar, 0).kind == TASK_CALENDAR_ROW_UNDATED,
            "after the last dated task only the undated ones are listed");
    task_calendar_destroy(calendar);
    close_case(&made);
}

static void verify_empty(void)
{
    struct task_agenda_source none[1] = {{"", "", nullptr}};
    struct task_agenda *agenda = nullptr;
    require(task_agenda_create(none, 0, day_of(2026, 12, 19), &agenda) == TASK_AGENDA_READY,
            "an agenda without notes");
    struct task_calendar *calendar = nullptr;
    require(task_calendar_create(agenda, day_of(2026, 12, 19), &calendar) == TASK_CALENDAR_READY &&
                task_calendar_count(calendar) == 0,
            "no task: no row");
    struct task_calendar_marks marks = task_calendar_marks_of(agenda, day_of(2026, 12, 19));
    struct task_calendar_summary summary = task_calendar_summary_of(agenda, 0, INT32_MAX);
    require(marks.open + marks.overdue + marks.held + marks.done == 0 && !marks.ranged &&
                summary.tasks + summary.undated == 0,
            "no task: no mark and nothing counted");
    task_calendar_destroy(calendar);
    task_calendar_destroy(nullptr);
    task_agenda_destroy(agenda);
}

static void expect_marks(const struct calendar_case *_Nonnull made, int day,
                         struct task_calendar_marks wanted)
{
    struct task_calendar_marks marks = task_calendar_marks_of(made->agenda, day_of(2026, 12, day));
    require(marks.open == wanted.open && marks.overdue == wanted.overdue &&
                marks.held == wanted.held && marks.done == wanted.done &&
                marks.ranged == wanted.ranged,
            "the marks under the day");
}

static void verify_marks(void)
{
    struct calendar_case made = open_case();
    expect_marks(&made, 24, (struct task_calendar_marks){.open = 3, .held = 1, .done = 1});
    expect_marks(&made, 18, (struct task_calendar_marks){.overdue = 1});
    expect_marks(&made, 16, (struct task_calendar_marks){.done = 1});
    expect_marks(&made, 17, (struct task_calendar_marks){.done = 0});
    expect_marks(&made, 28, (struct task_calendar_marks){.ranged = true});
    expect_marks(&made, 30, (struct task_calendar_marks){.ranged = true});
    expect_marks(&made, 31, (struct task_calendar_marks){.ranged = false});
    expect_marks(&made, 11, (struct task_calendar_marks){.ranged = true});
    expect_marks(&made, 12, (struct task_calendar_marks){.ranged = true, .overdue = 1});
    struct task_calendar_summary month =
        task_calendar_summary_of(made.agenda, day_of(2026, 12, 1), day_of(2026, 12, 31));
    require(month.tasks == 7 && month.overdue == 2 && month.held == 1 && month.undated == 2,
            "December's tasks, the overdue and on hold ones among them, and the undated");
    struct task_calendar_summary next =
        task_calendar_summary_of(made.agenda, day_of(2027, 1, 1), day_of(2027, 1, 31));
    require(next.tasks == 0 && next.overdue == 0 && next.held == 0 && next.undated == 2,
            "a month without tasks still counts the undated ones");
    struct task_calendar_summary edge =
        task_calendar_summary_of(made.agenda, day_of(2026, 12, 30), day_of(2026, 12, 31));
    require(edge.tasks == 1, "a range that reaches into the days is counted");
    close_case(&made);
}

static bool list_with_failure(const struct calendar_case *_Nonnull made, size_t nth)
{
    struct task_calendar *calendar = nullptr;
    allocation_probe_fail_at(nth);
    enum task_calendar_outcome outcome =
        task_calendar_create(made->agenda, day_of(2026, 12, 24), &calendar);
    allocation_probe_fail_at(0);
    bool ready = outcome == TASK_CALENDAR_READY;
    require(ready == (calendar != nullptr), "failure preserves out");
    require(ready || outcome == TASK_CALENDAR_OUT_OF_MEMORY, "the only failure is memory");
    task_calendar_destroy(calendar);
    return ready;
}

/* Only the measuring build sends core's allocations to the probe (eng/coverage.py). */
static void verify_allocation(void)
{
    struct calendar_case made = open_case();
    allocation_probe_fail_at(1);
    struct note_text *value = nullptr;
    bool probed = note_text_create("x", 1, &value) == NOTE_TEXT_OUT_OF_MEMORY;
    allocation_probe_fail_at(0);
    note_text_destroy(value);
    size_t nth = 1;
    while (probed && nth < 16 && !list_with_failure(&made, nth))
        ++nth;
    require(!probed || (nth > 1 && nth < 16),
            "the list's allocations fail one at a time, then it is made");
    close_case(&made);
}

void run_task_calendar_tests(void)
{
    verify_done();
    verify_list();
    verify_list_days();
    verify_empty();
    verify_marks();
    verify_allocation();
}
