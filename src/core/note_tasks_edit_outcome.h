#ifndef NENEFOLIO_NOTE_TASKS_EDIT_OUTCOME_H
#define NENEFOLIO_NOTE_TASKS_EDIT_OUTCOME_H
/* #1521 / ADR0137 decision 1: putting the `tasks` mark on a note or taking it off (C-005). */
enum note_tasks_edit_outcome : unsigned char
{
    NOTE_TASKS_EDIT_READY,
    NOTE_TASKS_EDIT_UNCHANGED,   /* the note already reads as asked; no replacement is made */
    NOTE_TASKS_EDIT_UNAVAILABLE, /* the front matter is unsupported, malformed or over a limit */
    NOTE_TASKS_EDIT_UNREADABLE,  /* `tasks` holds a value that is not true or false */
    NOTE_TASKS_EDIT_LIMIT,       /* the changed note would be over a limit of its own reading */
    NOTE_TASKS_EDIT_OUT_OF_MEMORY
};
#endif
