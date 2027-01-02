#ifndef NENEFOLIO_WINDOW_ADJUSTMENT_H
#define NENEFOLIO_WINDOW_ADJUSTMENT_H
#include "window_adjustment_action.h"
#include "window_adjustment_outcome.h"
#include "window_area.h"

/* ADR 0138. All lengths, including the host's current tracking limits, are physical pixels. */
struct window_adjustment
{
    struct window_area work;
    int minimum_width;
    int minimum_height;
};

/* Only READY writes out. Layout numbers match keys 1..9. Zones start at zero, in reading order. */
[[nodiscard]] enum window_adjustment_outcome
window_adjustment_zone(const struct window_adjustment *_Nonnull request, unsigned layout,
                       unsigned zone, struct window_area *_Nonnull out);
[[nodiscard]] enum window_adjustment_outcome
window_adjustment_step(const struct window_adjustment *_Nonnull request, struct window_area current,
                       enum window_adjustment_action action, struct window_area *_Nonnull out);
#endif
