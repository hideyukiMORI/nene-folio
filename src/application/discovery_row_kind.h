/* 「ノートを探す」の一覧の 1 行の種類（#1545 / ADR 0137 の決定 11）。閉じた集合（C-002）。
 * 並びは、当たったノート → 「アーカイブにも n 件」の行（当たったアーカイブがあるときだけ） →
 * その行を開いているあいだの、当たったアーカイブのノート。 */
#ifndef NENEFOLIO_DISCOVERY_ROW_KIND_H
#define NENEFOLIO_DISCOVERY_ROW_KIND_H

enum discovery_row_kind : unsigned char
{
    DISCOVERY_ROW_NOTE,
    DISCOVERY_ROW_ARCHIVES,     /* 開く・閉じる行。ノートではなく、下見も無い */
    DISCOVERY_ROW_ARCHIVED_NOTE /* その下に並ぶアーカイブのノート */
};

#endif
