#ifndef NENEFOLIO_NOTE_TASKS_MARK_H
#define NENEFOLIO_NOTE_TASKS_MARK_H
/* #1521 / ADR0137 decision 1: the root key `tasks` of the front matter, as note_metadata reads it.
 * OFF is `tasks: false` and a note without the key (or without a front matter); both are ordinary
 * notes. UNREADABLE is any other value (a string, a number, null, a collection), and a front
 * matter that cannot be read at all: the note is ordinary, and the mark is not changed from the
 * GUI (an unknown value is never rebuilt). */
enum note_tasks_mark : unsigned char
{
    NOTE_TASKS_MARK_OFF,
    NOTE_TASKS_MARK_ON,
    NOTE_TASKS_MARK_UNREADABLE
};
#endif
