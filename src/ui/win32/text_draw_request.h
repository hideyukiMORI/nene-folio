/* 単行または折返しの描画要求。描画中だけ借りる値。 */
#ifndef NENEFOLIO_TEXT_DRAW_REQUEST_H
#define NENEFOLIO_TEXT_DRAW_REQUEST_H

#include <windows.h>

struct text_draw_request
{
    RECT bounds;
    UINT format;
    bool wrapped;
    bool centered; /* 折り返す道だけが見る。各行を中央に置く（#1339） */
    int *_Nullable maximum_line_height;
};

#endif
