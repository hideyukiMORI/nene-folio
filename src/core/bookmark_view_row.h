/* ブックマークの一覧の面の 1 行（#1425 / ADR 0132 の決定 17）。heading はノートの見出しの行で、
 * 選べない。index は bookmark_list の中の番号（見出しの行では、その組の先頭の件）。全メンバーが
 * 独立に読める値（C-003 の例外）。 */
#ifndef NENEFOLIO_BOOKMARK_VIEW_ROW_H
#define NENEFOLIO_BOOKMARK_VIEW_ROW_H

#include <stddef.h>

struct bookmark_view_row
{
    bool heading;
    size_t index;
};

#endif
