#include "note_pane_quiet_link.h"
#include "note_pane_links.h"
#include <stdlib.h>
#include <wchar.h>

struct note_pane_quiet_link
{
    HWND _Nonnull window;
    const struct note_pane_links *_Nullable links; /* 借用。次の attach まで有効。 */
    COLORREF ground;
    HFONT _Nullable font; /* 最後に計った書体。face と高さが同じなら使い回す。 */
    wchar_t face[LF_FACESIZE];
    int height;
    ITextDocument *_Nullable document; /* 描いている間だけ借りる。 */
};

static const IID document_id = {
    0x8CC497C0, 0xA1DF, 0x11CE, {0x80, 0x98, 0x00, 0xAA, 0x00, 0x47, 0xBE, 0x5D}};

enum note_pane_outcome
note_pane_quiet_link_create(HWND _Nonnull window,
                            struct note_pane_quiet_link *_Nullable *_Nonnull out)
{
    struct note_pane_quiet_link *_Nullable quiet = calloc(1, sizeof *quiet);
    if (quiet == nullptr)
        return NOTE_PANE_OUT_OF_MEMORY;
    quiet->window = window;
    *out = quiet;
    return NOTE_PANE_CREATED;
}

void note_pane_quiet_link_destroy(struct note_pane_quiet_link *_Nullable quiet)
{
    if (quiet != nullptr && quiet->font != nullptr)
        DeleteObject(quiet->font);
    free(quiet);
}

void note_pane_quiet_link_ground(struct note_pane_quiet_link *_Nonnull quiet, COLORREF ground)
{
    quiet->ground = ground;
}

void note_pane_quiet_link_attach(struct note_pane_quiet_link *_Nonnull quiet,
                                 const struct note_pane_links *_Nullable links)
{
    quiet->links = links;
}

static ITextDocument *_Nullable document_of(HWND _Nonnull window)
{
    IUnknown *_Nullable unknown = nullptr;
    SendMessageW(window, EM_GETOLEINTERFACE, 0, (LPARAM)&unknown);
    if (unknown == nullptr)
        return nullptr;
    /* QueryInterfaceの出力はvoid**で受け、SDKの型へ直ちに写すWin32境界（C-006）。 */
    void *_Nullable result = nullptr;
    HRESULT queried = unknown->lpVtbl->QueryInterface(unknown, &document_id, &result);
    unknown->lpVtbl->Release(unknown);
    return FAILED(queried) ? nullptr : result;
}

/* 本文の表示倍率（EM_SETZOOM）。字の高さへ掛ける。 */
static void zoom_of(HWND _Nonnull window, int *_Nonnull numerator, int *_Nonnull denominator)
{
    *numerator = 0;
    *denominator = 0;
    SendMessageW(window, EM_GETZOOM, (WPARAM)numerator, (LPARAM)denominator);
    if (*numerator <= 0 || *denominator <= 0)
        *numerator = *denominator = 1;
}

/* 区間の書体を、画面の画素での高さで作る（作れなければ nullptr）。 */
static HFONT _Nullable range_font(struct note_pane_quiet_link *_Nonnull quiet,
                                  ITextRange *_Nonnull range)
{
    ITextFont *_Nullable font = nullptr;
    if (FAILED(range->lpVtbl->GetFont(range, &font)) || font == nullptr)
        return nullptr;
    BSTR _Nullable name = nullptr;
    float points = 0;
    bool read = SUCCEEDED(font->lpVtbl->GetName(font, &name)) && name != nullptr &&
                SUCCEEDED(font->lpVtbl->GetSize(font, &points)) && points > 0;
    font->lpVtbl->Release(font);
    int numerator = 1;
    int denominator = 1;
    zoom_of(quiet->window, &numerator, &denominator);
    int height = read ? -MulDiv(MulDiv((int)(points * 20.0F + 0.5F),
                                       (int)GetDpiForWindow(quiet->window), 1440),
                                numerator, denominator)
                      : 0;
    if (read && (quiet->font == nullptr || quiet->height != height ||
                 wcsncmp(quiet->face, name, LF_FACESIZE) != 0))
    {
        if (quiet->font != nullptr)
            DeleteObject(quiet->font);
        (void)wcsncpy_s(quiet->face, LF_FACESIZE, name, _TRUNCATE);
        quiet->height = height;
        quiet->font = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, quiet->face);
    }
    SysFreeString(name);
    return read ? quiet->font : nullptr;
}

/* 書体の下線の位置（基線から上向き）と太さ。計れなければ false。 */
static bool underline_metrics(HDC _Nonnull device, HFONT _Nonnull font, int *_Nonnull position,
                              int *_Nonnull size)
{
    HGDIOBJ previous = SelectObject(device, font);
    OUTLINETEXTMETRICW metrics = {.otmSize = sizeof metrics};
    bool read = GetOutlineTextMetricsW(device, sizeof metrics, &metrics) != 0;
    SelectObject(device, previous);
    *position = read ? metrics.otmsUnderscorePosition : 0;
    *size = read && metrics.otmsUnderscoreSize > 0 ? (int)metrics.otmsUnderscoreSize : 1;
    return read;
}

