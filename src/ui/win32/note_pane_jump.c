#include "note_pane_jump.h"
#include "jump_label.h"
#include "theme_palette.h"
#include <stdlib.h>

/* 設計の寸法（96 DPI・100% での px）。倍率と DPI を掛けて使う。 */
constexpr int label_font = 13;
constexpr int label_inset = 4;
constexpr BYTE dim_alpha = 150;

struct note_pane_jump
{
    HWND _Nonnull window;
    ITextDocument *_Nullable document; /* 借用。次の attach まで有効。 */
    COLORREF face;                     /* 札の地 */
    COLORREF ink;                      /* 札の字 */
    COLORREF typed_ink;                /* もう打った字 */
    COLORREF veil;                     /* 本文を暗くする色（本文の地） */
    bool dims;                         /* 高コントラストでは暗くしない */
    bool active;
    bool second; /* 2 段目（選んだ行の語）を出している */
    int zoom_percent;
    size_t count;
    LONG places[jump_label_capacity];
    char typed[jump_label_longest];
    size_t typed_length;
    HFONT _Nullable font;
    int font_height;
    HWND _Nullable layer; /* 札を載せる、透ける子窓。出ているあいだだけ見える。 */
};

static void render(struct note_pane_jump *_Nonnull jump);

static COLORREF to_color(struct rgb_color color)
{
    return RGB(color.red, color.green, color.blue);
}

static COLORREF mix(COLORREF from, COLORREF to)
{
    return RGB((GetRValue(from) + GetRValue(to)) / 2, (GetGValue(from) + GetGValue(to)) / 2,
               (GetBValue(from) + GetBValue(to)) / 2);
}

/* 札を載せる子窓。本文の窓の子で、画素ごとの透け（UpdateLayeredWindow）で重なる。入力は受けず、
 * 押した所は下の本文へ抜ける。RichEdit の描画とは別に合成されるので、本文が描き直されても消えない。
 */
static const wchar_t layer_class[] = L"NeNeFolioJumpLabels";

static LRESULT CALLBACK layer_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NCHITTEST)
        return HTTRANSPARENT;
    return DefWindowProcW(window, message, wparam, lparam);
}

static HWND _Nullable create_layer(HWND _Nonnull parent)
{
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW existing = {.cbSize = sizeof existing};
    if (!GetClassInfoExW(instance, layer_class, &existing))
    {
        WNDCLASSEXW described = {.cbSize = sizeof described,
                                 .lpfnWndProc = layer_procedure,
                                 .hInstance = instance,
                                 .lpszClassName = layer_class};
        if (RegisterClassExW(&described) == 0)
            return nullptr;
    }
    return CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, layer_class, L"",
                           WS_CHILD, 0, 0, 0, 0, parent, nullptr, instance, nullptr);
}

enum note_pane_outcome note_pane_jump_create(HWND _Nonnull window,
                                             struct note_pane_jump *_Nullable *_Nonnull out)
{
    struct note_pane_jump *_Nullable jump = calloc(1, sizeof *jump);
    if (jump == nullptr)
        return NOTE_PANE_OUT_OF_MEMORY;
    jump->window = window;
    jump->zoom_percent = 100;
    *out = jump;
    return NOTE_PANE_CREATED;
}

void note_pane_jump_destroy(struct note_pane_jump *_Nullable jump)
{
    if (jump == nullptr)
        return;
    if (jump->font != nullptr)
        DeleteObject(jump->font);
    if (jump->layer != nullptr)
        DestroyWindow(jump->layer);
    free(jump);
}

void note_pane_jump_palette(struct note_pane_jump *_Nonnull jump,
                            const struct theme_palette *_Nonnull theme)
{
    bool high = theme->contrast == FOLIO_CONTRAST_HIGH;
    jump->face = high ? GetSysColor(COLOR_HIGHLIGHT) : to_color(theme->chip_background);
    jump->ink = high ? GetSysColor(COLOR_HIGHLIGHTTEXT) : to_color(theme->chip_text);
    jump->typed_ink = mix(jump->face, jump->ink);
    jump->veil = to_color(theme->pane);
    jump->dims = !high;
    if (jump->active)
        render(jump);
}

void note_pane_jump_zoom(struct note_pane_jump *_Nonnull jump, int zoom_percent)
{
    jump->zoom_percent = zoom_percent > 0 ? zoom_percent : 100;
}

