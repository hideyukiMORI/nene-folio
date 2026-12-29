#ifndef NENEFOLIO_TASK_ASSIST_KIND_H
#define NENEFOLIO_TASK_ASSIST_KIND_H
/* #1609 / ADR0137 decision 16: which candidates the place of the caret asks for. */
enum task_assist_kind : unsigned char
{
    TASK_ASSIST_KIND_NONE,
    TASK_ASSIST_KIND_STATE, /* after `- [` that is the whole line: the three states */
    TASK_ASSIST_KIND_DATE   /* after an `@` that starts a word of a task line: the days */
};
#endif
