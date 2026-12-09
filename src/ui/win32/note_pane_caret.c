#include "note_pane_caret.h"

#include "caret_glide.h"
#include "caret_spark_burst.h"
#include "caret_sparks.h"
#include "theme_palette.h"

#include <richedit.h>
#include <stdint.h>
#include <stdlib.h>

constexpr UINT_PTR frame_timer_id = 1;
constexpr UINT frame_interval = 10;
constexpr int base_dpi = 96;

struct note_pane_caret
{
    HWND _Nonnull window;
    HWND _Nullable layer; /* 動きと粒を載せる、透ける子窓。描くものがあるあいだだけ見える。 */
    struct caret_effects effects;
    COLORREF ink;
    COLORREF tint;
    struct caret_glide_track track;
    unsigned glide_elapsed;
    LONG scroll_y;
    struct caret_spark_burst bursts[caret_spark_bursts];
    size_t next_burst;
    uint32_t serial;
    DWORD tick;
    bool tick_known;
    bool ticking;
    bool hidden; /* 動いているあいだ、システムのキャレットを隠している */
};

static const wchar_t layer_class[] = L"NeNeFolioCaretMotion";

/* キャレットが動きうるメッセージ。WM_PAINT は、外から選択が置かれた後の受け皿。 */
static const UINT watched[] = {
    WM_KEYDOWN, WM_CHAR,     WM_LBUTTONDOWN, WM_LBUTTONUP,  WM_MOUSEMOVE,
    WM_PAINT,   WM_SETFOCUS, WM_KILLFOCUS,   WM_MOUSEWHEEL, WM_VSCROLL,
    WM_SIZE,    EM_SETSEL,   EM_EXSETSEL,    WM_IME_CHAR,   WM_IME_ENDCOMPOSITION};

static COLORREF color_of(struct rgb_color color)
{
    return RGB(color.red, color.green, color.blue);
}

static float dpi_scale(const struct note_pane_caret *_Nonnull caret)
{
    return (float)GetDpiForWindow(caret->window) / (float)base_dpi;
}

static void show_system_caret(struct note_pane_caret *_Nonnull caret)
{
    if (!caret->hidden)
        return;
    caret->hidden = false;
    ShowCaret(caret->window);
}

static bool any_burst(const struct note_pane_caret *_Nonnull caret)
{
    for (size_t at = 0; at < caret_spark_bursts; ++at)
    {
        if (caret->bursts[at].live)
            return true;
    }
    return false;
}

/* 描くものが無くなった。子窓を隠し、時計を止め、システムのキャレットを戻す。 */
static void settle(struct note_pane_caret *_Nonnull caret)
{
    caret->track.moving = false;
    caret->track.shown = caret->track.target;
    for (size_t at = 0; at < caret_spark_bursts; ++at)
        caret->bursts[at].live = false;
    if (caret->ticking && caret->layer != nullptr)
        KillTimer(caret->layer, frame_timer_id);
    caret->ticking = false;
    caret->tick_known = false;
    if (caret->layer != nullptr)
        ShowWindow(caret->layer, SW_HIDE);
    show_system_caret(caret);
}

static uint32_t premultiplied(COLORREF color, unsigned alpha)
{
    uint32_t red = GetRValue(color) * alpha / 255U;
    uint32_t green = GetGValue(color) * alpha / 255U;
    uint32_t blue = GetBValue(color) * alpha / 255U;
    return ((uint32_t)alpha << 24) | (red << 16) | (green << 8) | blue;
}

/* 点（size が 0）か正方形を、1 画素の余白を付けて囲みに足す。 */
static void grow(RECT *_Nonnull box, float left, float top, float size)
{
    RECT part = {(LONG)left - 1, (LONG)top - 1, (LONG)(left + size) + 2, (LONG)(top + size) + 2};
    RECT joined = part;
    if (!IsRectEmpty(box))
        UnionRect(&joined, box, &part);
    *box = joined;
}

static void grow_quad(RECT *_Nonnull box, const struct caret_quad *_Nonnull quad)
{
    for (unsigned index = 0; index < caret_quad_corners; ++index)
        grow(box, quad->corners[index].x, quad->corners[index].y, 0.0F);
}

