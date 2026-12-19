#ifndef NENEFOLIO_FULLSCREEN_HEADER_REQUEST_H
#define NENEFOLIO_FULLSCREEN_HEADER_REQUEST_H
/* #1504 / ADR 0136 decision 6: what the pointer rule of the hidden top band needs. Lengths are
 * physical pixels. The pointer is measured from the window's top-left corner (the client's, which
 * is the whole window in the full screen); a pointer outside the window has a negative or too
 * large coordinate. */
struct fullscreen_header_request
{
    int pointer_x;
    int pointer_y;
    int width;       /* the window's width */
    int band_height; /* the band's height while it is shown */
    int reach;       /* how far down from the top edge the pointer brings the band */
    bool shown;      /* the band is shown now (for any reason) */
    bool pressed;    /* a mouse button is held or the mouse is captured (a drag) */
};
#endif
