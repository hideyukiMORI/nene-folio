#ifndef NENEFOLIO_MARKDOWN_OUTLINE_H
#define NENEFOLIO_MARKDOWN_OUTLINE_H
#include "markdown_outline_part.h"
#include "markdown_rtf_outcome.h"
#include <stddef.h>
/* #1544 / ADR0137 decision 6: the blocks of one note as the reading view's one Markdown traversal
 * finds them (its source map, ADR0116), without keeping what it draws. What reads or moves a
 * note's lines asks this which block and which list item they are in; nothing else parses
 * Markdown for it. Immutable once made. */
struct markdown_outline;
struct markdown_source_map;
struct note_text;
/* Borrows text, which must stay alive and unchanged until destroy. Failure preserves out. */
[[nodiscard]] enum markdown_rtf_outcome
markdown_outline_create(const struct note_text *_Nonnull text,
                        struct markdown_outline *_Nullable *_Nonnull out);
[[nodiscard]] const struct markdown_source_map *_Nonnull markdown_outline_map(
    const struct markdown_outline *_Nonnull outline);
/* Whether both notes read the same but for the parts left out: the same blocks in the same order,
 * each of the same kind, the same source bytes and as much a list item. The footnotes' list at
 * the end is not compared (it follows which references are left). */
[[nodiscard]] bool markdown_outline_same(struct markdown_outline_part one,
                                         struct markdown_outline_part other);
void markdown_outline_destroy(struct markdown_outline *_Nullable outline);
#endif