/* 束の粒 1 つの、欄の中の矩形。寿命を過ぎていれば false。 */
static bool spark_rect(const struct note_pane_caret *_Nonnull caret,
                       const struct caret_spark_burst *_Nonnull burst, size_t index,
                       struct caret_spark *_Nonnull spark)
{
    if (!burst->live || !caret_sparks_at(burst->serial, index, burst->age, spark))
        return false;
    float scale = dpi_scale(caret);
    spark->dx = burst->origin.x + spark->dx * scale;
    spark->dy = burst->origin.y + spark->dy * scale;
    spark->size *= scale;
    return true;
}

static RECT painted_bounds(const struct note_pane_caret *_Nonnull caret)
{
    RECT box = {0};
    if (caret->track.moving)
        grow_quad(&box, &caret->track.shown);
    for (size_t at = 0; at < caret_spark_bursts; ++at)
    {
        for (size_t index = 0; index < caret_spark_count; ++index)
        {
            struct caret_spark spark = {0};
            if (spark_rect(caret, &caret->bursts[at], index, &spark))
                grow(&box, spark.dx, spark.dy, spark.size);
        }
    }
    RECT client = {0};
    GetClientRect(caret->window, &client);
    RECT clipped = {0};
    IntersectRect(&clipped, &box, &client);
    return clipped;
}

/* 動いている四角形。白で塗った所を、キャレットの色の不透明な画素に置き換える。 */
static void draw_quad(const struct note_pane_caret *_Nonnull caret, HDC memory,
                      uint32_t *_Nonnull pixels, RECT box)
{
    if (!caret->track.moving)
        return;
    POINT corners[caret_quad_corners];
    for (unsigned index = 0; index < caret_quad_corners; ++index)
    {
        corners[index].x = (LONG)(caret->track.shown.corners[index].x + 0.5F) - box.left;
        corners[index].y = (LONG)(caret->track.shown.corners[index].y + 0.5F) - box.top;
    }
    HGDIOBJ brush = SelectObject(memory, GetStockObject(WHITE_BRUSH));
    HGDIOBJ pen = SelectObject(memory, GetStockObject(WHITE_PEN));
    Polygon(memory, corners, (int)caret_quad_corners);
    SelectObject(memory, pen);
    SelectObject(memory, brush);
    GdiFlush();
    size_t count = (size_t)(box.right - box.left) * (size_t)(box.bottom - box.top);
    uint32_t solid = premultiplied(caret->ink, 255);
    for (size_t at = 0; at < count; ++at)
    {
        if (pixels[at] != 0)
            pixels[at] = solid;
    }
}

static void draw_spark(const struct note_pane_caret *_Nonnull caret, uint32_t *_Nonnull pixels,
                       RECT box, const struct caret_spark *_Nonnull spark)
{
    RECT part = {(LONG)spark->dx, (LONG)spark->dy, (LONG)(spark->dx + spark->size + 0.5F),
                 (LONG)(spark->dy + spark->size + 0.5F)};
    RECT inside = {0};
    if (!IntersectRect(&inside, &part, &box))
        return;
    uint32_t color =
        premultiplied(spark->tinted ? caret->tint : caret->ink, (unsigned)(spark->alpha * 255.0F));
    LONG width = box.right - box.left;
    for (LONG y = inside.top; y < inside.bottom; ++y)
    {
        for (LONG x = inside.left; x < inside.right; ++x)
            pixels[(size_t)(y - box.top) * (size_t)width + (size_t)(x - box.left)] = color;
    }
}

static void draw_sparks(const struct note_pane_caret *_Nonnull caret, uint32_t *_Nonnull pixels,
                        RECT box)
{
    for (size_t at = 0; at < caret_spark_bursts; ++at)
    {
        for (size_t index = 0; index < caret_spark_count; ++index)
        {
            struct caret_spark spark = {0};
            if (spark_rect(caret, &caret->bursts[at], index, &spark))
                draw_spark(caret, pixels, box, &spark);
        }
    }
}

