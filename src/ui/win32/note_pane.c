#include "note_pane.h"

#include "caret_command.h"
#include "code_copy_target.h"
#include "folio_message.h"
#include "footnote_target.h"
#include "line_index.h"
#include "menu_request.h"
#include "note_pane_assist.h"
#include "note_pane_caret.h"
#include "note_pane_code_button.h"
#include "note_pane_headings.h"
#include "note_pane_images.h"
#include "note_pane_jump.h"
#include "note_pane_links.h"
#include "note_pane_month.h"
#include "note_pane_ole.h"
#include "note_pane_quiet_link.h"
#include "note_pane_table.h"
#include "note_pane_tail.h"
#include "pane_mode.h"
#include "pane_zoom_command.h"
#include "rtf_stream.h"
#include "task_mark_target.h"
#include "ui_pointer.h"
#include "utf8_text.h"
#include "view_motion.h"

#include <imm.h>
#include <limits.h>
#include <richedit.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <tom.h>
#include <windowsx.h>

struct note_pane
{
    HMODULE _Nullable library; /* Msftedit.dll。窓より長く生かす */
    HWND _Nullable handle;
    WNDPROC _Nullable original;
    COLORREF background; /* 実効paletteから受けた描画色。無効時も同じ地を使う（ADR0066）。 */
    bool composing;
    struct view_motion_keys view_keys; /* 閲覧の、打ちかけの移動の鍵（#1409 / ADR 0126） */
    HACCEL _Nullable navigation;
    HACCEL _Nullable zoom_keys;
    HACCEL _Nullable link_keys;
    struct note_pane_links *_Nullable links; /* Derived native positions, absent while editing. */
    /* #975 / ADR0114: the viewed note's headings, made on first use after each load. */
    struct note_pane_headings *_Nullable headings;
    bool headings_tried;
    /* コピー操作の札へ描画時に重ねるボタン（ADR0098 第3版）。links を借りる。 */
    struct note_pane_code_button *_Nullable code_button;
    /* 下線を見せない押せる部分（タスクの印）の装飾（#1539・ADR0137）。links を借りる。 */
    struct note_pane_quiet_link *_Nullable quiet_link;
    struct note_pane_caret *_Nullable caret;
    struct note_pane_jump *_Nullable jump;     /* 札で跳ぶ（#1411 / ADR 0128） */
    struct note_pane_assist *_Nullable assist; /* 書き方の候補（#1611 / ADR 0137 の決定 16） */
    LONG composed_from; /* 変換が始まったときのキャレット。確定で字が入ったかを見る（#1611） */
    struct note_pane_month *_Nullable month; /* 日付を選ぶ小さい月（#1617 / ADR 0137 の決定 16） */
    HIMC _Nullable month_context;            /* 月が出ているあいだ本文から外してある IME の文脈 */
    bool month_quiet;                        /* IME の文脈を外してある */
    struct note_pane_images *_Nullable images;
    int zoom_percent; /* 表示倍率の唯一の所有値。RTF投入がnative倍率を戻すので再適用する。 */
    int zoom_wheel_delta;
    LONG table_width; /* Successful native width in twips; reset on every document load. */
    bool table_layout_active;
    HWND _Nullable scroll_timer;
    double scroll_remaining; /* nativeの実位置とは別の、1画面以内の未消化量。 */
    double scroll_fraction;
    UINT scroll_left;
    DWORD scroll_tick;
    bool scroll_tick_known;
    bool scroll_projecting;
    ITextSelection *_Nullable selection;
    char16_t *_Nullable taken; /* 最後に取り出した本文（終端付き） */
    size_t capacity;           /* taken のバイト数 */
    /* 番号専用のバッファ。保存と検索が借りる taken を描画が無効化しない（ADR 0026 の決定 3） */
    char16_t *_Nullable numbered;
    size_t numbered_capacity;
    struct line_index *_Nullable lines; /* 本文の派生物の写し。所有者はここ */
    bool lines_stale;                   /* 次に番号を描くときに作り直す */
    enum note_pane_readiness readiness;
    bool recolor_undo_pending; /* 自分が停止したUndo。再開成功まで新たな停止をしない。 */
    float tail_base;           /* #1387: 最後の段落が投入時に持っていた後ろの間隔（ポイント） */
    bool recolor_input_locked; /* Undo停止中の入力だけを止め、本文のREADYは保持する。 */
    bool paint_held;           /* #1553: 窓へ何も描かない間（note_pane_hold_paint） */
};

static bool layout_tables(struct note_pane *_Nonnull pane, enum pane_mode mode);
static bool finish_recolor(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document);
static bool display_line_top(const struct note_pane *_Nonnull pane, LRESULT display,
                             size_t *_Nonnull position, LONG *_Nonnull top);
static void cancel_scroll(struct note_pane *_Nonnull pane);
static void pad_tail(struct note_pane *_Nonnull pane, bool fresh);
static ITextRange *_Nullable measuring_range(struct note_pane *_Nonnull pane);

static const wchar_t library_name[] = L"Msftedit.dll";
static const wchar_t class_name[] = L"RICHEDIT50W";
static const wchar_t scroll_class[] = L"NeNeFolioPaneScroll";
/* TOMのGUIDはSDKのtom.hとMicrosoftのUse TOM GUIDsに従う（ADR 0019）。 */
static const IID text_document_id = {
    0x8CC497C0, 0xA1DF, 0x11CE, {0x80, 0x98, 0x00, 0xAA, 0x00, 0x47, 0xBE, 0x5D}};

static const struct
{
    WORD key;
    enum caret_command command;
} navigation_bindings[] = {{'H', CARET_COMMAND_LEFT},
                           {'J', CARET_COMMAND_DOWN},
                           {'K', CARET_COMMAND_UP},
                           {'L', CARET_COMMAND_RIGHT}};

static const struct
{
    WORD key;
    BYTE modifiers;
    enum pane_zoom_command command;
} zoom_bindings[] = {{VK_OEM_PLUS, FCONTROL, PANE_ZOOM_COMMAND_IN},
                     {VK_OEM_PLUS, FCONTROL | FSHIFT, PANE_ZOOM_COMMAND_IN},
                     {VK_ADD, FCONTROL, PANE_ZOOM_COMMAND_IN},
                     {VK_OEM_MINUS, FCONTROL, PANE_ZOOM_COMMAND_OUT},
                     {VK_SUBTRACT, FCONTROL, PANE_ZOOM_COMMAND_OUT},
                     {'0', FCONTROL, PANE_ZOOM_COMMAND_RESET},
                     {VK_NUMPAD0, FCONTROL, PANE_ZOOM_COMMAND_RESET}};
static_assert((unsigned short)CARET_COMMAND_RIGHT < (unsigned short)PANE_ZOOM_COMMAND_IN,
              "pane accelerator ids do not overlap");

constexpr int zoom_normal = 100;
constexpr WORD open_link_command = 124;
static_assert((unsigned short)PANE_ZOOM_COMMAND_RESET < open_link_command,
              "link and zoom accelerator ids do not overlap");
constexpr int zoom_minimum = 50;
constexpr int zoom_maximum = 300;
constexpr int zoom_step = 10;
constexpr UINT scroll_duration = 240;
constexpr UINT scroll_interval = 16;
constexpr UINT_PTR scroll_timer_id = 1;

constexpr LONG editor_height = 220; /* 11pt（twips）。RTF 側の \fs22 と同じ */
constexpr UINT unicode_codepage = 1200;
/* 編集モードで打てる文字数の上限（既定は 32767）。EM_STREAMIN は流し込んだ長さまでしか広げないが、
 * 先に広げた上限は縮めない（2026-09-09 実測）。 */
constexpr LPARAM editor_limit = 0x7FFFFFFF;

/* EM_STREAMIN のコールバック。cookie は rtf_stream への DWORD_PTR。 */
static DWORD CALLBACK stream_in(DWORD_PTR cookie, LPBYTE buffer, LONG wanted, LONG *_Nonnull read)
{
    struct rtf_stream *_Nonnull stream = (struct rtf_stream *)cookie;
    size_t count = stream->remaining;
    if (wanted > 0 && count > (size_t)wanted)
    {
        count = (size_t)wanted;
    }
    memcpy(buffer, stream->bytes, count);
    stream->bytes += count;
    stream->remaining -= count;
    *read = (LONG)count;
    return 0;
}

/* 取り出し用の領域を bytes まで広げる。保存用と番号用が同じ形で別の領域を持つ。 */
static bool reserve_into(char16_t *_Nullable *_Nonnull slot, size_t *_Nonnull capacity,
                         size_t bytes)
{
    if (*slot != nullptr && bytes <= *capacity)
    {
        return true;
    }
    char16_t *_Nullable grown = realloc(*slot, bytes);
    if (grown == nullptr)
    {
        return false;
    }
    *slot = grown;
    *capacity = bytes;
    return true;
}

static HRESULT move_caret(ITextSelection *_Nonnull selection, enum caret_command command)
{
    switch (command)
    {
    case CARET_COMMAND_LEFT:
        return selection->lpVtbl->MoveLeft(selection, tomCharacter, 1, tomMove, nullptr);
    case CARET_COMMAND_DOWN:
        return selection->lpVtbl->MoveDown(selection, tomLine, 1, tomMove, nullptr);
    case CARET_COMMAND_UP:
        return selection->lpVtbl->MoveUp(selection, tomLine, 1, tomMove, nullptr);
    case CARET_COMMAND_RIGHT:
        return selection->lpVtbl->MoveRight(selection, tomCharacter, 1, tomMove, nullptr);
    }
    return E_INVALIDARG;
}

/* The position a line move starts from: the moving (active) end when extending, otherwise
 * the end the collapsed caret goes to (the start for up, the end for down). The other end is
 * the anchor that an extension keeps. */
static LONG edge_origin(ITextSelection *_Nonnull selection, bool down, bool extend,
                        LONG *_Nonnull anchor)
{
    LONG start = 0;
    LONG end = 0;
    long flags = 0;
    if (FAILED(selection->lpVtbl->GetStart(selection, &start)) ||
        FAILED(selection->lpVtbl->GetEnd(selection, &end)) ||
        FAILED(selection->lpVtbl->GetFlags(selection, &flags)))
        return -1;
    bool start_active = (flags & tomSelStartActive) != 0;
    *anchor = start_active ? end : start;
    if (extend)
        return start_active ? start : end;
    return down ? end : start;
}

/* #854: like Notepad, a line move up from the first display line lands at the start of the
 * document and a line move down from the last one at the end of its text; with Shift the
 * selection extends to the same place (the native control would also take the hidden final
 * paragraph mark). Anywhere else the native move is kept. Display lines, so wrapping is the
 * same rule. */
static bool edge_move(struct note_pane *_Nonnull pane, bool down, bool extend)
{
    if (pane->selection == nullptr || pane->composing ||
        pane->readiness == NOTE_PANE_READINESS_STREAMING)
        return false;
    LONG anchor = 0;
    LONG origin = edge_origin(pane->selection, down, extend, &anchor);
    if (origin < 0)
        return false;
    LRESULT line = SendMessageW(pane->handle, EM_EXLINEFROMCHAR, 0, origin);
    LRESULT edge = down ? SendMessageW(pane->handle, EM_GETLINECOUNT, 0, 0) - 1 : 0;
    if (line != edge)
        return false;
    cancel_scroll(pane);
    GETTEXTLENGTHEX query = {.flags = GTL_NUMCHARS | GTL_PRECISE, .codepage = unicode_codepage};
    LONG target =
        down ? (LONG)SendMessageW(pane->handle, EM_GETTEXTLENGTHEX, (WPARAM)&query, 0) : 0;
    /* EM_SETSEL keeps the first position as the anchor and makes the second one active. */
    SendMessageW(pane->handle, EM_SETSEL, (WPARAM)(extend ? anchor : target), target);
    SendMessageW(pane->handle, EM_SCROLLCARET, 0, 0);
    return true;
}

static bool edge_key(struct note_pane *_Nonnull pane, UINT message, WPARAM key)
{
    if (message != WM_KEYDOWN || (key != VK_UP && key != VK_DOWN))
        return false;
    if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
        return false;
    return edge_move(pane, key == VK_DOWN, GetKeyState(VK_SHIFT) < 0);
}

static bool edge_command(struct note_pane *_Nonnull pane, enum caret_command command)
{
    switch (command)
    {
    case CARET_COMMAND_DOWN:
        return edge_move(pane, true, false);
    case CARET_COMMAND_UP:
        return edge_move(pane, false, false);
    case CARET_COMMAND_LEFT:
    case CARET_COMMAND_RIGHT:
        return false;
    }
    return false;
}

static bool navigation_command(struct note_pane *_Nonnull pane, WPARAM command)
{
    if (HIWORD(command) != 1 || pane->selection == nullptr)
    {
        return false;
    }
    for (size_t index = 0; index < sizeof navigation_bindings / sizeof navigation_bindings[0];
         ++index)
    {
        if (LOWORD(command) != navigation_bindings[index].command)
        {
            continue;
        }
        if (edge_command(pane, navigation_bindings[index].command))
            return true;
        cancel_scroll(pane);
        if (FAILED(move_caret(pane->selection, navigation_bindings[index].command)))
        {
            MessageBeep(MB_ICONWARNING);
        }
        return true;
    }
    return false;
}

/* #1409 / ADR 0126: 閲覧の本文の Vim 風の移動。どの鍵がどの移動かは core の view_motion が決め、
 * ここは RichEdit の選択（キャレット）と送り位置を動かすだけ。本文・Undo・保存の状態は変えない。
 * 送りは project_scroll（ADR 0026 の 1 本の道）を通す。 */
static LONG client_height(const struct note_pane *_Nonnull pane);
static bool project_scroll(struct note_pane *_Nonnull pane, LONG pixels);

/* キャレットの左上（欄の中の画素）と、その行の下端。行の高さを隣の行との差で測らない
 * （見出し・段落の間・折り返しの終わりで狂う）。 */
static bool caret_extent(const struct note_pane *_Nonnull pane, POINT *_Nonnull top,
                         LONG *_Nonnull bottom)
{
    ITextSelection *_Nonnull selection = pane->selection;
    LONG left = 0;
    return selection->lpVtbl->GetPoint(
               selection, tomStart | TA_TOP | TA_LEFT | tomClientCoord | tomAllowOffClient, &top->x,
               &top->y) == S_OK &&
           selection->lpVtbl->GetPoint(
               selection, tomStart | TA_BOTTOM | TA_LEFT | tomClientCoord | tomAllowOffClient,
               &left, bottom) == S_OK;
}

static LONG scroll_y(const struct note_pane *_Nonnull pane)
{
    POINT position = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&position);
    return position.y;
}

/* キャレットの行を、欄の上（0）・中（1）・下（2）へ送る。キャレットは動かさない。 */
static void caret_line_to(struct note_pane *_Nonnull pane, int where)
{
    POINT top = {0};
    LONG bottom = 0;
    if (!caret_extent(pane, &top, &bottom))
        return;
    LONG room = client_height(pane) - (bottom - top.y);
    LONG target = room < 0 ? 0 : room * where / 2;
    (void)project_scroll(pane, top.y - target);
}

/* 欄の中の点にいちばん近い文字へキャレットを置く。 */
static void caret_to_point(struct note_pane *_Nonnull pane, LONG x, LONG y)
{
    POINTL point = {.x = x, .y = y};
    LONG place = (LONG)SendMessageW(pane->handle, EM_CHARFROMPOS, 0, (LPARAM)&point);
    SendMessageW(pane->handle, EM_SETSEL, (WPARAM)place, place);
}

/* キャレットを、見えている上（0）・中（1）・下（2）の行の頭へ置く。下は、全体が見えている行。 */
static void caret_to_screen(struct note_pane *_Nonnull pane, int where)
{
    LONG height = client_height(pane);
    caret_to_point(pane, 0, (height - 1) * where / 2);
    ITextSelection *_Nonnull selection = pane->selection;
    (void)selection->lpVtbl->HomeKey(selection, tomLine, tomMove, nullptr);
    POINT top = {0};
    LONG bottom = 0;
    if (where == 2 && caret_extent(pane, &top, &bottom) && bottom > height)
        (void)selection->lpVtbl->MoveUp(selection, tomLine, 1, tomMove, nullptr);
}

/* 半画面ぶん送り、キャレットは画面の上で同じ高さの行へ置く。端で送り切れなかった分は、
 * キャレットだけがその向きへ動く。キャレットが見えていなければ、先に画面の中ほどへ置く。 */
static void half_page(struct note_pane *_Nonnull pane, bool down, LONG count)
{
    LONG height = client_height(pane);
    POINT top = {0};
    LONG bottom = 0;
    if (!caret_extent(pane, &top, &bottom))
        return;
    if (top.y < 0 || top.y >= height)
    {
        caret_to_screen(pane, 1);
        if (!caret_extent(pane, &top, &bottom))
            return;
    }
    LONG wanted = (down ? 1 : -1) * (height / 2) * count;
    LONG before = scroll_y(pane);
    (void)project_scroll(pane, wanted);
    LONG rest = wanted - (scroll_y(pane) - before);
    LONG y = (top.y + bottom) / 2 + rest;
    y = y < 0 ? 0 : y;
    y = y > height - 1 ? height - 1 : y;
    caret_to_point(pane, top.x, y);
}

