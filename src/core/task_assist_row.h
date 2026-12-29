#ifndef NENEFOLIO_TASK_ASSIST_ROW_H
#define NENEFOLIO_TASK_ASSIST_ROW_H
#include "folio_language.h"
#include "task_assist_item.h"
#include "ui_text_format_outcome.h"
#include <stddef.h>
/* The longest label is a word and a weekday in brackets; the code is an item's text, and for a
 * state there is room for the line's own list mark before the box (the application adds it). */
constexpr size_t task_assist_row_label_capacity = 64;
constexpr size_t task_assist_row_code_capacity = 32;
/* #1611 / ADR0137 decision 16: how one candidate reads in the list at the caret: the word on the
 * left, and on the right the writing it puts in. A plain value (C-003's exception). */
struct task_assist_row
{
    enum task_assist_choice choice;
    char label[task_assist_row_label_capacity]; /* 今日（火）, 来週の月曜, 進行中 */
    /* A state: its box, `[ ]`. A day: `2026-12-29`. TIME: `T`, the letter the time is typed
     * after. PICK and RANGE put nothing in: empty. */
    char code[task_assist_row_code_capacity];
};
/* The row of an item of task_assist_offer, in the words of ui_text. The weekday is the item's day.
 * On TOO_LONG out is unchanged. */
[[nodiscard]] enum ui_text_format_outcome
task_assist_row_format(const struct task_assist_item *_Nonnull item, enum folio_language language,
                       struct task_assist_row *_Nonnull out);
#endif
