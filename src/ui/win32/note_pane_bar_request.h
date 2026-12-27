/* #1544 / ADR0137 decision 11: what note_pane_paragraph_bars is asked (C-012 keeps a function to
 * four parameters). Every member is valid on its own, so the type is complete (C-003). */
#ifndef NENEFOLIO_NOTE_PANE_BAR_REQUEST_H
#define NENEFOLIO_NOTE_PANE_BAR_REQUEST_H

#include "gutter_row.h"
#include "markdown_source_selection.h"

#include <stddef.h>

struct note_pane_bar_request
{
    /* The reading view's paragraphs of each run (first up to, not including, last): ascending,
     * never overlapping, none empty. */
    const struct markdown_source_selection *_Nonnull paragraphs;
    size_t count;
    struct gutter_row *_Nonnull rows; /* room for `capacity` */
    size_t capacity;
};

#endif
