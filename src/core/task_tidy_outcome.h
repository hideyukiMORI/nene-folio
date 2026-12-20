#ifndef NENEFOLIO_TASK_TIDY_OUTCOME_H
#define NENEFOLIO_TASK_TIDY_OUTCOME_H
/* #1544: putting a note's done tasks away (task_tidy and task_shelf). */
enum task_tidy_outcome : unsigned char
{
    TASK_TIDY_READY,
    TASK_TIDY_NOTHING,    /* no done task can be moved */
    TASK_TIDY_LIMIT,      /* more task lines than one note may hold (task_lines_max_count) */
    TASK_TIDY_UNREADABLE, /* the reading view refuses the text */
    TASK_TIDY_UNFIT,      /* what stays, or what is moved, would read as something else */
    TASK_TIDY_TOO_LARGE,  /* the archive would pass the persisted size limit */
    TASK_TIDY_OUT_OF_MEMORY
};
#endif
