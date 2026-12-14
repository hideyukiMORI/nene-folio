/* #1414 / ADR 0129: キャレットの動き（尾を引く四角形）の純関数。NeNeNib の CaretGlide（NeNeNib の
 * ADR 0192）と同じ式: 四隅のうち、進む向きに近い隅ほど早く着く（係数 0.45 / 0.6 / 0.85 / 1.0 ×
 * 時間、ease-out の 3 乗）。時計・OS に触れない（ARC-007）。時間はミリ秒。 */
#ifndef NENEFOLIO_CARET_GLIDE_H
#define NENEFOLIO_CARET_GLIDE_H

#include "caret_glide_track.h"

constexpr unsigned caret_glide_time_default = 120;
constexpr unsigned caret_glide_time_minimum = 40;
constexpr unsigned caret_glide_time_maximum = 300;
constexpr unsigned caret_glide_time_step = 20;

[[nodiscard]] struct caret_quad caret_glide_rect(float left, float top, float right, float bottom);
[[nodiscard]] bool caret_glide_same(const struct caret_quad *_Nonnull left,
                                    const struct caret_quad *_Nonnull right);
/* 時間を範囲の中へ寄せる。 */
[[nodiscard]] unsigned caret_glide_time_clamped(unsigned milliseconds);
/* 時間を 1 段（20 ms）送る。段の上にない値は、送る向きの手前の段へ寄せてから送る。 */
[[nodiscard]] unsigned caret_glide_time_stepped(unsigned milliseconds, bool forward);
/* from から to へ、elapsed / duration だけ進んだ四隅。duration が 0 なら to。 */
[[nodiscard]] struct caret_quad caret_glide_quad(const struct caret_quad *_Nonnull from,
                                                 const struct caret_quad *_Nonnull to,
                                                 unsigned elapsed, unsigned duration);
/* 行き先を置く。前と違えば、いま描いている四隅から動きを始め直して true（経過は 0 から数え直す）。
 * 初めての行き先と jump（動かさずに置く）では、その場に置いて false。 */
[[nodiscard]] bool caret_glide_aim(struct caret_glide_track *_Nonnull track,
                                   const struct caret_quad *_Nonnull target, bool jump);
/* 動きを elapsed まで進める。まだ動いていれば true。 */
[[nodiscard]] bool caret_glide_advance(struct caret_glide_track *_Nonnull track, unsigned elapsed,
                                       unsigned duration);

#endif
