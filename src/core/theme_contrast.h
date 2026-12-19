/* 線の色を全テーマで隣接色 3:1 以上に保つ正典の1本（ADR0060の決定3・WCAG 2.1 1.4.11）。
 * 役割の既定トークンが足りないテーマでは、決まった順の別の文字系トークンへ機械的に切り替える。 */
#ifndef NENEFOLIO_THEME_CONTRAST_H
#define NENEFOLIO_THEME_CONTRAST_H

#include "rgb_color.h"
#include "theme_diff.h"
#include "theme_line.h"
#include "theme_primary_hover.h"
#include "theme_unsaved.h"

struct theme_palette;

/* WCAG 2.1 の相対輝度によるコントラスト比（1〜21）。引数の順は問わない。
 * 線の選択と theme_tests の 4.5:1 / 3:1 の検査が同じ式を使うよう、core の唯一の定義として公開する。
 */
[[nodiscard]] double theme_contrast_ratio(struct rgb_color first, struct rgb_color second);

/* 役割の線の色。既定トークン、次に current / category / editor / selected / note / header
 * の文字色の順で、 役割の地すべてに 3:1
 * 以上の最初の色を返す。どれも届かなければ最も比の高い色を返す。 */
[[nodiscard]] struct rgb_color theme_contrast_line(const struct theme_palette *_Nonnull palette,
                                                   enum theme_line line);

/* 未保存の合図の色。塗りの候補は chip_background（字 chip_text）→ selected_background（字
 * selected_text）の順で、window と pane の両方に 3:1 以上の最初の塗り。どちらも届かなければ
 * 塗らず、THEME_LINE_UNSAVED の線の色で枠と字と丸を描く。 */
[[nodiscard]] struct theme_unsaved
theme_contrast_unsaved(const struct theme_palette *_Nonnull palette);

/* B主操作のhover面と文字。通常は静止色から4.5:1を保つ色対を導き、
 * 高コントラストではOSのhighlight/button対を保つ。外周は既存unsaved.fillで描く（#496）。 */
[[nodiscard]] struct theme_primary_hover
theme_contrast_primary_hover(const struct theme_palette *_Nonnull palette);

/* 見比べの行の色。地は dialog_surface に緑・赤を混ぜ、current_text が 4.5:1 を保てるものを選ぶ
 * （明るい緑・赤を 20% → 14% → 8%、次に暗い緑・赤を 40% →
 * 28%）。どれも保てなければ面の色のまま。記号は明るい色と暗い色のうち、
 * 地との比が大きいほう。高コントラストでは地を塗らず、記号は current_text（#1413）。 */
[[nodiscard]] struct theme_diff theme_contrast_diff(const struct theme_palette *_Nonnull palette);

/* 危ない操作（「タグの全体管理」の「削除…」）の字と枠の色（#1493）。dialog_surface に 4.5:1 以上の
 * 赤を、暗い赤 → 明るい赤の順に選ぶ。どちらも届かなければ current_text。高コントラストでは
 * current_text（色で示さず、文言と確認で示す）。 */
[[nodiscard]] struct rgb_color theme_contrast_danger(const struct theme_palette *_Nonnull palette);

#endif
