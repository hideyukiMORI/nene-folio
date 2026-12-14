/* 打ちかけの鍵の並び: 前に付けた数と、2 打の鍵の 1 打目（#1409 / ADR 0126）。
 * どのメンバーもどの値でも妥当で、{0} が「何も打っていない」なので完全型で公開する
 * （drop_target と同じ理由・C-003 の例外）。持ち主は主窓。 */
#ifndef NENEFOLIO_VIEW_MOTION_KEYS_H
#define NENEFOLIO_VIEW_MOTION_KEYS_H

#include "view_motion_prefix.h"

struct view_motion_keys
{
    unsigned count; /* 前に付けた数。0 は「付けていない」 */
    enum view_motion_prefix prefix;
};

#endif
