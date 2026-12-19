#ifndef NENEFOLIO_TASK_REQUEST_H
#define NENEFOLIO_TASK_REQUEST_H
#include "task_action.h"
#include <stddef.h>
#include <uchar.h>
/* #1517 / ADR0137 decision 3: one change to the task whose mark is on a source line. units and
 * count are the editor's text while editing (the same source a tag change reads) and are not read
 * while viewing. line counts from 1, as a bookmark's (ADR0132). Every member is independently
 * valid, so the type is complete (C-003's exception, like folio_ports). */
struct task_request
{
    const char16_t *_Nonnull units;
    size_t count;
    size_t line;
    enum task_action action;
};
#endif
