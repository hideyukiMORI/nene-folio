#ifndef NENEFOLIO_TASK_MONTH_OUTCOME_H
#define NENEFOLIO_TASK_MONTH_OUTCOME_H
/* #1609 / ADR0137 decisions 15 and 16: whether the small month has a grid (C-005). */
enum task_month_outcome : unsigned char
{
    TASK_MONTH_READY,
    TASK_MONTH_NO_SUCH_MONTH,  /* month 0 or 13, or a year outside 1..9999 (also where the months
                                  before 0001-01 and after 9999-12 would be) */
    TASK_MONTH_NO_SUCH_WEEKDAY /* a week start outside 0..6 */
};
#endif
