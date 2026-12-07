#ifndef NENEFOLIO_CARET_EFFECTS_H
#define NENEFOLIO_CARET_EFFECTS_H

/* キャレットの見せ方の設定（#1414 / ADR 0129）。3 つは独立に妥当な値なので完全型で公開する（C-003
 * の 例外）。time は caret_glide_time_minimum〜maximum のミリ秒。 */
struct caret_effects
{
    bool motion;       /* 動きを尾を引いて見せる */
    unsigned duration; /* 動きの時間（ミリ秒） */
    bool sparks;       /* 打ったときに粒を出す */
};

#endif