static void finish(struct note_pane_jump *_Nonnull jump)
{
    if (!jump->active)
        return;
    jump->active = false;
    jump->count = 0;
    jump->typed_length = 0;
    ShowCaret(jump->window);
    ShowWindow(jump->layer, SW_HIDE);
}

void note_pane_jump_attach(struct note_pane_jump *_Nonnull jump, ITextDocument *_Nullable document)
{
    finish(jump);
    jump->document = document;
}

bool note_pane_jump_active(const struct note_pane_jump *_Nonnull jump)
{
    return jump->active;
}

void note_pane_jump_cancel(struct note_pane_jump *_Nonnull jump)
{
    finish(jump);
}

static int scaled(const struct note_pane_jump *_Nonnull jump, int units)
{
    return MulDiv(MulDiv(units, (int)GetDpiForWindow(jump->window), 96), jump->zoom_percent, 100);
}

static LONG place_top(const struct note_pane_jump *_Nonnull jump, LONG place)
{
    POINTL point = {0};
    SendMessageW(jump->window, EM_POSFROMCHAR, (WPARAM)&point, place);
    return point.y;
}

/* 札より背の低い行（水平線など）。札を出すと隣の行の札に重なる。最後の行は低いと見なさない。 */
static bool low_line(const struct note_pane_jump *_Nonnull jump, LRESULT line, LONG top)
{
    LONG next = (LONG)SendMessageW(jump->window, EM_LINEINDEX, (WPARAM)(line + 1), 0);
    LONG tall = scaled(jump, label_font) + scaled(jump, label_inset);
    return next >= 0 && place_top(jump, next) - top < tall;
}

/* 1 段目: 上端が欄の中にある画面の行の頭。札より背の低い行は飛ばす。 */
static void collect_lines(struct note_pane_jump *_Nonnull jump)
{
    RECT client = {0};
    GetClientRect(jump->window, &client);
    LRESULT lines = SendMessageW(jump->window, EM_GETLINECOUNT, 0, 0);
    jump->count = 0;
    for (LRESULT line = SendMessageW(jump->window, EM_GETFIRSTVISIBLELINE, 0, 0);
         line < lines && jump->count < jump_label_capacity; ++line)
    {
        LONG place = (LONG)SendMessageW(jump->window, EM_LINEINDEX, (WPARAM)line, 0);
        LONG top = place_top(jump, place);
        if (place < 0 || top >= client.bottom)
            return;
        if (top >= 0 && !low_line(jump, line, top))
            jump->places[jump->count++] = place;
    }
}

/* 札 1 枚の幅（字数ぶん）。 */
static LONG label_width(const struct note_pane_jump *_Nonnull jump, size_t letters)
{
    return (LONG)(scaled(jump, label_font) * 62 / 100 * (int)letters +
                  2 * scaled(jump, label_inset));
}

/* 2 段目: 行の頭から終わりまでの語の頭（RichEdit の語の単位。`w` と同じ切れ目）。前の札に重なる
 * 語は飛ばす。 */
static void collect_words(struct note_pane_jump *_Nonnull jump, LONG start)
{
    jump->count = 0;
    ITextRange *_Nullable range = nullptr;
    if (jump->document == nullptr ||
        FAILED(jump->document->lpVtbl->Range(jump->document, start, start, &range)) ||
        range == nullptr)
        return;
    LRESULT line = SendMessageW(jump->window, EM_EXLINEFROMCHAR, 0, start);
    LONG end = (LONG)SendMessageW(jump->window, EM_LINEINDEX, (WPARAM)(line + 1), 0);
    LONG width = label_width(jump, jump_label_longest);
    LONG place = start;
    LONG free_from = LONG_MIN;
    while (jump->count < jump_label_capacity && (end < 0 || place < end))
    {
        POINTL point = {0};
        SendMessageW(jump->window, EM_POSFROMCHAR, (WPARAM)&point, place);
        if (point.x >= free_from)
        {
            jump->places[jump->count++] = place;
            free_from = point.x + width;
        }
        long moved = 0;
        LONG next = place;
        if (FAILED(range->lpVtbl->Move(range, tomWord, 1, &moved)) || moved != 1 ||
            FAILED(range->lpVtbl->GetStart(range, &next)) || next <= place)
            break;
        place = next;
    }
    range->lpVtbl->Release(range);
}