/* いまの絵を作って、子窓へ渡す。描く所が欄の外・作れないときは子窓を隠す。 */
static void render(struct note_pane_caret *_Nonnull caret)
{
    RECT box = painted_bounds(caret);
    SIZE size = {box.right - box.left, box.bottom - box.top};
    BITMAPINFO described = {.bmiHeader = {.biSize = sizeof described.bmiHeader,
                                          .biWidth = size.cx,
                                          .biHeight = -size.cy,
                                          .biPlanes = 1,
                                          .biBitCount = 32,
                                          .biCompression = BI_RGB}};
    void *_Nullable bits = nullptr;
    HDC memory = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = memory != nullptr && size.cx > 0 && size.cy > 0
                         ? CreateDIBSection(memory, &described, DIB_RGB_COLORS, &bits, nullptr, 0)
                         : nullptr;
    if (bitmap == nullptr || bits == nullptr)
    {
        if (memory != nullptr)
            DeleteDC(memory);
        ShowWindow(caret->layer, SW_HIDE);
        return;
    }
    HGDIOBJ previous = SelectObject(memory, bitmap);
    draw_quad(caret, memory, bits, box);
    draw_sparks(caret, bits, box);
    SetWindowPos(caret->layer, HWND_TOP, box.left, box.top, size.cx, size.cy, SWP_NOACTIVATE);
    POINT origin = {0, 0};
    BLENDFUNCTION blend = {
        .BlendOp = AC_SRC_OVER, .SourceConstantAlpha = 255, .AlphaFormat = AC_SRC_ALPHA};
    UpdateLayeredWindow(caret->layer, nullptr, nullptr, &size, memory, &origin, 0, &blend,
                        ULW_ALPHA);
    ShowWindow(caret->layer, SW_SHOWNA);
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

/* 1 こま進める。delta は前のこまからのミリ秒。 */
static void advance(struct note_pane_caret *_Nonnull caret, unsigned delta)
{
    caret->glide_elapsed += delta;
    bool moving = caret_glide_advance(&caret->track, caret->glide_elapsed, caret->effects.duration);
    for (size_t at = 0; at < caret_spark_bursts; ++at)
    {
        caret->bursts[at].age += delta;
        caret->bursts[at].live = caret->bursts[at].live && caret->bursts[at].age < caret_spark_life;
    }
    if (!moving)
        show_system_caret(caret);
    if (!moving && !any_burst(caret))
    {
        settle(caret);
        return;
    }
    render(caret);
}

static void CALLBACK frame(HWND window, UINT message, UINT_PTR timer, DWORD tick)
{
    (void)message;
    struct note_pane_caret *_Nullable caret =
        (struct note_pane_caret *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (caret == nullptr || timer != frame_timer_id || !caret->ticking)
        return;
    DWORD delta = caret->tick_known ? tick - caret->tick : frame_interval;
    caret->tick = tick;
    caret->tick_known = true;
    advance(caret, (unsigned)delta);
}

static LRESULT CALLBACK layer_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCHITTEST)
        return HTTRANSPARENT;
    return DefWindowProcW(window, message, wparam, lparam);
}

/* 子窓は初めて描くときに作る。透ける子窓は「Windows 8 以降に対応」と宣言した exe でだけ作れる。
 * 作れない所では何も描かず、システムのキャレットのままにする。 */
static bool layer_ready(struct note_pane_caret *_Nonnull caret)
{
    if (caret->layer != nullptr)
        return true;
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW existing = {.cbSize = sizeof existing};
    if (!GetClassInfoExW(instance, layer_class, &existing))
    {
        WNDCLASSEXW described = {.cbSize = sizeof described,
                                 .lpfnWndProc = layer_procedure,
                                 .hInstance = instance,
                                 .lpszClassName = layer_class};
        if (RegisterClassExW(&described) == 0)
            return false;
    }
    caret->layer =
        CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, layer_class, L"",
                        WS_CHILD, 0, 0, 0, 0, caret->window, nullptr, instance, nullptr);
    if (caret->layer != nullptr)
        SetWindowLongPtrW(caret->layer, GWLP_USERDATA, (LONG_PTR)caret);
    return caret->layer != nullptr;
}

static bool start_frames(struct note_pane_caret *_Nonnull caret)
{
    if (caret->ticking)
        return true;
    if (!layer_ready(caret) || SetTimer(caret->layer, frame_timer_id, frame_interval, frame) == 0)
        return false;
    caret->ticking = true;
    caret->tick_known = false;
    return true;
}

/* この窓が持つシステムのキャレットの矩形（欄の中の画素）。鍵が無い・キャレットが無ければ false。 */
static bool caret_rect(const struct note_pane_caret *_Nonnull caret, RECT *_Nonnull out)
{
    GUITHREADINFO info = {.cbSize = sizeof info};
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &info) || info.hwndCaret != caret->window)
        return false;
    *out = info.rcCaret;
    return !IsRectEmpty(out);
}

