#ifndef NENEFOLIO_TASK_LINE_OUTCOME_H
#define NENEFOLIO_TASK_LINE_OUTCOME_H
/* #1521: whether a list item's text starts with a task's mark (C-005). */
enum task_line_outcome : unsigned char
{
    TASK_LINE_FOUND,
    TASK_LINE_NOT_TASK,
    TASK_LINE_OUT_OF_MEMORY /* #1517: the item's code spans could not be paired */
};
#endif
