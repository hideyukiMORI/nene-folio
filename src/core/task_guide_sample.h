#ifndef NENEFOLIO_TASK_GUIDE_SAMPLE_H
#define NENEFOLIO_TASK_GUIDE_SAMPLE_H

#include <stddef.h>

/* #1622 / ADR0137 decision 16: the writings the guide lists, in the order it lists them: the three
 * states of a task's box, then the four forms of a date. */
enum task_guide_sample : unsigned char
{
    TASK_GUIDE_SAMPLE_IN_PROGRESS, /* `- [ ] ` */
    TASK_GUIDE_SAMPLE_ON_HOLD,     /* `- [-] ` */
    TASK_GUIDE_SAMPLE_DONE,        /* `- [x] ` */
    TASK_GUIDE_SAMPLE_DAY,         /* `@YYYY-MM-DD` */
    TASK_GUIDE_SAMPLE_TIME,        /* `@YYYY-MM-DDT14:00` */
    TASK_GUIDE_SAMPLE_SPAN,        /* `@YYYY-MM-DDT14:00-15:00` */
    TASK_GUIDE_SAMPLE_RANGE        /* `@YYYY-MM-DD..YYYY-MM-DD`, today and four days after */
};

constexpr size_t task_guide_sample_count = 7;
constexpr size_t task_guide_state_count = 3; /* the samples before the first date */

#endif
