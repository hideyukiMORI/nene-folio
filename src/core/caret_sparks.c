#include "caret_sparks.h"

constexpr size_t fan_count = 9;
/* 扇の 9 本の向き（真上から −1.1 … +1.1 rad の単位ベクトル。y は下が正なので上向きは負）。
 * 三角関数を使わず、表の線形補間で引く。 */
static const float fan_x[fan_count] = {-0.8912F, -0.7346F, -0.5227F, -0.2715F, 0.0F,
                                       0.2715F,  0.5227F,  0.7346F,  0.8912F};
static const float fan_y[fan_count] = {-0.4536F, -0.6785F, -0.8525F, -0.9624F, -1.0F,
                                       -0.9624F, -0.8525F, -0.6785F, -0.4536F};
constexpr float slowest = 40.0F;
constexpr float speed_span = 90.0F;
constexpr float gravity = 260.0F;
constexpr float smallest = 2.0F;
constexpr float size_span = 2.5F;
/* ハッシュの 10 ビットずつを 0〜1 の割合に読む。 */
constexpr uint32_t field_mask = 0x3FFU;
constexpr unsigned speed_shift = 10;
constexpr unsigned size_shift = 20;
/* 上の 4 ビットが 6 未満（16 のうち 6）なら 2 つ目の色。 */
constexpr unsigned tint_shift = 28;
constexpr uint32_t tinted_below = 6;

/* 32 ビットの整数の混ぜ（lowbias32・決定的）。 */
static uint32_t mixed(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352DU;
    value ^= value >> 15;
    value *= 0x846CA68BU;
    value ^= value >> 16;
    return value;
}

static float share_of(uint32_t hash, unsigned shift)
{
    return (float)((hash >> shift) & field_mask) / 1023.0F;
}

bool caret_sparks_at(uint32_t serial, size_t index, unsigned age, struct caret_spark *_Nonnull out)
{
    if (age >= caret_spark_life)
        return false;
    uint32_t hash = mixed((serial * 0x9E3779B9U) ^ (((uint32_t)index + 1U) * 0x85EBCA6BU));
    float place = share_of(hash, 0) * (float)(fan_count - 1);
    size_t lower = (size_t)place;
    lower = lower > fan_count - 2 ? fan_count - 2 : lower;
    float rest = place - (float)lower;
    float toward_x = fan_x[lower] + (fan_x[lower + 1] - fan_x[lower]) * rest;
    float toward_y = fan_y[lower] + (fan_y[lower + 1] - fan_y[lower]) * rest;
    float speed = slowest + speed_span * share_of(hash, speed_shift);
    float seconds = (float)age / 1000.0F;
    out->dx = toward_x * speed * seconds;
    out->dy = toward_y * speed * seconds + gravity * seconds * seconds;
    out->size = smallest + size_span * share_of(hash, size_shift);
    out->alpha = 1.0F - (float)age / (float)caret_spark_life;
    out->tinted = (hash >> tint_shift) < tinted_below;
    return true;
}
