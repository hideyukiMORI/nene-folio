#include "note_pane_month.h"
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
constexpr int edge = 12; /* 縁から中身まで */
constexpr int title_height = 32;
constexpr int arrow_width = 28; /* 題の右の ‹ と › の当たり */
constexpr int weekday_height = 22;
constexpr int cell_height = 28;
constexpr int cell_width = 34; /* いちばん狭いとき。案内の行が広ければ升も広がる */
constexpr int cell_inset = 3;  /* 升の中の、選択の面までの上下 */
constexpr int hint_height = 20;
constexpr int hint_gap = 5; /* 升と線、線と案内、案内と縁 */
constexpr int line_gap = 2; /* キャレットの行と月の間 */
constexpr int today_bar = 2;
constexpr int weeks = task_month_weeks;
constexpr int days = (int)note_pane_month_days;

struct note_pane_month
{
    HWND _Nonnull window;
    HWND _Nullable layer; /* 月を載せる子窓。出ているあいだだけ見える。 */
    struct folio_palette palette;
    struct note_pane_month_view view;
    RECT line; /* キャレットの行（本文の欄の中の画素） */
    bool active;
    SIZE size;      /* いま出ている絵の大きさ */
    LONG column;    /* 升の幅 */
    LONG grid_left; /* 升の左端 */
    size_t pressed; /* 押したままの所。無ければ note_pane_month_nothing */
    HFONT _Nullable words;
};

constexpr size_t note_pane_month_nothing = (size_t)-1;

static void render(struct note_pane_month *_Nonnull month);

static int scaled(const struct note_pane_month *_Nonnull month, int units)
{
    return MulDiv(units, (int)GetDpiForWindow(month->window), 96);
}

static LONG grid_top(const struct note_pane_month *_Nonnull month)
{
    return 1 + scaled(month, title_height) + scaled(month, weekday_height);
}

static RECT cell_rect(const struct note_pane_month *_Nonnull month, int cell)
{
    LONG height = scaled(month, cell_height);
    LONG left = month->grid_left + (cell % days) * month->column;
    LONG top = grid_top(month) + (cell / days) * height;
    return (RECT){left, top, left + month->column, top + height};
}

static RECT arrow_rect(const struct note_pane_month *_Nonnull month, bool next)
{
    LONG width = scaled(month, arrow_width);
    LONG right = month->size.cx - scaled(month, edge) + (next ? 0 : -width);
    return (RECT){right - width, 1, right, 1 + scaled(month, title_height)};
}

/* 絵の中の点が指すもの: 日のある升の番号、題の ‹（前の月）と ›（次の月）、どれでもなければ無し。 */
static size_t place_at(const struct note_pane_month *_Nonnull month, POINT point)
{
    RECT previous = arrow_rect(month, false);
    RECT next = arrow_rect(month, true);
    if (PtInRect(&previous, point))
        return (size_t)folio_month_press_previous;
    if (PtInRect(&next, point))
        return (size_t)folio_month_press_next;
    for (int cell = 0; cell < task_month_cells; ++cell)
    {
        RECT box = cell_rect(month, cell);
        if (PtInRect(&box, point))
            return month->view.cells[cell].number != 0 ? (size_t)cell : note_pane_month_nothing;
    }
    return note_pane_month_nothing;
}

/* 押して離した所を主窓へ知らせる。日を選ぶ・入れるのは主窓がメッセージの待ちの先頭で行う。 */
static void released(struct note_pane_month *_Nonnull month, POINT point)
{
    size_t place = place_at(month, point);
    bool chosen = month->active && place != note_pane_month_nothing && place == month->pressed;
    month->pressed = note_pane_month_nothing;
    if (chosen)
        PostMessageW(GetParent(month->window), folio_message_month_pressed, (WPARAM)place, 0);
}

static const wchar_t layer_class[] = L"NeNeFolioTaskMonth";

static LRESULT CALLBACK layer_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct note_pane_month *_Nullable month =
        (struct note_pane_month *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (month == nullptr)
        return DefWindowProcW(window, message, wparam, lparam);
    POINT point = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    switch (message)
    {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; /* 鍵は本文に残る */
    case WM_SETCURSOR:
        ui_pointer_show(UI_POINTER_ARROW);
        return TRUE;
    case WM_LBUTTONDOWN:
        month->pressed = place_at(month, point);
        return 0;
    case WM_LBUTTONUP:
        released(month, point);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam); /* Win32 messages are open. */
    }
}

