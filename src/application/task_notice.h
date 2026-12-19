/* #1527 / ADR0137 decision 3: the one line said after a task's state or a note's task list mark
 * changed (hide's choice C: the state is said in words in the line below the body, which the
 * reader hears too; the mark's name stays its glyph). The words are core's ui_text; this only
 * chooses which, so the window decides no wording (ARC-011). */
#ifndef NENEFOLIO_TASK_NOTICE_H
#define NENEFOLIO_TASK_NOTICE_H
#include "note_tasks_mark.h"
#include "task_state.h"
#include "ui_text.h"
/* The line for the state a task now has ({n} is its line). */
[[nodiscard]] enum ui_text task_notice_changed(enum task_state state);
/* The line after the list mark was toggled from `before` (the mark read before the change).
 * UI_TEXT_EMPTY when nothing is said: an unreadable mark is never toggled. */
[[nodiscard]] enum ui_text task_notice_list(enum note_tasks_mark before);
#endif