static bool scrolled(struct note_pane_caret *_Nonnull caret)
{
    POINT place = {0, 0};
    SendMessageW(caret->window, EM_GETSCROLLPOS, 0, (LPARAM)&place);
    bool moved = place.y != caret->scroll_y;
    caret->scroll_y = place.y;
    return moved;
}

static void burst(struct note_pane_caret *_Nonnull caret, RECT rect)
{
    if (!start_frames(caret))
        return;
    struct caret_spark_burst *slot = &caret->bursts[caret->next_burst];
    caret->next_burst = (caret->next_burst + 1) % caret_spark_bursts;
    slot->origin = (struct caret_point){(float)(rect.left + rect.right) / 2.0F,
                                        (float)(rect.top + rect.bottom) / 2.0F};
    slot->serial = caret->serial++;
    slot->age = 0;
    slot->live = true;
}

/* 動きを始める。システムのキャレットを隠し、始まりの形（元の位置）をすぐに描いて代わりにする。
 * 子窓や時計を用意できなければ動かさない。 */
static void begin_glide(struct note_pane_caret *_Nonnull caret)
{
    caret->glide_elapsed = 0;
    caret->track.moving = start_frames(caret);
    if (!caret->track.moving)
        return;
    if (!caret->hidden)
        caret->hidden = HideCaret(caret->window) != 0;
    render(caret);
}

/* いまのキャレットの位置を見て、動きを始める・置き直す。 */
static void follow(struct note_pane_caret *_Nonnull caret, bool still, bool typed)
{
    RECT rect = {0};
    if (!caret_rect(caret, &rect))
    {
        settle(caret);
        caret->track.placed = false;
        return;
    }
    bool jump = scrolled(caret) || still || !caret->effects.motion;
    struct caret_quad quad =
        caret_glide_rect((float)rect.left, (float)rect.top, (float)rect.right, (float)rect.bottom);
    if (caret_glide_aim(&caret->track, &quad, jump))
        begin_glide(caret);
    if (!caret->track.moving)
        show_system_caret(caret);
    if (typed && caret->effects.sparks)
        burst(caret, rect);
}

enum note_pane_outcome note_pane_caret_create(HWND _Nonnull window,
                                              struct note_pane_caret *_Nullable *_Nonnull out)
{
    struct note_pane_caret *_Nullable caret = calloc(1, sizeof *caret);
    if (caret == nullptr)
        return NOTE_PANE_OUT_OF_MEMORY;
    caret->window = window;
    caret->effects.duration = caret_glide_time_default;
    *out = caret;
    return NOTE_PANE_CREATED;
}

void note_pane_caret_destroy(struct note_pane_caret *_Nullable caret)
{
    if (caret == nullptr)
        return;
    settle(caret);
    if (caret->layer != nullptr)
    {
        SetWindowLongPtrW(caret->layer, GWLP_USERDATA, 0);
        DestroyWindow(caret->layer);
    }
    free(caret);
}

void note_pane_caret_palette(struct note_pane_caret *_Nonnull caret,
                             const struct theme_palette *_Nonnull theme)
{
    caret->ink = color_of(theme->editor_text);
    caret->tint = color_of(theme->chip_background);
}

void note_pane_caret_effects(struct note_pane_caret *_Nonnull caret, struct caret_effects effects)
{
    /* 見せ方が変わったら、途中の動きと粒はやめて、次の位置から数え直す。 */
    caret->effects = effects;
    settle(caret);
    caret->track.placed = false;
}

void note_pane_caret_reset(struct note_pane_caret *_Nonnull caret)
{
    settle(caret);
    caret->track.placed = false;
}

static bool watches(UINT message, WPARAM wparam)
{
    if (message == WM_MOUSEMOVE && (wparam & MK_LBUTTON) == 0)
        return false;
    for (size_t at = 0; at < sizeof watched / sizeof watched[0]; ++at)
    {
        if (watched[at] == message)
            return true;
    }
    return false;
}

void note_pane_caret_after(struct note_pane_caret *_Nonnull caret, UINT message, WPARAM wparam,
                           bool composing)
{
    if ((!caret->effects.motion && !caret->effects.sparks) || !watches(message, wparam))
        return;
    if (message == WM_SETFOCUS)
        caret->track.placed = false;
    bool writable = (GetWindowLongW(caret->window, GWL_STYLE) & ES_READONLY) == 0;
    bool typed = message == WM_CHAR && wparam >= L' ' && writable && !composing;
    follow(caret, composing, typed);
}
