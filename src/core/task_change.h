#ifndef NENEFOLIO_TASK_CHANGE_H
#define NENEFOLIO_TASK_CHANGE_H
#include "diagram_date.h"
#include "task_state.h"
/* #1521 / ADR0137 decision 3: the state one task line is to have, and the day it is today (from
 * the clock port, never read by core: ARC-007). The day is written into `@done(…)` when the line
 * becomes done. Both members are independently checked by task_lines_change. */
struct task_change
{
    enum task_state state;
    struct diagram_date today;
};
#endif
