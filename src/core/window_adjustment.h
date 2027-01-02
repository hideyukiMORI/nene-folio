#ifndef NENEFOLIO_WINDOW_ADJUSTMENT_H
#define NENEFOLIO_WINDOW_ADJUSTMENT_H
#include "window_adjustment_action.h"
#include "window_adjustment_outcome.h"
#include "window_area.h"
#include <stddef.h>

/* ADR 0138. All lengths, including the host's current tracking limits, are physical pixels. */
struct window_adjustment
{
    struct window_area work;
    int minimum_width;
    int minimum_height;
};

constexpr unsigned window_layout_count = 9;
constexpr unsigned window_zone_capacity = 4;

/* Stay put at an edge or for an absent zone. */
[[nodiscard]] unsigned window_adjustment_neighbor(unsigned layout, unsigned zone,
                                                  enum window_adjustment_action direction);

/* Only READY writes out. Layout numbers match keys 1..9. Zones start at zero, in reading order. */
[[nodiscard]] enum window_adjustment_outcome
window_adjustment_zone(const struct window_adjustment *_Nonnull request, unsigned layout,
                       unsigned zone, struct window_area *_Nonnull out);
[[nodiscard]] enum window_adjustment_outcome
window_adjustment_step(const struct window_adjustment *_Nonnull request, struct window_area current,
                       enum window_adjustment_action action, struct window_area *_Nonnull out);

/* Screen order uses distinct physical work rectangles. Return count on invalid input,
 * current if no other work area exists. The destination's own DPI is needed for transfer. */
[[nodiscard]] size_t window_adjustment_screen(const struct window_area *_Nonnull areas,
                                              size_t count, size_t current, bool previous);
[[nodiscard]] enum window_adjustment_outcome
window_adjustment_transfer(const struct window_adjustment *_Nonnull destination,
                           struct window_area current, struct window_area *_Nonnull out);
#endif
