#include "unit_tests.h"
#include "window_adjustment.h"
#include <limits.h>

static bool same_area(struct window_area a, struct window_area b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height && a.dpi == b.dpi;
}

static bool overlaps(struct window_area a, struct window_area b)
{
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

/* One pixel of remainder on both axes. Each partition must exactly tile a left-hand display. */
static void check_partition(unsigned layout, unsigned count)
{
    const struct window_adjustment request = {{-1921, -81, 1921, 1041, 96}, 320, 360};
    struct window_area zones[4];
    int pixels = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        require(window_adjustment_zone(&request, layout, i, &zones[i]) == WINDOW_ADJUSTMENT_READY,
                "all zones fit on the wide display");
        struct window_area area = zones[i];
        require(area.x >= -1921 && area.x + area.width <= 0 && area.y >= -81 &&
                    area.y + area.height <= 960 && area.dpi == 96,
                "every zone lies inside the work area");
        for (unsigned j = 0; j < i; ++j)
            require(!overlaps(area, zones[j]), "two regions never claim the same pixel");
        pixels += area.width * area.height;
    }
    require(pixels == 1921 * 1041, "no unclaimed pixels in any partition");
    struct window_area output = request.work;
    require(window_adjustment_zone(&request, layout, count, &output) == WINDOW_ADJUSTMENT_NO_ZONE &&
                same_area(output, request.work),
            "reject the first absent zone without writing");
}

static void check_layouts(void)
{
    static const unsigned counts[] = {2, 2, 3, 3, 4, 3, 2, 3, 2};
    for (unsigned i = 0; i < sizeof counts / sizeof counts[0]; ++i)
        check_partition(i + 1, counts[i]);
    const struct window_adjustment request = {{-1921, -81, 1921, 1041, 96}, 560, 360};
    /* One identifying zone per number, including the two asymmetric rows and columns. */
    static const struct window_area expected[] = {
        {-961, -81, 961, 1041, 96},   {-641, -81, 641, 1041, 96}, {-1281, -81, 640, 1041, 96},
        {-961, -81, 961, 520, 96},    {-961, -81, 961, 520, 96},  {-1441, -81, 960, 1041, 96},
        {-1281, -81, 1281, 1041, 96}, {-961, -81, 961, 1041, 96}, {-1921, 439, 1921, 521, 96}};
    struct window_area out = request.work;
    for (unsigned i = 0; i < sizeof expected / sizeof expected[0]; ++i)
        require(window_adjustment_zone(&request, i + 1, 1, &out) == WINDOW_ADJUSTMENT_READY &&
                    same_area(out, expected[i]),
                "layout number and reading order");
    require(window_adjustment_zone(&request, 0, 0, &out) == WINDOW_ADJUSTMENT_NO_ZONE &&
                window_adjustment_zone(&request, UINT_MAX, 0, &out) == WINDOW_ADJUSTMENT_NO_ZONE &&
                window_adjustment_zone(&request, 5, UINT_MAX, &out) == WINDOW_ADJUSTMENT_NO_ZONE,
            "reject numbers outside the gallery");
}

static void check_minimum(void)
{
    struct window_adjustment request = {{0, 0, 1200, 720, 96}, 320, 360};
    struct window_area out = request.work;
    require(window_adjustment_zone(&request, 6, 0, &out) == WINDOW_ADJUSTMENT_TOO_SMALL &&
                same_area(out, request.work),
            "a 300 pixel quarter is too narrow for the list");
    request.work.width = 1280;
    require(window_adjustment_zone(&request, 6, 0, &out) == WINDOW_ADJUSTMENT_READY &&
                out.width == 320,
            "the same quarter at exactly the minimum");
    request.minimum_width = 560;
    require(window_adjustment_zone(&request, 6, 0, &out) == WINDOW_ADJUSTMENT_TOO_SMALL,
            "the note needs more room than the list");
    request.work.height = 719;
    require(window_adjustment_zone(&request, 9, 0, &out) == WINDOW_ADJUSTMENT_TOO_SMALL &&
                window_adjustment_zone(&request, 9, 1, &out) == WINDOW_ADJUSTMENT_READY &&
                out.height == 360,
            "the lower half gets the spare pixel");
}

