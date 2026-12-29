#ifndef NENEFOLIO_TASK_OFFER_H
#define NENEFOLIO_TASK_OFFER_H
#include "note_search_span.h"
#include "task_assist.h"
#include "task_assist_row.h"
#include <stddef.h>
/* #1611 / ADR0137 decision 16: the candidates to list at the editor's caret, in the words of the
 * chosen language. replace is the range of the editor's text (UTF-16 units) a chosen row takes
 * the place of. An offer of kind NONE has no rows. A plain value (C-003's exception). */
struct task_offer
{
    enum task_assist_kind kind;
    struct note_search_span replace;
    size_t count;
    struct task_assist_row rows[task_assist_max_items];
};
#endif
