#ifndef NENEFOLIO_ADJUSTMENT_BINDING_H
#define NENEFOLIO_ADJUSTMENT_BINDING_H
#include "ui_text.h"
#include <windows.h>

struct folio_window;
struct adjustment_binding
{
    enum ui_text legend;
    enum ui_text keys;
    bool repeat;
    bool (*_Nonnull apply)(struct folio_window *_Nonnull self, WPARAM key, bool shift);
};
#endif