/* RichEdit の単位の移動 1 つで済むものの、向きと単位。表に無い種類は 0（動かさない）。 */
constexpr unsigned char way_left = 1;
constexpr unsigned char way_right = 2;
constexpr unsigned char way_up = 3;
constexpr unsigned char way_down = 4;
constexpr unsigned char way_home = 5;
constexpr unsigned char way_end = 6;
static const unsigned char motion_way[VIEW_MOTION_PARAGRAPH_NEXT + 1] = {
    [VIEW_MOTION_LEFT] = way_left,
    [VIEW_MOTION_RIGHT] = way_right,
    [VIEW_MOTION_UP] = way_up,
    [VIEW_MOTION_DOWN] = way_down,
    [VIEW_MOTION_WORD_PREVIOUS] = way_left,
    [VIEW_MOTION_WORD_NEXT] = way_right,
    [VIEW_MOTION_LINE_START] = way_home,
    [VIEW_MOTION_LINE_END] = way_end,
    [VIEW_MOTION_DOCUMENT_START] = way_home,
    [VIEW_MOTION_DOCUMENT_END] = way_end,
    [VIEW_MOTION_PARAGRAPH_PREVIOUS] = way_up,
    [VIEW_MOTION_PARAGRAPH_NEXT] = way_down,
};
static const long motion_unit[VIEW_MOTION_PARAGRAPH_NEXT + 1] = {
    [VIEW_MOTION_LEFT] = tomCharacter,
    [VIEW_MOTION_RIGHT] = tomCharacter,
    [VIEW_MOTION_UP] = tomLine,
    [VIEW_MOTION_DOWN] = tomLine,
    [VIEW_MOTION_WORD_PREVIOUS] = tomWord,
    [VIEW_MOTION_WORD_NEXT] = tomWord,
    [VIEW_MOTION_LINE_START] = tomLine,
    [VIEW_MOTION_LINE_END] = tomLine,
    [VIEW_MOTION_DOCUMENT_START] = tomStory,
    [VIEW_MOTION_DOCUMENT_END] = tomStory,
    [VIEW_MOTION_PARAGRAPH_PREVIOUS] = tomParagraph,
    [VIEW_MOTION_PARAGRAPH_NEXT] = tomParagraph,
};

static HRESULT unit_motion(struct note_pane *_Nonnull pane, enum view_motion_kind kind, long count)
{
    ITextSelection *_Nonnull selection = pane->selection;
    long unit = motion_unit[kind];
    switch (motion_way[kind])
    {
    case way_left:
        return selection->lpVtbl->MoveLeft(selection, unit, count, tomMove, nullptr);
    case way_right:
        return selection->lpVtbl->MoveRight(selection, unit, count, tomMove, nullptr);
    case way_up:
        return selection->lpVtbl->MoveUp(selection, unit, count, tomMove, nullptr);
    case way_down:
        return selection->lpVtbl->MoveDown(selection, unit, count, tomMove, nullptr);
    case way_home:
        return selection->lpVtbl->HomeKey(selection, unit, tomMove, nullptr);
    case way_end:
        return selection->lpVtbl->EndKey(selection, unit, tomMove, nullptr);
    default:
        /* 表に無い種類（数や 1 打目の途中など）は、動かさない。 */
        return S_FALSE;
    }
}

/* 画面の上の場所で決まるもの。扱ったら true。 */
static bool screen_motion(struct note_pane *_Nonnull pane, enum view_motion_kind kind, LONG count)
{
    switch (kind)
    {
    case VIEW_MOTION_SCREEN_TOP:
    case VIEW_MOTION_SCREEN_MIDDLE:
    case VIEW_MOTION_SCREEN_BOTTOM:
        caret_to_screen(pane, kind - VIEW_MOTION_SCREEN_TOP);
        return true;
    case VIEW_MOTION_CARET_TO_TOP:
    case VIEW_MOTION_CARET_TO_MIDDLE:
    case VIEW_MOTION_CARET_TO_BOTTOM:
        caret_line_to(pane, kind - VIEW_MOTION_CARET_TO_TOP);
        return true;
    case VIEW_MOTION_HALF_PAGE_DOWN:
    case VIEW_MOTION_HALF_PAGE_UP:
        half_page(pane, kind == VIEW_MOTION_HALF_PAGE_DOWN, count);
        return true;
    case VIEW_MOTION_NONE:
    case VIEW_MOTION_CONSUMED:
    case VIEW_MOTION_LEFT:
    case VIEW_MOTION_DOWN:
    case VIEW_MOTION_UP:
    case VIEW_MOTION_RIGHT:
    case VIEW_MOTION_WORD_NEXT:
    case VIEW_MOTION_WORD_PREVIOUS:
    case VIEW_MOTION_LINE_START:
    case VIEW_MOTION_LINE_END:
    case VIEW_MOTION_DOCUMENT_START:
    case VIEW_MOTION_DOCUMENT_END:
    case VIEW_MOTION_LINE_NUMBER: /* 主窓が、原文の行から段落を引いて置く */
    case VIEW_MOTION_PARAGRAPH_PREVIOUS:
    case VIEW_MOTION_PARAGRAPH_NEXT:
        return false;
    }
    return false;
}

/* #1411 / ADR 0128: 札で跳ぶ。閲覧（読み取り専用）で、準備ができていて、変換の途中でないときだけ
 * 始まる。 */
bool note_pane_jump_start(struct note_pane *_Nonnull pane)
{
    if (pane->jump == nullptr || pane->composing || pane->readiness != NOTE_PANE_READINESS_READY ||
        (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) == 0)
        return false;
    cancel_scroll(pane);
    return note_pane_jump_begin(pane->jump);
}

bool note_pane_jumping(const struct note_pane *_Nonnull pane)
{
    return pane->jump != nullptr && note_pane_jump_active(pane->jump);
}

void note_pane_jump_stop(struct note_pane *_Nonnull pane)
{
    if (pane->jump != nullptr)
        note_pane_jump_cancel(pane->jump);
}

/* 札の字を 1 つ。札の字でなければやめる。行き先が決まったら、そこへキャレットを置く。 */
void note_pane_jump_letter(struct note_pane *_Nonnull pane, unsigned character)
{
    if (pane->jump == nullptr)
        return;
    bool upper = character >= 'A' && character <= 'Z';
    /* 札の字は英小文字だけ。それ以外（制御文字・記号・日本語）は、どの札にも合わずにやめる。 */
    char letter = character > 'z' ? '\0' : (char)(upper ? character - 'A' + 'a' : character);
    LONG place = 0;
    if (note_pane_jump_key(pane->jump, letter, &place) == NOTE_PANE_JUMP_ARRIVED)
        SendMessageW(pane->handle, EM_SETSEL, (WPARAM)place, place);
}

struct view_motion_keys *_Nonnull note_pane_view_keys(struct note_pane *_Nonnull pane)
{
    return &pane->view_keys;
}

void note_pane_view_motion(struct note_pane *_Nonnull pane, enum view_motion_kind kind,
                           unsigned count)
{
    if (pane->selection == nullptr || pane->composing ||
        pane->readiness != NOTE_PANE_READINESS_READY ||
        (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) == 0)
        return;
    cancel_scroll(pane);
    LONG before = scroll_y(pane);
    /* 端で動けないのは失敗ではない（S_FALSE）。本当の失敗だけ音で知らせる。 */
    if (!screen_motion(pane, kind, (LONG)count) && FAILED(unit_motion(pane, kind, (long)count)))
        MessageBeep(MB_ICONWARNING);
    /* キャレットの移動で RichEdit が自分で送ったときも、行番号・ミニマップ・目次へ知らせる。 */
    if (scroll_y(pane) != before)
        SendMessageW(GetParent(pane->handle), folio_message_pane_scrolled, 0, 0);
}

/* 打ちかけの移動の鍵は、鍵が本文を離れる・押される・中身が入れ替わる・表示が切り替わるときに
 * 忘れる。 */
static void forget_view_keys(struct note_pane *_Nonnull pane, UINT message)
{
    if (message == WM_KILLFOCUS || message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN ||
        message == WM_MBUTTONDOWN || message == EM_STREAMIN || message == EM_SETTEXTEX ||
        message == WM_SETTEXT || message == EM_SETREADONLY)
        view_motion_reset(&pane->view_keys);
}

/* nativeの投影はここだけで変更し、成功した値だけを所有する。投入中にも同じ経路を使う。 */
static bool apply_zoom(struct note_pane *_Nonnull pane, int percent)
{
    if (SendMessageW(pane->handle, EM_SETZOOM, (WPARAM)percent, zoom_normal) == 0)
        return false;
    pane->zoom_percent = percent;
    if (pane->code_button != nullptr)
        note_pane_code_button_zoom(pane->code_button, percent);
    if (pane->jump != nullptr)
        note_pane_jump_zoom(pane->jump, percent);
    return true; /* 候補の一覧は倍率を持たない。EM_SETZOOM で消える（assist_before）。 */
}

static bool zoom_available(const struct note_pane *_Nonnull pane)
{
    return pane->handle != nullptr && !pane->composing &&
           pane->readiness == NOTE_PANE_READINESS_READY && IsWindowEnabled(pane->handle) &&
           IsWindowVisible(pane->handle);
}

static void finish_scroll(struct note_pane *_Nonnull pane)
{
    if (pane->scroll_timer != nullptr)
        KillTimer(pane->scroll_timer, scroll_timer_id);
    pane->scroll_left = 0;
    pane->scroll_remaining = 0;
    pane->scroll_tick_known = false;
}

static void cancel_scroll(struct note_pane *_Nonnull pane)
{
    finish_scroll(pane);
    pane->scroll_fraction = 0;
}

/* EM_SETSCROLLPOSは本文/選択を変更せず、nativeの端で要求を丸める。 */
static bool project_scroll(struct note_pane *_Nonnull pane, LONG pixels)
{
    POINT before = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&before);
    struct note_pane_geometry geometry;
    if (!note_pane_viewport(pane, &geometry))
        return false;
    LONGLONG wanted = (LONGLONG)before.y + pixels;
    wanted = wanted < 0 ? 0 : wanted;
    int limit = note_pane_geometry_limit(geometry);
    wanted = wanted > limit ? limit : wanted;
    POINT target = {.x = before.x, .y = (LONG)wanted};
    pane->scroll_projecting = true;
    SendMessageW(pane->handle, EM_SETSCROLLPOS, 0, (LPARAM)&target);
    pane->scroll_projecting = false;
    POINT after = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&after);
    SendMessageW(GetParent(pane->handle), folio_message_pane_scrolled, 0, 0);
    return after.y != before.y && after.y == target.y && wanted == (LONGLONG)before.y + pixels;
}

/* 残り時間に対する二次曲線。tickの遅れをframe数に置き換えて引き延ばさない。 */
static void advance_scroll(struct note_pane *_Nonnull pane, DWORD elapsed)
{
    elapsed = elapsed > pane->scroll_left ? pane->scroll_left : elapsed;
    double ratio = (double)(pane->scroll_left - elapsed) / pane->scroll_left;
    double remaining = pane->scroll_remaining * ratio * ratio;
    double movement = pane->scroll_remaining - remaining + pane->scroll_fraction;
    LONG pixels = (LONG)movement;
    pane->scroll_fraction = movement - pixels;
    pane->scroll_remaining = remaining;
    pane->scroll_left -= elapsed;
    if (pixels != 0 && !project_scroll(pane, pixels))
        cancel_scroll(pane);
    if (pane->scroll_left == 0)
        finish_scroll(pane);
}

static void CALLBACK scroll_frame(HWND window, UINT message, UINT_PTR timer, DWORD tick)
{
    (void)message;
    struct note_pane *_Nullable pane = (struct note_pane *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (pane == nullptr || timer != scroll_timer_id || pane->scroll_left == 0)
        return;
    if (!zoom_available(pane) || IsIconic(GetAncestor(pane->handle, GA_ROOT)))
    {
        cancel_scroll(pane);
        return;
    }
    DWORD elapsed = pane->scroll_tick_known ? tick - pane->scroll_tick : scroll_interval;
    pane->scroll_tick = tick;
    pane->scroll_tick_known = true;
    advance_scroll(pane, elapsed);
}

/* 専用のmessage-only窓にtimerを置き、RichEditの非公開timer IDと衝突させない。 */
static bool prepare_scroll(struct note_pane *_Nonnull pane)
{
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW kind = {0};
    if (!GetClassInfoW(instance, scroll_class, &kind))
    {
        kind = (WNDCLASSW){
            .lpfnWndProc = DefWindowProcW, .hInstance = instance, .lpszClassName = scroll_class};
        if (RegisterClassW(&kind) == 0)
            return false;
    }
    pane->scroll_timer = CreateWindowExW(0, scroll_class, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                         instance, nullptr);
    if (pane->scroll_timer == nullptr)
        return false;
    SetWindowLongPtrW(pane->scroll_timer, GWLP_USERDATA, (LONG_PTR)pane);
    return true;
}

static LONG scroll_page(const struct note_pane *_Nonnull pane)
{
    RECT bounds = {0};
    GetClientRect(pane->handle, &bounds);
    return bounds.bottom > bounds.top ? bounds.bottom - bounds.top : 0;
}

static LONG scroll_unit(const struct note_pane *_Nonnull pane, LONG page)
{
    UINT lines = 0;
    if (!SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0))
    {
        MessageBeep(MB_ICONWARNING);
        return 0;
    }
    if (lines == 0)
        return 0;
    if (lines == WHEEL_PAGESCROLL)
        return page;
    LONGLONG distance = (LONGLONG)note_pane_geometry_line(pane->handle) * lines;
    return distance > page ? page : (LONG)distance;
}

static void scroll_wheel(struct note_pane *_Nonnull pane, int delta)
{
    LONG page = scroll_page(pane);
    if (delta == 0 || page == 0)
        return;
    double movement = -(double)delta * scroll_unit(pane, page) / WHEEL_DELTA;
    if (movement == 0)
        return;
    if (movement * (pane->scroll_remaining + pane->scroll_fraction) < 0)
        cancel_scroll(pane);
    bool starting = pane->scroll_left == 0;
    double remaining = pane->scroll_remaining + movement;
    remaining = remaining < -page ? -page : remaining;
    pane->scroll_remaining = remaining > page ? page : remaining;
    pane->scroll_left = scroll_duration;
    if (starting &&
        SetTimer(pane->scroll_timer, scroll_timer_id, scroll_interval, scroll_frame) == 0)
    {
        cancel_scroll(pane);
        MessageBeep(MB_ICONWARNING);
    }
}

void note_pane_cancel_wheel(struct note_pane *_Nonnull pane)
{
    cancel_scroll(pane);
    pane->zoom_wheel_delta = 0;
}

void note_pane_scroll_wheel(struct note_pane *_Nonnull pane, int delta)
{
    pane->zoom_wheel_delta = 0;
    if (!zoom_available(pane))
    {
        cancel_scroll(pane);
        return;
    }
    scroll_wheel(pane, delta);
}

/* 別操作が所有する位置変更や入力へ、以前のホイールの余韻を持ち越さない。 */
static void interrupt_scroll(struct note_pane *_Nonnull pane, UINT message)
{
    if (pane->readiness == NOTE_PANE_READINESS_STREAMING)
        return;
    switch (message)
    {
    case EM_SETSCROLLPOS:
        if (!pane->scroll_projecting)
            cancel_scroll(pane);
        return;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_CHAR:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
    case WM_IME_STARTCOMPOSITION:
    case WM_SIZE:
    case WM_SHOWWINDOW:
    case WM_ENABLE:
    case WM_KILLFOCUS:
    case WM_DESTROY:
    case WM_SETTEXT:
    case WM_SETFONT:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case EM_STREAMIN:
    case EM_SETTEXTEX:
    case EM_REPLACESEL:
    case EM_UNDO:
    case EM_REDO:
    case EM_SETZOOM:
    case EM_SCROLLCARET:
    case EM_LINESCROLL:
    case EM_SETCHARFORMAT:
    case EM_SETPARAFORMAT:
    case EM_SETRECT:
    case EM_SETRECTNP:
    case EM_SETREADONLY:
        cancel_scroll(pane);
        return;
    default:
        return; /* Win32 messages are an open set. */
    }
}

