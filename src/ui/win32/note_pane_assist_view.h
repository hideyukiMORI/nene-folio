#ifndef NENEFOLIO_NOTE_PANE_ASSIST_VIEW_H
#define NENEFOLIO_NOTE_PANE_ASSIST_VIEW_H
#include "folio_language.h"
#include <stddef.h>
#include <uchar.h>
constexpr size_t note_pane_assist_rows = 7;   /* task_assist_max_items */
constexpr size_t note_pane_assist_units = 96; /* one label or one code, terminated */
constexpr size_t note_pane_assist_hint_units = 160;
/* #1611 / ADR0137 decision 16: what the list at the caret shows, made by the window from the
 * application's offer: each row's word (left) and the writing it puts in (right, in the keys'
 * face), and the dim last line that names the keys. Every member is independently valid, so the
 * type is complete (C-003's exception). */
struct note_pane_assist_view
{
    enum folio_language language; /* chooses the words' face */
    size_t count;
    char16_t labels[note_pane_assist_rows][note_pane_assist_units];
    char16_t codes[note_pane_assist_rows][note_pane_assist_units];
    char16_t hint[note_pane_assist_hint_units];
};
#endif
