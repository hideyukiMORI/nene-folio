#ifndef NENEFOLIO_TASK_AGENDA_ENTRY_H
#define NENEFOLIO_TASK_AGENDA_ENTRY_H
#include "task_agenda_group.h"
#include "task_date.h"
#include "task_state.h"
#include <stddef.h>
/* #1518 / ADR0137 decision 4: one row of the agenda, derived from one task line (never written to a
 * file). The strings belong to the agenda and live as long as it does. */
struct task_agenda_entry
{
    enum task_agenda_group group;
    enum task_state state; /* in progress or on hold; done tasks are not collected */
    struct task_date date;
    size_t note;                /* the note, as task_agenda_note_at counts them */
    size_t line;                /* the source line of the task's mark, from 1 (task_lines_number) */
    const char *_Nonnull text;  /* the head of the task's words, its date and `@done(…)` left out */
    const char *_Nonnull place; /* the whole line as a bookmark keeps it, to find it if it moved */
};
#endif
