#ifndef NENEFOLIO_TASK_MONTH_ANSWER_H
#define NENEFOLIO_TASK_MONTH_ANSWER_H
/* #1617 / ADR0137 decision 16: what accepting the selected day of the small month did (C-005). */
enum task_month_answer : unsigned char
{
    TASK_MONTH_ANSWER_CHOSEN, /* a day or a range is picked: there is something to put in */
    TASK_MONTH_ANSWER_STARTED /* the day became the range's first end; the other end is next */
};
#endif
