#ifndef NENEFOLIO_TRACKED_ELLIPSIS_H
#define NENEFOLIO_TRACKED_ELLIPSIS_H

#include <uchar.h>
#include <windows.h>

/* 字間（SetTextCharacterExtra）の付いた 1 行を、width に入る分と "..." に詰める（#1335）。
 * DrawTextW の DT_END_ELLIPSIS は字間を数えずに切る位置を決め、はみ出した分が省略記号ごと
 * 切り取られるので、呼び出し側はこれで詰めてから DT_END_ELLIPSIS を外して描く。
 * units の count 単位の中だけを書き換える。返すのは描く単位数（入るなら count のまま）。 */
[[nodiscard]] int tracked_ellipsis_fit(HDC _Nonnull device, char16_t *_Nonnull units, int count,
                                       int width);

#endif
