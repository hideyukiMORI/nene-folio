/* 主窓が所有する一時的な操作入力面。フォーカスの正本は引き続き Win32（ADR 0016）。 */
#ifndef NENEFOLIO_COMMAND_SURFACE_MODE_H
#define NENEFOLIO_COMMAND_SURFACE_MODE_H

enum command_surface_mode : unsigned char
{
    COMMAND_SURFACE_CLOSED,
    COMMAND_SURFACE_EX,
    COMMAND_SURFACE_PALETTE,
    /* ノート内検索。Ex と違い Enter で閉じない（ADR 0023 の決定 4） */
    COMMAND_SURFACE_SEARCH,
    /* 正規表現置換。EDIT を 2 つ持つ唯一の面（ADR 0028 の決定 8(a)・ADR 0016 の補正） */
    COMMAND_SURFACE_REPLACE,
    /* 設定。EDIT を持たず、レイヤー自身がフォーカスと鍵を受ける（ADR 0031 の決定 7） */
    COMMAND_SURFACE_SETTINGS,
    /* Searchable theme choices, sharing the modal settings frame (ADR0049). */
    COMMAND_SURFACE_THEMES,
    /* アプリの情報。設定の枠を共有し、設定と同じく EDIT を持たない（ADR0097） */
    COMMAND_SURFACE_ABOUT,
    /* 履歴から戻す。設定と同じく EDIT を持たず、行数は版の数で変わる（ADR 0038 の決定 12） */
    COMMAND_SURFACE_HISTORY,
    COMMAND_SURFACE_MENU,
    COMMAND_SURFACE_TAG_EDIT,
    COMMAND_SURFACE_TAG_FILTER,
    COMMAND_SURFACE_TAG_MANAGE,
    COMMAND_SURFACE_DISCOVERY,
    /* #941: ノートの移動先のカテゴリを選ぶ。テーマの選択と同じ枠（検索 EDIT と絞り込んだ行） */
    COMMAND_SURFACE_MOVE,
    /* #1425: ブックマークの一覧＋プレビュー。履歴の面と同じ並び（左に一覧・右にプレビュー）で、
     * EDIT を持たない（ADR 0132） */
    COMMAND_SURFACE_BOOKMARKS,
    /* #1518 / ADR0137 decision 4: the agenda of every task list, in the note's place (the right
     * area). Like the history, it has no EDIT: the layer takes the focus and the keys. */
    COMMAND_SURFACE_AGENDA,
    /* #1645 / ADR 0138: the adjustment card owns the keys until it is dismissed. */
    COMMAND_SURFACE_WINDOW_ADJUSTMENT,
    /* #1622 / ADR0137 decision 16: the guide of a task list's writing, a card over the note. No
     * EDIT: the layer takes the focus and the keys. */
    COMMAND_SURFACE_TASK_GUIDE
};

#endif
