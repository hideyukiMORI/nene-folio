#ifndef NENEFOLIO_CARET_QUAD_H
#define NENEFOLIO_CARET_QUAD_H

#include "caret_point.h"

constexpr unsigned caret_quad_corners = 4;

/* キャレットの四隅（左上・右上・右下・左下の順）。どの 4 点も妥当なので完全型で公開する（C-003 の
 * 例外）。 */
struct caret_quad
{
    struct caret_point corners[caret_quad_corners];
};

#endif
