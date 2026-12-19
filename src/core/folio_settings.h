/* data/settings.json の設定（ADR 0025・ADR 0031 の決定 1）。
 * 効果を実装したキーだけがスキーマに入る。
 * 版 10 の形（キーの順序も固定。違えば MALFORMED で既定値には落ちない・ARC-009）:
 *   {"version": 10, "number": false, "theme": "system", "language": "ja", "minimap": true,
 *    "note_order": "favorites_first", "motion": true, "note_header": true,
 *    "caret_motion": false, "caret_motion_time": 120, "caret_sparks": false, "outline": false}
 * 版 1 の形 {"version": 1, "number": <bool>} と版 2 の形
 * {"version": 2, "number": <bool>, "theme": "…"} と版 3
 * の3語テーマも読めて、足りないキーに既定値を埋める（移行）。
 * キーを足すときは必ず版を上げ、旧版からの移行は core の純関数で行う（決定 2）。
 * 版4は127固定テーマを受ける。版1〜4のminimapはtrue、版1〜5のnote_orderはfavorites_first、版1〜6のmotionはtrue、
 * 版1〜7のnote_headerはtrue（#1264）。版1〜8のキャレットの 3 つは、動き false・時間 120・粒 false
 * （#1414。時間は 40〜300 の整数で、外の値は MALFORMED）。版1〜9のoutline（見出しの欄）は false
 * （#1512）。起動だけでは書き換えず、次の設定変更で版10へ移る。
 */
#ifndef NENEFOLIO_FOLIO_SETTINGS_H
#define NENEFOLIO_FOLIO_SETTINGS_H

#include "caret_effects.h"
#include "folio_language.h"
#include "folio_settings_outcome.h"
#include "folio_theme_choice.h"
#include "note_order.h"

#include <stddef.h>

struct folio_settings;
struct json_writer;

/* ファイルが無いときに使う既定値（number = false・theme = system・language = ja・minimap = true）。
 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_default(struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] enum folio_settings_outcome
folio_settings_parse(const char *_Nonnull text, size_t length,
                     struct folio_settings *_Nullable *_Nonnull out);
/* number だけが違う新しい設定を作る（ARC-005）。同じ値でも複製を返す。
 * 「書く意味があるか」は application が決める（ARC-011 / 決定 5）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_number(const struct folio_settings *_Nonnull settings, bool number,
                           struct folio_settings *_Nullable *_Nonnull out);
/* minimapだけが違う新しい設定。保存採用はapplication（ADR0084）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_minimap(const struct folio_settings *_Nonnull settings, bool minimap,
                            struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] bool folio_settings_minimap(const struct folio_settings *_Nonnull settings);
/* 保存選択。OSの観測との積はapplicationだけが解決する（ADR0096）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_motion(const struct folio_settings *_Nonnull settings, bool motion,
                           struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] bool folio_settings_motion(const struct folio_settings *_Nonnull settings);
/* ノートの上部（題・タグ・道具の行）を表示するか。畳むのは主窓、保存採用はapplication（#1264）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_note_header(const struct folio_settings *_Nonnull settings, bool note_header,
                                struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] bool folio_settings_note_header(const struct folio_settings *_Nonnull settings);
/* 「見出し」の欄を開くか。欄を出すのは主窓、保存採用はapplication（#1512 / ADR 0114）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_outline(const struct folio_settings *_Nonnull settings, bool outline,
                            struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] bool folio_settings_outline(const struct folio_settings *_Nonnull settings);
/* キャレットの見せ方の 3 つ（動き・時間・粒）だけが違う新しい設定。時間は範囲の中へ寄せる。
 * OS の「アニメーション効果」との積は application が解く（#1414 / ADR 0129）。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_caret(const struct folio_settings *_Nonnull settings,
                          struct caret_effects caret,
                          struct folio_settings *_Nullable *_Nonnull out);
[[nodiscard]] struct caret_effects
folio_settings_caret(const struct folio_settings *_Nonnull settings);
/* theme だけが違う新しい設定を作る（ADR 0031 の決定 1）。with_number と同じ流儀。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_theme(const struct folio_settings *_Nonnull settings,
                          enum folio_theme_choice theme,
                          struct folio_settings *_Nullable *_Nonnull out);
/* language だけが違う新しい設定を作る（ADR 0032 の決定 1）。with_theme と同じ流儀。 */
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_language(const struct folio_settings *_Nonnull settings,
                             enum folio_language language,
                             struct folio_settings *_Nullable *_Nonnull out);
/* writer へ現行版（版 10）の文書を 1 つ書く。完了の判定は json_writer_finish で行う。 */
void folio_settings_write(const struct folio_settings *_Nonnull settings,
                          struct json_writer *_Nonnull writer);
/* 編集中の本文の左に原文の行番号を出すか（FR-021 / ADR 0026）。 */
[[nodiscard]] bool folio_settings_number(const struct folio_settings *_Nonnull settings);
/* 利用者が選んだテーマ（ADR 0031 の決定 1）。描画に使う値は folio_theme_choice_resolve が決める。
 */
[[nodiscard]] enum folio_theme_choice
folio_settings_theme(const struct folio_settings *_Nonnull settings);
/* 利用者が選んだ表示言語（ADR 0032 の決定 1）。UI へ渡すのは application である。 */
[[nodiscard]] enum folio_language
folio_settings_language(const struct folio_settings *_Nonnull settings);
[[nodiscard]] enum note_order
folio_settings_note_order(const struct folio_settings *_Nonnull settings);
[[nodiscard]] enum folio_settings_outcome
folio_settings_with_note_order(const struct folio_settings *_Nonnull settings,
                               enum note_order order,
                               struct folio_settings *_Nullable *_Nonnull out);
void folio_settings_destroy(struct folio_settings *_Nullable settings);

#endif
