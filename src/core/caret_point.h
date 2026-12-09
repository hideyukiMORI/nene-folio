#ifndef NENEFOLIO_CARET_POINT_H
#define NENEFOLIO_CARET_POINT_H

/* 本文の欄の中の 1 点（画素。小数あり）。x と y は独立に妥当なので完全型で公開する（C-003
 * の例外）。 */
struct caret_point
{
    float x;
    float y;
};

#endif