static void check_steps(void)
{
    const struct window_adjustment request = {{-2000, 40, 2001, 1201, 144}, 840, 540};
    const struct window_area current = {-1900, 140, 900, 600, 144};
    static const struct window_area expected[] = {[WINDOW_MOVE_LEFT] = {-1948, 140, 900, 600, 144},
                                                  [WINDOW_MOVE_DOWN] = {-1900, 188, 900, 600, 144},
                                                  [WINDOW_MOVE_UP] = {-1900, 92, 900, 600, 144},
                                                  [WINDOW_MOVE_RIGHT] = {-1852, 140, 900, 600, 144},
                                                  [WINDOW_NARROW] = {-1900, 140, 852, 600, 144},
                                                  [WINDOW_WIDEN] = {-1900, 140, 948, 600, 144},
                                                  [WINDOW_SHORTEN] = {-1900, 140, 900, 552, 144},
                                                  [WINDOW_HEIGHTEN] = {-1900, 140, 900, 648, 144},
                                                  [WINDOW_SHRINK] = {-1900, 140, 852, 552, 144},
                                                  [WINDOW_ENLARGE] = {-1900, 140, 948, 648, 144},
                                                  [WINDOW_CENTER] = {-1450, 340, 900, 600, 144}};
    struct window_area out = current;
    for (unsigned i = 0; i < sizeof expected / sizeof expected[0]; ++i)
        require(window_adjustment_step(&request, current, (enum window_adjustment_action)i, &out) ==
                        WINDOW_ADJUSTMENT_READY &&
                    same_area(out, expected[i]),
                "150 percent steps, anchored resizing and centering with an odd remainder");
}

static void check_limits(void)
{
    const struct window_adjustment request = {{0, 0, 1200, 800, 96}, 560, 360};
    struct window_area out = {620, 435, 570, 360, 96};
    require(window_adjustment_step(&request, out, WINDOW_ENLARGE, &out) ==
                    WINDOW_ADJUSTMENT_READY &&
                out.width == 580 && out.height == 365,
            "the last step stops at both edges");
    require(window_adjustment_step(&request, out, WINDOW_WIDEN, &out) ==
                    WINDOW_ADJUSTMENT_AT_LIMIT &&
                window_adjustment_step(&request, out, WINDOW_MOVE_DOWN, &out) ==
                    WINDOW_ADJUSTMENT_AT_LIMIT,
            "no room to the right or below");
    require(window_adjustment_step(&request, out, WINDOW_SHRINK, &out) == WINDOW_ADJUSTMENT_READY &&
                out.width == 560 && out.height == 360,
            "shrink to the minimum");
    require(window_adjustment_step(&request, out, WINDOW_SHORTEN, &out) ==
                WINDOW_ADJUSTMENT_AT_LIMIT,
            "stop at minimum height");
    require(window_adjustment_step(&request, out, WINDOW_MOVE_RIGHT, &out) ==
                    WINDOW_ADJUSTMENT_READY &&
                out.x == 640,
            "a final partial move");
    require(window_adjustment_step(&request, out, WINDOW_ENLARGE, &out) ==
                    WINDOW_ADJUSTMENT_READY &&
                out.width == 560 && out.height == 365,
            "the other axis still grows");
    out.x = -50;
    require(window_adjustment_step(&request, out, WINDOW_WIDEN, &out) ==
                    WINDOW_ADJUSTMENT_NO_ROOM &&
                out.x == -50,
            "resizing cannot move the anchor");
    require(window_adjustment_step(&request, out, WINDOW_MOVE_RIGHT, &out) ==
                    WINDOW_ADJUSTMENT_READY &&
                out.x == 0,
            "move a straddling window back inside");
    out.width = 1201;
    require(window_adjustment_step(&request, out, WINDOW_CENTER, &out) == WINDOW_ADJUSTMENT_NO_ROOM,
            "refuse to center an oversized window");
}

