#ifndef NENEFOLIO_TASK_ASSIST_CHOICE_H
#define NENEFOLIO_TASK_ASSIST_CHOICE_H
/* #1609 / ADR0137 decision 16: one candidate. The first three are the states of a STATE offer, the
 * rest the days of a DATE offer, each in the order it is listed. */
enum task_assist_choice : unsigned char
{
    TASK_ASSIST_CHOICE_IN_PROGRESS, /* `[ ] ` */
    TASK_ASSIST_CHOICE_ON_HOLD,     /* `[-] ` */
    TASK_ASSIST_CHOICE_DONE,        /* `[x] ` */
    TASK_ASSIST_CHOICE_TODAY,
    TASK_ASSIST_CHOICE_TOMORROW,
    TASK_ASSIST_CHOICE_WEEKEND,     /* the first Saturday after today */
    TASK_ASSIST_CHOICE_NEXT_MONDAY, /* the first Monday after today */
    TASK_ASSIST_CHOICE_PICK,        /* opens the small month; puts nothing in by itself */
    TASK_ASSIST_CHOICE_TIME,        /* today and `T`; the time is typed after it */
    TASK_ASSIST_CHOICE_RANGE        /* opens the small month to pick a range; puts nothing in */
};
#endif