static void zoom_to(struct note_pane *_Nonnull pane, int percent)
{
    percent = percent < zoom_minimum ? zoom_minimum : percent;
    percent = percent > zoom_maximum ? zoom_maximum : percent;
    if (!zoom_available(pane) || percent == pane->zoom_percent)
        return;
    size_t first = note_pane_first_visible_line(pane);
    if (!apply_zoom(pane, percent))
    {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    SendMessageW(GetParent(pane->handle), folio_message_pane_zoomed, (WPARAM)first, 0);
}

static void zoom_action(struct note_pane *_Nonnull pane, enum pane_zoom_command command)
{
    cancel_scroll(pane);
    int percent = pane->zoom_percent;
    switch (command)
    {
    case PANE_ZOOM_COMMAND_IN:
        percent += zoom_step;
        break;
    case PANE_ZOOM_COMMAND_OUT:
        percent -= zoom_step;
        break;
    case PANE_ZOOM_COMMAND_RESET:
        percent = zoom_normal;
        break;
    }
    pane->zoom_wheel_delta = 0;
    zoom_to(pane, percent);
}

static bool zoom_command(struct note_pane *_Nonnull pane, WPARAM command)
{
    if (HIWORD(command) != 1)
        return false;
    for (size_t index = 0; index < sizeof zoom_bindings / sizeof zoom_bindings[0]; ++index)
    {
        if (LOWORD(command) == zoom_bindings[index].command)
        {
            zoom_action(pane, zoom_bindings[index].command);
            return true;
        }
    }
    return false;
}

/* 本文外は主窓の同じ振分けへ戻す。通常wheelもCtrl倍率もnativeへ二重に渡さない。 */
static bool pane_wheel(struct note_pane *_Nonnull pane, UINT message, WPARAM keys, LPARAM position)
{
    if (message != WM_MOUSEWHEEL)
        return false;
    if (!zoom_available(pane))
    {
        note_pane_cancel_wheel(pane);
        return true;
    }
    RECT bounds;
    GetWindowRect(pane->handle, &bounds);
    POINT point = {GET_X_LPARAM(position), GET_Y_LPARAM(position)};
    if (!PtInRect(&bounds, point))
    {
        /* The parent decides whether this continues the same motion over the minimap. */
        SendMessageW(GetParent(pane->handle), message, keys, position);
        return true;
    }
    if ((GET_KEYSTATE_WPARAM(keys) & MK_CONTROL) == 0)
    {
        note_pane_scroll_wheel(pane, GET_WHEEL_DELTA_WPARAM(keys));
        return true;
    }
    cancel_scroll(pane);
    pane->zoom_wheel_delta += GET_WHEEL_DELTA_WPARAM(keys);
    int steps = pane->zoom_wheel_delta / WHEEL_DELTA;
    pane->zoom_wheel_delta %= WHEEL_DELTA;
    zoom_to(pane, pane->zoom_percent + steps * zoom_step);
    return true;
}

/* 外から来る文字（貼り付けと、OLE の投下）を、いま本文へ入れてよいか。判定はここだけ（ARC-001）:
 * 準備中・変換の途中・着色の錠・欄か主窓が入力を止めているあいだ・読み取り専用は断る。 */
static bool text_open(const struct note_pane *_Nonnull pane)
{
    return pane->handle != nullptr && pane->readiness == NOTE_PANE_READINESS_READY &&
           !pane->composing && !pane->recolor_undo_pending && !pane->recolor_input_locked &&
           IsWindowEnabled(pane->handle) && IsWindowEnabled(GetAncestor(pane->handle, GA_ROOT)) &&
           (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) == 0;
}

/* Keep native replacement/Undo, but never import the clipboard's character or paragraph format. */
static void paste_text(struct note_pane *_Nonnull pane)
{
    if (!text_open(pane))
        return;
    cancel_scroll(pane);
    SendMessageW(pane->handle, EM_PASTESPECIAL, CF_UNICODETEXT, 0);
}

/* #883: a right click outside the selection first moves the caret there (inside it, the selection
 * stays), as Windows text fields do. */
static void place_for_menu(struct note_pane *_Nonnull pane, LPARAM position)
{
    /* #908: while composing or not ready the press is left to the control and the IME, like
     * the menu itself (open_text_menu refuses in the same states). */
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return;
    POINTL point = {GET_X_LPARAM(position), GET_Y_LPARAM(position)};
    LONG at = (LONG)SendMessageW(pane->handle, EM_CHARFROMPOS, 0, (LPARAM)&point);
    CHARRANGE range = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    if (range.cpMin == range.cpMax || at < range.cpMin || at > range.cpMax)
        SendMessageW(pane->handle, EM_SETSEL, (WPARAM)at, (LPARAM)at);
    SetFocus(pane->handle);
}

/* The menu key and Shift+F10 open the menu under the selection's end (or the caret), kept inside
 * the pane when that is scrolled out of view. */
static RECT caret_anchor(const struct note_pane *_Nonnull pane)
{
    CHARRANGE range = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    POINTL top = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&top, range.cpMax);
    LONG line = (LONG)SendMessageW(pane->handle, EM_EXLINEFROMCHAR, 0, range.cpMax);
    LONG next = (LONG)SendMessageW(pane->handle, EM_LINEINDEX, (WPARAM)(line + 1), 0);
    POINTL below = {top.x, top.y + MulDiv(20, (int)GetDpiForWindow(pane->handle), 96)};
    if (next > range.cpMax)
        SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&below, next);
    RECT client = {0};
    GetClientRect(pane->handle, &client);
    POINT corner = {top.x, top.y};
    if (!PtInRect(&client, corner))
        return (RECT){client.left + 8, client.top + 8, client.left + 8, client.top + 8};
    return (RECT){top.x, top.y, top.x, below.y > top.y ? below.y : top.y};
}

/* #1517 / ADR0137: a task's mark in a task list is a link field (`nenefolio-task:<line>`). */
static bool task_target(const struct utf8_text *_Nonnull target)
{
    size_t line = 0;
    return task_mark_target_parse(utf8_text_bytes(target), utf8_text_length(target), &line) ==
           TASK_MARK_TARGET_LINE;
}

/* #908: a code block's Copy action is a link field too (`nenefolio-code:N`, ADR0098). It is not
 * a link to open or copy, so the menu on it is the plain viewing one. */
static bool web_target(const struct utf8_text *_Nonnull target)
{
    size_t slot = 0;
    /* #945: a footnote number's link is internal too. */
    return code_copy_target_parse(utf8_text_bytes(target), utf8_text_length(target), &slot) ==
               CODE_COPY_TARGET_OTHER &&
           footnote_target_parse(utf8_text_bytes(target), utf8_text_length(target), &slot) ==
               FOOTNOTE_TARGET_OTHER &&
           !task_target(target);
}

/* #900: on a link (the caret is there after a right click) the link's actions come first; on a
 * task's mark (#1517), its three states. */
static enum folio_menu_context viewing_menu(struct note_pane *_Nonnull pane)
{
    struct utf8_text *_Nullable target = nullptr;
    enum folio_menu_context context = FOLIO_MENU_TEXT_VIEW;
    if (note_pane_link_selection(pane, &target) == NOTE_PANE_LINK_READY)
    {
        if (web_target(target))
            context = FOLIO_MENU_TEXT_LINK;
        else if (task_target(target))
            context = FOLIO_MENU_TEXT_TASK;
    }
    utf8_text_destroy(target);
    return context;
}

static void open_text_menu(struct note_pane *_Nonnull pane, LPARAM position)
{
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return;
    bool keyboard = position == -1;
    RECT anchor = {0};
    if (keyboard)
        anchor = caret_anchor(pane);
    else
    {
        POINT point = {GET_X_LPARAM(position), GET_Y_LPARAM(position)};
        ScreenToClient(pane->handle, &point);
        anchor = (RECT){point.x, point.y, point.x, point.y};
    }
    HWND parent = GetParent(pane->handle);
    MapWindowPoints(pane->handle, parent, (POINT *)&anchor, 2);
    bool viewing = (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) != 0;
    struct menu_request request = {.context = viewing ? viewing_menu(pane) : FOLIO_MENU_TEXT_EDIT,
                                   .anchor = anchor,
                                   .keyboard = keyboard};
    SendMessageW(parent, folio_message_open_menu, 0, (LPARAM)&request);
}

/* #1062 / ADR0120: WM_DROPFILES で落とされたファイルは、ここで受けて主窓へ渡す（RichEdit には
 * 渡さない）。位置は、落とした点の下の文字。取り込むかどうかは主窓と application が決める。
 * #1195: 本物のドラッグがこの形で来るのは閲覧表示。編集表示では RichEdit の OLE の投下先が受け、
 * note_pane_ole が同じ主窓の道へ渡す。 */
static void files_dropped(struct note_pane *_Nonnull pane, HDROP _Nonnull drop)
{
    POINT point = {0};
    (void)DragQueryPoint(drop, &point);
    POINTL where = {point.x, point.y};
    LRESULT at = SendMessageW(pane->handle, EM_CHARFROMPOS, 0, (LPARAM)&where);
    SendMessageW(GetParent(pane->handle), folio_message_files_dropped, (WPARAM)(at < 0 ? 0 : at),
                 (LPARAM)drop);
    DragFinish(drop);
}

static bool pane_input(struct note_pane *_Nonnull pane, UINT message, WPARAM keys, LPARAM parameter)
{
    if (message == WM_DROPFILES)
    {
        files_dropped(pane, (HDROP)keys);
        return true;
    }
    if (message == WM_RBUTTONDOWN)
        place_for_menu(pane, parameter);
    if (message == WM_CONTEXTMENU)
    {
        open_text_menu(pane, parameter);
        return true;
    }
    if (message == WM_PASTE)
    {
        paste_text(pane);
        return true;
    }
    if (message == WM_COMMAND && parameter == 0 && HIWORD(keys) == 1 &&
        LOWORD(keys) == open_link_command)
    {
        SendMessageW(GetParent(pane->handle), folio_message_open_web_link, 0, 0);
        return true;
    }
    if (message == WM_COMMAND && parameter == 0)
        return zoom_command(pane, keys) || navigation_command(pane, keys);
    if (edge_key(pane, message, keys))
        return true;
    return pane_wheel(pane, message, keys, parameter);
}

static bool pane_writable(const struct note_pane *_Nonnull pane)
{
    return !pane->recolor_undo_pending && !pane->recolor_input_locked &&
           IsWindowEnabled(pane->handle) &&
           (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) == 0;
}

/* #1611 / ADR0137 decision 16: 書き方の候補。編集できて、変換の途中でなく、選択が無いときだけ
 * 出す。場所はキャレットの行。 */
bool note_pane_assist_start(struct note_pane *_Nonnull pane,
                            const struct note_pane_assist_view *_Nonnull view)
{
    POINT top = {0};
    LONG bottom = 0;
    CHARRANGE selected = {0, 0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&selected);
    if (pane->assist == nullptr || pane->selection == nullptr || pane->composing ||
        pane->readiness != NOTE_PANE_READINESS_READY || !pane_writable(pane) ||
        selected.cpMin != selected.cpMax || !caret_extent(pane, &top, &bottom))
        return false;
    return note_pane_assist_begin(pane->assist, view, (RECT){top.x, top.y, top.x, bottom});
}

bool note_pane_assisting(const struct note_pane *_Nonnull pane)
{
    return pane->assist != nullptr && note_pane_assist_active(pane->assist);
}

size_t note_pane_assist_step(struct note_pane *_Nonnull pane, int rows)
{
    return pane->assist == nullptr ? 0 : note_pane_assist_move(pane->assist, rows);
}

size_t note_pane_assist_choice(const struct note_pane *_Nonnull pane)
{
    return pane->assist == nullptr ? 0 : note_pane_assist_selected(pane->assist);
}

void note_pane_assist_stop(struct note_pane *_Nonnull pane)
{
    if (pane->assist != nullptr)
        note_pane_assist_cancel(pane->assist);
}

/* #1617 / ADR0137 decisions 15 and 16: 日付を選ぶ小さい月。出ているあいだは 1 文字のキー（h j k l
 * など）が月のキーになるので、本文から IME の文脈を外す（日本語入力が入でも、キーが変換へ行かず
 * そのまま届く）。月が消えたら戻す。 */
static void month_end(struct note_pane *_Nonnull pane)
{
    if (pane->month != nullptr)
        note_pane_month_cancel(pane->month);
    if (pane->month_quiet)
        ImmAssociateContext(pane->handle, pane->month_context);
    pane->month_quiet = false;
    pane->month_context = nullptr;
}

bool note_pane_month_start(struct note_pane *_Nonnull pane,
                           const struct note_pane_month_view *_Nonnull view)
{
    POINT top = {0};
    LONG bottom = 0;
    CHARRANGE selected = {0, 0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&selected);
    month_end(pane);
    if (pane->month == nullptr || pane->selection == nullptr || pane->composing ||
        pane->readiness != NOTE_PANE_READINESS_READY || !pane_writable(pane) ||
        selected.cpMin != selected.cpMax || !caret_extent(pane, &top, &bottom) ||
        !note_pane_month_begin(pane->month, view, (RECT){top.x, top.y, top.x, bottom}))
        return false;
    pane->month_context = ImmAssociateContext(pane->handle, nullptr);
    pane->month_quiet = true;
    return true;
}

bool note_pane_monthing(const struct note_pane *_Nonnull pane)
{
    return pane->month != nullptr && note_pane_month_active(pane->month);
}

void note_pane_month_update(struct note_pane *_Nonnull pane,
                            const struct note_pane_month_view *_Nonnull view)
{
    if (pane->month == nullptr)
        return;
    note_pane_month_show(pane->month, view);
    if (!note_pane_month_active(pane->month))
        month_end(pane);
}

void note_pane_month_stop(struct note_pane *_Nonnull pane)
{
    month_end(pane);
}

static bool pane_selected(const struct note_pane *_Nonnull pane)
{
    CHARRANGE range = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    return range.cpMax > range.cpMin;
}

static bool paragraph_mark(wchar_t value)
{
    return value == 0x0D || value == 0x07;
}

/* The marks before `first`, before `last` and in all of the raw text. */
static size_t count_marks(const wchar_t *_Nonnull text, size_t length,
                          struct markdown_source_selection at,
                          struct markdown_source_selection *_Nonnull out)
{
    size_t marks = 0;
    for (size_t index = 0; index < length; ++index)
    {
        if (index == at.first)
            out->first = marks;
        if (index == at.last)
            out->last = marks;
        marks += paragraph_mark(text[index]) ? 1 : 0;
    }
    if (at.first >= length)
        out->first = marks;
    if (at.last >= length)
        out->last = marks;
    return marks;
}

/* The raw text of the view (the caller frees it), or nullptr when it is not ready or there is
 * no memory. Raw positions are the positions EM_EXSETSEL takes. */
static wchar_t *_Nullable raw_text(struct note_pane *_Nonnull pane, size_t *_Nonnull read)
{
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return nullptr;
    GETTEXTLENGTHEX measure = {GTL_NUMCHARS | GTL_PRECISE, 1200};
    LRESULT length = SendMessageW(pane->handle, EM_GETTEXTLENGTHEX, (WPARAM)&measure, 0);
    if (length < 0 || (size_t)length >= SIZE_MAX / sizeof(wchar_t) - 1)
        return nullptr;
    wchar_t *_Nullable text = calloc((size_t)length + 1, sizeof *text);
    if (text == nullptr)
        return nullptr;
    GETTEXTEX request = {(DWORD)(((size_t)length + 1) * sizeof *text), GT_RAWTEXT, 1200, nullptr,
                         nullptr};
    *read = (size_t)SendMessageW(pane->handle, EM_GETTEXTEX, (WPARAM)&request, (LPARAM)text);
    return text;
}

bool note_pane_paragraph_total(struct note_pane *_Nonnull pane, size_t *_Nonnull total)
{
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return false;
    struct markdown_source_selection unused = {0, 0};
    *total = count_marks(text, read, (struct markdown_source_selection){0, 0}, &unused);
    free(text);
    return true;
}

/* The position after the `ordinal`th mark (0 for the first paragraph), or `length` + 1 when the
 * text has fewer marks. */
static size_t paragraph_start(const wchar_t *_Nonnull text, size_t length, size_t ordinal)
{
    size_t marks = 0;
    size_t index = 0;
    while (marks < ordinal && index < length)
    {
        marks += paragraph_mark(text[index]) ? 1 : 0;
        index += 1;
    }
    return marks == ordinal ? index : length + 1;
}

/* #1410 / ADR 0127: キャレットを ordinal 番目（0 から）の段落の頭へ置き、見える所へ送る。
 * 段落が足りなければ最後の段落。 */
bool note_pane_caret_paragraph(struct note_pane *_Nonnull pane, size_t ordinal)
{
    if (pane->readiness != NOTE_PANE_READINESS_READY)
        return false;
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return false;
    size_t start = 0;
    size_t marks = 0;
    for (size_t index = 0; index + 1 < read && marks < ordinal; ++index)
    {
        if (paragraph_mark(text[index]))
        {
            marks += 1;
            start = index + 1;
        }
    }
    free(text);
    cancel_scroll(pane);
    CHARRANGE caret = {(LONG)start, (LONG)start};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&caret);
    SendMessageW(pane->handle, EM_SCROLLCARET, 0, 0);
    return true;
}

bool note_pane_select_paragraphs(struct note_pane *_Nonnull pane,
                                 struct markdown_source_selection paragraphs)
{
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return false;
    size_t start = paragraph_start(text, read, paragraphs.first);
    size_t after = paragraph_start(text, read, paragraphs.last);
    free(text);
    if (start > read || paragraphs.last <= paragraphs.first)
        return false;
    /* `after` is past the last paragraph's mark; without that mark the selection ends on the
     * paragraph's own text. A last paragraph without a mark ends with the text. */
    size_t end = after > read ? read : after - 1;
    CHARRANGE caret = {(LONG)start, (LONG)start};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&caret);
    SendMessageW(pane->handle, EM_SCROLLCARET, 0, 0);
    CHARRANGE range = {(LONG)start, (LONG)(end < start ? start : end)};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    return true;
}

static LONG caret_height(const struct note_pane *_Nonnull pane)
{
    CHARRANGE at = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&at);
    POINTL place = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&place, at.cpMin);
    return place.y;
}

LONG note_pane_caret_into_view(struct note_pane *_Nonnull pane)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY)
        return 0;
    CHARRANGE at = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&at);
    POINTL place = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&place, at.cpMin);
    RECT client = {0};
    GetClientRect(pane->handle, &client);
    if (place.y >= 0 && place.y < client.bottom)
        return place.y;
    LRESULT line = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
    LRESULT first = SendMessageW(pane->handle, EM_LINEINDEX, (WPARAM)line, 0);
    CHARRANGE moved = {(LONG)first, (LONG)first};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&moved);
    LONG height = caret_height(pane);
    return height < 0 ? 0 : height;
}