static void check_extremes(void)
{
    struct window_adjustment request = {{INT_MIN, 0, INT_MAX, 1080, 96}, 320, 360};
    struct window_area out = {INT_MIN + 1, 0, 640, 480, 96};
    require(window_adjustment_step(&request, out, WINDOW_MOVE_LEFT, &out) ==
                    WINDOW_ADJUSTMENT_READY &&
                out.x == INT_MIN,
            "step below the coordinate range before clamping");
    require(window_adjustment_zone(&request, 3, 2, &out) == WINDOW_ADJUSTMENT_READY &&
                out.x + out.width == -1,
            "grid product uses wide arithmetic");
    request.work.x = 1;
    require(window_adjustment_zone(&request, 1, 0, &out) == WINDOW_ADJUSTMENT_INVALID,
            "unrepresentable right edge");
    request.work = (struct window_area){0, 0, INT_MAX, 1080, 96};
    out = (struct window_area){0, 0, INT_MAX - 1, 500, 96};
    require(window_adjustment_step(&request, out, WINDOW_WIDEN, &out) == WINDOW_ADJUSTMENT_READY &&
                out.width == INT_MAX,
            "clamp a growing width before converting to int");
    out.y = INT_MAX;
    require(window_adjustment_step(&request, out, WINDOW_MOVE_UP, &out) ==
                WINDOW_ADJUSTMENT_INVALID,
            "unrepresentable bottom edge");
    out = (struct window_area){0, 0, 640, 480, 96};
    request.work = (struct window_area){0, 0, 1920, 1040, 144};
    require(window_adjustment_step(&request, out, WINDOW_CENTER, &out) == WINDOW_ADJUSTMENT_INVALID,
            "stale DPI observation");
    out.dpi = 144;
    out.height = 359;
    require(window_adjustment_step(&request, out, WINDOW_WIDEN, &out) ==
                WINDOW_ADJUSTMENT_TOO_SMALL,
            "invalid starting height");
    request.work.dpi = 0;
    require(window_adjustment_step(&request, out, WINDOW_CENTER, &out) == WINDOW_ADJUSTMENT_INVALID,
            "no current monitor scale");
}

static void check_neighbors(void)
{
    require(window_adjustment_neighbor(5, 0, WINDOW_MOVE_RIGHT) == 1 &&
                window_adjustment_neighbor(5, 1, WINDOW_MOVE_DOWN) == 3 &&
                window_adjustment_neighbor(5, 3, WINDOW_MOVE_LEFT) == 2 &&
                window_adjustment_neighbor(5, 2, WINDOW_MOVE_UP) == 0,
            "the four directions go around the grid");
    require(window_adjustment_neighbor(4, 0, WINDOW_MOVE_RIGHT) == 1 &&
                window_adjustment_neighbor(4, 2, WINDOW_MOVE_LEFT) == 0 &&
                window_adjustment_neighbor(4, 0, WINDOW_MOVE_DOWN) == 0 &&
                window_adjustment_neighbor(8, 1, WINDOW_MOVE_LEFT) == 0 &&
                window_adjustment_neighbor(8, 2, WINDOW_MOVE_RIGHT) == 1,
            "prefer the upper neighbour along a split side");
    for (unsigned layout = 1; layout <= window_layout_count; ++layout)
    {
        require(window_adjustment_neighbor(layout, 0, WINDOW_MOVE_UP) == 0 &&
                    window_adjustment_neighbor(layout, 0, WINDOW_MOVE_LEFT) == 0,
                "the edge stops the selection");
        if (layout != 4 && layout != 5 && layout != 8)
            require(window_adjustment_neighbor(layout, 0, WINDOW_MOVE_DOWN) == 1 &&
                        window_adjustment_neighbor(layout, 0, WINDOW_MOVE_RIGHT) == 1 &&
                        window_adjustment_neighbor(layout, 1, WINDOW_MOVE_UP) == 0 &&
                        window_adjustment_neighbor(layout, 1, WINDOW_MOVE_LEFT) == 0,
                    "both axes work on a single row or column");
    }
    require(window_adjustment_neighbor(6, 1, WINDOW_MOVE_DOWN) == 2 &&
                window_adjustment_neighbor(3, 2, WINDOW_MOVE_RIGHT) == 2 &&
                window_adjustment_neighbor(5, 0, WINDOW_WIDEN) == 0 &&
                window_adjustment_neighbor(0, 2, WINDOW_MOVE_UP) == 2 &&
                window_adjustment_neighbor(9, 2, WINDOW_MOVE_UP) == 2,
            "thirds, limits, non-motion and absent zones");
}

