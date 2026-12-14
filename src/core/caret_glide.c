#include "caret_glide.h"

static const float corner_factors[caret_quad_corners] = {0.45F, 0.6F, 0.85F, 1.0F};

static struct caret_point center_of(const struct caret_quad *_Nonnull quad)
{
    return (struct caret_point){(quad->corners[0].x + quad->corners[2].x) / 2.0F,
                                (quad->corners[0].y + quad->corners[2].y) / 2.0F};
}

/* ease-out の 3 乗。progress は 0〜1。 */
static float eased(float progress)
{
    float rest = 1.0F - progress;
    return 1.0F - rest * rest * rest;
}

/* 順位は「自分より進む向きへ遠い隅の数（同じなら前の隅を先）」。 */
static unsigned rank_of(const float reach[_Nonnull static caret_quad_corners], unsigned index)
{
    unsigned rank = 0;
    for (unsigned other = 0; other < caret_quad_corners; ++other)
    {
        if (reach[other] > reach[index] || (reach[other] == reach[index] && other < index))
            rank += 1;
    }
    return rank;
}

struct caret_quad caret_glide_rect(float left, float top, float right, float bottom)
{
    return (struct caret_quad){{{left, top}, {right, top}, {right, bottom}, {left, bottom}}};
}

bool caret_glide_same(const struct caret_quad *_Nonnull left,
                      const struct caret_quad *_Nonnull right)
{
    for (unsigned index = 0; index < caret_quad_corners; ++index)
    {
        if (left->corners[index].x != right->corners[index].x ||
            left->corners[index].y != right->corners[index].y)
            return false;
    }
    return true;
}

unsigned caret_glide_time_clamped(unsigned milliseconds)
{
    if (milliseconds < caret_glide_time_minimum)
        return caret_glide_time_minimum;
    return milliseconds > caret_glide_time_maximum ? caret_glide_time_maximum : milliseconds;
}

unsigned caret_glide_time_stepped(unsigned milliseconds, bool forward)
{
    unsigned offset = caret_glide_time_clamped(milliseconds) - caret_glide_time_minimum;
    unsigned below = offset - offset % caret_glide_time_step;
    unsigned moved = below + caret_glide_time_step;
    if (!forward && offset % caret_glide_time_step != 0)
        moved = below;
    else if (!forward)
        moved = below >= caret_glide_time_step ? below - caret_glide_time_step : 0;
    return caret_glide_time_clamped(caret_glide_time_minimum + moved);
}

struct caret_quad caret_glide_quad(const struct caret_quad *_Nonnull from,
                                   const struct caret_quad *_Nonnull to, unsigned elapsed,
                                   unsigned duration)
{
    if (duration == 0)
        return *to;
    struct caret_point start = center_of(from);
    struct caret_point end = center_of(to);
    float reach[caret_quad_corners];
    for (unsigned index = 0; index < caret_quad_corners; ++index)
        reach[index] = (to->corners[index].x - end.x) * (end.x - start.x) +
                       (to->corners[index].y - end.y) * (end.y - start.y);
    struct caret_quad shown = *to;
    for (unsigned index = 0; index < caret_quad_corners; ++index)
    {
        float span = (float)duration * corner_factors[rank_of(reach, index)];
        float progress = (float)elapsed / span;
        float share = eased(progress > 1.0F ? 1.0F : progress);
        shown.corners[index].x =
            from->corners[index].x + (to->corners[index].x - from->corners[index].x) * share;
        shown.corners[index].y =
            from->corners[index].y + (to->corners[index].y - from->corners[index].y) * share;
    }
    return shown;
}

bool caret_glide_aim(struct caret_glide_track *_Nonnull track,
                     const struct caret_quad *_Nonnull target, bool jump)
{
    if (!track->placed || jump)
    {
        track->placed = true;
        track->from = track->target = track->shown = *target;
        track->moving = false;
        return false;
    }
    if (caret_glide_same(&track->target, target))
        return false;
    track->from = track->shown;
    track->target = *target;
    track->moving = !caret_glide_same(&track->from, target);
    return track->moving;
}

bool caret_glide_advance(struct caret_glide_track *_Nonnull track, unsigned elapsed,
                         unsigned duration)
{
    if (!track->moving)
        return false;
    track->moving = elapsed < duration;
    track->shown = track->moving ? caret_glide_quad(&track->from, &track->target, elapsed, duration)
                                 : track->target;
    return track->moving;
}
