#ifndef NENEFOLIO_TASK_AGENDA_OUTCOME_H
#define NENEFOLIO_TASK_AGENDA_OUTCOME_H
/* #1518: collecting the agenda (C-005). A note whose tasks cannot be read is no failure: it is a
 * task list without tasks in the agenda. */
enum task_agenda_outcome : unsigned char
{
    TASK_AGENDA_READY,
    TASK_AGENDA_OUT_OF_MEMORY
};
#endif
