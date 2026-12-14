/* #1413 / ADR 0131: 2 つの本文の、行ごとの違い。履歴の版と今の本文を見比べるのに使う。
 * 行は LF で区切り、行末の CR は行に含めない。先頭と末尾の同じ行を先に外し、残りを最長の共通の
 * 並び（LCS）で対応させる。残りが大きすぎるときは対応を取らない（TOO_DIFFERENT）。
 * 結果は入力のバイト位置だけを持つので、入力は結果より長く生きていること。OS・時計に触れない。 */
#ifndef NENEFOLIO_LINE_DIFF_H
#define NENEFOLIO_LINE_DIFF_H

#include "line_diff_outcome.h"
#include "line_diff_row.h"

struct line_diff;
struct line_diff_text;

/* 要約で、違う行の前後に残す同じ行の数。 */
constexpr size_t line_diff_context = 2;
/* 対応を取る表の升目（残りの古い行数 × 残りの新しい行数）の上限。 */
constexpr size_t line_diff_cell_limit = 1000000;

[[nodiscard]] enum line_diff_outcome line_diff_create(const struct line_diff_text *_Nonnull older,
                                                      const struct line_diff_text *_Nonnull newer,
                                                      struct line_diff *_Nullable *_Nonnull out);
/* 行の数（同じ行も含む）。古い側の順・新しい側の順を保つ。 */
[[nodiscard]] size_t line_diff_count(const struct line_diff *_Nonnull diff);
/* 違う行（ONLY_OLD と ONLY_NEW）の数。0 なら 2 つは行として同じ。 */
[[nodiscard]] size_t line_diff_changes(const struct line_diff *_Nonnull diff);
/* kind の行の数。GAP は要約の中の区切りの数。 */
[[nodiscard]] size_t line_diff_kind_count(const struct line_diff *_Nonnull diff,
                                          enum line_diff_kind kind);
/* 要約: 違う行と、その前後 line_diff_context 行だけを残し、省いた並びを GAP 1 行にしたもの。
 * 違いが無ければ 0 行。 */
[[nodiscard]] size_t line_diff_digest_count(const struct line_diff *_Nonnull diff);
[[nodiscard]] bool line_diff_digest_at(const struct line_diff *_Nonnull diff, size_t index,
                                       struct line_diff_row *_Nonnull out);
/* 見比べずに、本文 1 つの行を読む。行の区切り方は見比べと同じ。number は 0 始まり。行は SAME として
 * 返す。範囲の外は false で out に触れない。前から数えるので、行数に比例した時間が掛かる。 */
[[nodiscard]] size_t line_diff_text_lines(const struct line_diff_text *_Nonnull text);
[[nodiscard]] bool line_diff_text_line(const struct line_diff_text *_Nonnull text, size_t number,
                                       struct line_diff_row *_Nonnull out);
/* index 番目の行。範囲の外は false で out に触れない。 */
[[nodiscard]] bool line_diff_at(const struct line_diff *_Nonnull diff, size_t index,
                                struct line_diff_row *_Nonnull out);
void line_diff_destroy(struct line_diff *_Nullable diff);

#endif
