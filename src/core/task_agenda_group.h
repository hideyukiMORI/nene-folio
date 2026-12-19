#ifndef NENEFOLIO_TASK_AGENDA_GROUP_H
#define NENEFOLIO_TASK_AGENDA_GROUP_H
/* #1518 / ADR0137 decision 4: the groups of the agenda, in the order they are shown. A done task is
 * in none of them. hide chose "within 7 days" over "this week" (2026-12-19). */
enum task_agenda_group : unsigned char
{
    TASK_AGENDA_OVERDUE, /* its last day is before today */
    TASK_AGENDA_TODAY,   /* today, or a due range that has today in it */
    TASK_AGENDA_WEEK,    /* starts on one of the 7 days after today */
    TASK_AGENDA_LATER,   /* starts after those 7 days */
    TASK_AGENDA_UNDATED, /* in progress without a date */
    TASK_AGENDA_ON_HOLD  /* on hold, with a date or without one */
};
#endif
