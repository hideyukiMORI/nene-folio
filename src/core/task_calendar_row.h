#ifndef NENEFOLIO_TASK_CALENDAR_ROW_H
#define NENEFOLIO_TASK_CALENDAR_ROW_H
#include "task_calendar_row_kind.h"
#include <stddef.h>
#include <stdint.h>
/* #1520 / ADR0137 decision 15: one row of the calendar's list. A plain value (C-003's exception):
 * a heading holds its days and how many tasks follow it, a task holds its place in the agenda. The
 * fields a kind does not use are 0. */
struct task_calendar_row
{
    enum task_calendar_row_kind kind;
    int32_t first_day; /* DAYS, TASK and DONE: the date's first day */
    int32_t last_day;  /* the same as first_day except for a due range */
    size_t count;      /* DAYS and UNDATED: the tasks under the heading */
    size_t index;      /* TASK: task_agenda_at; DONE: task_agenda_done_at */
};
#endif
