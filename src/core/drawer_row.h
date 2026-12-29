/* ドロワーの 1 行の表示値。UI はこれを写すだけで判断しない（ARC-011）。
 * 座標は画素で、ドロワーの左上を原点とする。text は drawer_layout が所有し、layout と同じ寿命。 */
#ifndef NENEFOLIO_DRAWER_ROW_H
#define NENEFOLIO_DRAWER_ROW_H

#include "drawer_row_kind.h"
#include "rgb_color.h"

#include <stddef.h>

struct drawer_row
{
    enum drawer_row_kind kind;
    int top;    /* 行の上端の y 座標 */
    int height; /* 行の高さ */
    int indent; /* 文字（カテゴリ行は番号）の左端の x 座標 */
    const char *_Nonnull text;
    struct rgb_color color; /* 行が属するカテゴリの色 */
    size_t category;        /* 行が属するカテゴリの番号（台帳の順） */
    size_t note;            /* ノート行のときの索引台帳の番号。カテゴリ行では 0 */
    size_t ordinal;         /* カテゴリの 1 始まりの番号（表示用） */
    bool expanded;          /* カテゴリ行が展開しているか。ノート行では true */
    bool selected;          /* 選択中のノートの行か（面を敷く） */
    bool cursor;            /* 索引のカーソルの行か（角の印を置く・ADR 0015 の決定 8） */
    bool favorite;          /* ★の付いたノートの行か。カテゴリ行では false（落とし先の段に要る） */
    /* #1545: 「アーカイブにも n 件」の行では当たりの数、ほかの行では 0。その行の expanded は
     * 下にアーカイブのノートを並べているか。 */
    size_t archives;
    bool archived; /* その行の下に並べたアーカイブのノートの行か（箱の印を付ける） */
    /* #1584: 並べたアーカイブの行では、text のうち元のノートの名前のバイト数（付ける語とその前の
     * 空白を除く。語で終わらない名前では全体）と、そのカテゴリの名前。ほかの行では 0 と nullptr。
     * place は layout と同じ寿命。 */
    size_t origin_bytes;
    const char *_Nullable place;
};

#endif
