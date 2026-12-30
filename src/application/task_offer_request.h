#ifndef NENEFOLIO_TASK_OFFER_REQUEST_H
#define NENEFOLIO_TASK_OFFER_REQUEST_H
#include <stddef.h>
#include <uchar.h>
/* #1611 / ADR0137 decision 16: the place the candidates are asked for. units and count are the
 * editor's text (the same source a tag change reads); caret is the collapsed selection's place in
 * it, in UTF-16 units. Every member is independently valid, so the type is complete (C-003's
 * exception, like task_request). */
struct task_offer_request
{
    const char16_t *_Nonnull units;
    size_t count;
    size_t caret;
};
#endif
