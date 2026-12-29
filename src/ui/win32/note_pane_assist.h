/* #1611 / ADR0137 decision 16: the candidates at the caret of a task list being edited (the
 * states after `- [`, the days after `@`). A small list under the caret's line, drawn in a
 * layered child of the body like the jump labels (the body repaints itself, so a picture drawn
 * into the body would vanish), but only as large as the list and not transparent to the mouse: a
 * row can be pressed. It never takes the keyboard or activates. What the rows say and what a
 * chosen row puts in are the window's and the application's; this part owns the layer, the
 * picture, the selected row and the hit test. */
#ifndef NENEFOLIO_NOTE_PANE_ASSIST_H
#define NENEFOLIO_NOTE_PANE_ASSIST_H

#include "note_pane_assist_view.h"
#include "note_pane_outcome.h"
#include <windows.h>

struct note_pane_assist;
struct theme_palette;

[[nodiscard]] enum note_pane_outcome
note_pane_assist_create(HWND _Nonnull window, struct note_pane_assist *_Nullable *_Nonnull out);
void note_pane_assist_destroy(struct note_pane_assist *_Nullable assist);
/* The colours of the menus (the dialog surface, the selected row); a list that is up is drawn
 * again. */
void note_pane_assist_palette(struct note_pane_assist *_Nonnull assist,
                              const struct theme_palette *_Nonnull theme);
/* Shows the view's rows with the first one selected. line is the caret's line in the body's client
 * pixels: left is the caret, top and bottom the line's. The list goes under the line, above it
 * when there is no room below, and stays inside the body. False (nothing shown) for a view without
 * rows and where the layer cannot be made (an exe that does not declare Windows 8 or later). */
[[nodiscard]] bool note_pane_assist_begin(struct note_pane_assist *_Nonnull assist,
                                          const struct note_pane_assist_view *_Nonnull view,
                                          RECT line);
[[nodiscard]] bool note_pane_assist_active(const struct note_pane_assist *_Nonnull assist);
/* Moves the selection by rows (negative: up); it stops at the first and the last row. Returns the
 * selected row. */
size_t note_pane_assist_move(struct note_pane_assist *_Nonnull assist, int rows);
[[nodiscard]] size_t note_pane_assist_selected(const struct note_pane_assist *_Nonnull assist);
void note_pane_assist_cancel(struct note_pane_assist *_Nonnull assist);

#endif
