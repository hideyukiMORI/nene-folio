/* #1520 / ADR0137 decision 15: the calendar's list and the small month's marks, read from a
 * collected agenda. The list is made in two steps: the dated tasks from the day on are gathered
 * and sorted, then written out with a heading before each new pair of days. */
#include "task_calendar.h"
#include <stdlib.h>

struct task_calendar
{
    int32_t day;
    size_t count;
    struct task_calendar_row *_Nullable rows;
};

static bool dated(struct task_date date)
{
    return date.kind != TASK_DATE_NONE;
}

static bool timed(struct task_date date)
{
    return date.kind == TASK_DATE_TIME || date.kind == TASK_DATE_TIME_RANGE;
}

static bool ranged(struct task_date date)
{
    return date.kind == TASK_DATE_DAY_RANGE && date.first_day < date.last_day;
}

static struct task_date row_date(const struct task_agenda *_Nonnull agenda,
                                 const struct task_calendar_row *_Nonnull row)
{
    return row->kind == TASK_CALENDAR_ROW_DONE ? task_agenda_done_at(agenda, row->index).date
                                               : task_agenda_at(agenda, row->index).date;
}

static int compare(long long left, long long right)
{
    return left < right ? -1 : (left > right ? 1 : 0);
}

static size_t row_note(const struct task_agenda *_Nonnull agenda,
                       const struct task_calendar_row *_Nonnull row)
{
    return row->kind == TASK_CALENDAR_ROW_DONE ? task_agenda_done_at(agenda, row->index).note
                                               : task_agenda_at(agenda, row->index).note;
}

/* The order of two dates on the same days: one with a time first, then the earlier time. */
static int by_time(struct task_date left, struct task_date right)
{
    if (timed(left) != timed(right))
        return timed(left) ? -1 : 1;
    int order = compare(left.first_minute, right.first_minute);
    return order != 0 ? order : compare(left.last_minute, right.last_minute);
}

/* The order of two tasks on the same days: done ones last, by time, then by the notes' order and
 * the agenda's (which is the lines' order within one note and state). */
static int within_days(const struct task_agenda *_Nonnull agenda,
                       const struct task_calendar_row *_Nonnull left,
                       const struct task_calendar_row *_Nonnull right)
{
    int order =
        compare(left->kind == TASK_CALENDAR_ROW_DONE, right->kind == TASK_CALENDAR_ROW_DONE);
    order = order != 0 ? order : by_time(row_date(agenda, left), row_date(agenda, right));
    order = order != 0
                ? order
                : compare((long long)row_note(agenda, left), (long long)row_note(agenda, right));
    return order != 0 ? order : compare((long long)left->index, (long long)right->index);
}

static bool before(const struct task_agenda *_Nonnull agenda,
                   const struct task_calendar_row *_Nonnull left,
                   const struct task_calendar_row *_Nonnull right)
{
    int order = compare(left->first_day, right->first_day);
    order = order != 0 ? order : compare(left->last_day, right->last_day);
    order = order != 0 ? order : within_days(agenda, left, right);
    return order < 0;
}

static void sift(const struct task_agenda *_Nonnull agenda, struct task_calendar_row *_Nonnull rows,
                 size_t count, size_t root)
{
    for (size_t child = root * 2 + 1; child < count; child = root * 2 + 1)
    {
        if (child + 1 < count && before(agenda, &rows[child], &rows[child + 1]))
            child += 1;
        if (!before(agenda, &rows[root], &rows[child]))
            return;
        struct task_calendar_row kept = rows[root];
        rows[root] = rows[child];
        rows[child] = kept;
        root = child;
    }
}

static void sort(const struct task_agenda *_Nonnull agenda, struct task_calendar_row *_Nonnull rows,
                 size_t count)
{
    for (size_t root = count / 2; root > 0; --root)
        sift(agenda, rows, count, root - 1);
    for (size_t end = count; end > 1; --end)
    {
        struct task_calendar_row kept = rows[0];
        rows[0] = rows[end - 1];
        rows[end - 1] = kept;
        sift(agenda, rows, end - 1, 0);
    }
}

/* The dated tasks whose last day is `day` or later, unsorted, into rows; how many were written. */
static size_t gather(const struct task_agenda *_Nonnull agenda, int32_t day,
                     struct task_calendar_row *_Nonnull rows)
{
    size_t written = 0;
    for (size_t index = 0; index < task_agenda_count(agenda); ++index)
    {
        struct task_date date = task_agenda_at(agenda, index).date;
        if (dated(date) && date.last_day >= day)
            rows[written++] = (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_TASK,
                                                         .first_day = date.first_day,
                                                         .last_day = date.last_day,
                                                         .index = index};
    }
    for (size_t index = 0; index < task_agenda_done_count(agenda); ++index)
    {
        struct task_date date = task_agenda_done_at(agenda, index).date;
        if (date.last_day >= day)
            rows[written++] = (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_DONE,
                                                         .first_day = date.first_day,
                                                         .last_day = date.last_day,
                                                         .index = index};
    }
    return written;
}

