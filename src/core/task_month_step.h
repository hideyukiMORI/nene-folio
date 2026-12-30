#ifndef NENEFOLIO_TASK_MONTH_STEP_H
#define NENEFOLIO_TASK_MONTH_STEP_H
/* #1617 / ADR0137 decisions 15 and 16: one move of the selected day in the small month. */
enum task_month_step : unsigned char
{
    TASK_MONTH_STEP_PREVIOUS_DAY,   /* h, Left */
    TASK_MONTH_STEP_NEXT_DAY,       /* l, Right */
    TASK_MONTH_STEP_PREVIOUS_WEEK,  /* k, Up */
    TASK_MONTH_STEP_NEXT_WEEK,      /* j, Down */
    TASK_MONTH_STEP_PREVIOUS_MONTH, /* H, Page Up */
    TASK_MONTH_STEP_NEXT_MONTH      /* L, Page Down */
};
#endif
