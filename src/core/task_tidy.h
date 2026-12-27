#ifndef NENEFOLIO_TASK_TIDY_H
#define NENEFOLIO_TASK_TIDY_H
#include "task_tidy_item.h"
#include "task_tidy_outcome.h"
#include <stddef.h>
/* #1544 / ADR0137 decision 6: which lines of a task list go to its archive. A done task goes with
 * the lines that hang under it (child items and continuing text). Nothing that is not done is ever
 * taken along: a done task under a task stays with that task, and a done task stays whole while
 * any line under it starts like a task in progress or on hold, even where the reading view draws
 * that line as text or code. A task whose marker is not the first thing on its line (inside a
 * quote, or after another item's marker) stays too. Immutable once made. */
struct task_tidy;
struct markdown_outline;
struct note_text;
/* Keeps its own copy of text. NOTHING also for a note that is no task list. Failure preserves
 * out. */
[[nodiscard]] enum task_tidy_outcome task_tidy_create(const struct note_text *_Nonnull text,
                                                      struct task_tidy *_Nullable *_Nonnull out);
/* The done tasks that go (a done child is not counted on its own): 1 or more. */
[[nodiscard]] size_t task_tidy_count(const struct task_tidy *_Nonnull tidy);
/* All the lines that go, blank lines not counted. */
[[nodiscard]] size_t task_tidy_rows(const struct task_tidy *_Nonnull tidy);
/* The done tasks under no other task that stay because a line under them looks like a task that is
 * not done. */
[[nodiscard]] size_t task_tidy_kept(const struct task_tidy *_Nonnull tidy);
/* In source order, never overlapping. index is below count. */
[[nodiscard]] struct task_tidy_item task_tidy_at(const struct task_tidy *_Nonnull tidy,
                                                 size_t index);
[[nodiscard]] const struct note_text *_Nonnull task_tidy_text(
    const struct task_tidy *_Nonnull tidy);
[[nodiscard]] const struct markdown_outline *_Nonnull task_tidy_outline(
    const struct task_tidy *_Nonnull tidy);
/* The note without the moved lines. Every other byte stays, but for blank lines that would double
 * (the ones after a moved task when one stands before it) and a blank line put between two lines
 * that would otherwise be read as one block. UNFIT when what stays would still read differently
 * (a rule becoming a heading, a list becoming text): the caller then writes nothing. Failure
 * preserves out. */
[[nodiscard]] enum task_tidy_outcome task_tidy_rest(const struct task_tidy *_Nonnull tidy,
                                                    struct note_text *_Nullable *_Nonnull out);
void task_tidy_destroy(struct task_tidy *_Nullable tidy);
#endif
