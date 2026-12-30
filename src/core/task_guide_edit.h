#ifndef NENEFOLIO_TASK_GUIDE_EDIT_H
#define NENEFOLIO_TASK_GUIDE_EDIT_H

#include "note_byte_span.h"

#include <stddef.h>

/* A blank, `@YYYY-MM-DD..YYYY-MM-DD`, a blank and the terminator fit. */
constexpr size_t task_guide_text_capacity = 32;

/* #1622 / ADR0137 decision 16: one sample put into a line: `text` (terminated) replaces `replace`
 * (byte offsets into the line; always empty, the guide only adds). A plain value: every member is
 * valid on its own (C-003's exception). */
struct task_guide_edit
{
    struct note_byte_span replace;
    char text[task_guide_text_capacity];
};

#endif
