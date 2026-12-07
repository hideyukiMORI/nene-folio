/* #1411 / ADR 0128: 閲覧の本文で、見えている所へ札で跳ぶ。1 段目は見えている行の頭、2 段目は選んだ
 * 行の語の頭に札を出す。札は、本文の窓の上に重ねる透ける子窓に描く（設定の面の背景と同じ、重ねる
 * 子窓。RichEdit は自分の都合で本文を描き直すので、同じ窓へ重ねて描くと札が消える）。札の字の
 * 割り当ては core の jump_label。ここが持つのは、出ている
 * あいだの行き先の文字位置と、打った字だけ。本文・選択・Undo には触れない（キャレットを置くのは
 * 呼び出し側）。 */
#ifndef NENEFOLIO_NOTE_PANE_JUMP_H
#define NENEFOLIO_NOTE_PANE_JUMP_H

#include "note_pane_jump_step.h"
#include "note_pane_outcome.h"
#include <windows.h>

#include <richedit.h>
#include <tom.h>

struct note_pane_jump;
struct theme_palette;

[[nodiscard]] enum note_pane_outcome
note_pane_jump_create(HWND _Nonnull window, struct note_pane_jump *_Nullable *_Nonnull out);
void note_pane_jump_destroy(struct note_pane_jump *_Nullable jump);
/* 札は chip の配色、暗くする色は本文の地。高コントラストでは OS の選択の色を使い、暗くしない。 */
void note_pane_jump_palette(struct note_pane_jump *_Nonnull jump,
                            const struct theme_palette *_Nonnull theme);
void note_pane_jump_zoom(struct note_pane_jump *_Nonnull jump, int zoom_percent);
/* 文書の投入後に借りる。出ている札はやめる。document は次の attach まで生きていること。 */
void note_pane_jump_attach(struct note_pane_jump *_Nonnull jump, ITextDocument *_Nullable document);
/* 見えている行の頭に札を出す。行が無い・文書が無いときは false。 */
[[nodiscard]] bool note_pane_jump_begin(struct note_pane_jump *_Nonnull jump);
[[nodiscard]] bool note_pane_jump_active(const struct note_pane_jump *_Nonnull jump);
/* 1 字（小文字にして渡す）。ARRIVED のときだけ place へ行き先の文字位置を入れる。 */
[[nodiscard]] enum note_pane_jump_step note_pane_jump_key(struct note_pane_jump *_Nonnull jump,
                                                          char letter, LONG *_Nonnull place);
void note_pane_jump_cancel(struct note_pane_jump *_Nonnull jump);

#endif
