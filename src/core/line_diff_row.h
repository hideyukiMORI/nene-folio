#ifndef NENEFOLIO_LINE_DIFF_ROW_H
#define NENEFOLIO_LINE_DIFF_ROW_H

#include "line_diff_kind.h"

#include <stddef.h>

/* 違いの 1 行。offset と length は、ONLY_NEW なら新しい側、ほかは古い側の本文の中のバイト位置
 * （改行は含まない）。全メンバーが独立に読める値（C-003 の例外）。 */
struct line_diff_row
{
    enum line_diff_kind kind;
    size_t offset;
    size_t length;
};

#endif