static HWND _Nullable create_layer(struct note_pane_month *_Nonnull month)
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
                                 0, 0, month->window, nullptr, instance, nullptr);
    if (layer != nullptr)
        SetWindowLongPtrW(layer, GWLP_USERDATA, (LONG_PTR)month);
    return layer;
}

enum note_pane_outcome note_pane_month_create(HWND _Nonnull window,
                                              struct note_pane_month *_Nullable *_Nonnull out)
{
    struct note_pane_month *_Nullable month = calloc(1, sizeof *month);
    if (month == nullptr)
        return NOTE_PANE_OUT_OF_MEMORY;
    month->window = window;
    month->pressed = note_pane_month_nothing;
    *out = month;
    return NOTE_PANE_CREATED;
}

static void release_fonts(struct note_pane_month *_Nonnull month)
{
    if (month->words != nullptr)
        DeleteObject(month->words);
    month->words = nullptr;
}

void note_pane_month_destroy(struct note_pane_month *_Nullable month)
{
    if (month == nullptr)
        return;
    release_fonts(month);
    if (month->layer != nullptr)
        DestroyWindow(month->layer);
    free(month);
}

void note_pane_month_palette(struct note_pane_month *_Nonnull month,
                             const struct theme_palette *_Nonnull theme)
{
    month->palette = folio_palette_from(theme);
    if (month->active)
        render(month);
}

bool note_pane_month_active(const struct note_pane_month *_Nonnull month)
{
    return month->active;
}

void note_pane_month_cancel(struct note_pane_month *_Nonnull month)
{
    if (!month->active)
        return;
    month->active = false;
    month->pressed = note_pane_month_nothing;
    ShowWindow(month->layer, SW_HIDE);
}

/* 題・曜日・日の数字・案内は、どれも言語ごとの書体（メニューと同じ）。出すたびに作り直す: 言語と
 * DPI は出ているあいだ変わらない（変われば本文の大きさが変わり、月は消える）。 */
