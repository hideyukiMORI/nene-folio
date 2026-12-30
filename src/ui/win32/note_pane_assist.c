#include "note_pane_assist.h"
#include "folio_message.h"
#include "folio_palette.h"
#include "theme_palette.h"
#include "ui_face.h"
#include "ui_part.h"
#include "ui_pointer.h"
#include <stdlib.h>
#include <windowsx.h>

/* 設計の寸法（96 DPI での px）。DPI を掛けて使う。本文の倍率は掛けない（メニューと同じ部品）。 */
constexpr int word_font = 11;
constexpr int mono_font = 11;
constexpr int row_height = ui_part_height;
constexpr int hint_height = 26;
constexpr int text_inset = 16; /* ui_part_draw_menu の字の inset */
constexpr int column_gap = 24;
constexpr int line_gap = 2; /* キャレットの行と一覧の間 */

struct note_pane_assist
{
    HWND _Nonnull window;
    HWND _Nullable layer; /* 一覧を載せる子窓。出ているあいだだけ見える。 */
    struct folio_palette palette;
    struct note_pane_assist_view view;
    RECT line; /* キャレットの行（本文の欄の中の画素） */
    bool active;
    size_t selected;
    size_t pressed; /* 押したままの行。無ければ行の数 */
    HFONT _Nullable words;
    HFONT _Nullable keys;
};

static void render(struct note_pane_assist *_Nonnull assist);

static int scaled(const struct note_pane_assist *_Nonnull assist, int units)
{
    return MulDiv(units, (int)GetDpiForWindow(assist->window), 96);
}

/* 一覧の中の点の行。行の外（縁・案内の行）は行の数。 */
static size_t row_at(const struct note_pane_assist *_Nonnull assist, LONG y)
{
    LONG height = scaled(assist, row_height);
    LONG top = 1;
    if (y < top || height <= 0)
        return assist->view.count;
    size_t row = (size_t)((y - top) / height);
    return row < assist->view.count ? row : assist->view.count;
}

/* 押して離した行を主窓へ知らせる。置き換えは主窓がメッセージの待ちの先頭で行う。 */
static void released(struct note_pane_assist *_Nonnull assist, LONG y)
{
    size_t row = row_at(assist, y);
    bool chosen = assist->active && row < assist->view.count && row == assist->pressed;
    assist->pressed = assist->view.count;
    if (chosen)
        PostMessageW(GetParent(assist->window), folio_message_assist_pressed, (WPARAM)row, 0);
}

static const wchar_t layer_class[] = L"NeNeFolioTaskAssist";

static LRESULT CALLBACK layer_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct note_pane_assist *_Nullable assist =
        (struct note_pane_assist *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (assist == nullptr)
        return DefWindowProcW(window, message, wparam, lparam);
    switch (message)
    {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; /* 鍵は本文に残る */
    case WM_SETCURSOR:
        ui_pointer_show(UI_POINTER_ARROW);
        return TRUE;
    case WM_LBUTTONDOWN:
        assist->pressed = row_at(assist, GET_Y_LPARAM(lparam));
        return 0;
    case WM_LBUTTONUP:
        released(assist, GET_Y_LPARAM(lparam));
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam); /* Win32 messages are open. */
    }
}

static HWND _Nullable create_layer(struct note_pane_assist *_Nonnull assist)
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
    HWND layer = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE, layer_class, L"", WS_CHILD, 0, 0,
                                 0, 0, assist->window, nullptr, instance, nullptr);
    if (layer != nullptr)
        SetWindowLongPtrW(layer, GWLP_USERDATA, (LONG_PTR)assist);
    return layer;
}

enum note_pane_outcome note_pane_assist_create(HWND _Nonnull window,
                                               struct note_pane_assist *_Nullable *_Nonnull out)
{
    struct note_pane_assist *_Nullable assist = calloc(1, sizeof *assist);
    if (assist == nullptr)
        return NOTE_PANE_OUT_OF_MEMORY;
    assist->window = window;
    *out = assist;
    return NOTE_PANE_CREATED;
}

static void release_fonts(struct note_pane_assist *_Nonnull assist)
{
    if (assist->words != nullptr)
        DeleteObject(assist->words);
    if (assist->keys != nullptr)
        DeleteObject(assist->keys);
    assist->words = nullptr;
    assist->keys = nullptr;
}

void note_pane_assist_destroy(struct note_pane_assist *_Nullable assist)
{
    if (assist == nullptr)
        return;
    release_fonts(assist);
    if (assist->layer != nullptr)
        DestroyWindow(assist->layer);
    free(assist);
}

void note_pane_assist_palette(struct note_pane_assist *_Nonnull assist,
                              const struct theme_palette *_Nonnull theme)
{
    assist->palette = folio_palette_from(theme);
    if (assist->active)
        render(assist);
}

bool note_pane_assist_active(const struct note_pane_assist *_Nonnull assist)
{
    return assist->active;
}

