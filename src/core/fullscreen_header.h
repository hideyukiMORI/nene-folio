#ifndef NENEFOLIO_FULLSCREEN_HEADER_H
#define NENEFOLIO_FULLSCREEN_HEADER_H
#include "fullscreen_header_request.h"
/* #1504 / ADR 0136 decision 6: whether the pointer brings or keeps the top band of the full
 * screen window. It brings it at the window's top edge (within `reach` of the top). Once shown,
 * the band stays while the pointer is over it; it goes when the pointer is below the band's lower
 * edge or out of the window. While a button is held (a drag), the pointer changes nothing: it
 * neither brings the band nor takes a shown one away. Keyboard focus and an open menu of the band
 * are the window's own reasons and are not decided here. */
[[nodiscard]] bool
fullscreen_header_pointer(const struct fullscreen_header_request *_Nonnull request);
#endif
