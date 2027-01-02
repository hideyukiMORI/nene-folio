#include "window_adjustment.h"
#include "window_zone_edges.h"
#include <limits.h>
#include <stdint.h>

/* Zero-filled slots have no right edge. */
static const struct window_zone_edges layouts[][window_zone_capacity] = {
    {{0, 0, 6, 12}, {6, 0, 12, 12}},
    {{0, 0, 8, 12}, {8, 0, 12, 12}},
    {{0, 0, 4, 12}, {4, 0, 8, 12}, {8, 0, 12, 12}},
    {{0, 0, 6, 12}, {6, 0, 12, 6}, {6, 6, 12, 12}},
    {{0, 0, 6, 6}, {6, 0, 12, 6}, {0, 6, 6, 12}, {6, 6, 12, 12}},
    {{0, 0, 3, 12}, {3, 0, 9, 12}, {9, 0, 12, 12}},
    {{0, 0, 4, 12}, {4, 0, 12, 12}},
    {{0, 0, 6, 6}, {6, 0, 12, 12}, {0, 6, 6, 12}},
    {{0, 0, 12, 6}, {0, 6, 12, 12}},
};

static_assert(sizeof layouts / sizeof layouts[0] == window_layout_count);

static bool has_zone(unsigned layout, unsigned zone)
{
    return layout > 0 && layout <= window_layout_count && zone < window_zone_capacity &&
           layouts[layout - 1][zone].right != 0;
}

/* Only a shared side counts. Touching at one corner never makes a diagonal neighbour. */
static bool adjacent(struct window_zone_edges from, struct window_zone_edges to,
                     enum window_adjustment_action direction)
{
    bool same_row = from.top < to.bottom && to.top < from.bottom;
    bool same_column = from.left < to.right && to.left < from.right;
    switch (direction)
    {
    case WINDOW_MOVE_LEFT:
        return same_row && from.left == to.right;
    case WINDOW_MOVE_RIGHT:
        return same_row && from.right == to.left;
    case WINDOW_MOVE_UP:
        return same_column && from.top == to.bottom;
    case WINDOW_MOVE_DOWN:
        return same_column && from.bottom == to.top;
    case WINDOW_NARROW:
    case WINDOW_WIDEN:
    case WINDOW_SHORTEN:
    case WINDOW_HEIGHTEN:
    case WINDOW_SHRINK:
    case WINDOW_ENLARGE:
    case WINDOW_CENTER:
        return false;
    }
    return false;
}

static enum window_adjustment_action along_layout(unsigned layout,
                                                  enum window_adjustment_action direction)
{
    const struct window_zone_edges *zones = layouts[layout - 1];
    bool column = zones[0].right == 12;
    bool row = zones[0].bottom == 12 && zones[1].bottom == 12;
    if (column && direction == WINDOW_MOVE_LEFT)
        return WINDOW_MOVE_UP;
    if (column && direction == WINDOW_MOVE_RIGHT)
        return WINDOW_MOVE_DOWN;
    if (row && direction == WINDOW_MOVE_UP)
        return WINDOW_MOVE_LEFT;
    if (row && direction == WINDOW_MOVE_DOWN)
        return WINDOW_MOVE_RIGHT;
    return direction;
}

unsigned window_adjustment_neighbor(unsigned layout, unsigned zone,
                                    enum window_adjustment_action direction)
{
    if (!has_zone(layout, zone))
        return zone;
    const struct window_zone_edges *zones = layouts[layout - 1];
    direction = along_layout(layout, direction);
    /* Reading order breaks ties: top first, then left. */
    for (unsigned i = 0; has_zone(layout, i); ++i)
        if (adjacent(zones[zone], zones[i], direction))
            return i;
    return zone;
}

static bool valid_area(struct window_area area)
{
    return area.dpi > 0 && area.width > 0 && area.height > 0 && area.x <= INT_MAX - area.width &&
           area.y <= INT_MAX - area.height;
}

static bool valid_request(const struct window_adjustment *_Nonnull request)
{
    return valid_area(request->work) && request->minimum_width > 0 && request->minimum_height > 0;
}

static int edge(int length, unsigned char position)
{
    return (int)((int64_t)length * position / 12);
}

enum window_adjustment_outcome
window_adjustment_zone(const struct window_adjustment *_Nonnull request, unsigned layout,
                       unsigned zone, struct window_area *_Nonnull out)
{
    if (!valid_request(request))
        return WINDOW_ADJUSTMENT_INVALID;
    if (!has_zone(layout, zone))
        return WINDOW_ADJUSTMENT_NO_ZONE;
    const struct window_zone_edges edges = layouts[layout - 1][zone];
    struct window_area area = request->work;
    int left = edge(area.width, edges.left);
    int top = edge(area.height, edges.top);
    int width = edge(area.width, edges.right) - left;
    int height = edge(area.height, edges.bottom) - top;
    if (width < request->minimum_width || height < request->minimum_height)
        return WINDOW_ADJUSTMENT_TOO_SMALL;
    *out = (struct window_area){area.x + left, area.y + top, width, height, area.dpi};
    return WINDOW_ADJUSTMENT_READY;
}

static int compare_work(struct window_area a, struct window_area b)
{
    if (a.x != b.x)
        return a.x < b.x ? -1 : 1;
    if (a.y != b.y)
        return a.y < b.y ? -1 : 1;
    if (a.width != b.width)
        return a.width < b.width ? -1 : 1;
    return (a.height > b.height) - (a.height < b.height);
}

/* Prefer candidates strictly ahead. Among those (or on wrap) take the first rectangle
 * in the requested order. Equal work areas occupy the same slot, independent of DPI. */