static void make_fonts(struct note_pane_month *_Nonnull month)
{
    release_fonts(month);
    wchar_t face[LF_FACESIZE];
    ui_face_for(month->view.language, face);
    month->words = CreateFontW(-scaled(month, word_font), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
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

/* 中身の幅: 升 7 つ、題と 2 つの矢印、案内の 2 行のうち、いちばん広いもの。 */
static LONG content_width(const struct note_pane_month *_Nonnull month, HDC _Nonnull device)
{
    LONG widest = days * scaled(month, cell_width);
    LONG title = text_width(device, month->words, month->view.title) +
                 2 * scaled(month, arrow_width) + scaled(month, edge);
    widest = title > widest ? title : widest;
    for (size_t row = 0; row < note_pane_month_hints; ++row)
    {
        LONG hint = text_width(device, month->words, month->view.hints[row]);
        widest = hint > widest ? hint : widest;
    }
    return widest;
}

static LONG month_height(const struct note_pane_month *_Nonnull month)
{
    return grid_top(month) + weeks * scaled(month, cell_height) + 3 * scaled(month, hint_gap) + 1 +
           (LONG)note_pane_month_hints * scaled(month, hint_height) + 1;
}

/* 月の大きさを決め、升の幅と左端を覚える。本文の欄より広くも高くもしない。 */
static void measure(struct note_pane_month *_Nonnull month, HDC _Nonnull device, RECT client)
{
    LONG inside = content_width(month, device);
    LONG width = inside + 2 * scaled(month, edge);
    width = width < client.right ? width : client.right;
    inside = width - 2 * scaled(month, edge);
    LONG height = month_height(month);
    month->size = (SIZE){width, height < client.bottom ? height : client.bottom};
    month->column = inside > 0 ? inside / days : 0;
    month->grid_left = scaled(month, edge) + (inside - days * month->column) / 2;
}

/* 行の下にも上にも入らないときの左: キャレットの右、だめなら左、どちらも無理なら欄の右端。月は
 * 欄の下端に付くので、キャレットの行と重ならないように横へ逃がす。 */
static LONG beside_caret(const struct note_pane_month *_Nonnull month, RECT client)
{
    LONG gap = scaled(month, edge);
    if (month->line.left + gap + month->size.cx <= client.right)
        return month->line.left + gap;
    if (month->line.left - gap - month->size.cx >= 0)
        return month->line.left - gap - month->size.cx;
    return client.right - month->size.cx;
}

/* 月の左上（本文の欄の中の画素）。行の下、収まらなければ行の上で、左をキャレットに合わせ、欄の右
 * からはみ出すぶんは左へ寄せる。上下とも無理なら欄の下端で、キャレットの横。 */
static POINT month_origin(const struct note_pane_month *_Nonnull month, RECT client)
{
    LONG gap = scaled(month, line_gap);
    LONG left = month->line.left - scaled(month, edge);
    if (left + month->size.cx > client.right)
        left = client.right - month->size.cx;
    LONG top = month->line.bottom + gap;
    if (top + month->size.cy > client.bottom)
        top = month->line.top - gap - month->size.cy;
    if (top < 0)
    {
        top = client.bottom - month->size.cy;
        left = beside_caret(month, client);
    }
    return (POINT){left < 0 ? 0 : left, top < 0 ? 0 : top};
}

static void fill(HDC _Nonnull device, RECT box, COLORREF color)
{
    SetDCBrushColor(device, color);
    FillRect(device, &box, (HBRUSH)GetStockObject(DC_BRUSH));
}

static void draw_text(HDC _Nonnull device, const char16_t *_Nonnull text, RECT box, UINT side)
{
    DrawTextW(device, (const wchar_t *)text, -1, &box,
              side | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void draw_title(const struct note_pane_month *_Nonnull month, HDC _Nonnull device)
{
    RECT box = {scaled(month, edge), 1, month->size.cx - scaled(month, edge),
                1 + scaled(month, title_height)};
    if (month->words != nullptr)
        SelectObject(device, month->words);
    SetTextColor(device, month->palette.current_text);
    draw_text(device, month->view.title, box, DT_LEFT);
    draw_text(device, month->view.arrows[0], arrow_rect(month, false), DT_CENTER);
    draw_text(device, month->view.arrows[1], arrow_rect(month, true), DT_CENTER);
}

static void draw_weekdays(const struct note_pane_month *_Nonnull month, HDC _Nonnull device)
{
    LONG top = 1 + scaled(month, title_height);
    SetTextColor(device, month->palette.dialog_secondary);
    for (int day = 0; day < days; ++day)
    {
        LONG left = month->grid_left + day * month->column;
        RECT box = {left, top, left + month->column, top + scaled(month, weekday_height)};
        draw_text(device, month->view.weekdays[day], box, DT_CENTER);
    }
}

/* レンジの帯の色: 面の地に、選択の面の色を 3 割ほど重ねた色。明るい配色でも暗い配色でも、地とも
 * 選んでいる日の面とも見分けが付く。 */
static COLORREF band_color(const struct note_pane_month *_Nonnull month)
{
    COLORREF ground = month->palette.dialog_surface;
    COLORREF over = month->palette.selected_background;
    int red = (GetRValue(ground) * 13 + GetRValue(over) * 7) / 20;
    int green = (GetGValue(ground) * 13 + GetGValue(over) * 7) / 20;
    int blue = (GetBValue(ground) * 13 + GetBValue(over) * 7) / 20;
    return RGB(red, green, blue);
}

/* 升の地: レンジの帯（升の幅いっぱい）、その上に選んでいる日の面。レンジの始まりは枠で示す。 */
static void draw_cell_ground(const struct note_pane_month *_Nonnull month, HDC _Nonnull device,
                             const struct task_month_cell *_Nonnull cell, RECT box)
{
    RECT band = {box.left, box.top + scaled(month, cell_inset), box.right,
                 box.bottom - scaled(month, cell_inset)};
    RECT face = {band.left + 2, band.top, band.right - 2, band.bottom};
    if (cell->ranged)
        fill(device, band, band_color(month));
    if (cell->selected)
        fill(device, face, month->palette.selected_background);
    if (cell->anchor && !cell->selected)
    {
        SetDCBrushColor(device, month->palette.focus_item_line);
        FrameRect(device, &face, (HBRUSH)GetStockObject(DC_BRUSH));
    }
}

static COLORREF cell_ink(const struct note_pane_month *_Nonnull month,
                         const struct task_month_cell *_Nonnull cell)
{
    if (cell->selected)
        return month->palette.selected_text;
    return cell->outside ? month->palette.dialog_secondary : month->palette.current_text;
}

static void draw_cell(const struct note_pane_month *_Nonnull month, HDC _Nonnull device, int index)
{
    const struct task_month_cell *_Nonnull cell = &month->view.cells[index];
    if (cell->number == 0)
        return;
    RECT box = cell_rect(month, index);
    draw_cell_ground(month, device, cell, box);
    char16_t number[3] = {(char16_t)(u'0' + cell->number / 10),
                          (char16_t)(u'0' + cell->number % 10), 0};
    SetTextColor(device, cell_ink(month, cell));
    draw_text(device, cell->number < 10 ? number + 1 : number, box, DT_CENTER);
    if (cell->today)
    {
        LONG inset = month->column / 4;
        LONG bottom = box.bottom - scaled(month, cell_inset);
        RECT bar = {box.left + inset, bottom - scaled(month, today_bar), box.right - inset, bottom};
        fill(device, bar, cell_ink(month, cell));
    }
}

/* 升の下の 1px の線と、キーを言う薄い 2 行。 */
static void draw_hints(const struct note_pane_month *_Nonnull month, HDC _Nonnull device)
{
    LONG gap = scaled(month, hint_gap);
    LONG top = grid_top(month) + weeks * scaled(month, cell_height) + gap;
    fill(device, (RECT){1, top, month->size.cx - 1, top + 1}, month->palette.dialog_border);
    SetTextColor(device, month->palette.dialog_secondary);
    if (month->words != nullptr)
        SelectObject(device, month->words);
    top += 1 + gap;
    for (size_t row = 0; row < note_pane_month_hints; ++row)
    {
        RECT box = {scaled(month, edge), top, month->size.cx - scaled(month, edge),
                    top + scaled(month, hint_height)};
        draw_text(device, month->view.hints[row], box, DT_LEFT);
        top = box.bottom;
    }
}

static void draw_month(const struct note_pane_month *_Nonnull month, HDC _Nonnull device)
{
    ui_part_draw_surface(device, &month->palette, (RECT){0, 0, month->size.cx, month->size.cy});
    SetBkMode(device, TRANSPARENT);
    draw_title(month, device);
    draw_weekdays(month, device);
    for (int cell = 0; cell < task_month_cells; ++cell)
        draw_cell(month, device, cell);
    draw_hints(month, device);
}

/* GDI が塗った画素は透けの値が 0 のままなので、全部を透けない値へ直す。 */
static void opaque(DWORD *_Nonnull pixels, size_t count)
{
    for (size_t index = 0; index < count; ++index)
        pixels[index] |= 0xFF000000U;
}

/* 絵を子窓へ渡して見せる。 */
static void present(struct note_pane_month *_Nonnull month, HDC _Nonnull memory, POINT place)
{
    SIZE size = month->size;
    SetWindowPos(month->layer, HWND_TOP, place.x, place.y, size.cx, size.cy, SWP_NOACTIVATE);
    POINT origin = {0, 0};
    BLENDFUNCTION blend = {
        .BlendOp = AC_SRC_OVER, .SourceConstantAlpha = 255, .AlphaFormat = AC_SRC_ALPHA};
    UpdateLayeredWindow(month->layer, nullptr, nullptr, &size, memory, &origin, 0, &blend,
                        ULW_ALPHA);
    ShowWindow(month->layer, SW_SHOWNA);
}

/* いまの月の絵を作って、子窓へ渡す。作れなければ月をやめる（見えない月にキーを取らせない）。 */
static void render(struct note_pane_month *_Nonnull month)
{
    RECT client = {0};
    GetClientRect(month->window, &client);
    HDC memory = CreateCompatibleDC(nullptr);
    if (memory != nullptr)
        measure(month, memory, client);
    SIZE size = memory != nullptr ? month->size : (SIZE){0, 0};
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
        note_pane_month_cancel(month);
        return;
    }
    HGDIOBJ previous = SelectObject(memory, bitmap);
    HGDIOBJ font = GetCurrentObject(memory, OBJ_FONT);
    draw_month(month, memory);
    GdiFlush();
    opaque(bits, (size_t)size.cx * (size_t)size.cy);
    present(month, memory, month_origin(month, client));
    SelectObject(memory, font);
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

bool note_pane_month_begin(struct note_pane_month *_Nonnull month,
                           const struct note_pane_month_view *_Nonnull view, RECT line)
{
    note_pane_month_cancel(month);
    /* 子窓は初めて出すときに作る（透ける子窓は Windows 8 以降の対応を宣言した exe でだけ作れる。
     * note_pane_jump_begin と同じ）。 */
    if (month->layer == nullptr)
        month->layer = create_layer(month);
    if (month->layer == nullptr)
        return false;
    month->view = *view;
    month->line = line;
    month->pressed = note_pane_month_nothing;
    month->active = true;
    make_fonts(month);
    render(month);
    return month->active;
}

void note_pane_month_show(struct note_pane_month *_Nonnull month,
                          const struct note_pane_month_view *_Nonnull view)
{
    if (!month->active)
        return;
    month->view = *view;
    render(month);
}
