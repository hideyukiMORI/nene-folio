#ifndef NENEFOLIO_TASK_MONTH_PICK_H
#define NENEFOLIO_TASK_MONTH_PICK_H
#include "task_month.h"
#include "task_month_answer.h"
#include "task_month_cell.h"
#include "task_month_step.h"
/* #1617 / ADR0137 decisions 15 and 16: the day being picked in the small month: the month shown,
 * the selected day, and the range being made. The one set of rules the date picker and the
 * calendar share; the window only draws it and passes the keys. No clock or locale is read
 * (ARC-007): today and the week's first day are given. A plain value (C-003's exception). The
 * selected day is always a day of the month shown. */
struct task_month_pick
{
    struct task_month month;
    int32_t day;    /* the selected day */
    int32_t anchor; /* the range's first end; meaningful only when anchored */
    bool ranging;   /* a range is asked for: accepting sets the first end before it chooses */
    bool anchored;
};
/* The month of `day` with `day` selected. ranging starts a range whose first end is not set yet
 * (the candidate 「何日かにわたる」). NO_SUCH_MONTH for a day outside the years 1..9999. On any
 * result but READY out is unchanged. */
[[nodiscard]] enum task_month_outcome task_month_pick_begin(int32_t day, int week_start,
                                                            bool ranging,
                                                            struct task_month_pick *_Nonnull out);
/* Moves the selected day; the month shown follows it. A month step keeps the day of the month,
 * or takes the month's last day when it has no such day. At the calendar's two ends the day
 * stays. True when the day changed. */
bool task_month_pick_move(struct task_month_pick *_Nonnull pick, enum task_month_step step);
/* Selects a day (a pressed cell); the month shown becomes that day's. False, and nothing
 * changes, for a day outside the years 1..9999. */
bool task_month_pick_to(struct task_month_pick *_Nonnull pick, int32_t day);
/* The `.` key: the selected day becomes the range's first end; with a first end already set, the
 * range is given up and a single day is picked again. */
void task_month_pick_mark(struct task_month_pick *_Nonnull pick);
/* Enter: STARTED when a range was asked for and its first end was not set (it is now, nothing is
 * written to first and last); otherwise CHOSEN with the picked days in order (first == last for
 * a single day). */
[[nodiscard]] enum task_month_answer task_month_pick_accept(struct task_month_pick *_Nonnull pick,
                                                            int32_t *_Nonnull first,
                                                            int32_t *_Nonnull last);
/* How cell 0..41 of the month shown reads. A cell outside 0..41, or outside the calendar, has
 * number 0. */
[[nodiscard]] struct task_month_cell
task_month_pick_cell(const struct task_month_pick *_Nonnull pick, int cell, int32_t today);
#endif
