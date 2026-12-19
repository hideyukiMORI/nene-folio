/* #1504 / ADR 0136 decision 6: the pointer rule of the top band while the window fills the
 * screen. The window reads the pointer and passes its place here; this test passes places. */
#include "fullscreen_header.h"
#include "unit_tests.h"

static bool wanted(int x, int y, bool shown)
{
    struct fullscreen_header_request request = {.pointer_x = x,
                                                .pointer_y = y,
                                                .width = 1920,
                                                .band_height = 55,
                                                .reach = 2,
                                                .shown = shown};
    return fullscreen_header_pointer(&request);
}

static void verify_top_edge(void)
{
    require(wanted(10, 0, false) && wanted(1919, 1, false),
            "the top two pixels bring the band, across the whole width");
    require(!wanted(10, 2, false) && !wanted(10, 30, false),
            "below the top edge, a hidden band stays hidden");
    require(!wanted(-1, 0, false) && !wanted(1920, 0, false) && !wanted(10, -1, false),
            "a pointer out of the window (another screen, or unread) does not bring it");
}

static void verify_shown_band(void)
{
    require(wanted(10, 30, true) && wanted(10, 54, true),
            "a shown band stays while the pointer is over it");
    require(!wanted(10, 55, true) && !wanted(10, 400, true),
            "below the band's lower edge, the pointer lets it go");
    require(!wanted(-5, 10, true) && !wanted(2000, 10, true),
            "out of the window to the side, the pointer lets it go");
    require(wanted(10, 0, true), "at the top edge it stays");
}

/* #1504 review: while a button is held (a selection dragged up in the body, a scroll box drawn to
 * the top), the pointer does not bring the band; a band already shown is not taken away. */
static bool wanted_pressed(int y, bool shown)
{
    struct fullscreen_header_request request = {.pointer_x = 10,
                                                .pointer_y = y,
                                                .width = 1920,
                                                .band_height = 55,
                                                .reach = 2,
                                                .shown = shown,
                                                .pressed = true};
    return fullscreen_header_pointer(&request);
}

static void verify_pressed(void)
{
    require(!wanted_pressed(0, false) && !wanted_pressed(1, false),
            "a held button at the top edge does not bring the band");
    require(wanted_pressed(0, true) && wanted_pressed(300, true),
            "a band already shown stays while the button is held");
}

void run_fullscreen_header_tests(void)
{
    verify_top_edge();
    verify_shown_band();
    verify_pressed();
}
