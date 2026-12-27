/* ドロワーの配置が読む索引（ADR 0024 の決定 3）。台帳の列と、いま効いている絞り込みを 1
 * つに束ねる。 filter
 * が無ければ台帳のとおりに、あれば「見えるノートを持つカテゴリだけを展開して」並べる。 配置の関数は
 * 1 本だけで、絞り込みの有無で経路を分けない（ARC-001 / C-012 の 4 引数）。
 * 全メンバーが独立に妥当なので完全型で公開する（drawer_metrics と同じ理由・C-003 の例外）。 */
#ifndef NENEFOLIO_DRAWER_SOURCE_H
#define NENEFOLIO_DRAWER_SOURCE_H

#include "drawer_archives.h"
#include "note_order.h"
#include "note_ref.h"
#include "note_scope.h"

struct archive_names;
struct category_ledger;
struct index_filter;
struct note_ledger;

struct drawer_source
{
    const struct category_ledger *_Nonnull categories;
    /* categories と同じ数・同じ順の索引台帳。名前は配置へ複製され、台帳より長く生きてよい。 */
    const struct note_ledger *_Nonnull const *_Nonnull notes;
    enum note_order order;
    enum note_scope scope;
    const struct index_filter *_Nullable filter; /* 絞り込み。無ければ全部が見える */
    /* #1543 / ADR0137 の決定 9: いつも並べないノートの名前。隠すのは shown_note の 1 か所だけで、
     * 台帳の位置・順・★は変えない。 */
    const struct archive_names *_Nullable archives;
    /* #1545 / ADR0137 の決定 11: 絞り込みに当たったアーカイブを末尾にどう出すか。filter が
     * 無ければ読まれない。カテゴリの下の行は、どの値でもアーカイブを並べない。 */
    enum drawer_archives section;
};

[[nodiscard]] bool drawer_source_filtered(const struct drawer_source *_Nonnull source);
[[nodiscard]] bool drawer_source_shown_note(const struct drawer_source *_Nonnull source,
                                            struct note_ref ref);
[[nodiscard]] bool drawer_source_shown_category(const struct drawer_source *_Nonnull source,
                                                size_t category);
[[nodiscard]] bool drawer_source_expanded(const struct drawer_source *_Nonnull source,
                                          size_t category);
/* 絞り込みに当たったアーカイブのノートか（表示の範囲も通る）。section が HIDDEN なら、どの
 * ノートも偽。行になるのは LISTED のときだけ（drawer_source_listed_archive）。 */
[[nodiscard]] bool drawer_source_archive_hit(const struct drawer_source *_Nonnull source,
                                             struct note_ref ref);
/* 当たったアーカイブの数。1 つ以上あれば、末尾に「アーカイブにも n 件」の行が出る。 */
[[nodiscard]] size_t drawer_source_archive_hits(const struct drawer_source *_Nonnull source);
/* 末尾の行の下に並ぶアーカイブのノートか。 */
[[nodiscard]] bool drawer_source_listed_archive(const struct drawer_source *_Nonnull source,
                                                struct note_ref ref);
#endif