/* 区間の始まりと終わりの基線上の点（窓の座標）。1 行に収まらなければ false。 */
static bool run_baseline(ITextRange *_Nonnull range, LONG *_Nonnull left, LONG *_Nonnull right,
                         LONG *_Nonnull baseline)
{
    LONG end_baseline = 0;
    return range->lpVtbl->GetPoint(range, tomStart | TA_BASELINE | TA_LEFT | tomClientCoord, left,
                                   baseline) == S_OK &&
           range->lpVtbl->GetPoint(range, tomEnd | TA_BASELINE | TA_LEFT | tomClientCoord, right,
                                   &end_baseline) == S_OK &&
           end_baseline == *baseline && *right > *left;
}

/* 区間の下線の帯（窓の座標）。画面に掛からない・計れないときは false。 */
static bool underline_band(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nonnull device,
                           CHARRANGE run, RECT *_Nonnull out)
{
    ITextRange *_Nullable range = nullptr;
    ITextDocument *_Nullable document = quiet->document;
    if (document == nullptr ||
        FAILED(document->lpVtbl->Range(document, run.cpMin, run.cpMax, &range)) || range == nullptr)
        return false;
    LONG left = 0;
    LONG right = 0;
    LONG baseline = 0;
    bool placed = run_baseline(range, &left, &right, &baseline);
    HFONT _Nullable font = placed ? range_font(quiet, range) : nullptr;
    range->lpVtbl->Release(range);
    int position = 0;
    int size = 1;
    if (font == nullptr || !underline_metrics(device, font, &position, &size))
        return false;
    *out = (RECT){left, baseline - position, right, baseline - position + size};
    RECT client;
    RECT shared;
    GetClientRect(quiet->window, &client);
    return IntersectRect(&shared, out, &client) != 0;
}

/* 選択の中（の一部）にある区間は RichEdit の描いたままにする。 */
static bool selected(HWND _Nonnull window, CHARRANGE run)
{
    CHARRANGE selection = {0};
    SendMessageW(window, EM_EXGETSEL, 0, (LPARAM)&selection);
    return selection.cpMin != selection.cpMax && selection.cpMin < run.cpMax &&
           selection.cpMax > run.cpMin;
}

static void paint_runs(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nonnull device)
{
    RECT client;
    GetClientRect(quiet->window, &client);
    POINTL top = {0, 0};
    POINTL bottom = {client.right, client.bottom};
    LONG first = (LONG)SendMessageW(quiet->window, EM_CHARFROMPOS, 0, (LPARAM)&top);
    LONG last = (LONG)SendMessageW(quiet->window, EM_CHARFROMPOS, 0, (LPARAM)&bottom);
    size_t count = note_pane_links_quiet_count(quiet->links);
    COLORREF previous = SetDCBrushColor(device, quiet->ground);
    for (size_t index = 0; index < count; ++index)
    {
        CHARRANGE run = note_pane_links_quiet(quiet->links, index);
        if (run.cpMin > last)
            break;
        RECT band;
        if (run.cpMax < first || selected(quiet->window, run) ||
            !underline_band(quiet, device, run, &band))
            continue;
        FillRect(device, &band, (HBRUSH)GetStockObject(DC_BRUSH));
    }
    SetDCBrushColor(device, previous);
}

void note_pane_quiet_link_paint(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nullable device)
{
    if (note_pane_links_quiet_count(quiet->links) == 0)
        return;
    ITextDocument *_Nullable document = document_of(quiet->window);
    if (document == nullptr)
        return;
    HDC _Nullable target = device != nullptr ? device : GetDC(quiet->window);
    if (target != nullptr)
    {
        bool hidden = device == nullptr && HideCaret(quiet->window);
        quiet->document = document;
        paint_runs(quiet, target);
        quiet->document = nullptr;
        if (hidden)
            ShowCaret(quiet->window);
        if (device == nullptr)
            ReleaseDC(quiet->window, target);
    }
    document->lpVtbl->Release(document);
}

void note_pane_quiet_link_input(struct note_pane_quiet_link *_Nonnull quiet, UINT message,
                                WPARAM wparam)
{
    if (note_pane_links_quiet_count(quiet->links) == 0)
        return;
    switch (message)
    {
    case WM_MOUSEMOVE:
        if ((wparam & MK_LBUTTON) == 0)
            return;
        break;
    /* 選択・キャレット・スクロールが動く入力。RichEdit が WM_PAINT を経ずに描いても戻す。 */
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_MOUSEWHEEL:
    case WM_VSCROLL:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case EM_SETSEL:
    case EM_EXSETSEL:
    case EM_SETSCROLLPOS:
        break;
    default:
        return; /* Open Win32 message set. */
    }
    note_pane_quiet_link_paint(quiet, nullptr);
}
