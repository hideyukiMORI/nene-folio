/* ブックマークの一覧の面に出す並び（#1425 / ADR 0132 の決定 17・18）。一覧（足した順）から、
 * 絞り込みに合う件だけを、ノートごとにまとめて作る。ノートの順は、そのノートの件が一覧に初めて
 * 出た順。ノートの中は行番号の小さい順。各ノートの頭に見出しの行が 1 つ入る。
 * 絞り込みは、行の字・ノートの名前・カテゴリの名前のどれかに query を含む件（ASCII の大小は無視。
 * 空の query は全部）。作ったら変えない。元の一覧より長く生かさない。OS・時計に触れない。 */
#ifndef NENEFOLIO_BOOKMARK_VIEW_H
#define NENEFOLIO_BOOKMARK_VIEW_H

#include "bookmark_list.h"
#include "bookmark_view_row.h"

struct bookmark_view;

[[nodiscard]] enum bookmark_list_outcome
bookmark_view_create(const struct bookmark_list *_Nonnull list, const char *_Nonnull query,
                     struct bookmark_view *_Nullable *_Nonnull out);
/* 行の数（見出しの行を含む）。 */
[[nodiscard]] size_t bookmark_view_count(const struct bookmark_view *_Nonnull view);
/* 絞り込みに合った件の数（見出しの行を含まない）。 */
[[nodiscard]] size_t bookmark_view_entries(const struct bookmark_view *_Nonnull view);
/* row 行目。範囲の外は false で out に触れない。 */
[[nodiscard]] bool bookmark_view_at(const struct bookmark_view *_Nonnull view, size_t row,
                                    struct bookmark_view_row *_Nonnull out);
/* 一覧の index 番目の件が出ている行。出ていなければ false で row に触れない。 */
[[nodiscard]] bool bookmark_view_row_of(const struct bookmark_view *_Nonnull view, size_t index,
                                        size_t *_Nonnull row);
void bookmark_view_destroy(struct bookmark_view *_Nullable view);

#endif
