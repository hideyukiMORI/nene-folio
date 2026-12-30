#ifndef NENEFOLIO_TASK_AGENDA_DONE_H
#define NENEFOLIO_TASK_AGENDA_DONE_H
#include "task_date.h"
#include <stddef.h>
/* #1520 / ADR0137 decision 15: a done task with a day, kept beside the agenda's rows for the
 * calendar (the agenda's list never shows it). Its date is the task's own date when it has one,
 * else the day of its `@done(…)`; a done task with neither is not kept. The strings belong to the
 * agenda and live as long as it does. */
struct task_agenda_done
{
    struct task_date date;      /* never NONE */
    size_t note;                /* the note, as task_agenda_note_at counts them */
    size_t line;                /* the source line of the task's mark, from 1 */
    const char *_Nonnull text;  /* the head of the task's words, as task_agenda_entry's */
    const char *_Nonnull place; /* the whole line as a bookmark keeps it */
};
#endif
