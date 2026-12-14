#ifndef NENEFOLIO_CARET_GLIDE_TRACK_H
#define NENEFOLIO_CARET_GLIDE_TRACK_H

#include "caret_quad.h"

/* キャレットの動きの覚え（#1414 / ADR 0129）。from から target へ向かう途中の四隅が shown。
 * 各メンバーは独立に読める値で、進めるのは caret_glide の関数だけ（C-003 の例外）。 */
struct caret_glide_track
{
    struct caret_quad from;
    struct caret_quad target;
    struct caret_quad shown;
    bool placed; /* target を 1 度でも受け取った */
    bool moving; /* shown がまだ target に着いていない */
};

#endif
