/* #1544 / ADR0137 decision 11: what note_pane_paragraph_bars is asked (C-012 keeps a function to
 * four parameters). Every member is valid on its own, so the type is complete (C-003). */
#ifndef NENEFOLIO_NOTE_PANE_BAR_REQUEST_H
#define NENEFOLIO_NOTE_PANE_BAR_REQUEST_H

#include "gutter_row.h"
#include "note_search_span.h"

#include <stddef.h>

struct note_pane_bar_request
{
    /* The characters of each run (note_pane_paragraph_chars): ascending, never overlapping. */
    const struct note_search_span *_Nonnull chars;
    size_t count;
    struct gutter_row *_Nonnull rows; /* room for `capacity` */
    size_t capacity;
};

#endif
