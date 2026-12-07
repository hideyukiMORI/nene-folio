/* 閲覧の本文の、Vim 風の移動の鍵を解く（#1409 / ADR 0126）。 */
#ifndef NENEFOLIO_VIEW_MOTION_H
#define NENEFOLIO_VIEW_MOTION_H

#include "view_motion_keys.h"
#include "view_motion_kind.h"

/* 前に付けられる数の上限。越えるぶんは上限で止める。 */
constexpr unsigned view_motion_count_limit = 9999;

/* WM_CHAR の 1 文字を足す。移動が決まれば、その種類を返して *count に回数（数を付けていなければ
 * 1）を書き、並びを空に戻す。数や 1 打目なら CONSUMED。移動の鍵でなければ並びを空に戻して NONE
 * （数だけ打ってあった場合も、その数は捨てる）。2 打目が合わないときは並びを空に戻して CONSUMED
 * （`zi` の i で編集に入らないように、2 打目も食べる）。 */
[[nodiscard]] enum view_motion_kind view_motion_feed(struct view_motion_keys *_Nonnull keys,
                                                     unsigned character, unsigned *_Nonnull count);
/* 並びを空に戻す（鍵が本文を離れた・文字にならないキーが押された）。 */
void view_motion_reset(struct view_motion_keys *_Nonnull keys);

#endif
