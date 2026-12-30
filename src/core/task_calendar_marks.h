#ifndef NENEFOLIO_TASK_CALENDAR_MARKS_H
#define NENEFOLIO_TASK_CALENDAR_MARKS_H
#include <stddef.h>
/* #1520 / ADR0137 decision 15: what the small month shows under one day: how many tasks are placed
 * on it, by the dot they are drawn with, and whether a due range runs over it (the thin band). A
 * plain value (C-003's exception). */
struct task_calendar_marks
{
    size_t open;    /* in progress, not overdue: a filled dot */
    size_t overdue; /* in progress, its last day before today: a red dot */
    size_t held;    /* on hold: a hollow dot */
    size_t done;    /* done: a faint dot */
    bool ranged;    /* a due range of a task that is not done has this day in it */
};
#endif
