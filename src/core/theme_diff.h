/* 見比べの行の派生色（#1413 / ADR 0131）。固定の theme token ではなく、面の色から導く。
 * added は「その版にあって今は無い行」、removed は「今にあってその版には無い行」。fill は行の地、
 * mark は行の頭の記号の色。本文の字の色は変えない。各 RGB は独立に妥当な値（C-003 の例外）。 */
#ifndef NENEFOLIO_THEME_DIFF_H
#define NENEFOLIO_THEME_DIFF_H

#include "rgb_color.h"

struct theme_diff
{
    struct rgb_color added_fill;
    struct rgb_color added_mark;
    struct rgb_color removed_fill;
    struct rgb_color removed_mark;
};

#endif
