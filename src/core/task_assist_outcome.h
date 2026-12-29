#ifndef NENEFOLIO_TASK_ASSIST_OUTCOME_H
#define NENEFOLIO_TASK_ASSIST_OUTCOME_H
/* #1609: whether the place of the caret could be read (C-005). An offer of kind NONE is READY. */
enum task_assist_outcome : unsigned char
{
    TASK_ASSIST_READY,
    TASK_ASSIST_OUT_OF_MEMORY /* task_line could not pair the line's code spans */
};
#endif
