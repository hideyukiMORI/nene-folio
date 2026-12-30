#ifndef NENEFOLIO_TASK_MONTH_CELL_H
#define NENEFOLIO_TASK_MONTH_CELL_H
#include <stdint.h>
/* #1617 / ADR0137 decisions 15 and 16: how one cell of the small month is shown. A plain value:
 * every member is valid on its own (C-003's exception). */
struct task_month_cell
{
    int32_t day;  /* the cell's day number; meaningful only when number is not 0 */
    int number;   /* the day of its month, 1..31; 0 where the calendar has no day (shown empty) */
    bool outside; /* a day of the month before or after the one shown */
    bool today;
    bool selected; /* the day the keys move */
    bool ranged;   /* between the range's first end and the selected day, both included */
    bool anchor;   /* the range's first end */
};
#endif
