#ifndef NENEFOLIO_TASK_STATE_H
#define NENEFOLIO_TASK_STATE_H
/* #1521 / ADR0137 decisions 2: the state a task line's mark writes. Not started is not a state of
 * its own (hide's decision 2). */
enum task_state : unsigned char
{
    TASK_STATE_IN_PROGRESS, /* `[ ]` */
    TASK_STATE_ON_HOLD,     /* `[-]`, a Folio rule (ADR0121 decision 2) */
    TASK_STATE_DONE         /* `[x]` or `[X]` */
};
#endif
