#include "fullscreen_header.h"

bool fullscreen_header_pointer(const struct fullscreen_header_request *_Nonnull request)
{
    bool inside =
        request->pointer_x >= 0 && request->pointer_x < request->width && request->pointer_y >= 0;
    if (request->pressed)
        return request->shown; /* a drag neither brings the band nor takes it away */
    if (!inside)
        return false;
    if (request->pointer_y < request->reach)
        return true;
    return request->shown && request->pointer_y < request->band_height;
}
