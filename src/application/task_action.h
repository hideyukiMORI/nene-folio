#ifndef NENEFOLIO_TASK_ACTION_H
#define NENEFOLIO_TASK_ACTION_H
/* #1517 / ADR0137 decision 3: what a press asks of one task line. TOGGLE is the mark's click and
 * the toggle key: a done task goes back in progress, any other task becomes done. The others are
 * the three items of the mark's menu. */
enum task_action : unsigned char
{
    TASK_ACTION_TOGGLE,
    TASK_ACTION_IN_PROGRESS,
    TASK_ACTION_ON_HOLD,
    TASK_ACTION_DONE
};
#endif
