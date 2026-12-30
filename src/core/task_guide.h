#ifndef NENEFOLIO_TASK_GUIDE_H
#define NENEFOLIO_TASK_GUIDE_H

#include "task_assist_request.h"
#include "task_guide_edit.h"
#include "task_guide_outcome.h"
#include "task_guide_sample.h"

#include <stddef.h>
#include <stdint.h>

/* #1622 / ADR0137 decision 16: the guide's samples of a task list's writing, and where one goes in
 * a line. Only the writing of decision 2 is made. No clock is read: today is a day number of
 * diagram_calendar_day, given (ARC-007). */

/* Writes the sample as the guide shows it, terminated: a state without the words after its box, a
 * date with today in it. READY, NO_SUCH_DAY or TOO_LONG; out is unchanged unless READY. */
[[nodiscard]] enum task_guide_outcome task_guide_sample_text(enum task_guide_sample sample,
                                                             int32_t today, char *_Nonnull out,
                                                             size_t capacity);

/* Where the sample goes in the place the candidates are asked for too: the request's line, its
 * caret (clamped to the line) and its today.
 * A state goes to the line's head: after the indentation and the quote marks `- [ ] `, or only the
 * box after a list item's mark that has none; ALREADY_TASK for a line whose item has a box.
 * A date goes to the caret, with a blank on each side where the line has none; a caret before a
 * list item's text (in its indentation, mark or box) puts it at the line's end instead, so the
 * item's mark stays whole.
 * On any result but READY out is unchanged. */
[[nodiscard]] enum task_guide_outcome
task_guide_put(const struct task_assist_request *_Nonnull place, enum task_guide_sample sample,
               struct task_guide_edit *_Nonnull out);

#endif
