#ifndef NENEFOLIO_TASK_CHANGE_OUTCOME_H
#define NENEFOLIO_TASK_CHANGE_OUTCOME_H
/* #1521: changing the state of one task line (C-005). */
enum task_change_outcome : unsigned char
{
    TASK_CHANGE_READY,
    TASK_CHANGE_UNCHANGED, /* the line already has the state; no replacement is made */
    TASK_CHANGE_INVALID,   /* no such line, a state out of range, or a day that does not exist */
    TASK_CHANGE_LIMIT,     /* the changed note would be over persisted_size_limit */
    TASK_CHANGE_OUT_OF_MEMORY
};
#endif