void note_pane_select_at(struct note_pane *_Nonnull pane, size_t position, LONG height)
{
    note_pane_select(pane, position, position);
    if (pane->handle == nullptr)
        return;
    POINT scroll = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    scroll.y += caret_height(pane) - height;
    scroll.y = scroll.y < 0 ? 0 : scroll.y;
    pane->scroll_projecting = true;
    SendMessageW(pane->handle, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
    pane->scroll_projecting = false;
}

bool note_pane_paragraph_selection(struct note_pane *_Nonnull pane,
                                   struct markdown_source_selection *_Nonnull out,
                                   size_t *_Nonnull total)
{
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return false;
    CHARRANGE range = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    size_t first = (size_t)(range.cpMin < 0 ? 0 : range.cpMin);
    size_t last = range.cpMax > range.cpMin ? (size_t)range.cpMax - 1 : first;
    *total = count_marks(text, read, (struct markdown_source_selection){first, last}, out);
    free(text);
    return true;
}

bool note_pane_text_edit_available(const struct note_pane *_Nonnull pane, enum folio_text_edit edit)
{
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return false;
    switch (edit)
    {
    case FOLIO_TEXT_EDIT_NONE:
        return false;
    case FOLIO_TEXT_EDIT_UNDO:
        return pane_writable(pane) && SendMessageW(pane->handle, EM_CANUNDO, 0, 0) != 0;
    case FOLIO_TEXT_EDIT_CUT:
        return pane_writable(pane) && pane_selected(pane);
    case FOLIO_TEXT_EDIT_COPY:
        return pane_selected(pane);
    case FOLIO_TEXT_EDIT_PASTE:
        return pane_writable(pane) && IsClipboardFormatAvailable(CF_UNICODETEXT);
    case FOLIO_TEXT_EDIT_SELECT_ALL:
        return GetWindowTextLengthW(pane->handle) > 0;
    case FOLIO_TEXT_EDIT_OPEN_LINK:
    case FOLIO_TEXT_EDIT_COPY_LINK:
        return note_pane_link_available(pane);
    case FOLIO_TEXT_EDIT_EDIT_HERE:
    case FOLIO_TEXT_EDIT_COPY_MARKDOWN:
    case FOLIO_TEXT_EDIT_TASK_IN_PROGRESS:
    case FOLIO_TEXT_EDIT_TASK_ON_HOLD:
    case FOLIO_TEXT_EDIT_TASK_DONE:
        return !pane_writable(pane); /* the reading view; the window asks the source map */
    }
    return false;
}

/* The same messages the keys reach: paste goes through paste_text (WM_PASTE), never the
 * clipboard's formatting. */
void note_pane_text_edit(struct note_pane *_Nonnull pane, enum folio_text_edit edit)
{
    if (!note_pane_text_edit_available(pane, edit))
        return;
    SetFocus(pane->handle);
    switch (edit)
    {
    case FOLIO_TEXT_EDIT_NONE:
        return;
    case FOLIO_TEXT_EDIT_UNDO:
        SendMessageW(pane->handle, EM_UNDO, 0, 0);
        return;
    case FOLIO_TEXT_EDIT_CUT:
        SendMessageW(pane->handle, WM_CUT, 0, 0);
        return;
    case FOLIO_TEXT_EDIT_COPY:
        SendMessageW(pane->handle, WM_COPY, 0, 0);
        return;
    case FOLIO_TEXT_EDIT_PASTE:
        SendMessageW(pane->handle, WM_PASTE, 0, 0);
        return;
    case FOLIO_TEXT_EDIT_SELECT_ALL:
        SendMessageW(pane->handle, EM_SETSEL, 0, -1);
        return;
    case FOLIO_TEXT_EDIT_OPEN_LINK:
    case FOLIO_TEXT_EDIT_COPY_LINK:
    case FOLIO_TEXT_EDIT_EDIT_HERE:
    case FOLIO_TEXT_EDIT_COPY_MARKDOWN:
    case FOLIO_TEXT_EDIT_TASK_IN_PROGRESS:
    case FOLIO_TEXT_EDIT_TASK_ON_HOLD:
    case FOLIO_TEXT_EDIT_TASK_DONE:
        return; /* the window runs these through the link, source, clipboard and task paths */
    }
}

static LRESULT enable_pane(struct note_pane *_Nonnull pane, WPARAM enabled, LPARAM parameter)
{
    pane->zoom_wheel_delta = 0;
    LRESULT result = CallWindowProcW(pane->original, pane->handle, WM_ENABLE, enabled, parameter);
    LONG_PTR style = GetWindowLongPtrW(pane->handle, GWL_EXSTYLE);
    style = IsWindowEnabled(pane->handle) ? style & ~WS_EX_TRANSPARENT : style | WS_EX_TRANSPARENT;
    SetWindowLongPtrW(pane->handle, GWL_EXSTYLE, style);
    InvalidateRect(pane->handle, nullptr, TRUE);
    return result;
}

static bool background_requested(const struct note_pane *_Nonnull pane, UINT message, LPARAM flags)
{
    if (IsWindowEnabled(pane->handle))
        return false;
    if (message == WM_ERASEBKGND)
        return true;
    if (message != WM_PRINTCLIENT || (flags & (PRF_CLIENT | PRF_ERASEBKGND)) == 0)
        return false;
    return (flags & PRF_CHECKVISIBLE) == 0 || IsWindowVisible(pane->handle);
}

/* 文字とWM_PAINTはnativeが所有する。disabled時の地だけを同じpaletteで用意する。 */
static bool paint_background(const struct note_pane *_Nonnull pane, UINT message, WPARAM wparam,
                             LPARAM flags)
{
    if (message == WM_PAINT && !IsWindowEnabled(pane->handle))
    {
        /* nativeは選択内の文字を部分paintで再使用する。地を消すときは同じ本文全体を更新する。 */
        if (GetUpdateRect(pane->handle, nullptr, FALSE))
            InvalidateRect(pane->handle, nullptr, TRUE);
    }
    if (!background_requested(pane, message, flags))
        return false;
    HDC device = (HDC)wparam;
    RECT bounds;
    GetClientRect(pane->handle, &bounds);
    COLORREF previous = SetDCBrushColor(device, pane->background);
    FillRect(device, &bounds, (HBRUSH)GetStockObject(DC_BRUSH));
    SetDCBrushColor(device, previous);
    return message == WM_ERASEBKGND;
}

/* #1539: 下線を見せない押せる部分。窓へ描くときは、RichEdit が描く前に下線の帯を地の色で描いて
 * 更新領域から外す（#1549。描いた後に消すと、消すまでの間の下線が画面と窓の写しに出る）。
 * 渡された DC への印刷と、WM_PAINT を経ずに描き得る入力では、RichEdit の後に帯を戻す。 */
static void quiet_before(struct note_pane *_Nonnull pane, UINT message)
{
    if (message == WM_PAINT && pane->quiet_link != nullptr)
        note_pane_quiet_link_paint(pane->quiet_link, nullptr);
}

/* コピー操作のボタンの装飾（ADR0098 第3版）。nativeが描く前に札の矩形を更新領域から外し、
 * 描いた後に重ねる。済みの表示を戻すタイマーは RichEdit へ渡さない。 */
static bool decorate_before(struct note_pane *_Nonnull pane, UINT message, WPARAM wparam,
                            LPARAM lparam)
{
    quiet_before(pane, message);
    if (pane->code_button == nullptr)
        return false;
    if (message == WM_LBUTTONDOWN)
        note_pane_code_button_press(pane->code_button, lparam);
    if (message == WM_PAINT)
        note_pane_code_button_exclude(pane->code_button);
    return message == WM_TIMER && note_pane_code_button_timer(pane->code_button, wparam);
}

/* #1411 / ADR 0128: 札は、鍵が本文を離れる・押される・送られる・大きさが変わる・中身が入れ替わる
 * ときにやめる。 */
static void jump_before(struct note_pane *_Nonnull pane, UINT message)
{
    if (pane->jump == nullptr || !note_pane_jump_active(pane->jump))
        return;
    switch (message)
    {
    case WM_KILLFOCUS:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_SIZE:
    case EM_SETSCROLLPOS:
    case EM_STREAMIN:
    case EM_SETTEXTEX:
    case WM_SETTEXT:
    case EM_SETREADONLY:
    case EM_SETZOOM:
        note_pane_jump_cancel(pane->jump);
        return;
    default:
        return; /* Win32 messages are an open set. */
    }
}

/* #1611 / ADR0137 decision 16: 候補の一覧は、札と同じとき（鍵が本文を離れる・押される・送られる・
 * 大きさや倍率が変わる・中身が入れ替わる）に加えて、本文の字か選択が変わるどの知らせでも消える:
 * 打った字（WM_CHAR。続けて打てば消える）・変換の始まり・貼り付け・切り取り・Undo/Redo・置き換え・
 * 選択の移動・本文が無効になる（面が開く）・隠れる。キーは主窓が先に見る（folio_window_translate）
 * ので、ここへ来るキーは修飾キーだけで、消さない。 */
static bool assist_ends(UINT message)
{
    switch (message)
    {
    case WM_KILLFOCUS:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_SIZE:
    case WM_ENABLE:
    case WM_SHOWWINDOW:
    case EM_SETSCROLLPOS:
    case EM_SCROLL:
    case EM_LINESCROLL:
    case EM_STREAMIN:
    case EM_SETTEXTEX:
    case WM_SETTEXT:
    case EM_SETREADONLY:
    case EM_SETZOOM:
        return true;
    default:
        return false; /* Win32 messages are an open set. */
    }
}

static bool assist_edits(UINT message)
{
    switch (message)
    {
    case WM_CHAR:
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_PASTE:
    case WM_CUT:
    case WM_CLEAR:
    case WM_UNDO:
    case EM_UNDO:
    case EM_REDO:
    case EM_REPLACESEL:
    case EM_SETSEL:
    case EM_EXSETSEL:
        return true;
    default:
        return false; /* Win32 messages are an open set. */
    }
}

static void assist_before(struct note_pane *_Nonnull pane, UINT message)
{
    if (pane->assist != nullptr && note_pane_assist_active(pane->assist) &&
        (assist_ends(message) || assist_edits(message)))
        note_pane_assist_cancel(pane->assist);
    /* #1617: 小さい月も同じきっかけで消える。 */
    if (note_pane_monthing(pane) && (assist_ends(message) || assist_edits(message)))
        month_end(pane);
}

static LONG caret_place(const struct note_pane *_Nonnull pane)
{
    CHARRANGE selected = {0, 0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&selected);
    return selected.cpMin == selected.cpMax ? selected.cpMin : -1;
}

/* 候補を出すきっかけの字: `@`、IME が確定する全角の `＠`（U+FF20）、`[`。 */
static bool assist_sign(WPARAM unit)
{
    return unit == '@' || unit == '[' || unit == 0xFF20;
}

/* 変換の確定で入った字の最後がきっかけの字か。変換をやめた（キャレットが始まりのまま）ときと、
 * 選択があるときは偽。 */
static bool assist_committed(const struct note_pane *_Nonnull pane)
{
    LONG caret = caret_place(pane);
    if (caret <= pane->composed_from || caret <= 0)
        return false;
    wchar_t last[2] = {0};
    TEXTRANGEW range = {.chrg = {caret - 1, caret}, .lpstrText = last};
    return SendMessageW(pane->handle, EM_GETTEXTRANGE, 0, (LPARAM)&range) == 1 &&
           assist_sign(last[0]);
}

/* #1611: RichEdit が字を入れた後。直接打った字（WM_CHAR）と、IME の確定（変換の終わり）で入った
 * 字がきっかけの字なら、主窓へ知らせる。貼り付け・Undo・アプリ自身の置き換えは、この 2 つの
 * 知らせを通らないので、候補を出さない。変換の途中と、書けないときは知らせない。 */
static void assist_after(struct note_pane *_Nonnull pane, UINT message, WPARAM wparam)
{
    if (pane->assist == nullptr || pane->composing || !pane_writable(pane))
        return;
    bool typed = message == WM_CHAR && assist_sign(wparam);
    bool committed = message == WM_IME_ENDCOMPOSITION && assist_committed(pane);
    if (typed || committed)
        SendMessageW(GetParent(pane->handle), folio_message_assist_typed, 0, 0);
}

static void quiet_after(struct note_pane *_Nonnull pane, UINT message, WPARAM wparam)
{
    if (pane->quiet_link == nullptr)
        return;
    if (message == WM_PRINTCLIENT)
        note_pane_quiet_link_paint(pane->quiet_link, (HDC)wparam);
    else
        note_pane_quiet_link_input(pane->quiet_link, message, wparam);
}

static void decorate_after(struct note_pane *_Nonnull pane, UINT message, WPARAM wparam,
                           LPARAM lparam)
{
    quiet_after(pane, message, wparam);
    if (pane->code_button == nullptr)
        return;
    if (message == WM_PAINT)
        note_pane_code_button_paint(pane->code_button, nullptr);
    else if (message == WM_PRINTCLIENT)
        note_pane_code_button_paint(pane->code_button, (HDC)wparam);
    else
        note_pane_code_button_input(pane->code_button, message, wparam, lparam);
}

/* #1195: OLE のコールバック（prepare_drop）を持つ RichEdit は、右ボタンを離したときにコールバックへ
 * メニューを尋ね、WM_CONTEXTMENU を作らせなくなる（2026-11-23 の実験）。離した知らせだけは
 * RichEdit へ渡さず、窓の既定の処理へ回して、コールバックが無いときと同じに WM_CONTEXTMENU を
 * 作らせる（メニューは pane_input が出す）。 */
static LRESULT pane_forward(struct note_pane *_Nonnull pane, UINT message, WPARAM wparam,
                            LPARAM lparam)
{
    if (message == WM_RBUTTONUP)
        return DefWindowProcW(pane->handle, message, wparam, lparam);
    return CallWindowProcW(pane->original, pane->handle, message, wparam, lparam);
}

static bool paint_is_held(const struct note_pane *_Nonnull pane, UINT message)
{
    return pane->paint_held && (message == WM_PAINT || message == WM_ERASEBKGND);
}

/* #1553: 止めている間の描画の求めは、描かずに済ませる（離すときに全体を無効にする）。 */
static LRESULT held_paint(HWND window, UINT message)
{
    if (message == WM_ERASEBKGND)
        return 1;
    ValidateRect(window, nullptr);
    return 0;
}

static LRESULT CALLBACK pane_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    struct note_pane *_Nullable pane = (struct note_pane *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (pane == nullptr || pane->original == nullptr)
    {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    if (paint_is_held(pane, message))
        return held_paint(window, message);
    interrupt_scroll(pane, message);
    forget_view_keys(pane, message);
    jump_before(pane, message);
    assist_before(pane, message);
    note_pane_links_input(pane->links, message, lparam);
    if (message == WM_ENABLE)
    {
        LRESULT result = enable_pane(pane, wparam, lparam);
        ui_pointer_after(window, message);
        return result;
    }
    if (paint_background(pane, message, wparam, lparam))
        return 1;
    if (decorate_before(pane, message, wparam, lparam))
        return 0;
    if (pane_input(pane, message, wparam, lparam))
    {
        return 0;
    }
    if (message == WM_IME_STARTCOMPOSITION)
    {
        pane->composing = true;
        pane->zoom_wheel_delta = 0;
        pane->composed_from = caret_place(pane);
    }
    if (message == WM_IME_ENDCOMPOSITION)
    {
        pane->composing = false;
    }
    LRESULT result = pane_forward(pane, message, wparam, lparam);
    note_pane_links_finish_input(pane->links, message);
    decorate_after(pane, message, wparam, lparam);
    if (pane->caret != nullptr)
        note_pane_caret_after(pane->caret, message, wparam, pane->composing);
    assist_after(pane, message, wparam);
    ui_pointer_after(window, message);
    return result;
}

static bool subclass_pane(struct note_pane *_Nonnull pane)
{
    SetWindowLongPtrW(pane->handle, GWLP_USERDATA, (LONG_PTR)pane);
    pane->original =
        (WNDPROC)SetWindowLongPtrW(pane->handle, GWLP_WNDPROC, (LONG_PTR)pane_procedure);
    return pane->original != nullptr;
}

/* RichEdit から ITextDocument を 1 つ取る唯一の経路（ARC-001）。呼んだ側が Release する。
 * 取れなければ nullptr（選択の準備も再着色もその場合の振る舞いを自分で決める）。 */
static ITextDocument *_Nullable text_document(struct note_pane *_Nonnull pane)
{
    IUnknown *_Nullable unknown = nullptr;
    SendMessageW(pane->handle, EM_GETOLEINTERFACE, 0, (LPARAM)&unknown);
    if (unknown == nullptr)
    {
        return nullptr;
    }
    /* QueryInterfaceの出力はvoid**で受け、SDKの型へ直ちに写すWin32境界（C-006）。 */
    void *_Nullable result = nullptr;
    HRESULT queried = unknown->lpVtbl->QueryInterface(unknown, &text_document_id, &result);
    unknown->lpVtbl->Release(unknown);
    if (FAILED(queried))
    {
        return nullptr;
    }
    return result;
}

static bool resume_recolor(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                           enum pane_mode mode)
{
    if (pane->recolor_undo_pending)
    {
        if (FAILED(document->lpVtbl->Undo(document, tomResume, nullptr)))
        {
            return false;
        }
        pane->recolor_undo_pending = false;
    }
    if (pane->recolor_input_locked)
    {
        bool writable = mode == PANE_MODE_EDIT && pane->readiness == NOTE_PANE_READINESS_READY;
        if (SendMessageW(pane->handle, EM_SETREADONLY, (WPARAM)!writable, 0) == 0)
        {
            return false;
        }
        EnableWindow(pane->handle, TRUE);
        pane->recolor_input_locked = false;
    }
    return true;
}

/* 次の本文投入も、未解決のUndo停止を捨てず先に回復する。失敗なら元の本文を維持する。 */
static bool ready_to_load(struct note_pane *_Nonnull pane, enum pane_mode mode)
{
    if (!pane->recolor_undo_pending && !pane->recolor_input_locked)
    {
        return true;
    }
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
    {
        return false;
    }
    bool ready = resume_recolor(pane, document, mode);
    document->lpVtbl->Release(document);
    return ready;
}

static bool prepare_selection(struct note_pane *_Nonnull pane)
{
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
    {
        return false;
    }
    HRESULT selected = document->lpVtbl->GetSelection(document, &pane->selection);
    document->lpVtbl->Release(document);
    return SUCCEEDED(selected) && pane->selection != nullptr;
}

static bool prepare_zoom(struct note_pane *_Nonnull pane)
{
    constexpr size_t count = sizeof zoom_bindings / sizeof zoom_bindings[0];
    ACCEL accelerators[count];
    for (size_t index = 0; index < count; ++index)
    {
        accelerators[index] = (ACCEL){.fVirt = (BYTE)(FVIRTKEY | zoom_bindings[index].modifiers),
                                      .key = zoom_bindings[index].key,
                                      .cmd = zoom_bindings[index].command};
    }
    pane->zoom_keys = CreateAcceleratorTableW(accelerators, (int)count);
    return pane->zoom_keys != nullptr;
}

static bool prepare_navigation(struct note_pane *_Nonnull pane)
{
    constexpr size_t count = sizeof navigation_bindings / sizeof navigation_bindings[0];
    ACCEL accelerators[count];
    for (size_t index = 0; index < count; ++index)
    {
        accelerators[index] = (ACCEL){.fVirt = FVIRTKEY | FCONTROL,
                                      .key = navigation_bindings[index].key,
                                      .cmd = navigation_bindings[index].command};
    }
    pane->navigation = CreateAcceleratorTableW(accelerators, (int)count);
    ACCEL link = {.fVirt = FVIRTKEY | FCONTROL, .key = VK_RETURN, .cmd = open_link_command};
    pane->link_keys = CreateAcceleratorTableW(&link, 1);
    return pane->navigation != nullptr && pane->link_keys != nullptr && prepare_selection(pane) &&
           prepare_zoom(pane);
}

static void set_background(struct note_pane *_Nonnull pane, COLORREF background)
{
    pane->background = background;
    if (pane->quiet_link != nullptr)
        note_pane_quiet_link_ground(pane->quiet_link, background);
    SendMessageW(pane->handle, EM_SETBKGNDCOLOR, 0, (LPARAM)background);
    InvalidateRect(pane->handle, nullptr, TRUE);
}

static bool extend_background(const struct note_pane *_Nonnull pane)
{
    LRESULT styles =
        SendMessageW(pane->handle, EM_SETEDITSTYLE, SES_EXTENDBACKCOLOR, SES_EXTENDBACKCOLOR);
    return (styles & SES_EXTENDBACKCOLOR) != 0;
}

/* #1195 / ADR0120: 編集できる RichEdit は OLE の投下先を自分で登録する。コールバックを渡して、
 * 落とされたファイルを物として埋め込ませず、主窓の取り込みの道（files_dropped と同じ行き先）へ
 * 回させる。RichEdit が参照を持つので、ここの参照は放す（欄の窓が壊れるときに RichEdit が放す）。
 */
static bool prepare_drop(struct note_pane *_Nonnull pane)
{
    IRichEditOleCallback *_Nullable callback = nullptr;
    if (!note_pane_ole_create(pane->handle, &callback) || callback == nullptr)
        return false;
    LRESULT taken = SendMessageW(pane->handle, EM_SETOLECALLBACK, 0, (LPARAM)callback);
    callback->lpVtbl->Release(callback);
    return taken != 0;
}

enum note_pane_outcome note_pane_create(HWND _Nonnull parent, COLORREF background, COLORREF text,
                                        struct note_pane *_Nullable *_Nonnull out)
{
    struct note_pane *_Nullable pane = calloc(1, sizeof *pane);
    if (pane == nullptr)
    {
        return NOTE_PANE_OUT_OF_MEMORY;
    }
    pane->zoom_percent = zoom_normal;
    pane->library = LoadLibraryW(library_name);
    if (pane->library == nullptr)
    {
        note_pane_destroy(pane);
        return NOTE_PANE_NOT_CREATED;
    }
    /* nativeのスクロール能力を空/短文でも保ち、バーの外観だけを隠す。
     * ES_NOHIDESEL は、検索欄に鍵があるあいだも一致の選択を見せるため（ADR 0023 の決定 4）。 */
    DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | ES_MULTILINE | ES_READONLY |
                  ES_AUTOVSCROLL | ES_NOHIDESEL | WS_VSCROLL | ES_DISABLENOSCROLL;
    pane->handle =
        CreateWindowExW(WS_EX_ACCEPTFILES, class_name, L"", style, 0, 0, 0, 0, parent,
                        (HMENU)(INT_PTR)note_pane_control_id, GetModuleHandleW(nullptr), nullptr);
    if (pane->handle == nullptr || !subclass_pane(pane) || !prepare_navigation(pane) ||
        !extend_background(pane) || !prepare_scroll(pane) || !prepare_drop(pane))
    {
        note_pane_destroy(pane);
        return NOTE_PANE_NOT_CREATED;
    }
    if (note_pane_code_button_create(pane->handle, &pane->code_button) != NOTE_PANE_CREATED ||
        note_pane_quiet_link_create(pane->handle, &pane->quiet_link) != NOTE_PANE_CREATED ||
        note_pane_caret_create(pane->handle, &pane->caret) != NOTE_PANE_CREATED ||
        note_pane_jump_create(pane->handle, &pane->jump) != NOTE_PANE_CREATED ||
        note_pane_assist_create(pane->handle, &pane->assist) != NOTE_PANE_CREATED ||
        note_pane_month_create(pane->handle, &pane->month) != NOTE_PANE_CREATED)
    {
        note_pane_destroy(pane);
        return NOTE_PANE_OUT_OF_MEMORY;
    }
    SendMessageW(pane->handle, EM_SHOWSCROLLBAR, SB_VERT, FALSE);
    set_background(pane, background);
    /* 既定書式。閲覧も編集も RTF が face・大きさ・色を持ち込む（ADR 0006 の #245 補正）ので、
     * これは RTF が書式を持たない箇所の退避で、RTF の流し込みは既定を壊さない（2026-09-09 実測）。
     * **face はここでは決めない**（言語ごとの値の正本は core の ui_font で、
     * 主窓が作った直後と言語の切り替えで note_pane_reface が当てる・ADR 0032 の決定 4）。 */
    CHARFORMAT2W format = {.cbSize = sizeof format,
                           .dwMask = CFM_SIZE | CFM_COLOR,
                           .yHeight = editor_height,
                           .crTextColor = text};
    SendMessageW(pane->handle, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&format);
    /* 鍵の通知を親の WM_NOTIFY へ上げる（Ctrl+S と Esc）。ENM_KEYEVENTS は消さない。
     * スクロールと本文の増減は番号の帯の契機なので足す（ADR 0026 の決定 4）。 */
    SendMessageW(pane->handle, EM_SETEVENTMASK, 0,
                 ENM_KEYEVENTS | ENM_SCROLL | ENM_CHANGE | ENM_LINK | ENM_DROPFILES);
    *out = pane;
    return NOTE_PANE_CREATED;
}

HWND _Nullable note_pane_handle(const struct note_pane *_Nonnull pane)
{
    return pane->handle;
}

bool note_pane_composing(const struct note_pane *_Nonnull pane)
{
    return pane->composing;
}

bool note_pane_text_open(HWND _Nonnull window)
{
    const struct note_pane *_Nullable pane =
        (const struct note_pane *)GetWindowLongPtrW(window, GWLP_USERDATA);
    return pane != nullptr && pane->handle == window && text_open(pane);
}

/* #1517 / ADR0137: Ctrl+Enter while editing asks the window to change the task on the caret's
 * line. The window answers 0 for a note that is not a task list, and the key stays RichEdit's. */
static bool control_return(const struct note_pane *_Nonnull pane, const MSG *_Nonnull message)
{
    return message->message == WM_KEYDOWN && message->wParam == VK_RETURN && !pane->composing &&
           GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0;
}

/* #1517 review: the repeat bit of a key held down. Ctrl+Enter acts once per press (#1417). */
static bool held_down(const MSG *_Nonnull message)
{
    return (message->lParam & ((LPARAM)1 << 30)) != 0;
}

/* The window answers 1 when the key is a task list's (held down too, which changes nothing). */
static bool task_key(const struct note_pane *_Nonnull pane, const MSG *_Nonnull message)
{
    if (!control_return(pane, message))
        return false;
    return SendMessageW(GetParent(pane->handle), folio_message_task_key, held_down(message) ? 1 : 0,
                        0) != 0;
}

bool note_pane_translate(const struct note_pane *_Nonnull pane, const MSG *_Nonnull message,
                         enum pane_mode mode)
{
    if (message->hwnd != pane->handle || !zoom_available(pane))
    {
        return false;
    }
    MSG translated = *message;
    if (TranslateAcceleratorW(pane->handle, pane->zoom_keys, &translated) != 0)
        return true;
    /* Held down, the reading view's Ctrl+Enter (a link, a copy, a task) is not run again. */
    if (mode == PANE_MODE_VIEW && control_return(pane, message) && held_down(message))
        return true;
    if (mode == PANE_MODE_VIEW)
        return TranslateAcceleratorW(pane->handle, pane->link_keys, &translated) != 0;
    if (mode == PANE_MODE_EDIT && task_key(pane, message))
        return true;
    return mode == PANE_MODE_EDIT &&
           TranslateAcceleratorW(pane->handle, pane->navigation, &translated) != 0;
}

int note_pane_zoom_percent(const struct note_pane *_Nonnull pane)
{
    return pane->zoom_percent;
}

/* 閲覧と編集が共有する唯一の流し込み（ADR 0006 の #245 補正）。UTF-8 RTF で表示を置き換える。
 * 差し替えの中で印を付ける（外の呼び出し元は複数経路あり、呼び忘れを構造で防ぐ・決定 3）。 */
static bool stream_rtf(struct note_pane *_Nonnull pane, const char *_Nonnull rtf, size_t length)
{
    pane->lines_stale = true;
    struct rtf_stream stream = {.bytes = rtf, .remaining = length};
    EDITSTREAM editing = {.dwCookie = (DWORD_PTR)&stream, .dwError = 0, .pfnCallback = stream_in};
    /* 流し込みの途中で EN_VSCROLL が届いても、そこから表を作って印を落とさない（補正 5）。
     * 印を落とすのは流し込みが終わったあとの、最初の描き直しである。 */
    LRESULT count =
        SendMessageW(pane->handle, EM_STREAMIN, ((WPARAM)CP_UTF8 << 16) | SF_USECODEPAGE | SF_RTF,
                     (LPARAM)&editing);
    return count >= 0 && editing.dwError == 0 && stream.remaining == 0;
}

static bool prepare_links(struct note_pane *_Nonnull pane, enum pane_mode mode)
{
    if (mode == PANE_MODE_EDIT)
        return true;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return false;
    enum note_pane_link_outcome outcome = note_pane_links_create(document, &pane->links);
    if (outcome == NOTE_PANE_LINK_READY && pane->code_button != nullptr)
        note_pane_code_button_attach(pane->code_button, pane->links, document);
    if (outcome == NOTE_PANE_LINK_READY && pane->quiet_link != nullptr)
        note_pane_quiet_link_attach(pane->quiet_link, pane->links);
    if (outcome == NOTE_PANE_LINK_READY && pane->jump != nullptr)
        note_pane_jump_attach(pane->jump, document);
    document->lpVtbl->Release(document);
    return outcome == NOTE_PANE_LINK_READY;
}

/* readonly化自体も失敗したら入力窓を止める。親の既存札から再試行できる。 */
static enum note_pane_load_outcome failed_load(struct note_pane *_Nonnull pane, LRESULT modified)
{
    if (SendMessageW(pane->handle, EM_SETREADONLY, TRUE, 0) == 0)
    {
        EnableWindow(pane->handle, FALSE);
    }
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
    pane->readiness = NOTE_PANE_READINESS_UNAVAILABLE;
    return NOTE_PANE_LOAD_FAILED;
}

/* 前の文書から派生させた画像・リンクの位置と、それを借りる装飾を、投入の前に手放す。 */
static void discard_derived(struct note_pane *_Nonnull pane)
{
    note_pane_images_destroy(pane->images);
    pane->images = nullptr;
    if (pane->code_button != nullptr)
        note_pane_code_button_attach(pane->code_button, nullptr, nullptr);
    if (pane->quiet_link != nullptr)
        note_pane_quiet_link_attach(pane->quiet_link, nullptr);
    if (pane->caret != nullptr)
        note_pane_caret_reset(pane->caret);
    if (pane->jump != nullptr)
        note_pane_jump_attach(pane->jump, nullptr);
    note_pane_links_destroy(pane->links);
    pane->links = nullptr;
    note_pane_headings_destroy(pane->headings);
    pane->headings = nullptr;
    pane->headings_tried = false;
}

enum note_pane_load_outcome note_pane_load(struct note_pane *_Nonnull pane,
                                           const char *_Nonnull rtf, size_t length,
                                           enum pane_mode mode)
{
    if (pane->readiness == NOTE_PANE_READINESS_STREAMING)
    {
        return NOTE_PANE_LOAD_BUSY;
    }
    if (pane->handle == nullptr)
    {
        return NOTE_PANE_LOAD_UNAVAILABLE;
    }
    if (!ready_to_load(pane, mode))
    {
        /* applicationは既に次の対象を採用し得る。旧本文を次の保存対象へ渡してはいけない。 */
        return failed_load(pane, SendMessageW(pane->handle, EM_GETMODIFY, 0, 0));
    }
    cancel_scroll(pane);
    pane->readiness = NOTE_PANE_READINESS_STREAMING;
    discard_derived(pane);
    pane->table_width = 0;
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    SendMessageW(pane->handle, EM_EXLIMITTEXT, 0, editor_limit);
    if (SendMessageW(pane->handle, EM_SETREADONLY, FALSE, 0) == 0 ||
        !stream_rtf(pane, rtf, length) || !apply_zoom(pane, pane->zoom_percent) ||
        !layout_tables(pane, mode) || !prepare_links(pane, mode))
    {
        return failed_load(pane, modified);
    }
    switch (mode)
    {
    case PANE_MODE_EDIT:
        if (SendMessageW(pane->handle, EM_SETREADONLY, FALSE, 0) == 0)
        {
            return failed_load(pane, modified);
        }
        SendMessageW(pane->handle, EM_SETMODIFY, FALSE, 0);
        break;
    case PANE_MODE_VIEW:
        if (SendMessageW(pane->handle, EM_SETREADONLY, TRUE, 0) == 0)
            return failed_load(pane, modified);
        break;
    }
    EnableWindow(pane->handle, TRUE);
    pane->readiness = NOTE_PANE_READINESS_READY;
    pad_tail(pane, true);
    return NOTE_PANE_LOAD_READY;
}

/* #1553: 止めている間は RichEdit の描画を止め、届いた WM_PAINT は描かずに済ませる。離すときに
 * 全体を 1 回無効にする。見えていない窓は止めない（WM_SETREDRAW が窓を見えるようにしないため）。 */
bool note_pane_hold_paint(struct note_pane *_Nonnull pane)
{
    if (pane->handle == nullptr || pane->paint_held || !IsWindowVisible(pane->handle))
        return false;
    pane->paint_held = true;
    SendMessageW(pane->handle, WM_SETREDRAW, FALSE, 0);
    return true;
}

void note_pane_release_paint(struct note_pane *_Nonnull pane)
{
    if (!pane->paint_held)
        return;
    pane->paint_held = false;
    if (pane->handle == nullptr)
        return;
    SendMessageW(pane->handle, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(pane->handle, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

enum note_pane_readiness note_pane_readiness(const struct note_pane *_Nonnull pane)
{
    return pane->readiness;
}

/* 表示中の平文を slot へ取り出す。段落区切りを CR 1 つのまま受け取るので、EM_EXSETSEL の位置と
 * そのまま合う。GETTEXTEX の cb の単位（バイトか文字か）は版で揺れるので、どちらでも溢れない
 * 大きさを確保する（2026-09-17 の Win32 部品測定で実際の文字数を確かめている）。 */
static enum note_pane_text_outcome take_text(struct note_pane *_Nonnull pane,
                                             char16_t *_Nullable *_Nonnull slot,
                                             size_t *_Nonnull capacity, size_t *_Nonnull count)
{
    GETTEXTLENGTHEX request = {.flags = GTL_NUMCHARS, .codepage = unicode_codepage};
    LRESULT length = SendMessageW(pane->handle, EM_GETTEXTLENGTHEX, (WPARAM)&request, 0);
    size_t limit = length > 0 ? (size_t)length : 0;
    if (!reserve_into(slot, capacity, (limit + 1) * 2 * sizeof(char16_t)))
    {
        return NOTE_PANE_TEXT_OUT_OF_MEMORY;
    }
    GETTEXTEX taking = {.cb = (DWORD)((limit + 1) * sizeof(char16_t)),
                        .flags = GT_RAWTEXT,
                        .codepage = unicode_codepage};
    LRESULT taken = SendMessageW(pane->handle, EM_GETTEXTEX, (WPARAM)&taking, (LPARAM)*slot);
    *count = taken > 0 ? (size_t)taken : 0;
    (*slot)[*count] = u'\0';
    return NOTE_PANE_TEXT_TAKEN;
}

static LONG table_width(struct note_pane *_Nonnull pane)
{
    RECT client;
    GetClientRect(pane->handle, &client);
    RECT format = {0};
    SendMessageW(pane->handle, EM_GETRECT, 0, (LPARAM)&format);
    LONG pixels = client.right - client.left - format.left - (client.right - format.right);
    if (pixels <= 0)
        return 0;
    LONG width =
        MulDiv(MulDiv(pixels, 1440, (int)GetDpiForWindow(pane->handle)), 100, pane->zoom_percent);
    return width > 31679 ? 31679 : width;
}

static bool format_tables(struct note_pane *_Nonnull pane, LONG width, size_t count)
{
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return false;
    if (!resume_recolor(pane, document, PANE_MODE_VIEW) ||
        FAILED(document->lpVtbl->Undo(document, tomSuspend, nullptr)))
    {
        document->lpVtbl->Release(document);
        return false;
    }
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    bool placed =
        note_pane_table_layout(pane->handle, pane->numbered, count, width) == NOTE_PANE_LOAD_READY;
    bool resumed = finish_recolor(pane, document);
    document->lpVtbl->Release(document);
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
    return placed && resumed;
}

static bool layout_tables(struct note_pane *_Nonnull pane, enum pane_mode mode)
{
    if (mode == PANE_MODE_EDIT || pane->table_layout_active)
        return true;
    LONG width = table_width(pane);
    if (width <= 0 || width == pane->table_width)
        return true;
    size_t count = 0;
    pane->table_layout_active = true;
    bool taken =
        take_text(pane, &pane->numbered, &pane->numbered_capacity, &count) == NOTE_PANE_TEXT_TAKEN;
    bool placed = taken;
    if (taken)
    {
        enum note_pane_table_scan scanned =
            note_pane_table_scan(pane->handle, pane->numbered, count);
        placed = scanned != NOTE_PANE_TABLE_FAILED;
        if (scanned == NOTE_PANE_TABLE_PRESENT)
            placed = format_tables(pane, width, count);
    }
    pane->table_layout_active = false;
    if (placed)
    {
        pane->table_width = width;
        if (pane->images != nullptr)
            note_pane_images_reflow(pane->images);
    }
    return placed;
}

/* #1387: 最後の段落の「後ろの間隔」に、見えている高さの半分を足す。最後の行を表示の真ん中あたり
 * まで送れる。本文の文字は変えず（保存・検索・段落の対応に触れない）、Undo にも残さない。
 * base はその段落が初めに持っていた間隔（閲覧の RTF の \sa、編集では全段落の共通の値）。 */
static float tail_room(const struct note_pane *_Nonnull pane)
{
    RECT client = {0};
    GetClientRect(pane->handle, &client);
    UINT dpi = GetDpiForWindow(pane->handle);
    float points =
        (float)(client.bottom - client.top) / 2.0f * 72.0f / (float)(dpi == 0 ? 96 : dpi);
    return points * 100.0f / (float)pane->zoom_percent;
}

static ITextPara *_Nullable paragraph_at(ITextDocument *_Nonnull document, long position,
                                         long *_Nullable start)
{
    ITextRange *_Nullable range = nullptr;
    if (FAILED(document->lpVtbl->Range(document, position, position, &range)) || range == nullptr)
        return nullptr;
    ITextPara *_Nullable paragraph = nullptr;
    long delta = 0;
    if (SUCCEEDED(range->lpVtbl->Expand(range, tomParagraph, &delta)) &&
        (start == nullptr || SUCCEEDED(range->lpVtbl->GetStart(range, start))))
        (void)range->lpVtbl->GetPara(range, &paragraph);
    range->lpVtbl->Release(range);
    return paragraph;
}

static bool differs(float left, float right)
{
    float gap = left - right;
    return gap > 0.25f || gap < -0.25f;
}

static long story_length(ITextDocument *_Nonnull document)
{
    ITextRange *_Nullable story = nullptr;
    long length = 0;
    if (SUCCEEDED(document->lpVtbl->Range(document, 0, 0, &story)) && story != nullptr)
    {
        (void)story->lpVtbl->GetStoryLength(story, &length);
        story->lpVtbl->Release(story);
    }
    return length;
}

/* 編集で最後の段落を割ると、上の段落も同じ間隔を継ぐ。そのときだけ最後より前を base に戻す。 */
static void reset_body(ITextDocument *_Nonnull document, long end, float base)
{
    ITextRange *_Nullable body = nullptr;
    if (FAILED(document->lpVtbl->Range(document, 0, end, &body)) || body == nullptr)
        return;
    ITextPara *_Nullable paragraph = nullptr;
    if (SUCCEEDED(body->lpVtbl->GetPara(body, &paragraph)) && paragraph != nullptr)
    {
        (void)paragraph->lpVtbl->SetSpaceAfter(paragraph, base);
        paragraph->lpVtbl->Release(paragraph);
    }
    body->lpVtbl->Release(body);
}

/* 編集で、最後の段落のすぐ上の段落が base と違う間隔を持っているか（割ったときに継いだ）。 */
static bool leaked_above(const struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                         long last_start)
{
    if (!pane_writable(pane) || last_start <= 0)
        return false;
    ITextPara *_Nullable previous = paragraph_at(document, last_start - 1, nullptr);
    if (previous == nullptr)
        return false;
    float before = pane->tail_base;
    (void)previous->lpVtbl->GetSpaceAfter(previous, &before);
    previous->lpVtbl->Release(previous);
    return differs(before, pane->tail_base);
}

static void apply_tail(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                       ITextPara *_Nonnull last, const struct note_pane_tail *_Nonnull plan)
{
    bool leaked = leaked_above(pane, document, plan->last_start);
    if (!leaked && !differs(plan->now, plan->wanted))
        return;
    if (pane->recolor_undo_pending || FAILED(document->lpVtbl->Undo(document, tomSuspend, nullptr)))
        return;
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    /* 書式を変えると RichEdit がキャレットへ寄せることがある。読んでいた位置はそのまま。 */
    POINT scroll = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    /* 閲覧の本文は読み取り専用で、TOM の書式の変更も断られる。付け直すあいだだけ外す。 */
    bool locked = (GetWindowLongPtrW(pane->handle, GWL_STYLE) & ES_READONLY) != 0;
    if (locked)
        SendMessageW(pane->handle, EM_SETREADONLY, FALSE, 0);
    if (leaked)
        reset_body(document, plan->last_start, pane->tail_base);
    (void)last->lpVtbl->SetSpaceAfter(last, plan->wanted);
    if (locked)
        SendMessageW(pane->handle, EM_SETREADONLY, TRUE, 0);
    (void)finish_recolor(pane, document);
    pane->scroll_projecting = true;
    SendMessageW(pane->handle, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
    pane->scroll_projecting = false;
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
}

/* 本文が余白なしで表示の高さを越えるか（スクロールが出るときだけ、下に余白を足す）。
 * 最後の字の下端は、その段落に付けた余白に動かされない。 */
static bool last_bottom(const struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                        long length, LONG *_Nonnull bottom)
{
    ITextRange *_Nullable range = nullptr;
    if (length <= 0 || FAILED(document->lpVtbl->Range(document, length - 1, length, &range)) ||
        range == nullptr)
        return false;
    POINT end = {0};
    HRESULT placed = range->lpVtbl->GetPoint(
        range, tomEnd | TA_BOTTOM | TA_LEFT | tomAllowOffClient, &end.x, &end.y);
    range->lpVtbl->Release(range);
    if (FAILED(placed) || !ScreenToClient(pane->handle, &end))
        return false;
    *bottom = end.y;
    return true;
}

static LONG client_height(const struct note_pane *_Nonnull pane)
{
    RECT client = {0};
    GetClientRect(pane->handle, &client);
    return client.bottom - client.top;
}

static bool overflows(const struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                      long length)
{
    LONG bottom = 0;
    if (!last_bottom(pane, document, length, &bottom))
        return false;
    POINT scroll = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    return bottom + scroll.y > client_height(pane);
}

/* 本文を流し直すと、RichEdit は前の本文の縦の画素位置を残す。新しい本文の終わりを越えていると
 * 余白より下が空いて見え、次に送ったときに飛ぶ。最後の行が余白の上（真ん中）に来る所まで戻す。 */
static void settle_scroll(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                          long length, bool padded)
{
    LONG bottom = 0;
    POINT scroll = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    if (scroll.y <= 0 || !last_bottom(pane, document, length, &bottom))
        return;
    UINT dpi = GetDpiForWindow(pane->handle);
    LONG base = (LONG)(pane->tail_base * (float)(dpi == 0 ? 96 : dpi) / 72.0f *
                       (float)pane->zoom_percent / 100.0f);
    LONG height = client_height(pane);
    LONG lowest = padded ? height / 2 - base : height;
    if (bottom >= lowest - 2)
        return;
    scroll.y = padded ? scroll.y - (lowest - bottom) : 0;
    scroll.y = scroll.y < 0 ? 0 : scroll.y;
    pane->scroll_projecting = true;
    SendMessageW(pane->handle, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
    pane->scroll_projecting = false;
}

static void pad_document(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document,
                         bool fresh)
{
    long length = story_length(document);
    long last_start = 0;
    ITextPara *_Nullable last = paragraph_at(document, length > 0 ? length - 1 : 0, &last_start);
    if (last == nullptr)
        return;
    struct note_pane_tail plan = {.last_start = last_start};
    (void)last->lpVtbl->GetSpaceAfter(last, &plan.now);
    if (fresh)
        pane->tail_base = plan.now;
    bool padded = overflows(pane, document, length);
    plan.wanted = pane->tail_base + (padded ? tail_room(pane) : 0.0f);
    apply_tail(pane, document, last, &plan);
    last->lpVtbl->Release(last);
    settle_scroll(pane, document, length, padded);
}

static void pad_tail(struct note_pane *_Nonnull pane, bool fresh)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY)
        return;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return;
    pad_document(pane, document, fresh);
    document->lpVtbl->Release(document);
}

void note_pane_settle_tail(struct note_pane *_Nonnull pane)
{
    pad_tail(pane, false);
}

enum note_pane_load_outcome note_pane_reflow(struct note_pane *_Nonnull pane, enum pane_mode mode)
{
    if (pane->handle == nullptr)
        return NOTE_PANE_LOAD_UNAVAILABLE;
    if (pane->readiness == NOTE_PANE_READINESS_STREAMING || pane->table_layout_active)
        return NOTE_PANE_LOAD_BUSY;
    if (pane->readiness != NOTE_PANE_READINESS_READY)
        return NOTE_PANE_LOAD_FAILED;
    if (layout_tables(pane, mode))
    {
        pad_tail(pane, false);
        return NOTE_PANE_LOAD_READY;
    }
    return failed_load(pane, SendMessageW(pane->handle, EM_GETMODIFY, 0, 0));
}

enum note_pane_text_outcome note_pane_text(struct note_pane *_Nonnull pane,
                                           const char16_t *_Nonnull *_Nonnull units,
                                           size_t *_Nonnull count)
{
    if (pane->handle == nullptr)
    {
        return NOTE_PANE_TEXT_UNAVAILABLE;
    }
    if (pane->readiness != NOTE_PANE_READINESS_READY)
    {
        return NOTE_PANE_TEXT_NOT_READY;
    }
    size_t taken = 0;
    enum note_pane_text_outcome outcome = take_text(pane, &pane->taken, &pane->capacity, &taken);
    if (outcome != NOTE_PANE_TEXT_TAKEN)
    {
        return outcome;
    }
    *units = pane->taken;
    *count =
        pane->links == nullptr ? taken : note_pane_links_compact(pane->links, pane->taken, taken);
    return NOTE_PANE_TEXT_TAKEN;
}

void note_pane_invalidate_lines(struct note_pane *_Nonnull pane)
{
    pane->lines_stale = true;
}

/* 番号の表を、必要なときだけ作り直す（描画の合流が打鍵の連続をまとめる・決定 3）。 */
static bool refresh_lines(struct note_pane *_Nonnull pane)
{
    if (pane->readiness != NOTE_PANE_READINESS_READY)
    {
        /* 流し込みの途中の本文は原文ではない。表を作らず「古い」の印も残す（補正 5）。 */
        return false;
    }
    if (pane->lines != nullptr && !pane->lines_stale)
    {
        return true;
    }
    size_t count = 0;
    if (take_text(pane, &pane->numbered, &pane->numbered_capacity, &count) != NOTE_PANE_TEXT_TAKEN)
    {
        return false;
    }
    struct line_index *_Nullable built = nullptr;
    if (line_index_create(pane->numbered, count, &built) != LINE_INDEX_READY)
    {
        return false;
    }
    line_index_destroy(pane->lines);
    pane->lines = built;
    pane->lines_stale = false;
    return true;
}

/* 表示行の先頭の文字位置と、その y（RichEdit の client 座標）。行高は一定でないので 1 行ずつ問う。
 */
static bool display_line_top(const struct note_pane *_Nonnull pane, LRESULT display,
                             size_t *_Nonnull position, LONG *_Nonnull top)
{
    LRESULT at = SendMessageW(pane->handle, EM_LINEINDEX, (WPARAM)display, 0);
    if (at < 0)
    {
        return false;
    }
    POINTL point = {.x = 0, .y = 0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&point, (LPARAM)at);
    *position = (size_t)at;
    *top = point.y;
    return true;
}

/* その位置が論理行の先頭なら番号を、継続行なら 0 を答える（継続行には番号を出さない）。 */
static size_t number_at(const struct note_pane *_Nonnull pane, size_t position)
{
    struct line_mark mark = {.number = 0, .first = false};
    if (pane->lines == nullptr || line_index_at(pane->lines, position, &mark) != LINE_INDEX_READY ||
        !mark.first)
    {
        return 0;
    }
    return mark.number;
}

/* 直前に置いた行の高さを、次の表示行の y で確定する。opened が負なら待っている行は無い。 */
static void close_row(struct gutter_row *_Nonnull rows, size_t count, LONG *_Nonnull opened,
                      LONG top)
{
    if (*opened < 0)
    {
        return;
    }
    rows[count - 1].height = (int)(top - *opened);
    *opened = -1;
}

/* 選択を動かさず、本文の実baselineを測る範囲。所有者は呼び出し側。 */
static ITextRange *_Nullable measuring_range(struct note_pane *_Nonnull pane)
{
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
    {
        return nullptr;
    }
    ITextRange *_Nullable range = nullptr;
    HRESULT made = document->lpVtbl->Range(document, 0, 0, &range);
    document->lpVtbl->Release(document);
    return SUCCEEDED(made) ? range : nullptr;
}

bool note_pane_samples(struct note_pane *_Nonnull pane, const int *_Nonnull lines, size_t count,
                       struct note_pane_sample *_Nonnull out)
{
    if (count > note_pane_sample_work || pane->handle == nullptr || pane->composing ||
        pane->readiness != NOTE_PANE_READINESS_READY)
        return false;
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
        return false;
    bool ready = true;
    for (size_t at = 0; at < count && ready; ++at)
        ready = note_pane_sample_read(pane->handle, range, lines[at], &out[at]);
    range->lpVtbl->Release(range);
    return ready;
}

static bool row_baseline(ITextRange *_Nonnull range, size_t position, LONG *_Nonnull baseline)
{
    if (FAILED(range->lpVtbl->SetRange(range, (LONG)position, (LONG)position)))
    {
        return false;
    }
    LONG left = 0;
    return range->lpVtbl->GetPoint(range,
                                   tomStart | TA_BASELINE | tomClientCoord | tomAllowOffClient,
                                   &left, baseline) == S_OK;
}

static size_t collect_rows(struct note_pane *_Nonnull pane, ITextRange *_Nonnull range,
                           struct gutter_row *_Nonnull rows, size_t capacity)
{
    RECT bounds = {0, 0, 0, 0};
    GetClientRect(pane->handle, &bounds);
    POINT origin = {.x = 0, .y = 0};
    MapWindowPoints(pane->handle, GetParent(pane->handle), &origin, 1);
    LRESULT total = SendMessageW(pane->handle, EM_GETLINECOUNT, 0, 0);
    LONG opened = -1;
    size_t count = 0;
    for (LRESULT display = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
         display < total; ++display)
    {
        size_t position = 0;
        LONG top = 0;
        if (!display_line_top(pane, display, &position, &top))
        {
            break;
        }
        close_row(rows, count, &opened, top);
        if (top >= bounds.bottom || count == capacity)
        {
            break;
        }
        size_t number = number_at(pane, position);
        if (number == 0)
        {
            continue;
        }
        LONG baseline = 0;
        if (!row_baseline(range, position, &baseline))
        {
            break;
        }
        rows[count] = (struct gutter_row){.top = origin.y + top,
                                          .height = (int)(bounds.bottom - top),
                                          .baseline = origin.y + baseline,
                                          .number = number};
        count += 1;
        opened = top;
    }
    return count;
}

bool note_pane_visible_rows(struct note_pane *_Nonnull pane, struct gutter_row *_Nonnull rows,
                            size_t capacity, size_t *_Nonnull count)
{
    *count = 0;
    if (pane->handle == nullptr || !refresh_lines(pane))
    {
        return false;
    }
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
    {
        return false;
    }
    *count = collect_rows(pane, range, rows, capacity);
    range->lpVtbl->Release(range);
    return true;
}

/* position の表示行の上端と baseline を、主窓の client 座標で row に書く。見えていなければ false。
 */
static bool place_row(struct note_pane *_Nonnull pane, ITextRange *_Nonnull range, size_t position,
                      struct gutter_row *_Nonnull row)
{
    RECT bounds = {0, 0, 0, 0};
    GetClientRect(pane->handle, &bounds);
    POINT origin = {.x = 0, .y = 0};
    MapWindowPoints(pane->handle, GetParent(pane->handle), &origin, 1);
    POINTL point = {.x = 0, .y = 0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&point, (LPARAM)position);
    LONG baseline = 0;
    if (point.y >= bounds.bottom || !row_baseline(range, position, &baseline) || baseline <= 0)
        return false;
    row->top = origin.y + (int)point.y;
    row->baseline = origin.y + (int)baseline;
    row->height = (int)(baseline - point.y);
    return true;
}

/* rows の number に入れた文字位置を、その表示行の場所に置き換える。見えているものだけを前へ詰めて、
 * 数を返す。 */
static size_t place_rows(struct note_pane *_Nonnull pane, struct gutter_row *_Nonnull rows,
                         size_t count)
{
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
        return 0;
    size_t shown = 0;
    for (size_t at = 0; at < count; ++at)
    {
        struct gutter_row row = {.top = 0, .height = 0, .baseline = 0, .number = 0};
        if (!place_row(pane, range, rows[at].number, &row))
            continue;
        rows[shown] = row;
        shown += 1;
    }
    range->lpVtbl->Release(range);
    return shown;
}

size_t note_pane_line_places(struct note_pane *_Nonnull pane, const size_t *_Nonnull numbers,
                             size_t count, struct gutter_row *_Nonnull rows)
{
    if (pane->handle == nullptr || !refresh_lines(pane))
        return 0;
    size_t found = 0;
    for (size_t at = 0; at < count; ++at)
    {
        size_t position = 0;
        if (line_index_start(pane->lines, numbers[at], &position) != LINE_INDEX_READY)
            continue;
        rows[found].number = position;
        found += 1;
    }
    return place_rows(pane, rows, found);
}

/* index から先へ、段落の記号を need 個越えた位置。足りなければ read + 1。 */
static size_t after_marks(const wchar_t *_Nonnull text, size_t read, size_t index, size_t need)
{
    while (need > 0 && index < read)
    {
        need -= paragraph_mark(text[index]) ? 1 : 0;
        index += 1;
    }
    return need == 0 ? index : read + 1;
}

/* rows の number に入れた段落の番号（昇順）を、生の本文の 1 回の走査で文字位置に置き換える。
 * 段落が足りなくなったら、そこで止める。置き換えた数を返す。 */
static size_t paragraph_positions(const wchar_t *_Nonnull text, size_t read,
                                  struct gutter_row *_Nonnull rows, size_t count)
{
    size_t index = 0;
    size_t passed = 0;
    size_t found = 0;
    while (found < count)
    {
        index = after_marks(text, read, index, rows[found].number - passed);
        if (index > read)
            break;
        passed = rows[found].number;
        rows[found].number = index;
        found += 1;
    }
    return found;
}

size_t note_pane_paragraph_places(struct note_pane *_Nonnull pane, const size_t *_Nonnull ordinals,
                                  size_t count, struct gutter_row *_Nonnull rows)
{
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return 0;
    for (size_t at = 0; at < count; ++at)
        rows[at].number = ordinals[at];
    size_t found = paragraph_positions(text, read, rows, count);
    free(text);
    return place_rows(pane, rows, found);
}

/* The characters of one run of paragraphs: from its first character up to its last paragraph's
 * mark (the end of the text when it has none). `index` and `passed` are where the scan stands: a
 * character position and the marks before it. False when the text has fewer paragraphs. */
static bool paragraph_chars(const wchar_t *_Nonnull text, size_t read,
                            struct markdown_source_selection paragraphs,
                            struct note_search_span *_Nonnull scan)
{
    size_t start = after_marks(text, read, scan->start, paragraphs.first - scan->end);
    if (start > read)
        return false;
    size_t after = after_marks(text, read, start, paragraphs.last - paragraphs.first);
    scan->start = start;
    scan->end = after > read ? read : after - 1;
    return true;
}

bool note_pane_paragraph_chars(struct note_pane *_Nonnull pane,
                               const struct markdown_source_selection *_Nonnull paragraphs,
                               size_t count, struct note_search_span *_Nonnull chars)
{
    size_t read = 0;
    wchar_t *_Nullable text = raw_text(pane, &read);
    if (text == nullptr)
        return false;
    struct note_search_span scan = {0, 0};
    size_t at = 0;
    for (; at < count && paragraph_chars(text, read, paragraphs[at], &scan); ++at)
    {
        chars[at] = scan;
        scan.end = paragraphs[at].first; /* the scan goes on from the run's start */
    }
    free(text);
    return at == count;
}

/* One stretch takes the colour; `end` below zero is the end of the text. An empty stretch is
 * done. False when the control refuses the format. */
static bool fade_chars(struct note_pane *_Nonnull pane, LONG start, LONG end, COLORREF faded)
{
    CHARRANGE range = {start, end};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    if (range.cpMax <= range.cpMin || range.cpMin < start)
        return true;
    CHARFORMAT2W format = {.cbSize = sizeof format, .dwMask = CFM_COLOR, .crTextColor = faded};
    return SendMessageW(pane->handle, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&format) != 0;
}

/* What lies between the runs that keep their colours. A run's last mark keeps its colour too. */
static bool fade_between(struct note_pane *_Nonnull pane,
                         const struct note_search_span *_Nonnull kept, size_t count, COLORREF faded)
{
    bool done = true;
    LONG from = 0;
    for (size_t at = 0; at < count; ++at)
    {
        if ((LONG)kept[at].start > from)
            done = fade_chars(pane, from, (LONG)kept[at].start, faded) && done;
        from = (LONG)kept[at].end + 1;
    }
    return fade_chars(pane, from, -1, faded) && done;
}

/* The pane's usual guard of a change of format that is no edit (as apply_tail): Undo does not
 * record it, the changed mark, the selection and the scroll are put back, the scroll it causes
 * is not taken for the reader's, and nothing is painted on the way. */
bool note_pane_fade_others(struct note_pane *_Nonnull pane,
                           const struct note_search_span *_Nonnull kept, size_t count,
                           COLORREF faded)
{
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return false;
    if (pane->recolor_undo_pending || FAILED(document->lpVtbl->Undo(document, tomSuspend, nullptr)))
    {
        document->lpVtbl->Release(document);
        return false;
    }
    cancel_scroll(pane);
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    CHARRANGE selected = {0, 0};
    POINT scroll = {0, 0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&selected);
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);
    bool held = note_pane_hold_paint(pane);
    pane->scroll_projecting = true;
    bool done = fade_between(pane, kept, count, faded);
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&selected);
    SendMessageW(pane->handle, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
    pane->scroll_projecting = false;
    done = finish_recolor(pane, document) && done;
    document->lpVtbl->Release(document);
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
    if (held)
        note_pane_release_paint(pane);
    return done;
}

/* The top of the line of `chars.start` and the bottom of the line of `chars.end`. */
static bool place_bar(struct note_pane *_Nonnull pane, ITextRange *_Nonnull range,
                      struct note_search_span chars, struct gutter_row *_Nonnull row)
{
    const LONG flags = tomStart | tomClientCoord | tomAllowOffClient;
    LONG left = 0;
    LONG top = 0;
    LONG bottom = 0;
    if (FAILED(range->lpVtbl->SetRange(range, (LONG)chars.start, (LONG)chars.start)) ||
        range->lpVtbl->GetPoint(range, flags | TA_TOP, &left, &top) != S_OK ||
        FAILED(range->lpVtbl->SetRange(range, (LONG)chars.end, (LONG)chars.end)) ||
        range->lpVtbl->GetPoint(range, flags | TA_BOTTOM, &left, &bottom) != S_OK || bottom <= top)
        return false;
    POINT origin = {.x = 0, .y = 0};
    MapWindowPoints(pane->handle, GetParent(pane->handle), &origin, 1);
    row->top = origin.y + (int)top;
    row->baseline = origin.y + (int)bottom;
    row->height = (int)(bottom - top);
    return true;
}

/* The first and the last character that have a place in the client area. */
static struct note_search_span chars_in_view(const struct note_pane *_Nonnull pane)
{
    RECT client = {0, 0, 0, 0};
    GetClientRect(pane->handle, &client);
    POINTL first = {.x = 0, .y = 0};
    POINTL last = {.x = client.right > 0 ? client.right - 1 : 0,
                   .y = client.bottom > 0 ? client.bottom - 1 : 0};
    return (struct note_search_span){
        (size_t)SendMessageW(pane->handle, EM_CHARFROMPOS, 0, (LPARAM)&first),
        (size_t)SendMessageW(pane->handle, EM_CHARFROMPOS, 0, (LPARAM)&last)};
}

size_t note_pane_paragraph_bars(struct note_pane *_Nonnull pane,
                                const struct note_pane_bar_request *_Nonnull request)
{
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
        return 0;
    struct note_search_span seen = chars_in_view(pane);
    size_t shown = 0;
    for (size_t at = 0; at < request->count && shown < request->capacity; ++at)
    {
        struct note_search_span chars = request->chars[at];
        if (chars.end < seen.start || chars.start > seen.end ||
            !place_bar(pane, range, chars, &request->rows[shown]))
            continue;
        request->rows[shown].number = at;
        shown += 1;
    }
    range->lpVtbl->Release(range);
    return shown;
}

size_t note_pane_line_digits(struct note_pane *_Nonnull pane)
{
    /* 作り直せなかった（確保失敗・流し込み中）ときも、古い表があればその桁数を答える。
     * 番号が描けないのに帯の幅だけ縮んで本文が動く、を作らない（ADR 0026 の補正 8）。 */
    bool rebuilt = pane->handle != nullptr && refresh_lines(pane);
    if (!rebuilt && pane->lines == nullptr)
    {
        return line_index_minimum_digits;
    }
    return line_index_digits(pane->lines);
}

size_t note_pane_first_visible_line(struct note_pane *_Nonnull pane)
{
    if (pane->handle == nullptr || !refresh_lines(pane))
    {
        return 0;
    }
    LRESULT display = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
    size_t position = 0;
    LONG top = 0;
    if (!display_line_top(pane, display, &position, &top))
    {
        return 0;
    }
    struct line_mark mark = {.number = 0, .first = false};
    if (line_index_at(pane->lines, position, &mark) != LINE_INDEX_READY)
    {
        return 0;
    }
    return mark.number;
}

/* 論理行の復元とミニマップの表示行操作は、同じnative移動へ渡す。 */
static void scroll_native_line(HWND pane, LRESULT target)
{
    LRESULT now = SendMessageW(pane, EM_GETFIRSTVISIBLELINE, 0, 0);
    if (target < 0 || now < 0)
        return;
    SendMessageW(pane, EM_LINESCROLL, 0, (LPARAM)(target - now));
}

void note_pane_scroll_pixels(struct note_pane *_Nonnull pane, int position)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY ||
        pane->composing || !IsWindowEnabled(pane->handle))
        return;
    cancel_scroll(pane);
    POINT current = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&current);
    LONGLONG distance = (LONGLONG)position - current.y;
    distance = distance < LONG_MIN ? LONG_MIN : distance;
    distance = distance > LONG_MAX ? LONG_MAX : distance;
    bool moved = project_scroll(pane, (LONG)distance);
    (void)moved;
}

bool note_pane_viewport(struct note_pane *_Nonnull pane, struct note_pane_geometry *_Nonnull out)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return false;
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
        return false;
    bool ready = note_pane_geometry_read(pane->handle, range, out);
    range->lpVtbl->Release(range);
    return ready;
}

