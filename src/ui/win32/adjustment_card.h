#ifndef NENEFOLIO_ADJUSTMENT_CARD_H
#define NENEFOLIO_ADJUSTMENT_CARD_H
#include <stddef.h>
#include <windows.h>

/* Command-layer client coordinates. Only the hints between status and exit scroll. */
struct adjustment_card
{
    RECT heading;
    RECT grid;
    RECT status;
    RECT hints;
    RECT exit;
    int row_height;
    size_t visible;
    UINT dpi;
};
#endif
