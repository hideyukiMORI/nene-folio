/* ui/win32 の子ウィンドウが親へ伝える通知（Win32 の WM_APP 領域）。値の集合は閉じている。 */
#ifndef NENEFOLIO_FOLIO_MESSAGE_H
#define NENEFOLIO_FOLIO_MESSAGE_H

#include <windows.h>

/* ドロワーのノート行が押された。主窓が「編集中なら保存 → 選択 → 同じモードで開く」の順を
 * 1 か所で行う（ADR 0013 の決定 4 / 7）。wParam = カテゴリ・lParam = ノート。同期で送り、
 * 結果の enum folio_state_outcome を LRESULT で受ける。 */
constexpr UINT folio_message_select_note = WM_APP + 1;
/* 操作入力から別の区画へ移ったあとに、主窓が実フォーカスを確認して入力面を閉じる。 */
constexpr UINT folio_message_command_focus_lost = WM_APP + 2;
/* 本文がホイールで動いた。EN_VSCROLL が来ない経路なので、番号の帯を主窓が描き直す
 * （ADR 0026 の決定 4）。 */
constexpr UINT folio_message_pane_scrolled = WM_APP + 3;
/* 番号の桁数が変わったので、帯の幅と本文の矩形を配り直す（決定 6）。描画の途中では動かさない。 */
constexpr UINT folio_message_gutter_resized = WM_APP + 4;
/* ドロワーの右クリックのメニューで選ばれた項目（FR-038・ADR 0039 の決定 11）。
 * 主窓が閉じた switch で既存のコマンドの受け口へ渡す。wParam = enum drawer_menu_item・
 * lParam = 送る側のスタックにある const struct note_ref *（カテゴリ行と行の無い所では
 * ノート番号を使わない）。同期で送り、失敗は主窓が出すので戻り値は使わない。 */
constexpr UINT folio_message_drawer_menu = WM_APP + 5;

constexpr UINT folio_message_accessibility_changed = WM_APP + 6;
constexpr UINT folio_message_accessibility_invoke = WM_APP + 7;
/* drawerの描画で索引のkeyboard focusを調べる。主窓がboolを返す。 */
constexpr UINT folio_message_index_focused = WM_APP + 8;
/* drawerのpointer操作が索引へfocusを置く。 */
constexpr UINT folio_message_index_focus = WM_APP + 9;
/* OS外観を安全な時点で読み直す。モーダルも同じ所有者へ要求する（ADR0057）。 */
constexpr UINT folio_message_appearance_changed = WM_APP + 10;
/* drawerの描画でキーボードの印（focus）を描いてよいかを調べる。主窓がboolを返す（ADR0060）。 */
constexpr UINT folio_message_focus_cues = WM_APP + 11;
/* drawerの描画で「すべてのノートを検索」の欄にfocusがあるかを調べる。主窓がboolを返す。 */
constexpr UINT folio_message_filter_focused = WM_APP + 12;

/* lParamは同期呼出し元が所有するmenu_request。 */
constexpr UINT folio_message_open_menu = WM_APP + 13;
/* drawer操作の結果を主窓のreport_outcomeへ渡す。wParam=folio_state_outcome。 */
constexpr UINT folio_message_report_outcome = WM_APP + 14;
/* modal取消の応答: 0=標準OS面、1=受理、2=IME等により拒否。 */
constexpr UINT folio_message_modal_cancel = WM_APP + 15;
constexpr UINT folio_message_modal_reflow = WM_APP + 16;
/* 最外dispatch/native呼出しが戻った地点で通常終了を一度だけ再開する。 */
constexpr UINT folio_message_close_requested = WM_APP + 17;
/* drawer色選択のowner/取消/暗幕を主窓の同期境界へ集約する。 */
constexpr UINT folio_message_choose_color = WM_APP + 18;
/* 本文倍率の適用後、行番号font/幅と配置を更新する。wParamは変更前の先頭論理行。 */
constexpr UINT folio_message_pane_zoomed = WM_APP + 19;
/* 子が覆う点を主窓のresizeへ通せるか同期で問い合わせる。wParamは未使用、lParamはsignedの
 * screen座標。capture中/最大化中/窓縁以外は0、通せるときだけ1。子は寸法を複製しない。 */
constexpr UINT folio_message_resize_through = WM_APP + 20;
/* 入れ子のOS面が戻ったとき、既存の終了要求を外側の面の取消へ伝える。状態は主窓だけが持つ。 */
constexpr UINT folio_message_close_pending = WM_APP + 21;
/* Explicit Ctrl+Enter from the view pane; parent owns guards and application intent. */
constexpr UINT folio_message_open_web_link = WM_APP + 22;
/* 子のpointer表示が親の既存入力guardを同期で尋ねる。遮断中は非zero、状態は親だけが持つ。 */
constexpr UINT folio_message_pointer_blocked = WM_APP + 23;
/* drawerの選択群が主窓のkeyboard押下表示を同じ所有者へ問い合わせる。 */
constexpr UINT folio_message_part_pressed = WM_APP + 24;
/* #1071 / ADR0118: 主窓が持っている「開く」依頼のリンクを、メッセージの待ちの先頭で開く。受けた
 * 所（WM_COPYDATA の中・起動の直後）では開かない: 送り手を待たせず、ほかの処理の途中に入らない。 */
