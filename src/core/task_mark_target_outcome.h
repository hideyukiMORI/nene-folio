#ifndef NENEFOLIO_TASK_MARK_TARGET_OUTCOME_H
#define NENEFOLIO_TASK_MARK_TARGET_OUTCOME_H
/* #1517: reading a link target as a task's mark (C-005). */
enum task_mark_target_outcome : unsigned char
{
    TASK_MARK_TARGET_LINE, /* a task's mark; line is its source line, 1 or more */
    TASK_MARK_TARGET_OTHER /* any other target */
};
#endif
