#ifndef NENEFOLIO_TASK_DATE_TEXT_OUTCOME_H
#define NENEFOLIO_TASK_DATE_TEXT_OUTCOME_H
/* #1609 / ADR0137 decision 16: whether a picked day or range was written as a task line's `@…` word
 * (C-005). */
enum task_date_text_outcome : unsigned char
{
    TASK_DATE_TEXT_WRITTEN,
    TASK_DATE_TEXT_TOO_LONG,  /* the word and its terminator do not fit in the capacity */
    TASK_DATE_TEXT_NOT_A_DAY, /* a day number outside the years 1..9999 */
    TASK_DATE_TEXT_BAD_RANGE  /* the last day is before the first */
};
#endif
