#ifndef NENEFOLIO_TASK_PICKED_H
#define NENEFOLIO_TASK_PICKED_H
#include <stdint.h>
/* #1617 / ADR0137 decision 16: the day or the range picked in the small month, as day numbers of
 * diagram_calendar_day; first == last for a single day. A plain value (C-003's exception). */
struct task_picked
{
    int32_t first;
    int32_t last;
};
#endif