constexpr UINT folio_message_open_link = WM_APP + 25;
/* #1062 / ADR0120: 本文の欄へファイルが落とされた。wParam は落とした点の本文の文字の位置、
 * lParam は HDROP（送った側のもの。戻ってから送った側が放す）。主窓が取り込みの意図へ渡す。
 * lParam が 0 なら、落とされたが並びを読めなかった（OLE の投下で、送り手のデータを取れない・
 * 壊れている）: 主窓は取り込まず、「読めません」の 1 行だけを出す。
 * 送るのは、欄の WM_DROPFILES（閲覧表示）と、RichEdit の OLE の投下（編集表示。#1195）。 */
constexpr UINT folio_message_files_dropped = WM_APP + 26;
/* 左の欄の固定帯の高さが変わった（絞り込みの札の行・#1199）。主窓が説明の矩形と focus を
 * 合わせ直す。左の欄が描いた後に post する。 */
constexpr UINT folio_message_drawer_band = WM_APP + 27;
/* #1442 / ADR0133: 起動の直後に、前に閉じたときのノートを開く。窓ができた後の、メッセージの待ちの
 * 先頭で開く（リンクと同じ理由）。 */
constexpr UINT folio_message_reopen_last = WM_APP + 28;
/* #1517 / ADR0137: タスクの印が押された。wParam は印の行（原文の行、1 始まり）。押した所
 * （RichEdit の EN_LINK の中）では本文を流し直さず、メッセージの待ちの先頭で切り替える。 */
constexpr UINT folio_message_task_pressed = WM_APP + 29;
/* #1517: 編集表示の Ctrl+Enter。主窓がキャレットの行のタスクを切り替えたら非 0（キーを使った）。
 * タスクの一覧でないノートでは 0 を返し、RichEdit の既定のまま（同期で送る）。 */
constexpr UINT folio_message_task_key = WM_APP + 30;
/* #1518: the drawer asks whether the agenda is open in the right area (its row then has the
 * selected face). Non-zero when it is. */
constexpr UINT folio_message_agenda_open = WM_APP + 31;
/* #1544 / ADR0137 decision 11: the confirmation of putting done tasks away was answered by a key
 * (Enter in the body, Esc). wParam is 1 for 「移す」, 0 for 「やめる」, and 2 when the
 * Enter that answered is no longer held. Sent synchronously from the key's translation. */
constexpr UINT folio_message_tidy_answer = WM_APP + 32;
/* #1611 / ADR0137 decision 16: a character that may ask for candidates (`@`, `＠`, `[`) was put
 * before the editor's caret by typing or by the IME's commit. Sent synchronously by the body after
 * RichEdit has taken the character; the window asks the application for the offer and shows the
 * list. Pasting, Undo and the window's own replacements do not send it. */
constexpr UINT folio_message_assist_typed = WM_APP + 33;
/* A key while the candidates are up, sent synchronously from the key's translation (the key is
 * then not translated: no WM_CHAR follows). wParam is one of the folio_assist_key values. */
constexpr UINT folio_message_assist_key = WM_APP + 34;
constexpr WPARAM folio_assist_key_next = 0;     /* Ctrl+J, Down */
constexpr WPARAM folio_assist_key_previous = 1; /* Ctrl+K, Up */
constexpr WPARAM folio_assist_key_accept = 2;   /* Enter, Tab */
constexpr WPARAM folio_assist_key_close = 3;    /* Esc, and any key that goes on to the body */
/* A row of the candidates was pressed with the mouse. wParam is the row. Posted by the list: the
 * replacement runs at the head of the message wait, not inside the list's procedure. */
constexpr UINT folio_message_assist_pressed = WM_APP + 35;
/* #1617 / ADR0137 decisions 15 and 16: a key while the small month is up, sent synchronously from
 * the key's translation (the key is then not translated: no WM_CHAR follows). wParam is one of
 * the folio_month_key values. */
constexpr UINT folio_message_month_key = WM_APP + 36;
constexpr WPARAM folio_month_key_previous_day = 0;   /* h, Left */
constexpr WPARAM folio_month_key_next_day = 1;       /* l, Right */
constexpr WPARAM folio_month_key_previous_week = 2;  /* k, Up */
constexpr WPARAM folio_month_key_next_week = 3;      /* j, Down */
constexpr WPARAM folio_month_key_previous_month = 4; /* H, Page Up */
constexpr WPARAM folio_month_key_next_month = 5;     /* L, Page Down */
constexpr WPARAM folio_month_key_mark = 6;           /* `.`: the range's first end */
constexpr WPARAM folio_month_key_accept = 7;         /* Enter */
constexpr WPARAM folio_month_key_close = 8;          /* q, Esc, and a key that goes on */
constexpr WPARAM folio_month_key_nothing = 9; /* a key the month keeps and does nothing with */
/* A day of the small month, or one of its title's arrows, was pressed with the mouse. wParam is
 * the cell (0..41) or one of the two values below. Posted by the month: the replacement runs at
 * the head of the message wait, not inside the month's procedure. */
constexpr UINT folio_message_month_pressed = WM_APP + 37;
constexpr WPARAM folio_month_press_previous = 42; /* the title's arrow to the month before */
constexpr WPARAM folio_month_press_next = 43;     /* the title's arrow to the month after */
#endif