size_t note_pane_assist_selected(const struct note_pane_assist *_Nonnull assist)
{
    return assist->selected;
}

void note_pane_assist_cancel(struct note_pane_assist *_Nonnull assist)
{
    if (!assist->active)
        return;
    assist->active = false;
    ShowWindow(assist->layer, SW_HIDE);
}

/* 言葉は言語ごとの書体、入る字はキーと同じ等幅の書体（主窓のメニューと同じ選び方）。出すたびに
 * 作り直す: 言語と DPI は出ているあいだ変わらない（変われば本文の大きさが変わり、一覧は消える）。
 */
static void make_fonts(struct note_pane_assist *_Nonnull assist)
{
    release_fonts(assist);
    wchar_t face[LF_FACESIZE];
    ui_face_for(assist->view.language, face);
    assist->words = CreateFontW(-scaled(assist, word_font), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    int size = ui_face_mono(face, mono_font);
    assist->keys = CreateFontW(-scaled(assist, size), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static LONG text_width(HDC _Nonnull device, HFONT _Nullable font, const char16_t *_Nonnull text)
{
    if (font != nullptr)
        SelectObject(device, font);
    SIZE size = {0};
    GetTextExtentPoint32W(device, (const wchar_t *)text, lstrlenW((const wchar_t *)text), &size);
    return size.cx;
}

/* 言葉の列でいちばん広い幅。 */
static LONG label_column(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device)
{
    LONG widest = 0;
    for (size_t row = 0; row < assist->view.count; ++row)
    {
        LONG width = text_width(device, assist->words, assist->view.labels[row]);
        widest = width > widest ? width : widest;
    }
    return widest;
}

static LONG code_column(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device)
{
    LONG widest = 0;
    for (size_t row = 0; row < assist->view.count; ++row)
    {
        LONG width = text_width(device, assist->keys, assist->view.codes[row]);
        widest = width > widest ? width : widest;
    }
    return widest;
}

/* 一覧の大きさ: 行（言葉・間・入る字）と案内の行のうち広い方。本文の欄より広くはしない。 */
static SIZE list_size(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device,
                      RECT client)
{
    LONG inset = 2 * scaled(assist, text_inset);
    LONG rows = label_column(assist, device) + scaled(assist, column_gap) +
                code_column(assist, device) + inset;
    LONG hint = text_width(device, assist->words, assist->view.hint) + inset;
    LONG width = rows > hint ? rows : hint;
    LONG height =
        (LONG)assist->view.count * scaled(assist, row_height) + scaled(assist, hint_height) + 2;
    return (SIZE){width < client.right ? width : client.right,
                  height < client.bottom ? height : client.bottom};
}

/* 一覧の左上（本文の欄の中の画素）。行の下、収まらなければ行の上、どちらも無理なら欄の下端。字の
 * 始まりをキャレットに合わせ、欄の右からはみ出すぶんは左へ寄せる。 */
static POINT list_origin(const struct note_pane_assist *_Nonnull assist, SIZE size, RECT client)
{
    LONG gap = scaled(assist, line_gap);
    LONG left = assist->line.left - scaled(assist, text_inset);
    if (left + size.cx > client.right)
        left = client.right - size.cx;
    LONG top = assist->line.bottom + gap;
    if (top + size.cy > client.bottom)
        top = assist->line.top - gap - size.cy;
    if (top < 0)
        top = client.bottom - size.cy;
    return (POINT){left < 0 ? 0 : left, top};
}

static void draw_text(HDC _Nonnull device, const char16_t *_Nonnull text, RECT box, UINT side)
{
    DrawTextW(device, (const wchar_t *)text, -1, &box,
              side | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void draw_row(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device,
                     size_t row, LONG width)
{
    LONG height = scaled(assist, row_height);
    LONG top = 1 + (LONG)row * height;
    struct ui_part_menu_paint part = {.bounds = {1, top, width - 1, top + height},
                                      .dpi = GetDpiForWindow(assist->window),
                                      .selected = row == assist->selected,
                                      .enabled = true};
    struct ui_part_ink ink = ui_part_draw_menu(device, &assist->palette, &part);
    SetTextColor(device, part.selected ? ink.text : assist->palette.dialog_secondary);
    if (assist->keys != nullptr)
        SelectObject(device, assist->keys);
    draw_text(device, assist->view.codes[row], ink.label, DT_RIGHT);
    SetTextColor(device, ink.text);
    if (assist->words != nullptr)
        SelectObject(device, assist->words);
    draw_text(device, assist->view.labels[row], ink.label, DT_LEFT);
}

/* 行の下の 1px の線と、キーを言う薄い 1 行。 */
static void draw_hint(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device,
                      SIZE size)
{
    LONG top = 1 + (LONG)assist->view.count * scaled(assist, row_height);
    RECT rule = {1, top, size.cx - 1, top + 1};
    SetDCBrushColor(device, assist->palette.dialog_border);
    FillRect(device, &rule, (HBRUSH)GetStockObject(DC_BRUSH));
    RECT box = {scaled(assist, text_inset), top + 1, size.cx - scaled(assist, text_inset),
                size.cy - 1};
    SetTextColor(device, assist->palette.dialog_secondary);
    if (assist->words != nullptr)
        SelectObject(device, assist->words);
    draw_text(device, assist->view.hint, box, DT_LEFT);
}

static void draw_list(const struct note_pane_assist *_Nonnull assist, HDC _Nonnull device,
                      SIZE size)
{
    ui_part_draw_surface(device, &assist->palette, (RECT){0, 0, size.cx, size.cy});
    SetBkMode(device, TRANSPARENT);
    for (size_t row = 0; row < assist->view.count; ++row)
        draw_row(assist, device, row, size.cx);
    draw_hint(assist, device, size);
}

/* GDI が塗った画素は透けの値が 0 のままなので、全部を透けない値へ直す。 */
static void opaque(DWORD *_Nonnull pixels, size_t count)
{
    for (size_t index = 0; index < count; ++index)
        pixels[index] |= 0xFF000000U;
}

/* 絵を子窓へ渡して見せる。 */
static void present(struct note_pane_assist *_Nonnull assist, HDC _Nonnull memory, SIZE size,
                    POINT place)
{
    SetWindowPos(assist->layer, HWND_TOP, place.x, place.y, size.cx, size.cy, SWP_NOACTIVATE);
    POINT origin = {0, 0};
    BLENDFUNCTION blend = {
        .BlendOp = AC_SRC_OVER, .SourceConstantAlpha = 255, .AlphaFormat = AC_SRC_ALPHA};
    UpdateLayeredWindow(assist->layer, nullptr, nullptr, &size, memory, &origin, 0, &blend,
                        ULW_ALPHA);
    ShowWindow(assist->layer, SW_SHOWNA);
}

/* いまの一覧の絵を作って、子窓へ渡す。作れなければ一覧をやめる（見えない一覧にキーを取らせない）。
 */
static void render(struct note_pane_assist *_Nonnull assist)
{
    RECT client = {0};
    GetClientRect(assist->window, &client);
    HDC memory = CreateCompatibleDC(nullptr);
    SIZE size = memory != nullptr ? list_size(assist, memory, client) : (SIZE){0, 0};
    BITMAPINFO described = {.bmiHeader = {.biSize = sizeof described.bmiHeader,
                                          .biWidth = size.cx,
                                          .biHeight = -size.cy,
                                          .biPlanes = 1,
                                          .biBitCount = 32,
                                          .biCompression = BI_RGB}};
    void *_Nullable bits = nullptr;
    HBITMAP bitmap = size.cx > 0 && size.cy > 0
                         ? CreateDIBSection(memory, &described, DIB_RGB_COLORS, &bits, nullptr, 0)
                         : nullptr;
    if (bitmap == nullptr || bits == nullptr)
    {
        if (memory != nullptr)
            DeleteDC(memory);
        note_pane_assist_cancel(assist);
        return;
    }
    HGDIOBJ previous = SelectObject(memory, bitmap);
    HGDIOBJ font = GetCurrentObject(memory, OBJ_FONT);
    draw_list(assist, memory, size);
    GdiFlush();
    opaque(bits, (size_t)size.cx * (size_t)size.cy);
    present(assist, memory, size, list_origin(assist, size, client));
    SelectObject(memory, font);
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

bool note_pane_assist_begin(struct note_pane_assist *_Nonnull assist,
                            const struct note_pane_assist_view *_Nonnull view, RECT line)
{
    note_pane_assist_cancel(assist);
    if (view->count == 0 || view->count > note_pane_assist_rows)
        return false;
    /* 子窓は初めて出すときに作る（透ける子窓は Windows 8 以降の対応を宣言した exe でだけ作れる。
     * note_pane_jump_begin と同じ）。 */
    if (assist->layer == nullptr)
        assist->layer = create_layer(assist);
    if (assist->layer == nullptr)
        return false;
    assist->view = *view;
    assist->line = line;
    assist->selected = 0;
    assist->pressed = view->count;
    assist->active = true;
    make_fonts(assist);
    render(assist);
    return assist->active;
}

size_t note_pane_assist_move(struct note_pane_assist *_Nonnull assist, int rows)
{
    if (!assist->active)
        return assist->selected;
    size_t last = assist->view.count - 1;
    size_t wanted = assist->selected;
    if (rows < 0)
        wanted = wanted > (size_t)-rows ? wanted - (size_t)-rows : 0;
    else
        wanted = wanted + (size_t)rows < last ? wanted + (size_t)rows : last;
    if (wanted != assist->selected)
    {
        assist->selected = wanted;
        render(assist);
    }
    return assist->selected;
}