/* Writes the sorted dated tasks with a heading before each new pair of days. */
static void write_dated(struct task_calendar *_Nonnull calendar,
                        const struct task_calendar_row *_Nonnull tasks, size_t count)
{
    struct task_calendar_row *_Nonnull rows = calendar->rows;
    size_t heading = 0;
    for (size_t index = 0; index < count; ++index)
    {
        bool opens = index == 0 || tasks[index].first_day != tasks[index - 1].first_day ||
                     tasks[index].last_day != tasks[index - 1].last_day;
        if (opens)
        {
            heading = calendar->count;
            rows[calendar->count++] =
                (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_DAYS,
                                           .first_day = tasks[index].first_day,
                                           .last_day = tasks[index].last_day};
        }
        rows[heading].count += 1;
        rows[calendar->count++] = tasks[index];
    }
}

/* The tasks without a date, in the agenda's order, under their heading (none: no heading). */
static void write_undated(struct task_calendar *_Nonnull calendar,
                          const struct task_agenda *_Nonnull agenda)
{
    struct task_calendar_row *_Nonnull rows = calendar->rows;
    size_t heading = calendar->count;
    for (size_t index = 0; index < task_agenda_count(agenda); ++index)
    {
        if (dated(task_agenda_at(agenda, index).date))
            continue;
        if (calendar->count == heading)
            rows[calendar->count++] = (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_UNDATED};
        rows[heading].count += 1;
        rows[calendar->count++] =
            (struct task_calendar_row){.kind = TASK_CALENDAR_ROW_TASK, .index = index};
    }
}

enum task_calendar_outcome task_calendar_create(const struct task_agenda *_Nonnull agenda,
                                                int32_t day,
                                                struct task_calendar *_Nullable *_Nonnull out)
{
    /* Every task is one row and at most one heading comes with it. */
    size_t tasks = task_agenda_count(agenda) + task_agenda_done_count(agenda);
    if (tasks >= SIZE_MAX / (2 * sizeof(struct task_calendar_row)) - 1)
        return TASK_CALENDAR_OUT_OF_MEMORY;
    struct task_calendar *_Nullable calendar = calloc(1, sizeof *calendar);
    struct task_calendar_row *_Nullable dated_rows = calloc(tasks + 1, sizeof *dated_rows);
    if (calendar != nullptr)
        calendar->rows = calloc(2 * tasks + 1, sizeof *calendar->rows);
    if (calendar == nullptr || dated_rows == nullptr || calendar->rows == nullptr)
    {
        free(dated_rows);
        task_calendar_destroy(calendar);
        return TASK_CALENDAR_OUT_OF_MEMORY;
    }
    calendar->day = day;
    size_t count = gather(agenda, day, dated_rows);
    sort(agenda, dated_rows, count);
    write_dated(calendar, dated_rows, count);
    write_undated(calendar, agenda);
    free(dated_rows);
    *out = calendar;
    return TASK_CALENDAR_READY;
}

int32_t task_calendar_day(const struct task_calendar *_Nonnull calendar)
{
    return calendar->day;
}

size_t task_calendar_count(const struct task_calendar *_Nonnull calendar)
{
    return calendar->count;
}

struct task_calendar_row task_calendar_at(const struct task_calendar *_Nonnull calendar,
                                          size_t index)
{
    return calendar->rows[index];
}

void task_calendar_destroy(struct task_calendar *_Nullable calendar)
{
    if (calendar == nullptr)
        return;
    free(calendar->rows);
    free(calendar);
}

/* One task that is not done, on `day`. */
static void mark_task(const struct task_agenda_entry *_Nonnull entry, int32_t day,
                      struct task_calendar_marks *_Nonnull marks)
{
    struct task_date date = entry->date;
    if (!dated(date) || day < date.first_day || day > date.last_day)
        return;
    bool overdue = entry->group == TASK_AGENDA_OVERDUE;
    if (ranged(date))
    {
        marks->ranged = true;
        marks->overdue += overdue && day == date.last_day ? 1 : 0;
        return;
    }
    marks->held += entry->state == TASK_STATE_ON_HOLD ? 1 : 0;
    marks->overdue += overdue ? 1 : 0;
    marks->open += entry->state == TASK_STATE_IN_PROGRESS && !overdue ? 1 : 0;
}

struct task_calendar_marks task_calendar_marks_of(const struct task_agenda *_Nonnull agenda,
                                                  int32_t day)
{
    struct task_calendar_marks marks = {
        .open = 0, .overdue = 0, .held = 0, .done = 0, .ranged = false};
    for (size_t index = 0; index < task_agenda_count(agenda); ++index)
    {
        struct task_agenda_entry entry = task_agenda_at(agenda, index);
        mark_task(&entry, day, &marks);
    }
    for (size_t index = 0; index < task_agenda_done_count(agenda); ++index)
        marks.done += task_agenda_done_at(agenda, index).date.last_day == day ? 1 : 0;
    return marks;
}

struct task_calendar_summary task_calendar_summary_of(const struct task_agenda *_Nonnull agenda,
                                                      int32_t first, int32_t last)
{
    struct task_calendar_summary summary = {.tasks = 0, .overdue = 0, .held = 0, .undated = 0};
    for (size_t index = 0; index < task_agenda_count(agenda); ++index)
    {
        struct task_agenda_entry entry = task_agenda_at(agenda, index);
        if (!dated(entry.date))
        {
            summary.undated += 1;
            continue;
        }
        if (entry.date.first_day > last || entry.date.last_day < first)
            continue;
        summary.tasks += 1;
        summary.overdue += entry.group == TASK_AGENDA_OVERDUE ? 1 : 0;
        summary.held += entry.state == TASK_STATE_ON_HOLD ? 1 : 0;
    }
    return summary;
}
