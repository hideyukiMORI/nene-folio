#ifndef NENEFOLIO_MARKDOWN_OUTLINE_PART_H
#define NENEFOLIO_MARKDOWN_OUTLINE_PART_H
#include "note_byte_span.h"
#include <stddef.h>
struct markdown_outline;
/* #1544: an outline without the blocks that begin in some spans of its source (in source order,
 * not overlapping). Borrowed for one comparison; every member is independently valid (C-003's
 * exception, like folio_ports). */
struct markdown_outline_part
{
    const struct markdown_outline *_Nonnull outline;
    const struct note_byte_span *_Nullable left_out;
    size_t count;
};
#endif
