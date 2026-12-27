#ifndef NENEFOLIO_TASK_TIDY_ITEM_H
#define NENEFOLIO_TASK_TIDY_ITEM_H
#include "note_byte_span.h"
#include "task_date.h"
#include <stddef.h>
/* #1544: one done task to put away with everything that hangs under it. `lines` is whole source
 * lines, the last one's newline included and the blank lines after it not. `done` is the task's
 * own first `@done(…)`, or NONE. `level` counts the list items the task is in, its own included,
 * and `column` is where its marker stands, so the lines can be moved to the left edge. */
struct task_tidy_item
{
    struct note_byte_span lines;
    struct task_date done;
    size_t level;
    size_t column;
};
#endif
