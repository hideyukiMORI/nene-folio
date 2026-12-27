/* 閉じる・設定・折畳・選択の印を、既存の DC へ GDI+ で塗る 1 本（ADR 0033 の決定 3 / 5）。
 * 形は 24 の viewBox の点の表で icon_paint.c が持ち、bounds へ等倍で写す。
 * 描画関数なので結果を返さない。GDI+ が失敗したら何も描かずに戻る（現行の draw_* と同じ）。 */
#ifndef NENEFOLIO_ICON_PAINT_H
#define NENEFOLIO_ICON_PAINT_H

#include "icon_paint_kind.h"
#include "icon_paint_outcome.h"

#include <windows.h>

/* 同期面と主窓がそれぞれ所有する描画寿命。成功したtokenをstopへ一回渡す。 */
[[nodiscard]] enum icon_paint_outcome icon_paint_start(ULONG_PTR *_Nonnull token);
void icon_paint_stop(ULONG_PTR token);

void icon_paint_fill(HDC _Nonnull device, RECT bounds, enum icon_paint_kind kind, COLORREF color);

/* #1545: アーカイブの箱の印（ICON_PAINT_ARCHIVE）を行の字の前に置くときの、升目の辺と字との間
 * （96 DPI の論理 px）。左の欄と「ノートを探す」が同じ値を使う。 */
constexpr int icon_paint_archive_size = 14;
constexpr int icon_paint_archive_gap = 8;

#endif