size_t note_pane_image_count(const struct note_pane *_Nonnull pane)
{
    return pane->images == nullptr ? 0 : note_pane_images_count(pane->images);
}

bool note_pane_image_bounds(struct note_pane *_Nonnull pane, size_t index, RECT *_Nonnull out)
{
    if (pane->images == nullptr || pane->readiness != NOTE_PANE_READINESS_READY)
        return false;
    ITextRange *_Nullable range = measuring_range(pane);
    if (range == nullptr)
        return false;
    bool ready = note_pane_images_bounds(pane->images, range, index, out);
    range->lpVtbl->Release(range);
    return ready;
}

void note_pane_scroll_to_line(struct note_pane *_Nonnull pane, size_t number)
{
    size_t position = 0;
    if (pane->handle == nullptr || !refresh_lines(pane) ||
        line_index_start(pane->lines, number, &position) != LINE_INDEX_READY)
    {
        return;
    }
    LRESULT wanted = SendMessageW(pane->handle, EM_EXLINEFROMCHAR, 0, (LPARAM)position);
    scroll_native_line(pane->handle, wanted);
}

void note_pane_select(struct note_pane *_Nonnull pane, size_t start, size_t end)
{
    if (pane->handle == nullptr)
    {
        return;
    }
    CHARRANGE range = note_pane_links_native(pane->links, (struct note_search_span){start, end});
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    SendMessageW(pane->handle, EM_SCROLLCARET, 0, 0);
}

