#ifndef NENEFOLIO_TASK_AGENDA_SOURCE_H
#define NENEFOLIO_TASK_AGENDA_SOURCE_H
/* #1518 / ADR0137 decision 4: one note the agenda is collected from, in the notes' order (the
 * categories' order, then the notes' order in each). The names and the body are borrowed for the
 * call only. A complete type: every member is independently valid (C-003's exception). */
struct note_text;
struct task_agenda_source
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    const struct note_text *_Nullable text; /* the saved body; absent when it could not be read */
};
#endif
