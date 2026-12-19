#ifndef NENEFOLIO_TASK_LINES_OUTCOME_H
#define NENEFOLIO_TASK_LINES_OUTCOME_H
/* #1521: collecting the task lines of one note (C-005). */
enum task_lines_outcome : unsigned char
{
    TASK_LINES_READY,
    TASK_LINES_LIMIT,      /* more than task_lines_max_count task lines */
    TASK_LINES_UNREADABLE, /* the Markdown traversal refused the text */
    TASK_LINES_OUT_OF_MEMORY
};
#endif
