#ifndef NENEFOLIO_TASK_MONTH_H
#define NENEFOLIO_TASK_MONTH_H
#include "task_month_outcome.h"
#include <stdint.h>
constexpr int task_month_weeks = 6;
constexpr int task_month_cells = 42; /* six weeks of seven days */
/* #1609 / ADR0137 decisions 15 and 16: the grid of the small month, the one part the calendar and
 * the date picker share. Days are the day numbers of diagram_calendar_day, so cell n (0..41, row by
 * row) is first_cell + n and its column is n % 7. No clock or locale is read (ARC-007): the week's
 * first day is given. A plain value (C-003's exception).
 * The grid always has six weeks, so its cells outside the month belong to the months around it. At
 * the calendar's two ends those cells are not days: before 0001-01-01 (diagram_calendar_first_day;
 * first_cell may be up to six below it, still a non-negative number) and after 9999-12-31
 * (diagram_calendar_last_day). Such a cell is shown empty and never picked; task_date_text refuses
 * it. */
struct task_month
{
    int year;           /* 1..9999 */
    int month;          /* 1..12 */
    int week_start;     /* 0 for Monday through 6 for Sunday, as diagram_calendar_weekday */
    int32_t first_cell; /* the week_start day on or before first_day */
    int32_t first_day;  /* the 1st */
    int32_t last_day;   /* the month's last day */
};
/* On any result but READY out is unchanged. */
[[nodiscard]] enum task_month_outcome task_month_of(int year, int month, int week_start,
                                                    struct task_month *_Nonnull out);
/* The month before and the month after, with the same week start; out may be `month` itself.
 * NO_SUCH_MONTH before 0001-01 and after 9999-12, where out is unchanged. */
[[nodiscard]] enum task_month_outcome task_month_previous(const struct task_month *_Nonnull month,
                                                          struct task_month *_Nonnull out);
[[nodiscard]] enum task_month_outcome task_month_next(const struct task_month *_Nonnull month,
                                                      struct task_month *_Nonnull out);
#endif
