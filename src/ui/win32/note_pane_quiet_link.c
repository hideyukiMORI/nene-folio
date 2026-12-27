#include "note_pane_quiet_link.h"
#include "note_pane_links.h"
#include "theme_palette.h"
#include <stdlib.h>
#include <wchar.h>

struct note_pane_quiet_link
{
    HWND _Nonnull window;
    const struct note_pane_links *_Nullable links; /* 借用。次の attach まで有効。 */
    COLORREF ground;
    bool enabled; /* 高コントラストでは飾らない（コピーの札と同じ・ADR0098） */
    /* 最後に計った書体と、その下線の計量。face と高さが同じなら計り直さない。 */
    HFONT _Nullable font;
    wchar_t face[LF_FACESIZE];
    int height;
    bool measured;
    int underline_position; /* 基線から上向き */
    int underline_size;
    /* 以下は 1 回の通しの間だけ持つ値（通しで 1 度だけ尋ねる）。 */
    HDC _Nullable device;
    ITextDocument *_Nullable document;
    int zoom_numerator;
    int zoom_denominator;
    int dpi;
    CHARRANGE selection;
    RECT client;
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
    quiet->enabled = true;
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

void note_pane_quiet_link_palette(struct note_pane_quiet_link *_Nonnull quiet,
                                  const struct theme_palette *_Nonnull theme)
{
    switch (theme->contrast)
    {
    case FOLIO_CONTRAST_STANDARD:
        quiet->enabled = true;
        return;
    case FOLIO_CONTRAST_HIGH:
        quiet->enabled = false;
        return;
    }
}

void note_pane_quiet_link_attach(struct note_pane_quiet_link *_Nonnull quiet,
                                 const struct note_pane_links *_Nullable links)
{
    quiet->links = links;
}

static size_t quiet_count(const struct note_pane_quiet_link *_Nonnull quiet)
{
    return quiet->enabled ? note_pane_links_quiet_count(quiet->links) : 0;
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

/* 通しで 1 度だけ尋ねる値: 表示倍率（EM_SETZOOM）・DPI・選択・窓の大きさ。 */
static void begin_pass(struct note_pane_quiet_link *_Nonnull quiet)
{
    quiet->zoom_numerator = 0;
    quiet->zoom_denominator = 0;
    SendMessageW(quiet->window, EM_GETZOOM, (WPARAM)&quiet->zoom_numerator,
                 (LPARAM)&quiet->zoom_denominator);
    if (quiet->zoom_numerator <= 0 || quiet->zoom_denominator <= 0)
        quiet->zoom_numerator = quiet->zoom_denominator = 1;
    quiet->dpi = (int)GetDpiForWindow(quiet->window);
    quiet->selection = (CHARRANGE){0, 0};
    SendMessageW(quiet->window, EM_EXGETSEL, 0, (LPARAM)&quiet->selection);
    GetClientRect(quiet->window, &quiet->client);
}

/* 下線の位置と太さを書体から計る。計れなければ false（計り直しはまた次に）。 */
static bool measure(struct note_pane_quiet_link *_Nonnull quiet)
{
    quiet->measured = false;
    if (quiet->font == nullptr || quiet->device == nullptr)
        return false;
    HGDIOBJ previous = SelectObject(quiet->device, quiet->font);
    OUTLINETEXTMETRICW metrics = {.otmSize = sizeof metrics};
    bool read = GetOutlineTextMetricsW(quiet->device, sizeof metrics, &metrics) != 0;
    SelectObject(quiet->device, previous);
    quiet->underline_position = read ? metrics.otmsUnderscorePosition : 0;
    quiet->underline_size =
        read && metrics.otmsUnderscoreSize > 0 ? (int)metrics.otmsUnderscoreSize : 1;
    quiet->measured = read;
    return read;
}

/* face と高さが覚えた書体と違えば作り直し、計量を忘れる。 */
static void remember_font(struct note_pane_quiet_link *_Nonnull quiet, const wchar_t *_Nonnull name,
                          int height)
{
    if (quiet->font != nullptr && quiet->height == height &&
        wcsncmp(quiet->face, name, LF_FACESIZE) == 0)
        return;
    if (quiet->font != nullptr)
        DeleteObject(quiet->font);
    (void)wcsncpy_s(quiet->face, LF_FACESIZE, name, _TRUNCATE);
    quiet->height = height;
    quiet->font = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH, quiet->face);
    quiet->measured = false;
}

/* 区間の書体（face と画面の画素での高さ）を覚え、下線を計る。同じなら覚えた計量を使う。 */
static bool range_metrics(struct note_pane_quiet_link *_Nonnull quiet, ITextRange *_Nonnull range)
{
    ITextFont *_Nullable font = nullptr;
    if (FAILED(range->lpVtbl->GetFont(range, &font)) || font == nullptr)
        return false;
    BSTR _Nullable name = nullptr;
    float points = 0;
    bool read = SUCCEEDED(font->lpVtbl->GetName(font, &name)) && name != nullptr &&
                SUCCEEDED(font->lpVtbl->GetSize(font, &points)) && points > 0;
    font->lpVtbl->Release(font);
    if (read)
        remember_font(quiet, name,
                      -MulDiv(MulDiv((int)(points * 20.0F + 0.5F), quiet->dpi, 1440),
                              quiet->zoom_numerator, quiet->zoom_denominator));
    SysFreeString(name);
    return read && (quiet->measured || measure(quiet));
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

/* 区間のある行の下端（次の行の上端。最後の行なら窓の下端）。帯はここで切り、次の行の墨を消さない。
 */
static LONG line_bottom(const struct note_pane_quiet_link *_Nonnull quiet, LONG position)
{
    LONG line = (LONG)SendMessageW(quiet->window, EM_EXLINEFROMCHAR, 0, position);
    LONG next = (LONG)SendMessageW(quiet->window, EM_LINEINDEX, (WPARAM)(line + 1), 0);
    if (next < 0)
        return quiet->client.bottom;
    POINTL below = {0};
    SendMessageW(quiet->window, EM_POSFROMCHAR, (WPARAM)&below, next);
    return below.y;
}

/* 区間の下線の帯（窓の座標）。画面に掛からない・計れないときは false。 */
static bool underline_band(struct note_pane_quiet_link *_Nonnull quiet, CHARRANGE run,
                           RECT *_Nonnull out)
{
    ITextRange *_Nullable range = nullptr;
    ITextDocument *_Nullable document = quiet->document;
    if (document == nullptr ||
        FAILED(document->lpVtbl->Range(document, run.cpMin, run.cpMax, &range)) || range == nullptr)
        return false;
    LONG left = 0;
    LONG right = 0;
    LONG baseline = 0;
    bool measured = run_baseline(range, &left, &right, &baseline) && range_metrics(quiet, range);
    range->lpVtbl->Release(range);
    if (!measured)
        return false;
    LONG top = baseline - quiet->underline_position;
    LONG bottom = top + quiet->underline_size;
    LONG limit = line_bottom(quiet, run.cpMin);
    *out = (RECT){left, top, right, bottom < limit ? bottom : limit};
    RECT shared;
    return IntersectRect(&shared, out, &quiet->client) != 0;
}

/* 選択の中（の一部）にある区間は RichEdit の描いたままにする。 */
static bool selected(const struct note_pane_quiet_link *_Nonnull quiet, CHARRANGE run)
{
    CHARRANGE selection = quiet->selection;
    return selection.cpMin != selection.cpMax && selection.cpMin < run.cpMax &&
           selection.cpMax > run.cpMin;
}

/* 窓へ直接描くときは、帯を更新領域からも外す。続く WM_PAINT で RichEdit は帯へ描かない（#1549）。
 */
static void paint_runs(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nonnull device,
                       bool onto_window)
{
    begin_pass(quiet);
    POINTL top = {0, 0};
    POINTL bottom = {quiet->client.right, quiet->client.bottom};
    LONG first = (LONG)SendMessageW(quiet->window, EM_CHARFROMPOS, 0, (LPARAM)&top);
    LONG last = (LONG)SendMessageW(quiet->window, EM_CHARFROMPOS, 0, (LPARAM)&bottom);
    size_t count = quiet_count(quiet);
    COLORREF previous = SetDCBrushColor(device, quiet->ground);
    for (size_t index = 0; index < count; ++index)
    {
        CHARRANGE run = note_pane_links_quiet(quiet->links, index);
        if (run.cpMin > last)
            break;
        RECT band;
        if (run.cpMax < first || selected(quiet, run) || !underline_band(quiet, run, &band))
            continue;
        FillRect(device, &band, (HBRUSH)GetStockObject(DC_BRUSH));
        if (onto_window)
            ValidateRect(quiet->window, &band);
    }
    SetDCBrushColor(device, previous);
}

void note_pane_quiet_link_paint(struct note_pane_quiet_link *_Nonnull quiet, HDC _Nullable device)
{
    if (quiet_count(quiet) == 0)
        return;
    ITextDocument *_Nullable document = document_of(quiet->window);
    if (document == nullptr)
        return;
    HDC _Nullable target = device != nullptr ? device : GetDC(quiet->window);
    if (target != nullptr)
    {
        bool hidden = device == nullptr && HideCaret(quiet->window);
        quiet->document = document;
        quiet->device = target;
        paint_runs(quiet, target, device == nullptr);
        quiet->device = nullptr;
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
    if (quiet_count(quiet) == 0)
        return;
    switch (message)
    {
    case WM_MOUSEMOVE:
        if ((wparam & MK_LBUTTON) == 0)
            return;
        break;
    /* 選択・キャレット・スクロールが動く入力。RichEdit が WM_PAINT を経ずに描いても戻す。
     * WM_TIMER はドラッグ中の自動送り、WM_LBUTTONDBLCLK は語の選択。 */
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_TIMER:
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
