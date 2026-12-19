/* たどった所の 1 件（#1447 / ADR 0134）。ノートと、その中の場所。category と note は名前（拡張子
 * なし）、line は原文（.md）の行番号（1 始まり）。文字列は借りもので、受け取った側が要るなら写す。
 * kind が予定の面（#1518）なら、名前は空で line は 0。書かなければノート（0 の値）。
 * 全メンバーが独立に読める値（C-003 の例外）。 */
#ifndef NENEFOLIO_VISIT_PLACE_H
#define NENEFOLIO_VISIT_PLACE_H

#include "visit_place_kind.h"
#include <stddef.h>

struct visit_place
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    size_t line;
    enum visit_place_kind kind;
};

#endif
