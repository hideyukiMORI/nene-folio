#ifndef NENEFOLIO_TASK_ASSIST_H
#define NENEFOLIO_TASK_ASSIST_H
#include "note_byte_span.h"
#include "task_assist_item.h"
#include "task_assist_kind.h"
#include "task_assist_outcome.h"
#include "task_assist_request.h"
#include <stddef.h>
/* The seven days of a DATE offer; a STATE offer has three items. */
constexpr size_t task_assist_max_items = 7;
/* #1609 / ADR0137 decision 16: the candidates to show at the caret of a task list's line being
 * edited. Putting one in replaces `replace` (byte offsets into the request's line) with the item's
 * text and leaves the caret after it; the result is the writing of decision 2 and nothing else. A
 * plain value (C-003's exception). An offer of kind NONE has no items and an empty range at 0. */
struct task_assist
{
    enum task_assist_kind kind;
    struct note_byte_span replace; /* STATE: the `[`. DATE: the `@` (or the `＠`, three bytes) */
    size_t count;
    struct task_assist_item items[task_assist_max_items];
};
/* STATE when the line is nothing but a list item's mark (after spaces, tabs and `>`: `-`, `*`, `+`,
 * or up to nine digits and `.` or `)`), blanks and `[`, with the caret at its end: IN_PROGRESS,
 * ON_HOLD, DONE.
 * DATE when the caret is right after an `@` (or the `＠` U+FF20 an IME commits for that key; the
 * candidate replaces it with the half-width writing) that starts a word (a space, a tab or U+3000
 * before it) and ends at the caret (a blank or the line's end after it), in the text of a line
 * whose box task_line reads as a task: TODAY, TOMORROW, WEEKEND, NEXT_MONDAY, PICK, TIME, RANGE. A
 * day after the calendar's last (9999-12-31) is left out. NONE everywhere else, also for a caret
 * past the line. Whether the note is a task list is the caller's question. On OUT_OF_MEMORY out is
 * unchanged. */
[[nodiscard]] enum task_assist_outcome
task_assist_offer(const struct task_assist_request *_Nonnull request,
                  struct task_assist *_Nonnull out);

/* #1622: where a list item's text starts on the line (after the indentation, the quote marks, the
 * mark an offer reads and its blanks); false, and out unchanged, for a line that is not a list
 * item's. The guide puts its samples in by the same reading. */
[[nodiscard]] bool task_assist_item_text(const char *_Nonnull line, size_t length,
                                         size_t *_Nonnull out);
#endif
