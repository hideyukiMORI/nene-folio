/* ドロワーの行の種類。閉じた集合（C-002）。 */
#ifndef NENEFOLIO_DRAWER_ROW_KIND_H
#define NENEFOLIO_DRAWER_ROW_KIND_H

enum drawer_row_kind : unsigned char
{
    DRAWER_ROW_CATEGORY,
    DRAWER_ROW_NOTE,
    /* 検索の結果の末尾の「アーカイブにも n 件」の行（#1545 / ADR 0137 の決定 12）。押すと、
     * その下に当たったアーカイブのノートが並ぶ。語で探していて、当たりがあるときだけある。 */
    DRAWER_ROW_ARCHIVES
};

#endif
