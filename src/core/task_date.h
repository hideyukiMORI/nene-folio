#ifndef NENEFOLIO_TASK_DATE_H
#define NENEFOLIO_TASK_DATE_H
#include "task_date_kind.h"
#include <stdint.h>
/* #1521 / ADR0137 decision 2: a date read from a task line. Days are the day numbers of the gantt's
 * integer calendar (diagram_calendar_day; diagram_calendar_date turns them back), so they compare
 * and count as integers. Minutes are counted from midnight, 0..1439. Every field of a kind that
 * does not use it is 0; a day that does not exist or a range that ends before it starts is never
 * read, so first <= last always holds. */
struct task_date
{
    enum task_date_kind kind;
    int32_t first_day; /* every kind but NONE */
    int32_t last_day;  /* first_day except for DAY_RANGE */
    int first_minute;  /* TIME and TIME_RANGE */
    int last_minute;   /* first_minute for TIME; the end of a TIME_RANGE */
};
#endif
