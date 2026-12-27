#ifndef NENEFOLIO_TASK_TALLY_H
#define NENEFOLIO_TASK_TALLY_H
#include <stddef.h>
/* #1554 / ADR0137 decision 10: how many task lines of one note are in each state. A plain value. */
struct task_tally
{
    size_t open; /* in progress: `[ ]` */
    size_t held; /* on hold: `[-]` */
    size_t done; /* `[x]` or `[X]` */
};
#endif
