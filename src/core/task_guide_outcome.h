#ifndef NENEFOLIO_TASK_GUIDE_OUTCOME_H
#define NENEFOLIO_TASK_GUIDE_OUTCOME_H

/* #1622 / ADR0137 decision 16: whether a sample of the guide was written or placed (C-005). */
enum task_guide_outcome : unsigned char
{
    TASK_GUIDE_READY,
    TASK_GUIDE_ALREADY_TASK, /* a state for a line that has a box already: nothing is put in */
    TASK_GUIDE_NO_SUCH_DAY,  /* today, or the range's last day, is outside the calendar */
    TASK_GUIDE_TOO_LONG      /* the sample and its terminator do not fit in the capacity */
};

#endif