bool note_pane_show_footnote(struct note_pane *_Nonnull pane, bool back, size_t number)
{
    CHARRANGE range = {0};
    if (pane->handle == nullptr || !note_pane_links_footnote(pane->links, back, number, &range))
        return false;
    /* A caret, not a selection: a link is activated from a caret (Ctrl+Enter) or a click with
     * nothing selected, so the way back works from where the jump lands. */
    range.cpMax = range.cpMin;
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    SendMessageW(pane->handle, EM_SCROLLCARET, 0, 0);
    return true;
}

/* The index is made the first time it is asked for after a load; the editing view (no links)
 * has none. A failure leaves the note without headings until the next load. */
static const struct note_pane_headings *_Nullable headings_of(struct note_pane *_Nonnull pane)
{
    if (pane->handle == nullptr || pane->links == nullptr || pane->headings_tried)
        return pane->headings;
    pane->headings_tried = true;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return nullptr;
    if (note_pane_headings_create(document, &pane->headings) != NOTE_PANE_LINK_READY)
        pane->headings = nullptr;
    document->lpVtbl->Release(document);
    return pane->headings;
}

size_t note_pane_heading_count(struct note_pane *_Nonnull pane)
{
    return note_pane_headings_count(headings_of(pane));
}

bool note_pane_heading(struct note_pane *_Nonnull pane, size_t index,
                       struct note_pane_heading *_Nonnull out)
{
    if (index >= note_pane_heading_count(pane))
        return false;
    *out = note_pane_headings_at(pane->headings, index);
    return true;
}