bool note_pane_jump_begin(struct note_pane_jump *_Nonnull jump)
{
    finish(jump);
    if (jump->document == nullptr)
        return false;
    /* 子窓は初めて札を出すときに作る。透ける子窓は Windows 8 以降の対応を宣言した exe でだけ作れる
     * ので、作れない所（マニフェストの無い試験の exe など）では札を出さず、本文の窓は作れる。 */
    if (jump->layer == nullptr)
        jump->layer = create_layer(jump->window);
    if (jump->layer == nullptr)
        return false;
    collect_lines(jump);
    if (jump->count == 0)
        return false;
    jump->active = true;
    jump->second = false;
    jump->typed_length = 0;
    HideCaret(jump->window);
    render(jump);
    return true;
}

/* 行が決まった。語が 2 つ以上あれば 2 段目へ、無ければその行の頭で着く。 */
static enum note_pane_jump_step chosen(struct note_pane_jump *_Nonnull jump, LONG place,
                                       LONG *_Nonnull out)
{
    if (!jump->second)
    {
        collect_words(jump, place);
        if (jump->count > 1)
        {
            jump->second = true;
            jump->typed_length = 0;
            render(jump);
            return NOTE_PANE_JUMP_WAITING;
        }
    }
    *out = place;
    finish(jump);
    return NOTE_PANE_JUMP_ARRIVED;
}

enum note_pane_jump_step note_pane_jump_key(struct note_pane_jump *_Nonnull jump, char letter,
                                            LONG *_Nonnull place)
{
    if (!jump->active || jump->typed_length >= jump_label_longest)
    {
        finish(jump);
        return NOTE_PANE_JUMP_CANCELLED;
    }
    jump->typed[jump->typed_length++] = letter;
    size_t index = 0;
    switch (jump_label_find(jump->count, jump->typed, jump->typed_length, &index))
    {
    case JUMP_LABEL_NONE:
        finish(jump);
        return NOTE_PANE_JUMP_CANCELLED;
    case JUMP_LABEL_PARTIAL:
        render(jump);
        return NOTE_PANE_JUMP_WAITING;
    case JUMP_LABEL_EXACT:
        return chosen(jump, jump->places[index], place);
    }
    return NOTE_PANE_JUMP_CANCELLED;
}

static HFONT _Nullable label_face(struct note_pane_jump *_Nonnull jump)
{
    int height = scaled(jump, label_font);
    if (jump->font != nullptr && jump->font_height == height)
        return jump->font;
    if (jump->font != nullptr)
        DeleteObject(jump->font);
    jump->font = CreateFontW(-height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             FIXED_PITCH | FF_MODERN, L"Consolas");
    jump->font_height = height;
    return jump->font;
}

/* 文字位置の行の下端（欄の中の画素）。分からなければ上端＋札の高さ。 */
static LONG place_bottom(const struct note_pane_jump *_Nonnull jump, LONG place, LONG top)
{
    LONG fallback = top + scaled(jump, label_font) + 2 * scaled(jump, label_inset);
    ITextRange *_Nullable range = nullptr;
    if (jump->document == nullptr ||
        FAILED(jump->document->lpVtbl->Range(jump->document, place, place, &range)) ||
        range == nullptr)
        return fallback;
    LONG left = 0;
    LONG bottom = fallback;
    if (range->lpVtbl->GetPoint(range,
                                tomStart | TA_BOTTOM | TA_LEFT | tomClientCoord | tomAllowOffClient,
                                &left, &bottom) != S_OK)
        bottom = fallback;
    range->lpVtbl->Release(range);
    return bottom;
}