static bool earlier(struct window_area current, struct window_area best,
                    struct window_area candidate, int order)
{
    bool ahead = compare_work(candidate, current) * order > 0;
    bool best_ahead = compare_work(best, current) * order > 0;
    if (ahead != best_ahead)
        return ahead;
    return compare_work(candidate, best) * order < 0;
}

size_t window_adjustment_screen(const struct window_area *_Nonnull areas, size_t count,
                                size_t current, bool previous)
{
    if (current >= count)
        return count;
    size_t best = current;
    int order = previous ? -1 : 1;
    for (size_t i = 0; i < count; ++i)
    {
        if (!valid_area(areas[i]))
            return count;
        if (compare_work(areas[i], areas[current]) == 0)
            continue;
        if (best == current || earlier(areas[current], areas[best], areas[i], order))
            best = i;
    }
    return best;
}

static int fitted_length(int length, unsigned source, unsigned destination, int room)
{
    int64_t scaled = ((int64_t)length * destination + source / 2) / source;
    return scaled > room ? room : (int)scaled;
}

enum window_adjustment_outcome
window_adjustment_transfer(const struct window_adjustment *_Nonnull destination,
                           struct window_area current, struct window_area *_Nonnull out)
{
    if (!valid_request(destination) || !valid_area(current))
        return WINDOW_ADJUSTMENT_INVALID;
    struct window_area work = destination->work;
    int width = fitted_length(current.width, current.dpi, work.dpi, work.width);
    int height = fitted_length(current.height, current.dpi, work.dpi, work.height);
    if (width < destination->minimum_width || height < destination->minimum_height)
        return WINDOW_ADJUSTMENT_TOO_SMALL;
    *out = (struct window_area){work.x + (work.width - width) / 2,
                                work.y + (work.height - height) / 2, width, height, work.dpi};
    return WINDOW_ADJUSTMENT_READY;
}

static int bounded(int64_t value, int low, int high)
{
    if (value < low)
        return low;
    return value > high ? high : (int)value;
}

/* One 32 DIP step, rounded to the nearest physical pixel. */
static int64_t step_pixels(unsigned dpi)
{
    int64_t pixels = ((int64_t)dpi * 32 + 48) / 96;
    return pixels > 0 ? pixels : 1;
}

static enum window_adjustment_outcome move(struct window_area work, struct window_area current,
                                           enum window_adjustment_action action,
                                           struct window_area *_Nonnull out)
{
    int horizontal = work.width - current.width;
    int vertical = work.height - current.height;
    if (horizontal < 0 || vertical < 0)
        return WINDOW_ADJUSTMENT_NO_ROOM;
    struct window_area next = current;
    int64_t step = step_pixels(work.dpi);
    int64_t dx = step * ((action == WINDOW_MOVE_RIGHT) - (action == WINDOW_MOVE_LEFT));
    int64_t dy = step * ((action == WINDOW_MOVE_DOWN) - (action == WINDOW_MOVE_UP));
    next.x = bounded(current.x + dx, work.x, work.x + horizontal);
    next.y = bounded(current.y + dy, work.y, work.y + vertical);
    if (action == WINDOW_CENTER)
    {
        next.x = work.x + horizontal / 2;
        next.y = work.y + vertical / 2;
    }
    if (next.x == current.x && next.y == current.y)
        return WINDOW_ADJUSTMENT_AT_LIMIT;
    *out = next;
    return WINDOW_ADJUSTMENT_READY;
}

static bool contains(struct window_area work, struct window_area current)
{
    return current.x >= work.x && current.y >= work.y &&
           current.x + current.width <= work.x + work.width &&
           current.y + current.height <= work.y + work.height;
}

static enum window_adjustment_outcome resize(const struct window_adjustment *_Nonnull request,
                                             struct window_area current,
                                             enum window_adjustment_action action,
                                             struct window_area *_Nonnull out)
{
    struct window_area work = request->work;
    if (!contains(work, current))
        return WINDOW_ADJUSTMENT_NO_ROOM;
    int64_t step = step_pixels(work.dpi);
    if (action == WINDOW_NARROW || action == WINDOW_SHORTEN || action == WINDOW_SHRINK)
        step = -step;
    struct window_area next = current;
    if (action != WINDOW_HEIGHTEN && action != WINDOW_SHORTEN)
        next.width =
            bounded(current.width + step, request->minimum_width, work.x + work.width - current.x);
    if (action != WINDOW_WIDEN && action != WINDOW_NARROW)
        next.height = bounded(current.height + step, request->minimum_height,
                              work.y + work.height - current.y);
    if (next.width == current.width && next.height == current.height)
        return WINDOW_ADJUSTMENT_AT_LIMIT;
    *out = next;
    return WINDOW_ADJUSTMENT_READY;
}

enum window_adjustment_outcome
window_adjustment_step(const struct window_adjustment *_Nonnull request, struct window_area current,
                       enum window_adjustment_action action, struct window_area *_Nonnull out)
{
    if (!valid_request(request) || !valid_area(current) || current.dpi != request->work.dpi)
        return WINDOW_ADJUSTMENT_INVALID;
    if (current.width < request->minimum_width || current.height < request->minimum_height)
        return WINDOW_ADJUSTMENT_TOO_SMALL;
    switch (action)
    {
    case WINDOW_MOVE_LEFT:
    case WINDOW_MOVE_DOWN:
    case WINDOW_MOVE_UP:
    case WINDOW_MOVE_RIGHT:
    case WINDOW_CENTER:
        return move(request->work, current, action, out);
    case WINDOW_NARROW:
    case WINDOW_WIDEN:
    case WINDOW_SHORTEN:
    case WINDOW_HEIGHTEN:
    case WINDOW_SHRINK:
    case WINDOW_ENLARGE:
        return resize(request, current, action, out);
    }
    return WINDOW_ADJUSTMENT_INVALID;
}