/* Characters that stand for an object or for table structure are not a heading's text. */
static bool label_structure(char16_t unit)
{
    return unit == 0xFFFC || (unit >= 0xFFF9 && unit <= 0xFFFB);
}

static bool label_blank(char16_t unit)
{
    return unit == u'\t' || unit == u'\v' || unit == u' ';
}

/* What a row shows of the paragraph's text: up to its end, without the structure characters,
 * with breaks inside it as spaces, trimmed. */
static size_t heading_label(const char16_t *_Nonnull text, size_t length,
                            struct note_pane_heading_label *_Nonnull out)
{
    size_t limit = (size_t)note_pane_heading_label_capacity - 1;
    size_t written = 0;
    for (size_t at = 0; at < length && text[at] != u'\r' && written < limit; ++at)
    {
        bool blank = label_blank(text[at]);
        if (label_structure(text[at]) || (blank && written == 0))
            continue;
        out->units[written++] = blank ? u' ' : text[at];
    }
    while (written != 0 && out->units[written - 1] == u' ')
        --written;
    out->units[written] = u'\0';
    return written;
}

size_t note_pane_heading_text(struct note_pane *_Nonnull pane, size_t index,
                              struct note_pane_heading_label *_Nonnull out)
{
    constexpr LONG window = 1024;
    struct note_pane_heading heading = {0};
    out->units[0] = u'\0';
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing ||
        !note_pane_heading(pane, index, &heading))
        return 0;
    char16_t text[window + 1];
    TEXTRANGEW range = {.chrg = {heading.position, heading.position + window},
                        .lpstrText = (wchar_t *)text};
    LRESULT taken = SendMessageW(pane->handle, EM_GETTEXTRANGE, 0, (LPARAM)&range);
    if (taken <= 0 || taken > window)
        return 0;
    size_t length =
        note_pane_links_compact_from(pane->links, (size_t)heading.position, text, (size_t)taken);
    return heading_label(text, length, out);
}

/* The heading being read is the last one at or above the first visible line. */
bool note_pane_heading_current(struct note_pane *_Nonnull pane, size_t *_Nonnull out)
{
    size_t count = note_pane_heading_count(pane);
    if (count == 0 || pane->readiness != NOTE_PANE_READINESS_READY)
        return false;
    LRESULT line = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
    LRESULT anchor = SendMessageW(pane->handle, EM_LINEINDEX, (WPARAM)line, 0);
    size_t low = 0;
    size_t high = count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        if (note_pane_headings_at(pane->headings, middle).position <= anchor)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == 0)
        return false;
    *out = low - 1;
    return true;
}

/* After a pixel scroll the first visible line can be cut off at the top; counting lines then
 * leaves the heading's line cut off too. Bring its top edge to the top of the view. */
static void align_heading_line(struct note_pane *_Nonnull pane, LONG position)
{
    POINTL place = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&place, position);
    if (place.y >= 0)
        return;
    POINT current = {0};
    SendMessageW(pane->handle, EM_GETSCROLLPOS, 0, (LPARAM)&current);
    note_pane_scroll_pixels(pane, (int)(current.y + place.y));
}

