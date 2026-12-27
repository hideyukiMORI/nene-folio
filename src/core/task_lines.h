#ifndef NENEFOLIO_TASK_LINES_H
#define NENEFOLIO_TASK_LINES_H
#include "note_byte_span.h"
#include "task_change.h"
#include "task_change_outcome.h"
#include "task_line.h"
#include "task_lines_outcome.h"
#include "task_tally.h"
#include <stddef.h>
/* #1521 / ADR0137 decisions 1 to 3: the task lines of one note, in source order. Only a note whose
 * front matter says `tasks: true` (note_metadata_tasks) has any: every other note has none, and its
 * checks stay ordinary checks. A list item is whatever the one Markdown traversal of the reading
 * view takes for one (markdown_blocks and its source map), inside quotes and nested lists too;
 * fences, indented code and tables are never read. Immutable once made. */
struct task_lines;
struct note_text;
struct replace_edit;
/* The most task lines one note may hold; a note with more is refused as a whole. */
constexpr size_t task_lines_max_count = 1024;
/* Borrows text, which must stay alive and unchanged until destroy. Failure preserves out. */
[[nodiscard]] enum task_lines_outcome task_lines_create(const struct note_text *_Nonnull text,
                                                        struct task_lines *_Nullable *_Nonnull out);
[[nodiscard]] size_t task_lines_count(const struct task_lines *_Nonnull lines);
/* index is below count. */
[[nodiscard]] struct task_line task_lines_at(const struct task_lines *_Nonnull lines, size_t index);
/* The source line the task's mark is on, counted from 1 like a bookmark's (ADR0132): every CRLF,
 * LF and lone CR ends one, the front matter's lines included. index is below count. */
[[nodiscard]] size_t task_lines_number(const struct task_lines *_Nonnull lines, size_t index);
/* #1544: the whole source lines of the task's list item, from the line of its marker to the first
 * line that is no longer in it (child items, continuing text and the blank lines after it
 * included), and how many list items it is in, its own included. index is below count. */
[[nodiscard]] struct note_byte_span task_lines_item(const struct task_lines *_Nonnull lines,
                                                    size_t index);
[[nodiscard]] size_t task_lines_level(const struct task_lines *_Nonnull lines, size_t index);
/* #1554: how many of the lines are in each state. */
[[nodiscard]] struct task_tally task_lines_tally(const struct task_lines *_Nonnull lines);
/* One native editor replacement (CR paragraphs, UTF-16 units, the same as a tag change) that
 * gives the line the state: its mark becomes ` `, `-` or `x`; becoming done adds ` @done(today)`
 * after the last word of the line unless it has a `@done(…)` already, and leaving done removes
 * the line's `@done(…)` word with one blank (the one before it; the one after it when it is the
 * first word). Nothing outside the line, and no newline, changes. The text the lines were made from
 * must be the editor's current text. Every result but READY preserves out. */
[[nodiscard]] enum task_change_outcome
task_lines_change(const struct task_lines *_Nonnull lines, size_t index, struct task_change change,
                  struct replace_edit *_Nullable *_Nonnull out);
void task_lines_destroy(struct task_lines *_Nullable lines);
#endif
