#ifndef NENEFOLIO_NOTE_PANE_MONTH_VIEW_H
#define NENEFOLIO_NOTE_PANE_MONTH_VIEW_H
#include "folio_language.h"
#include "task_month.h"
#include "task_month_cell.h"
#include <stddef.h>
#include <uchar.h>
constexpr size_t note_pane_month_days = 7;
constexpr size_t note_pane_month_title_units = 64;
constexpr size_t note_pane_month_weekday_units = 16;
constexpr size_t note_pane_month_arrows = 2; /* the month before, the month after */
constexpr size_t note_pane_month_arrow_units = 4;
constexpr size_t note_pane_month_hints = 2;
constexpr size_t note_pane_month_hint_units = 160;
/* #1617 / ADR0137 decisions 15 and 16: what the small month at the caret shows, made by the
 * window from core's pick: the title (the year and the month) and its two arrows, the seven
 * weekdays from the week's first day, the 42 cells row by row, and the two dim lines that name the
 * keys. Every member is independently valid, so the type is complete (C-003's exception). */
struct note_pane_month_view
{
    enum folio_language language; /* chooses the words' face */
    char16_t title[note_pane_month_title_units];
    char16_t arrows[note_pane_month_arrows][note_pane_month_arrow_units];
    char16_t weekdays[note_pane_month_days][note_pane_month_weekday_units];
    struct task_month_cell cells[task_month_cells];
    char16_t hints[note_pane_month_hints][note_pane_month_hint_units];
};
#endif
