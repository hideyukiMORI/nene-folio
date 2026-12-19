#ifndef NENEFOLIO_TASK_AGENDA_NOTE_H
#define NENEFOLIO_TASK_AGENDA_NOTE_H
#include <stddef.h>
/* #1518: one task list note of the agenda (its front matter says `tasks: true`) and how many of its
 * tasks are in progress and on hold. The names belong to the agenda and live as long as it does. */
struct task_agenda_note
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    size_t open; /* in progress: the number the list beside the note shows */
    size_t held; /* on hold */
};
#endif