static void check_screen_order(void)
{
    struct window_area areas[] = {{0, 0, 1920, 1040, 96},     {1920, 0, 1600, 900, 120},
                                  {-1600, 0, 1600, 900, 144}, {0, -900, 1920, 900, 120},
                                  {0, 0, 1920, 1040, 144},    {0, 0, 1600, 900, 96},
                                  {0, 0, 1920, 900, 120}};
    static const size_t order[] = {2, 3, 5, 6, 0, 1};
    size_t count = sizeof areas / sizeof areas[0];
    size_t distinct = sizeof order / sizeof order[0];
    for (size_t i = 0; i < distinct; ++i)
    {
        size_t next = order[(i + 1) % distinct];
        require(window_adjustment_screen(areas, count, order[i], false) == next &&
                    window_adjustment_screen(areas, count, next, true) == order[i],
                "cycle both ways through distinct work areas in geometric order");
    }
    require(window_adjustment_screen(areas, count, 4, false) == 1 &&
                window_adjustment_screen(areas, count, 4, true) == 6,
            "a co-located monitor never adds a step");
    require(window_adjustment_screen(areas, 3, 0, true) == 2 &&
                window_adjustment_screen(areas, 2, 0, true) == 1 &&
                window_adjustment_screen(areas, 2, 2, false) == 2 &&
                window_adjustment_screen(areas, 1, 0, false) == 0,
            "unplug the left display, reject its stale index and stop when alone");
    areas[1] = areas[0];
    require(window_adjustment_screen(areas, 2, 1, false) == 1 &&
                window_adjustment_screen(areas, 1, 0, true) == 0,
            "one geometric destination");
    areas[0].width = 0;
    require(window_adjustment_screen(areas, count, 1, false) == count &&
                window_adjustment_screen(areas, count, count, true) == count,
            "do not transfer with an invalid snapshot");
}

static void check_transfer(void)
{
    struct window_area current = {100, 100, 641, 481, 96};
    struct window_adjustment target = {{-1600, -120, 1600, 901, 144}, 840, 540};
    struct window_area out = {0};
    require(window_adjustment_transfer(&target, current, &out) == WINDOW_ADJUSTMENT_READY &&
                same_area(out, (struct window_area){-1281, -31, 962, 722, 144}),
            "round half pixels up and leave spare space on the right and bottom");
    target.work = (struct window_area){0, 0, 900, 540, 144};
    require(window_adjustment_transfer(&target, current, &out) == WINDOW_ADJUSTMENT_READY &&
                same_area(out, target.work),
            "fit both axes exactly at the minimum height");
    target.work.height--;
    require(window_adjustment_transfer(&target, current, &out) == WINDOW_ADJUSTMENT_TOO_SMALL &&
                out.height == 540,
            "refusal preserves the last output");
    target.work.height++;
    target.work.width = 839;
    require(window_adjustment_transfer(&target, current, &out) == WINDOW_ADJUSTMENT_TOO_SMALL,
            "a narrow work area does not widen the target");
    current.dpi = 0;
    require(window_adjustment_transfer(&target, current, &out) == WINDOW_ADJUSTMENT_INVALID,
            "reject a missing source scale");
}

void run_window_adjustment_tests(void)
{
    check_layouts();
    check_neighbors();
    check_screen_order();
    check_transfer();
    check_minimum();
    check_steps();
    check_limits();
    check_extremes();
}
