/* #1414 / ADR 0129: 本文のキャレットの動き（尾を引く四角形）と、打ったときの粒。
 * 形と時間の式は中核の caret_glide・caret_sparks。ここは、RichEdit のキャレットの位置を読み、
 * 本文の窓の上に重ねる透ける子窓へ描くだけで、本文・選択・送りには触れない。 */
#ifndef NENEFOLIO_NOTE_PANE_CARET_H
#define NENEFOLIO_NOTE_PANE_CARET_H

#include "caret_effects.h"
#include "note_pane_outcome.h"

#include <windows.h>

struct note_pane_caret;
struct theme_palette;

[[nodiscard]] enum note_pane_outcome
note_pane_caret_create(HWND _Nonnull window, struct note_pane_caret *_Nullable *_Nonnull out);
void note_pane_caret_destroy(struct note_pane_caret *_Nullable caret);
void note_pane_caret_palette(struct note_pane_caret *_Nonnull caret,
                             const struct theme_palette *_Nonnull theme);
/* 実際に見せる形（設定と OS の「アニメーション効果」の積。application が解いたもの）。 */
void note_pane_caret_effects(struct note_pane_caret *_Nonnull caret, struct caret_effects effects);
/* 次のキャレットの位置は、動かさずに置く（中身の入れ替え・表示の切り替えの後）。 */
void note_pane_caret_reset(struct note_pane_caret *_Nonnull caret);
/* 本文の窓がメッセージを処理した後に呼ぶ。キャレットが動いていれば動きを始め、文字が打たれて
 * いれば粒を出す。composing は IME の変換中。 */
void note_pane_caret_after(struct note_pane_caret *_Nonnull caret, UINT message, WPARAM wparam,
                           bool composing);

#endif
