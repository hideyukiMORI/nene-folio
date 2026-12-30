#ifndef NENEFOLIO_TASK_CALENDAR_SUMMARY_H
#define NENEFOLIO_TASK_CALENDAR_SUMMARY_H
#include <stddef.h>
/* #1520 / ADR0137 decision 15: the line under the calendar's title. A plain value (C-003's
 * exception). Done tasks are not counted. */
struct task_calendar_summary
{
    size_t tasks;   /* in progress or on hold, with a date that has a day of the month in it */
    size_t overdue; /* of those: in progress with the last day before today */
    size_t held;    /* of those: on hold */
    size_t undated; /* every task without a date, in progress or on hold */
};
#endif
