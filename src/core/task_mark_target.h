/* #1517 / ADR0137 decision 3: the internal target of a task's mark in the reading view's RTF.
 * Its form is `nenefolio-task:<line>`: the source line the mark is on, counted from 1 like
 * task_lines_number (canonical decimal, no leading zero). Only markdown_blocks writes it, and only
 * in a note marked as a task list; a user's link becomes a field only through web_uri (http and
 * https), so Markdown cannot make this target. The UI reads it only through the parse here. */
#ifndef NENEFOLIO_TASK_MARK_TARGET_H
#define NENEFOLIO_TASK_MARK_TARGET_H
#include "task_mark_target_outcome.h"
#include <stddef.h>
struct text_buffer;
/* Written as a HYPERLINK target; it holds nothing RTF escapes. line is 1 or more. */
void task_mark_target_append(struct text_buffer *_Nonnull out, size_t line);
/* Writes line only for LINE. A form that is not canonical or a line past the limit is OTHER. */
[[nodiscard]] enum task_mark_target_outcome
task_mark_target_parse(const char *_Nonnull bytes, size_t length, size_t *_Nonnull line);
#endif
