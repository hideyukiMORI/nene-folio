/* 検索に当たったアーカイブのノートを、左の欄の末尾にどう出すか（#1545 / ADR 0137 の決定 11）。
 * 閉じた集合（C-002）。語で探していないあいだは HIDDEN で、行も数も出ない。 */
#ifndef NENEFOLIO_DRAWER_ARCHIVES_H
#define NENEFOLIO_DRAWER_ARCHIVES_H

enum drawer_archives : unsigned char
{
    DRAWER_ARCHIVES_HIDDEN,  /* 語で探していない: アーカイブはどこにも出ない */
    DRAWER_ARCHIVES_OFFERED, /* 当たりがあれば、末尾に「アーカイブにも n 件」の行だけを出す */
    DRAWER_ARCHIVES_LISTED   /* その行の下に、当たったアーカイブのノートを並べる */
};

#endif
