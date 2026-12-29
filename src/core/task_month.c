/* #1609 / ADR0137 decisions 15 and 16: the small month's grid on the gantt's integer calendar. */
#include "task_month.h"
#include "diagram_calendar.h"

constexpr int days_per_week = 7;
constexpr int longest_month = 31;

enum task_month_outcome task_month_of(int year, int month, int week_start,
                                      struct task_month *_Nonnull out)
{
    struct task_month grid = {.year = year, .month = month, .week_start = week_start};
    if (week_start < 0 || week_start >= days_per_week)
        return TASK_MONTH_NO_SUCH_WEEKDAY;
    if (!diagram_calendar_day((struct diagram_date){year, month, 1}, &grid.first_day))
        return TASK_MONTH_NO_SUCH_MONTH;
    int length = longest_month;
    while (!diagram_calendar_day((struct diagram_date){year, month, length}, &grid.last_day))
        --length;
    int before =
        (diagram_calendar_weekday(grid.first_day) - week_start + days_per_week) % days_per_week;
    grid.first_cell = grid.first_day - before;
    *out = grid;
    return TASK_MONTH_READY;
}

enum task_month_outcome task_month_previous(const struct task_month *_Nonnull month,
                                            struct task_month *_Nonnull out)
{
    if (month->month == 1)
        return task_month_of(month->year - 1, 12, month->week_start, out);
    return task_month_of(month->year, month->month - 1, month->week_start, out);
}

enum task_month_outcome task_month_next(const struct task_month *_Nonnull month,
                                        struct task_month *_Nonnull out)
{
    if (month->month == 12)
        return task_month_of(month->year + 1, 1, month->week_start, out);
    return task_month_of(month->year, month->month + 1, month->week_start, out);
}
