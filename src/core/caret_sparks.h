/* #1414 / ADR 0129: 打ったときの粒の純関数。NeNeNib の CaretSparks（NeNeNib の ADR 0192 の追補）と
 * 同じ式: 1 打鍵 7 個・寿命 420 ms・真上から ±1.1 rad の扇・重力あり。向き・速さ・大きさ・色は、
 * 打鍵の通し番号と粒の番号の整数のハッシュ（lowbias32）で決まる。乱数・時計・OS に触れない。 */
#ifndef NENEFOLIO_CARET_SPARKS_H
#define NENEFOLIO_CARET_SPARKS_H

#include "caret_spark.h"
#include <stddef.h>
#include <stdint.h>

constexpr size_t caret_spark_count = 7;
constexpr unsigned caret_spark_life = 420;
/* 生きている束（打鍵）の上限。越えたら古い束から捨てる。 */
constexpr size_t caret_spark_bursts = 8;

/* 通し番号 serial の打鍵の index 番目の粒の、生まれて age ミリ秒の姿。寿命を過ぎていれば false。 */
[[nodiscard]] bool caret_sparks_at(uint32_t serial, size_t index, unsigned age,
                                   struct caret_spark *_Nonnull out);

#endif
