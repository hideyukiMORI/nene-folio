#ifndef NENEFOLIO_MARKDOWN_INLINE_TOKENS_H
#define NENEFOLIO_MARKDOWN_INLINE_TOKENS_H
#include "markdown_render.h"
#include "markdown_rtf_outcome.h"
#include "markdown_view.h"
struct text_buffer;
/* Only temporary delimiter metadata is allocated; the source stays borrowed. */
[[nodiscard]] enum markdown_rtf_outcome markdown_inline_tokens_render(struct markdown_render render,
                                                                      struct markdown_view view);
/* #1517: which of the view's first `limit` bytes are verbatim (a code span with its backtick runs,
 * or an autolink), paired exactly as markdown_inline_tokens_render pairs them, so a reader of the
 * source (task_line) sees code where the reading view draws it. marks holds `limit` entries and is
 * cleared first; on failure it stays cleared. */
[[nodiscard]] enum markdown_rtf_outcome
markdown_inline_tokens_verbatim(struct markdown_view view, bool *_Nonnull marks, size_t limit);
#endif
