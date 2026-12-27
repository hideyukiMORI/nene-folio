/* 閲覧の「下線を見せない押せる部分」（#1539・ADR0137）。RichEdit は friendly name のリンクへ
 * 書式に関わらず自前の下線を引き、書式（\ul0・下線の型・TOM）では消せない。だからリンクの道は
 * そのままに（鍵・読み上げ・クリックは下のリンクが担う）、下線の帯だけを地の色にする。
 * 区間は note_pane_links の派生した文字位置から引き、位置は持たない。帯の位置と太さは、その
 * 区間に実際に使われている書体の計量（下線の位置・太さ）から決め、その行の下端で切る。
 * 選択の中の区間と高コントラストの配色では触らない（RichEdit の描いたまま）。 */
#ifndef NENEFOLIO_NOTE_PANE_QUIET_LINK_H
#define NENEFOLIO_NOTE_PANE_QUIET_LINK_H

#include "note_pane_outcome.h"
#include <windows.h>

#include <richedit.h>
#include <tom.h>

struct note_pane_quiet_link;
struct note_pane_links;
struct theme_palette;

[[nodiscard]] enum note_pane_outcome
note_pane_quiet_link_create(HWND _Nonnull window,
                            struct note_pane_quiet_link *_Nullable *_Nonnull out);
void note_pane_quiet_link_destroy(struct note_pane_quiet_link *_Nullable quiet);
/* 本文の地の色。帯をこの色へ戻す。 */
void note_pane_quiet_link_ground(struct note_pane_quiet_link *_Nonnull quiet, COLORREF ground);
/* 高コントラストでは働かない（RichEdit の描いたまま。コピーの札と同じ・ADR0098）。 */
void note_pane_quiet_link_palette(struct note_pane_quiet_link *_Nonnull quiet,
                                  const struct theme_palette *_Nonnull theme);
/* 文書の投入後に区間の派生値を借りる。links が無ければ（編集）何もしない。links は次の attach
 * まで生きていること。 */
void note_pane_quiet_link_attach(struct note_pane_quiet_link *_Nonnull quiet,
                                 const struct note_pane_links *_Nullable links);
/* 見えている区間の下線の帯を地の色にする。device が nullptr なら窓の DC へ直接描き、帯を更新領域
 * から外す。だから WM_PAINT では RichEdit より前に呼ぶ（#1549）。device があれば、RichEdit が
 * その DC へ描いた後に呼ぶ。 */
void note_pane_quiet_link_paint(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nullable device);
/* RichEdit が処理した後の入力。RichEdit が WM_PAINT を経ずに描き得るものなら描き直す。 */
void note_pane_quiet_link_input(struct note_pane_quiet_link *_Nonnull quiet, UINT message,
                                WPARAM wparam);

#endif
