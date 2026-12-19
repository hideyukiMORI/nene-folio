#ifndef NENEFOLIO_TASK_AGENDA_MARK_H
#define NENEFOLIO_TASK_AGENDA_MARK_H
#include <stddef.h>
/* #1518 review: a task the agenda's reader chose, by what it is rather than by its row: its note's
 * names, its source line and the head of its words (task_agenda_entry's text). Kept by the caller
 * across collections; the strings belong to the caller. */
struct task_agenda_mark
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    size_t line;
    const char *_Nonnull text;
};
#endif
