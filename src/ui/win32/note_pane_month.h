/* #1617 / ADR0137 decisions 15 and 16: the small month at the caret of a task list being edited
 * (the candidate 「日付を選ぶ…」). A layered child of the body like the candidates' list
 * (note_pane_assist): it never takes the keyboard or activates, and a day or one of the title's
 * arrows can be pressed. Which day is selected, what the keys do and what is put in are core's
 * (task_month_pick), the application's and the window's; this part owns the layer, the picture
 * and the hit test. */
#ifndef NENEFOLIO_NOTE_PANE_MONTH_H
#define NENEFOLIO_NOTE_PANE_MONTH_H

#include "note_pane_month_view.h"
#include "note_pane_outcome.h"
#include <windows.h>

struct note_pane_month;
struct theme_palette;

[[nodiscard]] enum note_pane_outcome
note_pane_month_create(HWND _Nonnull window, struct note_pane_month *_Nullable *_Nonnull out);
void note_pane_month_destroy(struct note_pane_month *_Nullable month);
/* The colours of the menus; a month that is up is drawn again. */
void note_pane_month_palette(struct note_pane_month *_Nonnull month,
                             const struct theme_palette *_Nonnull theme);
/* Shows the view. line is the caret's line in the body's client pixels: left is the caret, top
 * and bottom the line's. The month goes under the line, above it when there is no room below,
 * and stays inside the body. False (nothing shown) where the layer cannot be made. */
[[nodiscard]] bool note_pane_month_begin(struct note_pane_month *_Nonnull month,
                                         const struct note_pane_month_view *_Nonnull view,
                                         RECT line);
/* Draws another view at the same place (the selected day or the month changed). Nothing while
 * the month is not up. */
void note_pane_month_show(struct note_pane_month *_Nonnull month,
                          const struct note_pane_month_view *_Nonnull view);
[[nodiscard]] bool note_pane_month_active(const struct note_pane_month *_Nonnull month);
void note_pane_month_cancel(struct note_pane_month *_Nonnull month);

#endif