bool note_pane_heading_in_view(struct note_pane *_Nonnull pane, size_t index)
{
    struct note_pane_heading heading = {0};
    RECT client = {0};
    if (pane->readiness != NOTE_PANE_READINESS_READY || !note_pane_heading(pane, index, &heading) ||
        !GetClientRect(pane->handle, &client))
        return false;
    POINTL place = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&place, heading.position);
    return place.y >= 0 && place.y < client.bottom;
}

bool note_pane_show_heading(struct note_pane *_Nonnull pane, size_t index)
{
    struct note_pane_heading heading = {0};
    if (pane->readiness != NOTE_PANE_READINESS_READY || pane->composing ||
        !note_pane_heading(pane, index, &heading))
        return false;
    /* A caret at the heading, and the heading's line at the top of the view (or as near as the
     * end of the note allows). A scroll still running would carry the line away again. */
    cancel_scroll(pane);
    CHARRANGE range = {heading.position, heading.position};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    LRESULT line = SendMessageW(pane->handle, EM_EXLINEFROMCHAR, 0, range.cpMin);
    LRESULT first = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
    SendMessageW(pane->handle, EM_LINESCROLL, 0, line - first);
    align_heading_line(pane, heading.position);
    return true;
}

void note_pane_restore_selection(struct note_pane *_Nonnull pane, struct note_search_span span)
{
    if (pane->handle == nullptr)
    {
        return;
    }
    /* EM_SCROLLCARET を送らない。流し直しで保たれた位置を動かさない（ADR 0031 の決定 6）。 */
    CHARRANGE range = note_pane_links_native(pane->links, span);
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
}

/* 文字色だけを scope（SCF_ALL か SCF_DEFAULT）へ当てる。書体と大きさは触らない。 */
static bool apply_text_color(struct note_pane *_Nonnull pane, COLORREF text, WPARAM scope)
{
    CHARFORMAT2W format = {.cbSize = sizeof format, .dwMask = CFM_COLOR, .crTextColor = text};
    return SendMessageW(pane->handle, EM_SETCHARFORMAT, scope, (LPARAM)&format) != 0;
}

/* 閲覧は RTF が文字色を持っていて直後に流し直すので、SCF_ALL は捨てる書式を
 * 1 度塗るだけでちらつきの元になる。既定書式は RTF が書式を持たない箇所の退避なので
 * 閲覧でも更新が要る（ADR 0031 の補正節・D6。編集の流し込みも RTF になった・#245）。 */
static bool recolor_body(enum pane_mode mode)
{
    switch (mode)
    {
    case PANE_MODE_VIEW:
        return false;
    case PANE_MODE_EDIT:
        return true;
    }
    return true;
}

/* 既定書式を先に塗り、本文に失敗したら既定色も戻す。背景は両方の成功まで保持する。 */
static bool recolor_text(struct note_pane *_Nonnull pane, COLORREF text, enum pane_mode mode)
{
    CHARFORMAT2W previous = {.cbSize = sizeof previous};
    SendMessageW(pane->handle, EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&previous);
    if ((previous.dwMask & CFM_COLOR) == 0 || !apply_text_color(pane, text, SCF_DEFAULT))
    {
        return false;
    }
    if (recolor_body(mode) && !apply_text_color(pane, text, SCF_ALL))
    {
        /* 本文は編集の単色。復元が失敗しても成功扱いせず次の通知で再試行する。 */
        apply_text_color(pane, previous.crTextColor, SCF_ALL);
        apply_text_color(pane, previous.crTextColor, SCF_DEFAULT);
        return false;
    }
    return true;
}

static bool finish_recolor(struct note_pane *_Nonnull pane, ITextDocument *_Nonnull document)
{
    if (SUCCEEDED(document->lpVtbl->Undo(document, tomResume, nullptr)))
    {
        return true;
    }
    pane->recolor_undo_pending = true;
    pane->recolor_input_locked = true;
    if (SendMessageW(pane->handle, EM_SETREADONLY, TRUE, 0) == 0)
    {
        EnableWindow(pane->handle, FALSE);
    }
    return false;
}

enum note_pane_recolor_outcome note_pane_recolor(struct note_pane *_Nonnull pane,
                                                 COLORREF background, COLORREF text,
                                                 enum pane_mode mode)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY)
    {
        return NOTE_PANE_RECOLOR_FAILED;
    }
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
    {
        return NOTE_PANE_RECOLOR_FAILED;
    }
    if (!resume_recolor(pane, document, mode))
    {
        document->lpVtbl->Release(document);
        return NOTE_PANE_RECOLOR_FAILED;
    }
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    /* 特殊Countの停止/再開は実MsfteditがS_FALSEも返す。負のHRESULTだけを失敗とする。 */
    if (FAILED(document->lpVtbl->Undo(document, tomSuspend, nullptr)))
    {
        document->lpVtbl->Release(document);
        return NOTE_PANE_RECOLOR_FAILED;
    }
    bool colored = recolor_text(pane, text, mode);
    bool resumed = finish_recolor(pane, document);
    document->lpVtbl->Release(document);
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
    if (colored)
    {
        set_background(pane, background);
    }
    return colored && resumed ? NOTE_PANE_RECOLOR_READY : NOTE_PANE_RECOLOR_FAILED;
}

/* 既定書式の face だけを当て直す（ADR 0032 の決定 6）。色（note_pane_recolor）と同じ枠で、
 * 本文・選択・Undo の段数・変更印は変わらない（実測 (c2)）。SCF_ALL は当てない
 * （既定書式を継いでいる本文は既定書式の変更に追随する）。
 * 再折り返しが起きるので、呼び出し側が論理行を退避・復元する。 */
void note_pane_reface(struct note_pane *_Nonnull pane, const wchar_t *_Nonnull face)
{
    if (pane->handle == nullptr || pane->recolor_undo_pending || pane->recolor_input_locked)
    {
        return;
    }
    CHARFORMAT2W format = {.cbSize = sizeof format, .dwMask = CFM_FACE};
    size_t at = 0;
    while (face[at] != L'\0')
    {
        if (at + 1 >= LF_FACESIZE)
        {
            return; /* 収まらない face は当てない（szFaceName は終端を含む） */
        }
        format.szFaceName[at] = face[at];
        at += 1;
    }
    format.szFaceName[at] = L'\0';
    /* 本文の表は face で幅が変わるので、次に番号を描くときに作り直す（ADR 0026 の決定 3）。 */
    pane->lines_stale = true;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
    {
        return; /* Undo を汚さない方を取る（note_pane_recolor と同じ判断） */
    }
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    document->lpVtbl->Undo(document, tomSuspend, nullptr);
    SendMessageW(pane->handle, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&format);
    /* CJKの自動bindingにも同じfaceを使う。絵文字などのnative fallbackは残す（#783）。 */
    format.dwMask |= CFM_CHARSET;
    const BYTE charsets[] = {SHIFTJIS_CHARSET, GB2312_CHARSET};
    for (size_t index = 0; index < sizeof charsets / sizeof charsets[0]; ++index)
    {
        format.bCharSet = charsets[index];
        SendMessageW(pane->handle, EM_SETCHARFORMAT, SCF_ASSOCIATEFONT, (LPARAM)&format);
    }
    document->lpVtbl->Undo(document, tomResume, nullptr);
    document->lpVtbl->Release(document);
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
}

void note_pane_replace(struct note_pane *_Nonnull pane, struct note_search_span span,
                       const char16_t *_Nonnull units)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY ||
        pane->recolor_undo_pending || pane->recolor_input_locked)
    {
        return;
    }
    CHARRANGE range = {.cpMin = (LONG)span.start, .cpMax = (LONG)span.end};
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&range);
    /* fCanUndo = TRUE で 1 回だけ。流し込みではないので streaming の印は付けない（決定 7）。 */
    SendMessageW(pane->handle, EM_REPLACESEL, TRUE, (LPARAM)units);
}

static LONG body_units(const struct note_pane *_Nonnull pane)
{
    GETTEXTLENGTHEX count = {.flags = GTL_PRECISE | GTL_NUMCHARS, .codepage = 1200};
    return (LONG)SendMessageW(pane->handle, EM_GETTEXTLENGTHEX, (WPARAM)&count, 0);
}

bool note_pane_insert(struct note_pane *_Nonnull pane, size_t position,
                      const char16_t *_Nonnull units)
{
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY ||
        pane->composing || !pane_writable(pane))
        return false;
    LONG added = 0;
    while (units[added] != 0)
        ++added;
    LONG before = body_units(pane);
    note_pane_replace(pane, (struct note_search_span){position, position}, units);
    return body_units(pane) - before == added;
}

bool note_pane_selection(const struct note_pane *_Nonnull pane, size_t *_Nonnull start,
                         size_t *_Nonnull end)
{
    if (pane->handle == nullptr)
    {
        return false;
    }
    CHARRANGE range = {.cpMin = 0, .cpMax = 0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    *start = note_pane_links_visible(pane->links, range.cpMin > 0 ? (size_t)range.cpMin : 0);
    *end = note_pane_links_visible(pane->links, range.cpMax > 0 ? (size_t)range.cpMax : 0);
    return true;
}

bool note_pane_link_available(const struct note_pane *_Nonnull pane)
{
    return pane->handle != nullptr && pane->links != nullptr && !pane->composing &&
           pane->readiness == NOTE_PANE_READINESS_READY && IsWindowEnabled(pane->handle);
}

static enum note_pane_link_outcome link_target(struct note_pane *_Nonnull pane, CHARRANGE range,
                                               struct utf8_text *_Nullable *_Nonnull out)
{
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return NOTE_PANE_LINK_UNAVAILABLE;
    enum note_pane_link_outcome outcome = note_pane_links_target(document, range, out);
    document->lpVtbl->Release(document);
    return outcome;
}

enum note_pane_link_outcome note_pane_link_selection(struct note_pane *_Nonnull pane,
                                                     struct utf8_text *_Nullable *_Nonnull out)
{
    if (!note_pane_link_available(pane))
        return NOTE_PANE_LINK_ABSENT;
    CHARRANGE range = {0};
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&range);
    return link_target(pane, range, out);
}

enum note_pane_link_outcome note_pane_link_click(struct note_pane *_Nonnull pane,
                                                 const ENLINK *_Nonnull notice,
                                                 struct utf8_text *_Nullable *_Nonnull out)
{
    if (!note_pane_link_available(pane) ||
        !note_pane_links_clicked(pane->links, pane->handle, notice))
        return NOTE_PANE_LINK_ABSENT;
    return link_target(pane, notice->chrg, out);
}

void note_pane_code_palette(struct note_pane *_Nonnull pane,
                            const struct theme_palette *_Nonnull theme)
{
    if (pane->code_button != nullptr)
        note_pane_code_button_palette(pane->code_button, theme);
    if (pane->quiet_link != nullptr)
        note_pane_quiet_link_palette(pane->quiet_link, theme);
    if (pane->caret != nullptr)
        note_pane_caret_palette(pane->caret, theme);
    if (pane->jump != nullptr)
        note_pane_jump_palette(pane->jump, theme);
    if (pane->assist != nullptr)
        note_pane_assist_palette(pane->assist, theme);
    if (pane->month != nullptr)
        note_pane_month_palette(pane->month, theme);
}

void note_pane_caret_shown(struct note_pane *_Nonnull pane, struct caret_effects effects)
{
    if (pane->caret != nullptr)
        note_pane_caret_effects(pane->caret, effects);
}

void note_pane_code_copied(struct note_pane *_Nonnull pane, size_t slot,
                           const char16_t *_Nonnull text)
{
    if (pane->code_button != nullptr)
        note_pane_code_button_done(pane->code_button, slot, text);
}

enum image_outcome note_pane_prepare_images(struct note_pane *_Nonnull pane, size_t count)
{
    note_pane_images_destroy(pane->images);
    pane->images = nullptr;
    if (pane->handle == nullptr || pane->readiness != NOTE_PANE_READINESS_READY)
        return IMAGE_FAILED;
    if (count == 0)
        return IMAGE_READY;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return IMAGE_FAILED;
    enum image_outcome result =
        note_pane_images_create(pane->handle, document, count, &pane->images);
    document->lpVtbl->Release(document);
    return result;
}
bool note_pane_next_image(const struct note_pane *_Nonnull pane, size_t *_Nonnull index)
{
    return pane->images != nullptr && pane->handle != nullptr &&
           pane->readiness == NOTE_PANE_READINESS_READY &&
           note_pane_images_next(pane->images, pane->handle, index);
}
void note_pane_finish_image(struct note_pane *_Nonnull pane, size_t index)
{
    if (pane->images != nullptr)
        note_pane_images_finish(pane->images, index);
}
static enum image_outcome insert_image(struct note_pane *_Nonnull pane,
                                       ITextDocument *_Nonnull document, size_t index,
                                       const struct image_bitmap *_Nonnull bitmap)
{
    CHARRANGE selection;
    SendMessageW(pane->handle, EM_EXGETSEL, 0, (LPARAM)&selection);
    LRESULT first = SendMessageW(pane->handle, EM_GETFIRSTVISIBLELINE, 0, 0);
    LRESULT anchor = SendMessageW(pane->handle, EM_LINEINDEX, (WPARAM)first, 0);
    POINTL before = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&before, anchor);
    LRESULT modified = SendMessageW(pane->handle, EM_GETMODIFY, 0, 0);
    pane->readiness = NOTE_PANE_READINESS_STREAMING;
    enum image_outcome outcome = IMAGE_FAILED;
    if (SendMessageW(pane->handle, EM_SETREADONLY, FALSE, 0) != 0)
        outcome = note_pane_images_insert(pane->images, document, index, bitmap);
    bool readonly = SendMessageW(pane->handle, EM_SETREADONLY, TRUE, 0) != 0;
    bool resumed = finish_recolor(pane, document);
    SendMessageW(pane->handle, EM_EXSETSEL, 0, (LPARAM)&selection);
    POINTL after = {0};
    SendMessageW(pane->handle, EM_POSFROMCHAR, (WPARAM)&after, anchor);
    SendMessageW(pane->handle, EM_SETMODIFY, (WPARAM)(modified != 0), 0);
    pane->readiness = NOTE_PANE_READINESS_READY;
    LONGLONG shift = (LONGLONG)after.y - before.y;
    shift = shift < LONG_MIN ? LONG_MIN : shift;
    shift = shift > LONG_MAX ? LONG_MAX : shift;
    bool moved = project_scroll(pane, (LONG)shift);
    (void)moved;
    if (!readonly)
    {
        EnableWindow(pane->handle, FALSE);
        pane->readiness = NOTE_PANE_READINESS_UNAVAILABLE;
    }
    return readonly && resumed ? outcome : IMAGE_FAILED;
}
enum image_outcome note_pane_insert_image(struct note_pane *_Nonnull pane, size_t index,
                                          const struct image_bitmap *_Nonnull bitmap)
{
    if (pane->images == nullptr || pane->handle == nullptr ||
        pane->readiness != NOTE_PANE_READINESS_READY || pane->composing)
        return IMAGE_FAILED;
    ITextDocument *_Nullable document = text_document(pane);
    if (document == nullptr)
        return IMAGE_FAILED;
    enum image_outcome result = IMAGE_FAILED;
    if (resume_recolor(pane, document, PANE_MODE_VIEW) &&
        SUCCEEDED(document->lpVtbl->Undo(document, tomSuspend, nullptr)))
        result = insert_image(pane, document, index, bitmap);
    document->lpVtbl->Release(document);
    return result;
}
enum image_outcome note_pane_resize_image(struct note_pane *_Nonnull pane)
{
    if (pane->images == nullptr)
        return IMAGE_READY;
    size_t index = 0;
    const struct image_bitmap *bitmap = note_pane_images_resize_next(pane->images, &index);
    if (bitmap == nullptr)
        return IMAGE_READY;
    enum image_outcome result = note_pane_insert_image(pane, index, bitmap);
    return result == IMAGE_READY ? IMAGE_PENDING : result;
}
void note_pane_destroy(struct note_pane *_Nullable pane)
{
    if (pane == nullptr)
    {
        return;
    }
    cancel_scroll(pane);
    note_pane_code_button_destroy(pane->code_button);
    pane->code_button = nullptr;
    note_pane_quiet_link_destroy(pane->quiet_link);
    pane->quiet_link = nullptr;
    note_pane_caret_destroy(pane->caret);
    pane->caret = nullptr;
    note_pane_jump_destroy(pane->jump);
    pane->jump = nullptr;
    note_pane_assist_destroy(pane->assist);
    pane->assist = nullptr;
    month_end(pane);
    note_pane_month_destroy(pane->month);
    pane->month = nullptr;
    if (pane->scroll_timer != nullptr)
    {
        SetWindowLongPtrW(pane->scroll_timer, GWLP_USERDATA, 0);
        DestroyWindow(pane->scroll_timer);
        pane->scroll_timer = nullptr;
    }
    if (pane->selection != nullptr)
    {
        pane->selection->lpVtbl->Release(pane->selection);
    }
    if (pane->navigation != nullptr)
    {
        DestroyAcceleratorTable(pane->navigation);
    }
    if (pane->zoom_keys != nullptr)
        DestroyAcceleratorTable(pane->zoom_keys);
    if (pane->link_keys != nullptr)
        DestroyAcceleratorTable(pane->link_keys);
    if (pane->handle != nullptr && IsWindow(pane->handle))
    {
        DestroyWindow(pane->handle);
    }
    if (pane->library != nullptr)
    {
        FreeLibrary(pane->library);
    }
    line_index_destroy(pane->lines);
    note_pane_links_destroy(pane->links);
    note_pane_headings_destroy(pane->headings);
    note_pane_images_destroy(pane->images);
    free(pane->numbered);
    free(pane->taken);
    free(pane);
}