/* 札 1 枚を描き、塗った矩形を box へ入れる。打った字に合わない札は描かずに false。 */
static bool paint_label(const struct note_pane_jump *_Nonnull jump, HDC _Nonnull device,
                        size_t index, RECT *_Nonnull out)
{
    char text[jump_label_longest + 1] = {0};
    jump_label_text(jump->count, index, text);
    size_t letters = jump_label_width(jump->count);
    for (size_t at = 0; at < jump->typed_length; ++at)
    {
        if (text[at] != jump->typed[at])
            return false;
    }
    POINTL point = {0};
    SendMessageW(jump->window, EM_POSFROMCHAR, (WPARAM)&point, jump->places[index]);
    LONG bottom = place_bottom(jump, jump->places[index], point.y);
    LONG height = scaled(jump, label_font) + scaled(jump, label_inset);
    LONG top = point.y + (bottom - point.y - height) / 2;
    RECT box = {point.x, top, point.x + label_width(jump, letters), top + height};
    HBRUSH brush = CreateSolidBrush(jump->face);
    if (brush == nullptr)
        return false;
    FillRect(device, &box, brush);
    DeleteObject(brush);
    wchar_t wide[jump_label_longest] = {0};
    for (size_t at = 0; at < letters; ++at)
        wide[at] = (wchar_t)text[at];
    SIZE typed = {0};
    GetTextExtentPoint32W(device, wide, (int)jump->typed_length, &typed);
    LONG x = box.left + scaled(jump, label_inset);
    LONG y = box.top + (height - scaled(jump, label_font)) / 2 - 1;
    SetTextColor(device, jump->typed_ink);
    TextOutW(device, x, y, wide, (int)jump->typed_length);
    SetTextColor(device, jump->ink);
    TextOutW(device, x + typed.cx, y, wide + jump->typed_length,
             (int)(letters - jump->typed_length));
    *out = box;
    return true;
}

/* 画素の列（上から下・BGRA・乗算済み）を、本文の地の色の半透明で埋める。暗くしないなら透明。 */
static void veil(const struct note_pane_jump *_Nonnull jump, DWORD *_Nonnull pixels, size_t count)
{
    DWORD alpha = jump->dims ? dim_alpha : 0;
    DWORD value = alpha << 24 | (GetRValue(jump->veil) * alpha / 255) << 16 |
                  (GetGValue(jump->veil) * alpha / 255) << 8 | GetBValue(jump->veil) * alpha / 255;
    for (size_t index = 0; index < count; ++index)
        pixels[index] = value;
}

/* GDI が塗った札の矩形は透けの値が 0 のままなので、透けない値へ直す。 */
static void opaque(DWORD *_Nonnull pixels, SIZE size, RECT box)
{
    LONG left = box.left < 0 ? 0 : box.left;
    LONG top = box.top < 0 ? 0 : box.top;
    LONG right = box.right > size.cx ? size.cx : box.right;
    LONG bottom = box.bottom > size.cy ? size.cy : box.bottom;
    for (LONG y = top; y < bottom; ++y)
    {
        for (LONG x = left; x < right; ++x)
            pixels[(size_t)y * (size_t)size.cx + (size_t)x] |= 0xFF000000U;
    }
}

static void draw_labels(struct note_pane_jump *_Nonnull jump, HDC _Nonnull memory,
                        DWORD *_Nonnull pixels, SIZE size)
{
    HFONT _Nullable font = label_face(jump);
    if (font != nullptr)
        SelectObject(memory, font);
    SetBkMode(memory, TRANSPARENT);
    for (size_t index = 0; index < jump->count; ++index)
    {
        RECT box = {0};
        if (paint_label(jump, memory, index, &box))
            opaque(pixels, size, box);
    }
}

/* いまの段の絵を作って、子窓へ渡す。作れなければ子窓を隠す（札の字は効いたまま）。 */
static void render(struct note_pane_jump *_Nonnull jump)
{
    RECT client = {0};
    GetClientRect(jump->window, &client);
    SIZE size = {client.right, client.bottom};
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
        ShowWindow(jump->layer, SW_HIDE);
        return;
    }
    HGDIOBJ previous = SelectObject(memory, bitmap);
    veil(jump, bits, (size_t)size.cx * (size_t)size.cy);
    draw_labels(jump, memory, bits, size);
    GdiFlush();
    SetWindowPos(jump->layer, HWND_TOP, 0, 0, size.cx, size.cy, SWP_NOACTIVATE);
    POINT origin = {0, 0};
    BLENDFUNCTION blend = {
        .BlendOp = AC_SRC_OVER, .SourceConstantAlpha = 255, .AlphaFormat = AC_SRC_ALPHA};
    UpdateLayeredWindow(jump->layer, nullptr, nullptr, &size, memory, &origin, 0, &blend,
                        ULW_ALPHA);
    ShowWindow(jump->layer, SW_SHOWNA);
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
}
