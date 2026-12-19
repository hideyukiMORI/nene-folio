#ifndef NENEFOLIO_TASK_DATE_KIND_H
#define NENEFOLIO_TASK_DATE_KIND_H
/* #1521 / ADR0137 decision 2: the shapes of the date a task line's `@…` word writes. */
enum task_date_kind : unsigned char
{
    TASK_DATE_NONE,
    TASK_DATE_DAY,        /* @2026-12-22, the whole day */
    TASK_DATE_TIME,       /* @2026-12-22T14:00 */
    TASK_DATE_TIME_RANGE, /* @2026-12-22T14:00-15:00 */
    TASK_DATE_DAY_RANGE   /* @2026-12-22..2026-12-26, a due range */
};
#endif
