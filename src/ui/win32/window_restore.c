#include "window_restore.h"
#include "window_adjustment.h"
#include "window_fit.h"

constexpr size_t screen_limit = 16;

/* At startup the areas carry the recorded DPI until window_restore_settle. A transfer
 * uses the current DPI to enumerate and measures the chosen destination separately. */
struct window_restore
{
    struct window_area areas[screen_limit];
    HMONITOR monitors[screen_limit];
    bool incomplete;
    size_t count;
    unsigned dpi;
};

static BOOL CALLBACK add_screen(HMONITOR monitor, HDC device, LPRECT bounds, LPARAM parameter)
{
    (void)device;
    (void)bounds;
    struct window_restore *screens = (struct window_restore *)parameter;
    MONITORINFO info = {.cbSize = sizeof info};
    if (screens->count == screen_limit || !GetMonitorInfoW(monitor, &info))
    {
        screens->incomplete = true;
        return TRUE;
    }
    screens->monitors[screens->count] = monitor;
    screens->areas[screens->count++] =
        (struct window_area){.x = info.rcWork.left,
                             .y = info.rcWork.top,
                             .width = info.rcWork.right - info.rcWork.left,
                             .height = info.rcWork.bottom - info.rcWork.top,
                             .dpi = screens->dpi};
    return TRUE;
}

/* A hidden one-pixel window gives the destination's effective DPI through the same
 * per-monitor Win32 path as the main window, before we move or resize anything. */
static UINT display_dpi(HMONITOR monitor, struct window_area area)
{
    HWND probe = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", nullptr, WS_POPUP,
                                 area.x + area.width / 2, area.y + area.height / 2, 1, 1, nullptr,
                                 nullptr, GetModuleHandleW(nullptr), nullptr);
    if (probe == nullptr)
        return 0;
    UINT dpi =
        MonitorFromWindow(probe, MONITOR_DEFAULTTONULL) == monitor ? GetDpiForWindow(probe) : 0;
    DestroyWindow(probe);
    return dpi;
}

enum window_display_outcome window_restore_destination(HWND _Nonnull window, bool previous,
                                                       struct window_area *_Nonnull out)
{
    HMONITOR current = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    struct window_restore screens = {.dpi = GetDpiForWindow(window)};
    if (!EnumDisplayMonitors(nullptr, nullptr, add_screen, (LPARAM)&screens) || screens.incomplete)
        return WINDOW_DISPLAY_UNAVAILABLE;
    size_t source = 0;
    while (source < screens.count && screens.monitors[source] != current)
        ++source;
    size_t index = window_adjustment_screen(screens.areas, screens.count, source, previous);
    if (index == screens.count)
        return WINDOW_DISPLAY_UNAVAILABLE;
    if (index == source)
        return WINDOW_DISPLAY_SINGLE;
    struct window_area destination = screens.areas[index];
    destination.dpi = display_dpi(screens.monitors[index], destination);
    if (destination.dpi == 0)
        return WINDOW_DISPLAY_UNAVAILABLE;
    *out = destination;
    return WINDOW_DISPLAY_READY;
}

bool window_restore_place(struct window_fit_request request, struct window_area *_Nonnull out)
{
    struct window_restore screens = {.dpi = request.saved->dpi};
    EnumDisplayMonitors(nullptr, nullptr, add_screen, (LPARAM)&screens);
    request.areas = screens.areas;
    request.count = screens.count;
    return window_fit_resolve(&request, out) == WINDOW_FIT_RESTORE;
}

void window_restore_settle(HWND _Nonnull window, const struct window_placement *_Nonnull saved)
{
    UINT dpi = GetDpiForWindow(window);
    MONITORINFO info = {.cbSize = sizeof info};
    if (dpi == 0 || dpi == saved->dpi ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info))
        return;
    int width = MulDiv(saved->width, (int)dpi, (int)saved->dpi);
    int height = MulDiv(saved->height, (int)dpi, (int)saved->dpi);
    int room_width = info.rcWork.right - info.rcWork.left;
    int room_height = info.rcWork.bottom - info.rcWork.top;
    SetWindowPos(window, nullptr, 0, 0, width < room_width ? width : room_width,
                 height < room_height ? height : room_height,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

struct window_placement window_restore_from(const WINDOWPLACEMENT *_Nonnull native, UINT dpi)
{
    struct window_placement recorded = window_placement_default();
    if (dpi == 0)
        return recorded;
    /* rcNormalPosition is in workspace coordinates: offset by the work area's origin on that
     * screen to get screen coordinates (they differ when a taskbar is at the top or the left). */
    MONITORINFO info = {.cbSize = sizeof info};
    POINT offset = {0, 0};
    if (GetMonitorInfoW(MonitorFromRect(&native->rcNormalPosition, MONITOR_DEFAULTTONEAREST),
                        &info))
        offset =
            (POINT){info.rcWork.left - info.rcMonitor.left, info.rcWork.top - info.rcMonitor.top};
    recorded.placed = true;
    recorded.x = native->rcNormalPosition.left + offset.x;
    recorded.y = native->rcNormalPosition.top + offset.y;
    recorded.width = native->rcNormalPosition.right - native->rcNormalPosition.left;
    recorded.height = native->rcNormalPosition.bottom - native->rcNormalPosition.top;
    recorded.dpi = dpi;
    recorded.maximized =
        native->showCmd == SW_SHOWMAXIMIZED ||
        (native->showCmd == SW_SHOWMINIMIZED && (native->flags & WPF_RESTORETOMAXIMIZED) != 0);
    return recorded;
}

struct window_placement window_restore_capture(HWND _Nonnull window)
{
    WINDOWPLACEMENT native = {.length = sizeof native};
    UINT dpi = GetDpiForWindow(window);
    if (!GetWindowPlacement(window, &native) || dpi == 0)
        return window_placement_default();
    struct window_placement captured = window_restore_from(&native, dpi);
    /* #904: a window that is neither minimized nor maximized is recorded where it is on the
     * screen. That needs no conversion, and a snapped window is recorded as it is shown. */
    RECT bounds;
    if (!IsIconic(window) && !IsZoomed(window) && GetWindowRect(window, &bounds))
    {
        captured.x = bounds.left;
        captured.y = bounds.top;
        captured.width = bounds.right - bounds.left;
        captured.height = bounds.bottom - bounds.top;
    }
    return captured;
}
