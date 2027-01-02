/* 文言の正本の単体（FR なし・ADR 0030 の「検証」）。
 * 期待表は **#74 の前のソースから機械的に写した**もので、ui_text の表と 1 字ずつ突き合わせる
 * （#65 と同じ手順。道具は out/design/2026-09-22/ui-text-probe/）。
 *
 * **どこにも残らない文言が 2 つある**ので期待表には無い。どちらも全値の switch の後ろの
 * 到達しない既定で、表示されたことが無い:
 *   - "このノート内を検索  "（folio_window.c の search_direction_label）
 *   - "実行ファイルの場所が取得できません。"（main.c の adapter_failure）
 * 確保に失敗したときの退避の文言（name_prompt.c の「エラー表示の記憶域が不足しています。…」）も、
 * 確保そのものが無くなるので消える（決定 5）。
 *
 * #76（ADR 0032）で期待表が動いたのは次の 2 種類だけである:
 *   - 構文の見本を ASCII に揃えた 2 件（HELP_EX_SUBSTITUTE と COMMAND_SUBSTITUTE の
 *     「パターン／置換」→ `pattern` / `replacement`。決定 3）
 *   - この単位で新しく足した 5 つの ID（HELP_EX_SET_LANGUAGE・SETTINGS_LANGUAGE と 3 つの自称） */
#include "folio_command.h"
#include "folio_language.h"
#include "folio_shortcut.h"
#include "ui_text.h"
#include "ui_text_request.h"
#include "unit_tests.h"
#include "utf16_text.h"

#include <string.h>

/* 変更前の文言（機械的に写した）。ui_text.c の表と 1 字も違ってはいけない。 */
static const char *_Nonnull const expected[] = {
    [UI_TEXT_COMMAND_DISCOVER_NOTES] = "ノートを探す",
    [UI_TEXT_COMMAND_MOVE_NOTE] = "カテゴリを移動",
    [UI_TEXT_MOVE_TITLE] = "移動先のカテゴリを選ぶ",
    [UI_TEXT_MOVE_FILTER] = "カテゴリ名で検索",
    [UI_TEXT_MOVE_GUIDANCE] = "↑↓で選ぶ・Enterで移動・Escでやめる",
    [UI_TEXT_MOVE_COUNT] = "{k} / {n} 件",
    [UI_TEXT_MOVE_EMPTY] = "一致するカテゴリがありません",
    [UI_TEXT_MOVE_SOURCE] = "移すノート: {from} / {name}",
    [UI_TEXT_MOVE_CURRENT] = "{name}（いまのカテゴリ）",
    [UI_TEXT_DISCOVERY_INPUT] = "名前・カテゴリ（文字を飛ばしても当たる）",
    [UI_TEXT_DISCOVERY_CONDITIONS] = "この検索だけ: {from} / タグ{n}件 ({name}) / {to}",
    [UI_TEXT_DISCOVERY_ALL] = "すべてのノート",
    [UI_TEXT_DISCOVERY_FAVORITES] = "お気に入りのみ",
    [UI_TEXT_DISCOVERY_MANUAL] = "手動順",
    [UI_TEXT_DISCOVERY_FAVORITES_FIRST] = "お気に入り優先",
    [UI_TEXT_DISCOVERY_TAG_REMOVE] = "{name} を解除 ({k}/{n})",
    [UI_TEXT_DISCOVERY_STAR_CLEAR] = "星の条件を解除",
    [UI_TEXT_DISCOVERY_CLEAR] = "条件を全解除",
    [UI_TEXT_DISCOVERY_PREVIOUS_TAG] = "前のタグ",
    [UI_TEXT_DISCOVERY_NEXT_TAG] = "次のタグ",
    [UI_TEXT_DISCOVERY_OPEN] = "開く",
    [UI_TEXT_DISCOVERY_RESULTS] = "結果を見る",
    [UI_TEXT_DISCOVERY_PREVIEW] = "原文を見る",
    [UI_TEXT_DISCOVERY_PREPARING] = "保存済み本文を確認中 {k}/{n}",
    [UI_TEXT_DISCOVERY_MATCHING] = "名前を検索中…",
    [UI_TEXT_DISCOVERY_READY] = "{n}件の一致、{k}件を表示{from}",
    [UI_TEXT_DISCOVERY_RANKED] =
        "{n}件の一致、上位{k}件を表示（完全→前方→部分→あいまいの順）{from}",
    [UI_TEXT_DISCOVERY_FIRST] = "{n}件の一致、先頭の{k}件を表示{from}",
    [UI_TEXT_DISCOVERY_INCOMPLETE] = " / 読取不能{k}件・タグ解析不可{n}件",
    [UI_TEXT_DISCOVERY_PREVIEW_NONE] = "候補を選ぶと保存済み原文を表示します。",
    [UI_TEXT_DISCOVERY_PREVIEW_WAIT] = "原文を読み込み中…",
    [UI_TEXT_DISCOVERY_PREVIEW_UNREADABLE] = "このノートの保存済み本文を読み取れません。",
    [UI_TEXT_DISCOVERY_PREVIEW_TITLE] = "{from} / {name}",
    [UI_TEXT_DISCOVERY_FULL] = "原文 {n}行",
    [UI_TEXT_DISCOVERY_LINE_LIMIT] = "原文の先頭{n}行を表示（行数上限）",
    [UI_TEXT_DISCOVERY_BYTE_LIMIT] = "原文の先頭{n}行までを表示（16KiB上限）",
    [UI_TEXT_DISCOVERY_ROW] = "{from} / {name} — {to}",
    [UI_TEXT_DISCOVERY_MATCH_ALL] = "全件",
    [UI_TEXT_DISCOVERY_NAME_EXACT] = "名前の完全一致",
    [UI_TEXT_DISCOVERY_NAME_PREFIX] = "名前の前方一致",
    [UI_TEXT_DISCOVERY_NAME_CONTAINS] = "名前の部分一致",
    [UI_TEXT_DISCOVERY_NAME_SUBSEQUENCE] = "名前のあいまい一致",
    [UI_TEXT_DISCOVERY_CATEGORY_EXACT] = "カテゴリの完全一致",
    [UI_TEXT_DISCOVERY_CATEGORY_PREFIX] = "カテゴリの前方一致",
    [UI_TEXT_DISCOVERY_CATEGORY_CONTAINS] = "カテゴリの部分一致",
    [UI_TEXT_DISCOVERY_CATEGORY_SUBSEQUENCE] = "カテゴリのあいまい一致",
    [UI_TEXT_DISCOVERY_HINT] =
        "候補の移動はプレビューだけ。Enterで開く、Ctrl+Enterで編集表示で開く、Escで閉じる。",
    [UI_TEXT_DISCOVERY_MODE_LABEL] = "検索対象",
    [UI_TEXT_DISCOVERY_MODE_NAMES] = "名前",
    [UI_TEXT_DISCOVERY_MODE_BODY] = "本文",
    [UI_TEXT_DISCOVERY_BODY_INPUT] = "保存済み本文（書いたとおりに探す）",
    [UI_TEXT_DISCOVERY_BODY_EMPTY] = "本文の検索語を入力してください。",
    [UI_TEXT_DISCOVERY_BODY_MATCHING] = "本文を検索中…",
    [UI_TEXT_DISCOVERY_BODY_OPEN] = "一致行を開く",
    [UI_TEXT_DISCOVERY_EDIT_OPEN] = "編集で開く",
    [UI_TEXT_DISCOVERY_KEY_OPEN] = "Enter",
    [UI_TEXT_DISCOVERY_KEY_EDIT] = "Ctrl+Enter",
    [UI_TEXT_DISCOVERY_KEY_NAMES] = "Alt+←",
    [UI_TEXT_DISCOVERY_KEY_BODY] = "Alt+→",
    [UI_TEXT_DISCOVERY_BODY_FIRST] = "本文の最初の一致",
    [UI_TEXT_DISCOVERY_BODY_SNIPPET] = "最初の一致 {k}行: {from}{name}{to}",
    [UI_TEXT_DISCOVERY_BODY_RANGE] = "原文 {k}–{n}行{from}{to}{name}",
    [UI_TEXT_DISCOVERY_BODY_LEADING] = " / 先頭行の一部を省略",
    [UI_TEXT_DISCOVERY_BODY_TRAILING] = " / 末尾行の一部を省略",
    [UI_TEXT_DISCOVERY_BODY_LINE_LIMIT] = " / 80行上限",
    [UI_TEXT_DISCOVERY_BODY_BYTE_LIMIT] = " / 16KiB上限",
    [UI_TEXT_DISCOVERY_BODY_HINT] =
        "保存済み本文の最初の一致。Enterで閲覧表示、Ctrl+Enterで編集表示へ開きます。",
    [UI_TEXT_DISCOVERY_CHANGED] =
        "保存内容が検索時から変わったため、一致箇所へは移動していません。",
    [UI_TEXT_DISCOVERY_ELLIPSIS] = "…",
    [UI_TEXT_OPEN_LINK_INVALID] = "リンクの形が正しくないため、開けませんでした。",
    [UI_TEXT_OPEN_LINK_BUSY] = "ほかの操作の途中です。終えてから、もう一度リンクを開いてください。",
    [UI_TEXT_OPEN_LINK_NO_CATEGORY] = "リンクのカテゴリが見つかりません。何も開いていません。",
    [UI_TEXT_OPEN_LINK_NO_NOTE] = "リンクのノートが見つかりません。何も開いていません。",
    [UI_TEXT_OPEN_LINK_LINES] = "指定の文は見つかりませんでした。指定の行を選んでいます。",
    [UI_TEXT_OPEN_LINK_ELSEWHERE] =
        "指定の行の近くには無く、ノート内の別の場所の文を選んでいます。",
    [UI_TEXT_OPEN_LINK_NO_PLACE] = "指定の箇所は見つかりませんでした。ノートを開きました。",
    [UI_TEXT_OUTSIDE_RELOADED] = "外部の変更を読み込みました。",
    [UI_TEXT_OUTSIDE_CHANGED] = "このノートは外部で変更されました。編集中の本文はそのままです。",
    [UI_TEXT_DISCARD_KEPT] = "ファイルを読み直せなかったため、最後に読んだ本文に戻しました。",
    [UI_TEXT_IMAGE_DROP_VIEWING] = "編集表示で落としてください。閲覧表示では画像を取り込みません。",
    [UI_TEXT_IMAGE_DROP_UNTITLED] = "名前を付けて保存してから、画像を落としてください。",
    [UI_TEXT_IMAGE_DROP_NO_NOTE] = "ノートを開いてから、画像を落としてください。",
    [UI_TEXT_IMAGE_DROP_BUSY] = "前の画像を取り込んでいます。終わってから落としてください。",
    [UI_TEXT_IMAGE_DROP_PROGRESS] = "画像を取り込んでいます（{k}/{n}）",
    [UI_TEXT_IMAGE_DROP_TAKEN] = "{n}件の画像を取り込みました。",
    [UI_TEXT_IMAGE_DROP_SOME_NOT_IMAGE] =
        "{n}件を取り込みました。{k}件はPNGでもJPEGでもないため、取り込んでいません。",
    [UI_TEXT_IMAGE_DROP_SOME_TOO_LARGE] =
        "{n}件を取り込みました。{k}件は16MBを超えるため、取り込んでいません。",
    [UI_TEXT_IMAGE_DROP_SOME_UNREADABLE] =
        "{n}件を取り込みました。{k}件は読めないため、取り込んでいません。",
    [UI_TEXT_IMAGE_DROP_SOME_NOT_STORED] =
        "{n}件を取り込みました。{k}件はimagesフォルダへ書けないため、取り込んでいません。",
    [UI_TEXT_IMAGE_DROP_SOME_BEYOND] = "{n}件を取り込みました。1回に取り込めるのは{offset}"
                                       "件までで、残りの{k}件は取り込んでいません。",
    [UI_TEXT_IMAGE_DROP_SOME_MIXED] =
        "{n}件を取り込みました。{k}"
        "件は取り込んでいません（画像でない・大きすぎる・読めない・上限を超えたなど）。",
    [UI_TEXT_IMAGE_DROP_NONE_NOT_IMAGE] = "取り込んでいません。PNGかJPEGの画像を落としてください。",
    [UI_TEXT_IMAGE_DROP_NONE_TOO_LARGE] = "取り込んでいません。1枚は16MBまでです。",
    [UI_TEXT_IMAGE_DROP_NONE_UNREADABLE] = "取り込んでいません。ファイルを読めません。",
    [UI_TEXT_IMAGE_DROP_NONE_NOT_STORED] = "取り込んでいません。imagesフォルダへ書けません。",
    [UI_TEXT_IMAGE_DROP_NONE_MIXED] =
        "取り込んでいません。画像でない・大きすぎる・読めないファイルでした。",
    [UI_TEXT_IMAGE_DROP_NOT_WRITTEN] =
        "{n}件をimagesフォルダへ写しましたが、ノートが切り替わったため本文には書いていません。",
    [UI_TEXT_IMAGE_DROP_NOT_INSERTED] =
        "{n}件をimagesフォルダへ写しましたが、本文へ書き込めませんでした。",
    [UI_TEXT_IMAGE_DROP_STOPPED] = "ノートが切り替わったため、画像を取り込んでいません。",
    [UI_TEXT_REQUEST_PROMPT_TITLE] = "ノートを開く依頼",
    [UI_TEXT_REQUEST_PROMPT_MESSAGE] =
        "「{name}」を開く依頼が来ました。「{from}」に、保存していない変更があります。",
    [UI_TEXT_REQUEST_PROMPT_SAVE] = "保存して開く(&S)",
    [UI_TEXT_REQUEST_PROMPT_SAVE_HINT] = "「{from}」を保存してから開きます。",
    [UI_TEXT_REQUEST_PROMPT_KEEP] = "別の名前で残して開く(&K)",
    [UI_TEXT_REQUEST_PROMPT_KEEP_HINT] =
        "編集中の本文を「{to}」として保存します。「{from}」のファイルは変えません。",
    [UI_TEXT_REQUEST_PROMPT_DECLINE] = "開かない(&N)",
    [UI_TEXT_REQUEST_PROMPT_DECLINE_HINT] = "このまま編集を続けます。",
    [UI_TEXT_OUTSIDE_PROMPT_TITLE] = "外部で変更されたノート",
    [UI_TEXT_OUTSIDE_PROMPT_MESSAGE] =
        "「{from}」のファイルが、NeNe Folio "
        "の外で変更されました。編集中の変更は、まだ保存していません。",
    [UI_TEXT_OUTSIDE_PROMPT_KEEP] = "編集中の本文を別の名前で残す(&K)",
    [UI_TEXT_OUTSIDE_PROMPT_KEEP_HINT] =
        "編集中の本文を「{to}」として保存します。「{from}」は外部の版のままです。",
    [UI_TEXT_OUTSIDE_PROMPT_RELOAD] = "外部の変更を読み込む(&R)",
    [UI_TEXT_OUTSIDE_PROMPT_RELOAD_HINT] = "編集中の変更を捨てて、ファイルから読み直します。",
    [UI_TEXT_OUTSIDE_PROMPT_CONTINUE] = "このまま編集を続ける(&C)",
    [UI_TEXT_OUTSIDE_PROMPT_CONTINUE_HINT] = "保存すると、また聞きます。",
    [UI_TEXT_REQUEST_KEPT] = "編集中の本文を「{to}」として残しました。",
    [UI_TEXT_TAG_MANAGE_SOURCE] = "対象のタグ: {name}",
    [UI_TEXT_TAG_MANAGE_CHANGE] = "変更内容",
    [UI_TEXT_CODE_COPY] = "コピー",
    [UI_TEXT_CODE_COPIED] = "コードをコピーしました。",
    [UI_TEXT_FAILURE_CODE_COPY_REJECTED] = "このコードブロックはコピーできません。",
    [UI_TEXT_FAILURE_SOURCE_UNMAPPED] = "この場所の原文を特定できません。",
    [UI_TEXT_FAILURE_LEDGER_CHANGED_OUTSIDE] =
        "一覧がアプリの外で変わっていたので読み直しました。操作は行っていません。",
    [UI_TEXT_FAILURE_LEDGER_REFRESHED] = "アプリの外で変わった一覧を読み直しました。",
    [UI_TEXT_FAILURE_CLIPBOARD_BUSY] =
        "ほかのアプリがクリップボードを使用中です。もう一度お試しください。",
    [UI_TEXT_FAILURE_CLIPBOARD_UNAVAILABLE] = "クリップボードへコピーできませんでした。",
    [UI_TEXT_CODE_COPY_DONE] = "完了",
    [UI_TEXT_COMMAND_MANAGE_TAGS] = "タグを管理",
    [UI_TEXT_TAG_MANAGE_TITLE] = "タグの全体管理",
    [UI_TEXT_TAG_MANAGE_TOTAL] = "{n} 個",
    [UI_TEXT_TAG_MANAGE_RENAME] = "名前を変える",
    [UI_TEXT_TAG_MANAGE_REMOVE] = "削除…",
    [UI_TEXT_TAG_MANAGE_TARGET] = "「{name}」を",
    [UI_TEXT_TAG_MANAGE_KEY_DELETE] = "Del",
    [UI_TEXT_TAG_MANAGE_PREPARE] = "対象を確認",
    [UI_TEXT_TAG_MANAGE_APPLY] = "変更を実行",
    [UI_TEXT_TAG_MANAGE_STOP] = "中止",
    [UI_TEXT_TAG_MANAGE_RETRY] = "残りを確認し直す",
    [UI_TEXT_TAG_MANAGE_BACK] = "戻る",
    [UI_TEXT_TAG_MANAGE_CLOSE] = "閉じる",
    [UI_TEXT_TAG_MANAGE_NAME] = "新しいタグ名",
    [UI_TEXT_TAG_MANAGE_SCOPE] =
        "全カテゴリの保存済みノートが対象です。検索・星・タグの絞り込みに関係なく変更します。",
    [UI_TEXT_TAG_MANAGE_INTENT_RENAME] = "「{from}」→「{to}」",
    [UI_TEXT_TAG_MANAGE_INTENT_REMOVE] = "「{name}」を解除（ノートは残ります）",
    [UI_TEXT_TAG_MANAGE_MERGE] =
        "既存のタグへ統合します。元の二つのタグへの一括取り消しはできません。",
    [UI_TEXT_TAG_MANAGE_PREPARING] = "対象を確認中 {k} / {n}",
    [UI_TEXT_TAG_MANAGE_PREVIEW] = "変更対象 {k}件 ・ 見送り {n}件",
    [UI_TEXT_TAG_MANAGE_APPLYING] = "変更済み {k}件 ・ 未処理 {n}件",
    [UI_TEXT_TAG_MANAGE_RESULT] = "変更済み {k}件 ・ 見送り {n}件 ・ 失敗 {offset}件",
    [UI_TEXT_TAG_MANAGE_PENDING] = "未処理 {n}件。変更済みのノートは元に戻りません。",
    [UI_TEXT_TAG_MANAGE_STOPPED] = "中止しました。変更済みのノートは元に戻りません。",
    [UI_TEXT_TAG_MANAGE_ROW] = "{from} / {name} — {to}",
    [UI_TEXT_TAG_MANAGE_READY] = "変更予定",
    [UI_TEXT_TAG_MANAGE_CHANGED] = "変更済み",
    [UI_TEXT_TAG_MANAGE_UNCHANGED] = "変更なし",
    [UI_TEXT_TAG_MANAGE_UNREADABLE] = "読み取れません",
    [UI_TEXT_TAG_MANAGE_UNAVAILABLE] = "タグを解釈できません",
    [UI_TEXT_TAG_MANAGE_LIMIT] = "更新後に上限を超えます",
    [UI_TEXT_TAG_MANAGE_CONFLICT] = "確認後に変更・削除されています",
    [UI_TEXT_TAG_MANAGE_HISTORY_FAILED] = "履歴を保存できません",
    [UI_TEXT_TAG_MANAGE_WRITE_FAILED] = "本文を保存できません",
    [UI_TEXT_TAG_MANAGE_MEMORY_FAILED] = "メモリ不足",
    [UI_TEXT_TAG_MANAGE_UNPROCESSED] = "未処理",

    [UI_TEXT_STATUS_NOTE_TIMES] = "更新 {from}  ·  作成 {to}",
    [UI_TEXT_STATUS_NOTE_UPDATED] = "更新 {from}",
    [UI_TEXT_STATUS_TIMES_UNAVAILABLE] = "日時を取得できません",
    [UI_TEXT_STATUS_KEYS] = "{from} ヘルプ  ·  {to} コマンド",
    [UI_TEXT_STATUS_HELP] = "{from} ヘルプ",
    [UI_TEXT_STATUS_CONTENT] = "{name}  |  {from}",
    [UI_TEXT_STATUS_TASKS] = "タスク  進行中 {from}  保留 {to}  完了 {name}",
    [UI_TEXT_STATUS_WITH_TASKS] = "{name}  ·  {from}",
    [UI_TEXT_TASK_LIST_BADGE] = "タスク",
    [UI_TEXT_ACCESSIBLE_WITH_BADGE] = "{name}（{from}）",
    [UI_TEXT_KEYS_GROUP_BASIC] = "よく使う操作",
    [UI_TEXT_KEYS_DESC_MODE] = "閲覧・編集を切り替える\n閲覧へ戻るときに保存します。",
    [UI_TEXT_KEYS_DESC_MENU] = "このノートの操作メニューを開く",
    [UI_TEXT_KEYS_DESC_FILTER] = "すべてのノートを検索\n名前と本文で一覧を絞り込みます。",
    [UI_TEXT_KEYS_DESC_PALETTE] = "操作を名前で探す",
    [UI_TEXT_KEYS_DESC_FILE_SCOPE] = "新規・保存・別名保存は、入力欄からも使えます。",
    [UI_TEXT_KEYS_GROUP_VIEW] = "表示と区画の移動",
    [UI_TEXT_KEYS_DESC_DRAWER] = "一覧だけを表示\n窓を細くします。",
    [UI_TEXT_KEYS_KEY_F6] = "F6",
    [UI_TEXT_KEYS_DESC_F6] = "次の区画へ移る",
    [UI_TEXT_KEYS_KEY_SHIFT_F6] = "Shift+F6",
    [UI_TEXT_KEYS_DESC_SHIFT_F6] = "前の区画へ移る",
    [UI_TEXT_KEYS_KEY_TAB] = "Tab",
    [UI_TEXT_KEYS_DESC_TAB] = "区画内の次の操作へ移る",
    [UI_TEXT_KEYS_KEY_SHIFT_TAB] = "Shift+Tab",
    [UI_TEXT_KEYS_DESC_SHIFT_TAB] = "区画内の前の操作へ移る",
    [UI_TEXT_KEYS_GROUP_NOTE] = "ノート本文",
    [UI_TEXT_KEYS_KEY_ESC] = "Esc",
    [UI_TEXT_KEYS_DESC_ESC] = "保存して一覧へ戻る\n編集モードは維持します。",
    [UI_TEXT_KEYS_KEY_ZOOM_WHEEL] = "Ctrl+ホイール",
    [UI_TEXT_KEYS_DESC_ZOOM_WHEEL] = "本文を拡大・縮小する",
    [UI_TEXT_KEYS_KEY_ZOOM_IN] = "Ctrl++",
    [UI_TEXT_KEYS_DESC_ZOOM_IN] = "本文を拡大する",
    [UI_TEXT_KEYS_KEY_ZOOM_OUT] = "Ctrl+-",
    [UI_TEXT_KEYS_DESC_ZOOM_OUT] = "本文を縮小する",
    [UI_TEXT_KEYS_KEY_ZOOM_RESET] = "Ctrl+0",
    [UI_TEXT_KEYS_DESC_ZOOM_RESET] = "本文の倍率を100%に戻す",
    [UI_TEXT_KEYS_KEY_EDIT_LEFT] = "Ctrl+h",
    [UI_TEXT_KEYS_DESC_EDIT_LEFT] = "編集中のカーソルを左へ動かす",
    [UI_TEXT_KEYS_KEY_EDIT_DOWN] = "Ctrl+j",
    [UI_TEXT_KEYS_DESC_EDIT_DOWN] = "編集中のカーソルを下へ動かす",
    [UI_TEXT_KEYS_KEY_EDIT_UP] = "Ctrl+k",
    [UI_TEXT_KEYS_DESC_EDIT_UP] = "編集中のカーソルを上へ動かす",
    [UI_TEXT_KEYS_KEY_EDIT_RIGHT] = "Ctrl+l",
    [UI_TEXT_KEYS_DESC_EDIT_RIGHT] = "編集中のカーソルを右へ動かす",
    [UI_TEXT_KEYS_GROUP_INDEX] = "ノート一覧",
    [UI_TEXT_KEYS_KEY_INDEX_NEXT] = "j",
    [UI_TEXT_KEYS_DESC_INDEX_NEXT] = "一覧の次の項目へ",
    [UI_TEXT_KEYS_KEY_INDEX_PREVIOUS] = "k",
    [UI_TEXT_KEYS_DESC_INDEX_PREVIOUS] = "一覧の前の項目へ",
    [UI_TEXT_KEYS_KEY_INDEX_FIRST] = "gg",
    [UI_TEXT_KEYS_DESC_INDEX_FIRST] = "先頭へ（gを2回）",
    [UI_TEXT_KEYS_KEY_INDEX_LAST] = "G",
    [UI_TEXT_KEYS_DESC_INDEX_LAST] = "末尾へ（Shift+g）",
    [UI_TEXT_KEYS_KEY_INDEX_FOLD] = "h",
    [UI_TEXT_KEYS_DESC_INDEX_FOLD] = "カテゴリを折り畳む",
    [UI_TEXT_KEYS_KEY_INDEX_UNFOLD] = "l",
    [UI_TEXT_KEYS_DESC_INDEX_UNFOLD] = "カテゴリを展開する",
    [UI_TEXT_KEYS_DESC_BODY] = "一覧から本文へ移る",
    [UI_TEXT_KEYS_KEY_SCROLL] = "↑ / ↓",
    [UI_TEXT_KEYS_DESC_SCROLL] = "一覧をスクロールする",
    [UI_TEXT_KEYS_KEY_PAGES] = "PgUp / PgDn",
    [UI_TEXT_KEYS_DESC_INDEX_PAGES] = "一覧をページ単位でスクロールする",
    [UI_TEXT_KEYS_GROUP_SEARCH] = "検索欄と検索結果",
    [UI_TEXT_KEYS_DESC_NEXT_MATCH] = "次の一致へ\n検索の向きは変えません。",
    [UI_TEXT_KEYS_DESC_PREVIOUS_MATCH] = "前の一致へ\n検索の向きは変えません。",
    [UI_TEXT_KEYS_DESC_SEARCH_ENTER] = "ノート内検索欄で、現在の向きの次の一致へ",
    [UI_TEXT_KEYS_DESC_SEARCH_SHIFT_ENTER] = "ノート内検索欄で、逆向きの一致へ",
    [UI_TEXT_KEYS_DESC_SEARCH_ESCAPE] = "ノート内検索を閉じる\n一致の選択は残ります。",
    [UI_TEXT_KEYS_KEY_FILTER_RETURN] = "Esc / Enter",
    [UI_TEXT_KEYS_DESC_FILTER_RETURN] = "全ノート検索欄から一覧へ戻る\n絞り込みは残ります。",
    [UI_TEXT_KEYS_DESC_FILTER_CLEAR] =
        "全ノート検索欄を空にすると絞り込みを解除します。絞り込み中は並び替えと折り畳み・展開ができ"
        "ません。色の変更・保存・編集は使えます。",
    [UI_TEXT_KEYS_GROUP_VIEW_KEYS] = "一覧・閲覧中の文字キー",
    [UI_TEXT_KEYS_KEY_COLON] = ":",
    [UI_TEXT_KEYS_DESC_COLON] = "コマンド入力を開く",
    [UI_TEXT_KEYS_KEY_EDIT] = "i",
    [UI_TEXT_KEYS_DESC_EDIT] = "編集を始める",
    [UI_TEXT_KEYS_KEY_FIND_FORWARD] = "/",
    [UI_TEXT_KEYS_DESC_FIND_FORWARD] = "前方へ検索を始める",
    [UI_TEXT_KEYS_KEY_FIND_BACKWARD] = "?",
    [UI_TEXT_KEYS_DESC_FIND_BACKWARD] = "後方へ検索を始める",
    [UI_TEXT_KEYS_KEY_REPEAT] = "n",
    [UI_TEXT_KEYS_DESC_REPEAT] = "同じ向きで検索を繰り返す",
    [UI_TEXT_KEYS_GROUP_VIEW_MOVE] = "閲覧の本文の移動",
    [UI_TEXT_KEYS_KEY_MOVE_HJKL] = "h / j / k / l",
    [UI_TEXT_KEYS_DESC_MOVE_HJKL] = "左・下・上・右へ（前に数を打つと、その回数）",
    [UI_TEXT_KEYS_KEY_MOVE_WORD] = "w / b",
    [UI_TEXT_KEYS_DESC_MOVE_WORD] = "次の語・前の語へ",
    [UI_TEXT_KEYS_KEY_MOVE_LINE] = "0 / $",
    [UI_TEXT_KEYS_DESC_MOVE_LINE] = "行の頭・行の終わりへ",
    [UI_TEXT_KEYS_KEY_MOVE_DOCUMENT] = "gg / G",
    [UI_TEXT_KEYS_DESC_MOVE_DOCUMENT] = "ノートの先頭・末尾へ",
    [UI_TEXT_KEYS_KEY_MOVE_NUMBER] = "12G / :12",
    [UI_TEXT_KEYS_DESC_MOVE_NUMBER] = "原文のその行へ（:$ は最後の行）",
    [UI_TEXT_KEYS_KEY_MOVE_JUMP] = "s",
    [UI_TEXT_KEYS_DESC_MOVE_JUMP] = "見えている所へ札で跳ぶ（行の札、次に語の札。Esc でやめる）",
    [UI_TEXT_KEYS_KEY_MOVE_HALF] = "d / u",
    [UI_TEXT_KEYS_DESC_MOVE_HALF] = "半画面ぶん下・上へ（Ctrl+d / Ctrl+u も同じ）",
    [UI_TEXT_KEYS_KEY_MOVE_SCREEN] = "H / M / L",
    [UI_TEXT_KEYS_DESC_MOVE_SCREEN] = "見えている上・中・下の行へ",
    [UI_TEXT_KEYS_KEY_MOVE_CENTER] = "zt / zz / zb",
    [UI_TEXT_KEYS_DESC_MOVE_CENTER] = "いまの行を画面の上・中・下へ送る",
    [UI_TEXT_KEYS_KEY_REVERSE] = "N",
    [UI_TEXT_KEYS_DESC_REVERSE] = "逆向きで検索を繰り返す（Shift+n）",
    [UI_TEXT_KEYS_GROUP_REPLACE] = "置換欄",
    [UI_TEXT_KEYS_DESC_REPLACE_TAB] = "パターン欄と置換欄を移る",
    [UI_TEXT_KEYS_DESC_REPLACE_ONE] = "1件置き換える",
    [UI_TEXT_KEYS_KEY_REPLACE_ALL] = "Ctrl+Enter",
    [UI_TEXT_KEYS_DESC_REPLACE_ALL] = "すべて置き換える",
    [UI_TEXT_KEYS_DESC_REPLACE_CLOSE] = "置換欄を閉じる",
    [UI_TEXT_KEYS_GROUP_HELP] = "ヘルプ内の操作",
    [UI_TEXT_KEYS_DESC_HELP_TAB] = "「操作」と「キー」を切り替える",
    [UI_TEXT_KEYS_DESC_HELP_PAGES] = "「キー」の前・次のページへ",
    [UI_TEXT_KEYS_DESC_HELP_SELECT] = "「操作」の候補を選ぶ",
    [UI_TEXT_KEYS_DESC_HELP_RUN] = "「操作」の選んだ候補を実行する",
    [UI_TEXT_KEYS_DESC_HELP_CLOSE] = "ヘルプを閉じる",
    [UI_TEXT_KEYS_GROUP_WIDTH] = "一覧と本文の境界",
    [UI_TEXT_KEYS_DESC_WIDTH_FOCUS] =
        "「両方」で使えます。F6で一覧へ移り、Tabで境界へ移動します。ドラッグでも幅を変えられます。"
        "幅は今回の起動中だけ保持します。",
    [UI_TEXT_KEYS_KEY_WIDTH_ARROWS] = "← / →",
    [UI_TEXT_KEYS_DESC_WIDTH_ARROWS] = "幅を少しずつ調整する",
    [UI_TEXT_KEYS_DESC_WIDTH_PAGES] = "幅を大きく調整する",
    [UI_TEXT_KEYS_KEY_WIDTH_LIMIT] = "Home / End",
    [UI_TEXT_KEYS_DESC_WIDTH_LIMIT] = "最小・最大の幅へ",
    [UI_TEXT_KEYS_DESC_WIDTH_CANCEL] = "ドラッグ中の幅変更を取り消す",
    [UI_TEXT_KEYS_GROUP_EX] = "コマンド入力（Ex）",
    [UI_TEXT_KEYS_KEY_NUMBER_ON] = ":set number",
    [UI_TEXT_KEYS_DESC_NUMBER_ON] = "編集本文の行番号を表示する",
    [UI_TEXT_KEYS_KEY_NUMBER_OFF] = ":set nonumber",
    [UI_TEXT_KEYS_DESC_NUMBER_OFF] = "編集本文の行番号を隠す",
    [UI_TEXT_KEYS_KEY_NUMBER_TOGGLE] = ":set nu!",
    [UI_TEXT_KEYS_DESC_NUMBER_TOGGLE] = "編集本文の行番号を切り替える",
    [UI_TEXT_KEYS_KEY_THEME_DRACULA] = ":set theme=dracula",
    [UI_TEXT_KEYS_DESC_THEME_DRACULA] = "テーマをDraculaにする",
    [UI_TEXT_KEYS_KEY_THEME_SYSTEM] = ":set theme=system",
    [UI_TEXT_KEYS_DESC_THEME_SYSTEM] = "テーマをOSに合わせる",
    [UI_TEXT_KEYS_KEY_LANGUAGE_JA] = ":set language=ja",
    [UI_TEXT_KEYS_DESC_LANGUAGE_JA] = "表示を日本語にする",
    [UI_TEXT_KEYS_KEY_LANGUAGE_EN] = ":set language=en",
    [UI_TEXT_KEYS_DESC_LANGUAGE_EN] = "表示を英語にする",
    [UI_TEXT_KEYS_KEY_LANGUAGE_ZH] = ":set language=zh-Hans",
    [UI_TEXT_KEYS_DESC_LANGUAGE_ZH] = "表示を簡体字中国語にする",
    [UI_TEXT_KEYS_KEY_SUBSTITUTE] = ":%s/pattern/replacement/[g]",
    [UI_TEXT_KEYS_DESC_SUBSTITUTE] =
        "正規表現で置き換える\ngあり: すべて。gなし: 各行の最初の一致。",
    [UI_TEXT_KEYS_DESC_RENAME_CATEGORY] =
        "カテゴリ名を変更する\n名前を続けて入力するか、名前入力面で指定します。",
    [UI_TEXT_KEYS_DESC_TRASH] = "ノートと履歴をごみ箱へ移す\n確認なしで実行します。",
    [UI_TEXT_KEYS_DESC_DELETE_CATEGORY] = "空のカテゴリを削除する\n確認なしで実行します。",
    [UI_TEXT_KEYS_EX_ALIASES] = ":{name} / :{from}",
    [UI_TEXT_KEYS_VALUE] = "{name}",
    [UI_TEXT_KEYS_NAME] = "{name} — {from}: {to}",
    [UI_TEXT_KEYS_NOTE_NAME] = "{name} — {to}",

    [UI_TEXT_COMMAND_IMPORT] = "このカテゴリへMarkdownを取り込む",
    [UI_TEXT_COMMAND_EXPORT_NOTE] = "このノートを書き出す",
    [UI_TEXT_COMMAND_EXPORT_CATEGORY] = "保存済みカテゴリをZIPに書き出す",
    [UI_TEXT_COMMAND_EXPORT_ALL] = "保存済み全ノートをZIPに書き出す",
    [UI_TEXT_IMPORT_TITLE] = "「{name}」へ取り込み（同名はスキップ）",
    [UI_TEXT_EXPORT_NOTE_TITLE] = "Markdownを書き出す（編集中の内容を含む）",
    [UI_TEXT_EXPORT_ZIP_TITLE] = "保存済みノートを書き出す（設定・履歴を除く）",
    [UI_TEXT_IMPORT_RESULT] = "{n}件を追加、同名{k}件をスキップ、残り{offset}件。\n{from}",
    [UI_TEXT_EXPORT_DONE] = "書き出しました。元のノートはそのままです。",
    [UI_TEXT_FAILURE_EXPORT_TOO_LARGE] =
        "ZIPの上限は128MiB・65,534ファイル・画像参照4,096件です。画像1枚は16MiBまでです。",
    [UI_TEXT_FAILURE_EXPORT_EXISTS] = "その名前のファイルがあります。別の名前を指定してください。",
    [UI_TEXT_FAILURE_EXPORT_FAILED] =
        "書き出せませんでした。保存先の場所と書き込み権限を確認してください。",
    [UI_TEXT_FAILURE_TRANSFER_UNAVAILABLE] =
        "ファイル選択画面を開けないか、選んだ場所を扱えませんでした。",
    [UI_TEXT_FILTER_MARKDOWN] = "Markdown (*.md)",
    [UI_TEXT_FILTER_ZIP] = "ZIP (*.zip)",

    [UI_TEXT_FAILURE_WEB_LINK_REJECTED] = "このリンクは開けません。",
    [UI_TEXT_FAILURE_REVEAL_UNAVAILABLE] = "エクスプローラーで開けませんでした。",
    [UI_TEXT_FAILURE_REVEAL_ABSENT] =
        "ファイルが見つからないので、エクスプローラーで開けませんでした。",
    [UI_TEXT_FAILURE_WEB_LINK_UNAVAILABLE] = "既定のブラウザーでリンクを開けませんでした。",
    [UI_TEXT_ACCESSIBLE_COMMAND] = "コマンド入力",
    [UI_TEXT_ACCESSIBLE_PALETTE] = "コマンド一覧",
    [UI_TEXT_ACCESSIBLE_PATTERN] = "検索する正規表現",
    [UI_TEXT_ACCESSIBLE_REPLACEMENT] = "置換文字列",
    [UI_TEXT_ACCESSIBLE_CURRENT] = "現在の設定",
    [UI_TEXT_ACCESSIBLE_NO_RESULTS] = "候補がありません。",
    [UI_TEXT_ACCESSIBLE_HEADER] = "共通操作",
    [UI_TEXT_ACCESSIBLE_PANE_TOOLS] = "本文の操作帯",
    [UI_TEXT_ACCESSIBLE_MODE] = "ノートのモード",
    [UI_TEXT_ACCESSIBLE_BODY] = "ノート本文",
    [UI_TEXT_DRAWER_WIDTH] = "一覧の幅",
    [UI_TEXT_DRAWER_WIDTH_HELP] = "境界をドラッグして幅を調整。F6で一覧、Tabで境界へ。左右キーで微"
                                  "調整、PageUp/PageDownで大きく移動、Home/Endで最小/"
                                  "最大。ドラッグ中のEscで取消。幅は起動中だけ保持します。",
    [UI_TEXT_ACCESSIBLE_NAMED_BODY] = "{name} — ノート本文",
    [UI_TEXT_EMPTY] = "",
    [UI_TEXT_FAILURE_EXPORT_IMAGES] =
        "画像を同梱できませんでした。画像の参照先と読み取り権限を確認してください。",
    [UI_TEXT_IMAGES_READING] = "画像を読み込んでいます",
    [UI_TEXT_IMAGES_RESIZING] = "画像を加工しています",
    [UI_TEXT_DIAGRAM_PARSING] = "図を読み取っています",
    [UI_TEXT_DIAGRAM_LAYOUT] = "図を配置しています",
    [UI_TEXT_DIAGRAM_DRAWING] = "図を描画しています",
    [UI_TEXT_DIAGRAM_FAILED] = "図を表示できません。編集でMermaidの原文を確認できます。",
    [UI_TEXT_DIAGRAM_UNSUPPORTED] =
        "図に未対応の種類または構文があります。対応範囲はMarkdownの利用案内を参照してください。",
    [UI_TEXT_DIAGRAM_TOO_LARGE] = "図が表示上限を超えています。いくつかの図に分けてください。",
    [UI_TEXT_MEDIA_LIMIT] = "画像と図の表示数が上限を超えています。ノートを分けてください。",
    [UI_TEXT_IMAGES_ADVISORY] =
        "ローカル画像は、このノートのフォルダー内の images/ に置くと持ち出しやすくなります。",
    [UI_TEXT_IMAGES_FAILED] = "一部の画像を表示できません。編集から閲覧へ戻ると再試行します。",
    [UI_TEXT_IMAGES_EXPORT_EXTERNAL] =
        "images/ 外のローカル画像もZIPへ同梱しますか？参照の変更は書き出すコピーだけに適用します。",
    [UI_TEXT_FAILURE_APPEARANCE_UNAVAILABLE] =
        "Windowsの外観を取得できません。前の配色（初回は通常配色）を保ちます。",
    [UI_TEXT_HIGH_CONTRAST_ACTIVE] = "Windowsの高コントラストを適用中",
    [UI_TEXT_FAILURE_DATA_UNREADABLE] = "data/ を読めませんでした。",
    [UI_TEXT_FAILURE_LEDGER_MALFORMED] =
        "data/ の台帳（categories.json / index.json）が版 1 の形ではありません。",
    [UI_TEXT_FAILURE_STORE_FAILED] = "data/ の台帳（categories.json / "
                                     "index.json）に書き戻せませんでした。表示は変えていません。",
    [UI_TEXT_FAILURE_NO_SUCH_CATEGORY] = "索引に無いカテゴリが操作されました。",
    [UI_TEXT_FAILURE_NO_SUCH_NOTE] = "索引に無いノートが操作されました。",
    [UI_TEXT_FAILURE_NOTE_UNREADABLE] = "ノートを読めませんでした。表示は変えていません。",
    [UI_TEXT_FAILURE_NOTHING_SELECTED] = "ノートを選んでから編集してください。",
    [UI_TEXT_FAILURE_NOT_EDITING] = "編集モードではありません。",
    [UI_TEXT_FAILURE_NOTE_MALFORMED] =
        "編集中の本文に壊れた文字、または扱えない文字があります。保存していません。",
    [UI_TEXT_FAILURE_NOTE_TOO_LARGE] =
        "本文が大きすぎて保存できません。上限は 16 MiB です。本文を減らしてから保存してください。",
    [UI_TEXT_FAILURE_NOTE_UNEDITABLE] = "この本文には編集で保てない文字（U+0007・U+2028・U+"
                                        "2029）があります。閲覧のままにしました。",
    [UI_TEXT_FAILURE_NOTE_STORE_FAILED] =
        "ノートを書き戻せませんでした。編集中の本文はそのままです。"
        "別名で保存するか、編集を破棄して読み直せます。",
    [UI_TEXT_FAILURE_HISTORY_FAILED] =
        "履歴を書けなかったので保存していません。編集中の本文は残っています。"
        "編集を破棄して読み直せます。",
    [UI_TEXT_FAILURE_UNSAVED_CHANGES] =
        "未保存の変更があります。保存するか、未保存変更を破棄して終了してください。",
    [UI_TEXT_FAILURE_NAME_TAKEN] =
        "同じ名前のノートがあります。別の名前を指定してください。既存ファイルは変更していません。",
    [UI_TEXT_FAILURE_LEDGER_STALE] =
        "mdは反映しましたが、台帳（index."
        "json）を書き戻せませんでした。保存を再試行するか、次回の起動で揃います。",
    [UI_TEXT_FAILURE_LEDGER_UNSYNCED] =
        "前回の台帳（index."
        "json）をまだ書き戻せていません。今回の操作は行っていないので、保存を再試行してください。",
    [UI_TEXT_FAILURE_RENAME_PENDING] =
        "名前の変更が途中で止まっています。「名前を変更」から再試行してください。",
    [UI_TEXT_FAILURE_RENAME_UNLOCKED] =
        "data/ に書けないため名前を変更できません。名前は変更していません。",
    [UI_TEXT_FAILURE_RENAME_UNSUPPORTED] = "この data/ では名前を変更できません（ローカルの NTFS "
                                           "以外、またはシンボリックリンク／junction）。",
    [UI_TEXT_FAILURE_RENAME_IDENTITY_FAILED] =
        "元のファイルやカテゴリを確かめられないので名前を変更できません。名前は変更していません。",
    [UI_TEXT_FAILURE_RENAME_JOURNAL_FAILED] =
        "名前変更の記録（data/.rename.json）を書けませんでした。名前は変更していません。",
    [UI_TEXT_FAILURE_RENAME_JOURNAL_BROKEN] =
        "名前変更の記録（data/.rename.json）の版か形を読めません。記録は残しています。",
    [UI_TEXT_FAILURE_RENAME_HALTED] = "名前変更の記録と実ファイルが一致しません。data/.rename.json "
                                      "と data/<カテゴリ>/ を確認してください。",
    [UI_TEXT_FAILURE_SEARCH_MALFORMED] = "検索する語に壊れた文字があります。語は前のままです。",
    [UI_TEXT_FAILURE_DISCOVERY_QUERY_LIMIT] = "検索語は256文字以内で入力してください。",
    [UI_TEXT_FAILURE_DISCOVERY_QUERY_INVALID] =
        "検索できない文字があります。検索語を入力し直してください。",
    [UI_TEXT_FAILURE_FILTERED] =
        "絞り込み中はこの操作ができません。絞り込みを解いてからやり直してください。",
    [UI_TEXT_FAILURE_SETTINGS_UNREADABLE] =
        "設定（data/settings.json）を読めません。既定値で始め、直すまで上書きしません。",
    [UI_TEXT_FAILURE_SETTINGS_STORE_FAILED] =
        "設定（data/settings.json）を書けませんでした。設定は変えていません。",
    [UI_TEXT_FAILURE_PANE_UNAVAILABLE] = "表示中の本文を取り出せませんでした。探していません。",
    [UI_TEXT_FAILURE_PANE_LOAD_FAILED] = "本文読込失敗。同じモードで再試行。",
    [UI_TEXT_FAILURE_PANE_RECOLOR_FAILED] =
        "本文の配色を更新できませんでした。本文は保持しています。テーマの再選択で再試行できます。",
    [UI_TEXT_FAILURE_REPLACE_NO_PATTERN] = "置換するパターンを入れてください。",
    [UI_TEXT_FAILURE_REPLACE_BAD_PATTERN] = "正規表現の書き方が違います。",
    [UI_TEXT_FAILURE_REPLACE_BAD_TEMPLATE] =
        "置換後の文字列の書き方が違います。使えるのは & \\0〜\\9 \\r \\n \\\\ \\& \\/ です。",
    [UI_TEXT_FAILURE_REPLACE_TIMED_OUT] =
        "このパターンは時間がかかりすぎるので止めました。本文は変えていません。",
    [UI_TEXT_FAILURE_REPLACE_TOO_COMPLEX] =
        "このパターンは複雑すぎて当てられません。本文は変えていません。",
    [UI_TEXT_FAILURE_REPLACE_TOO_MANY] = "一致が多すぎます。パターンを狭めてください。",
    [UI_TEXT_FAILURE_REPLACE_TOO_LARGE] = "置き換えた本文が大きすぎます。本文は変えていません。",
    [UI_TEXT_FAILURE_REPLACE_STALE] = "下見が古くなりました。もう一度入力してください。",
    [UI_TEXT_FAILURE_REPLACE_BAD_SPAN] = "選択範囲が正しくありません。本文は変えていません。",
    [UI_TEXT_FAILURE_OUT_OF_MEMORY] = "記憶域が足りません。",
    [UI_TEXT_FAILURE_NAME_REQUIRED] =
        "無題のノートに名前をつけて保存してください。本文は残っています。",
    [UI_TEXT_FAILURE_INVALID_NAME] = "使えない名前です。予約名・末尾の空白やピリオド・区切りを避け"
                                     "、.mdを含め255バイト以内で指定してください。",
    [UI_TEXT_FAILURE_ALREADY_NAMED] = "このノートには名前があります。別名保存（:"
                                      "saveas）または名前変更（:rename）を使ってください。",
    [UI_TEXT_FAILURE_HISTORY_EMPTY] = "履歴はありません。",
    [UI_TEXT_FAILURE_HISTORY_UNREADABLE] = "その版は読めません。",
    [UI_TEXT_FAILURE_BOOKMARKS_UNREADABLE] =
        "ブックマークのファイルを読めません。直すまで、ブックマークは変えられません。",
    [UI_TEXT_FAILURE_BOOKMARKS_FULL] = "ブックマークは 256 件までです。",
    [UI_TEXT_FAILURE_CATEGORY_NAME_INVALID] =
        "使えないカテゴリ名です。先頭のピリオド・予約名・末尾の空白やピリオド・区切りを避け、"
        "255バイト以内で指定してください。",
    [UI_TEXT_FAILURE_CATEGORY_NAME_TAKEN] =
        "同じ名前のカテゴリがあります。別の名前を指定してください。何も変えていません。",
    [UI_TEXT_FAILURE_CATEGORY_NOT_CREATED] =
        "カテゴリのフォルダを作れませんでした。何も変えていません。"
        "data/ に書き込めるか確かめてください。",
    [UI_TEXT_FAILURE_CATEGORY_LEDGER_STALE] =
        "カテゴリは反映しましたが、台帳（categories.json）を書き戻せませんでした。"
        "表示はフォルダに従い、次に台帳を書くときに揃います。",
    [UI_TEXT_FAILURE_TRASH_UNAVAILABLE] =
        "この場所ではごみ箱を使えないため、ノートを移していません。",
    [UI_TEXT_FAILURE_TRASH_BUSY] = "ほかのプログラムが使用中のため、ノートを移していません。",
    [UI_TEXT_FAILURE_TRASH_FAILED] =
        "ごみ箱への移動を確認できませんでした。ファイルとごみ箱を確認してください。"
        "履歴だけ移っている場合があります。",
    [UI_TEXT_FAILURE_CATEGORY_NOT_EMPTY] =
        "ノートが残っているカテゴリや、無題のノートの保存先は削除できません。",
    [UI_TEXT_FAILURE_CATEGORY_HAS_FILES] =
        "フォルダにほかのファイルが残っているので削除していません。フォルダを確認してください。",
    [UI_TEXT_FAILURE_CATEGORY_HISTORY_NOT_RECYCLED] =
        "履歴のごみ箱への移動を確認できないため、カテゴリのフォルダを削除していません。"
        "履歴とごみ箱を確認してください。",
    [UI_TEXT_FAILURE_CATEGORY_REMOVE_FAILED] =
        "カテゴリのフォルダの削除を確認できませんでした。フォルダとごみ箱を確認してください。"
        "履歴や索引だけ処理済みの場合があります。",
    [UI_TEXT_FAILURE_FONT_BUNDLE_UNAVAILABLE] =
        "同梱の書体を読めなかったので、OS の書体で表示します。",
    [UI_TEXT_COMMAND_SAVE] = "保存",
    [UI_TEXT_COMMAND_QUIT] = "保存済みなら終了",
    [UI_TEXT_COMMAND_SAVE_QUIT] = "保存して終了",
    [UI_TEXT_COMMAND_FORCE_QUIT] = "未保存変更を破棄して終了",
    [UI_TEXT_COMMAND_HELP] = "ヘルプ",
    [UI_TEXT_COMMAND_EDIT] = "編集",
    [UI_TEXT_COMMAND_VIEW] = "保存して閲覧",
    [UI_TEXT_COMMAND_NEW] = "新しいノート",
    [UI_TEXT_COMMAND_SAVE_AS] = "別名で保存",
    [UI_TEXT_COMMAND_RENAME] = "名前を変更",
    [UI_TEXT_COMMAND_RENAME_CATEGORY] = "カテゴリ名を変更",
    [UI_TEXT_MENU_RENAME_CATEGORY] = "カテゴリ名を変更…",
    [UI_TEXT_COMMAND_FIND] = "このノート内を検索",
    [UI_TEXT_COMMAND_SET] = "設定を変える（:set number）",
    [UI_TEXT_COMMAND_TOGGLE_NUMBER] = "行番号の表示を切り替える",
    [UI_TEXT_COMMAND_REPLACE] = "置換",
    /* #76 で構文の見本だけ ASCII に揃えた（括弧の外の日本語はそのまま・決定 3）。 */
    [UI_TEXT_COMMAND_SUBSTITUTE] = "正規表現で置換（:%s/pattern/replacement/g）",
    [UI_TEXT_COMMAND_SETTINGS] = "設定",
    [UI_TEXT_COMMAND_LAYOUT_DRAWER] = "一覧のみ表示",
    [UI_TEXT_COMMAND_LAYOUT_BOTH] = "一覧とノートを表示",
    [UI_TEXT_COMMAND_LAYOUT_NOTE] = "ノートのみ表示",
    [UI_TEXT_LAYOUT_BUTTON_DRAWER] = "一覧",
    [UI_TEXT_LAYOUT_BUTTON_BOTH] = "両方",
    [UI_TEXT_LAYOUT_BUTTON_NOTE] = "ノート",
    [UI_TEXT_LAYOUT_GROUP] = "表示",
    [UI_TEXT_LAYOUT_KEY_DRAWER] = "Ctrl+Shift+1",
    [UI_TEXT_LAYOUT_KEY_BOTH] = "Ctrl+Shift+2",
    [UI_TEXT_LAYOUT_KEY_NOTE] = "Ctrl+Shift+3",
    [UI_TEXT_LAYOUT_NARROW_HINT] = "\n窓を細くします。",
    [UI_TEXT_TOOLTIP_NAMED_KEY] = "{name}\n{from}{to}",
    [UI_TEXT_LAYOUT_MENU] = "{name}\t{from}",
    [UI_TEXT_LAYOUT_HELP] = "{from}  {name}",
    [UI_TEXT_TOOLTIP_SETTINGS] = "設定を開く",
    [UI_TEXT_TOOLTIP_CLOSE] = "閉じる",
    [UI_TEXT_TOOLTIP_MINIMIZE] = "最小化",
    [UI_TEXT_TOOLTIP_MAXIMIZE] = "最大化",
    [UI_TEXT_TOOLTIP_RESTORE] = "元に戻す",
    [UI_TEXT_LAYOUT_CHOOSER] = "表示: {name}",
    /* #348（ADR0060 の決定 5）で tooltip を名前とキーの 1 つの元から組むために足した。 */
    [UI_TEXT_TOOLTIP_KEY] = "{from}{to}",
    [UI_TEXT_TOOLTIP_OPERATIONS] = "このノートの操作",
    [UI_TEXT_TOOLTIP_EDIT] = "本文の編集を始める",
    [UI_TEXT_TOOLTIP_TOGGLE_MODE] = "閲覧・編集を切り替える",
    [UI_TEXT_TOOLTIP_DESCRIPTION_KEY] = "{name} ({from})",
    [UI_TEXT_KEY_NEW] = "Ctrl+N",
    [UI_TEXT_KEY_SAVE] = "Ctrl+S",
    [UI_TEXT_KEY_HELP] = "F1",
    [UI_TEXT_KEY_FIND] = "Ctrl+F",
    [UI_TEXT_KEY_CLOSE] = "Alt+F4",
    [UI_TEXT_COMMAND_DISCARD_EDITS] = "編集を破棄して読み直す",
    [UI_TEXT_COMMAND_HISTORY] = "履歴から戻す",
    [UI_TEXT_COMMAND_TRASH_NOTE] = "ノートをごみ箱へ移す",
    [UI_TEXT_MENU_TRASH_NOTE] = "ごみ箱へ移す",
    [UI_TEXT_TRASH_NOTE_COMPLETED] = "一覧から除きました。",
    [UI_TEXT_NOTE_OPENED_IN_VIEW] = "閲覧で開きました。編集で保てない文字があります。",
    [UI_TEXT_COMMAND_DELETE_CATEGORY] = "カテゴリを削除",
    [UI_TEXT_MENU_DELETE_CATEGORY] = "カテゴリを削除",
    [UI_TEXT_FAILURE_CATEGORY_NOT_SELECTED] = "カテゴリを選んでください。",
    [UI_TEXT_COMMAND_NEW_CATEGORY] = "新しいカテゴリ",
    [UI_TEXT_MENU_RECOLOR] = "色を変える…",
    [UI_TEXT_MENU_UNDO] = "元に戻す",
    [UI_TEXT_MENU_CUT] = "切り取り",
    [UI_TEXT_MENU_COPY] = "コピー",
    [UI_TEXT_MENU_PASTE] = "貼り付け",
    [UI_TEXT_MENU_SELECT_ALL] = "すべて選択",
    [UI_TEXT_MENU_OPEN_LINK] = "リンクを開く",
    [UI_TEXT_MENU_COPY_LINK] = "リンクをコピー",
    [UI_TEXT_MENU_EDIT_HERE] = "ここを編集",
    [UI_TEXT_MENU_COPY_MARKDOWN] = "Markdownとしてコピー",
    [UI_TEXT_MENU_RENAME_NOTE] = "名前を変更…",
    [UI_TEXT_MENU_NEW_CATEGORY] = "新しいカテゴリ…",
    [UI_TEXT_MENU_NEW_NOTE_IN_CATEGORY] = "このカテゴリに新しいノート",
    [UI_TEXT_SESSION_UNTITLED] = "無題のノートを保存してから終了してください。",
    [UI_TEXT_SESSION_RENAME_PENDING] = "名前変更の復旧を完了してから終了してください。",
    [UI_TEXT_SESSION_COMPOSING] = "文字の変換を確定してから終了してください。",
    [UI_TEXT_SESSION_BUSY] = "開いている操作を終えてから終了してください。",
    [UI_TEXT_SESSION_SAVE_INCOMPLETE] = "保存処理が未完了です。保存を再試行してください。",
    [UI_TEXT_TITLE_UNTITLED] = "無題",
    [UI_TEXT_TITLE_RECOVERING] = "名前変更の復旧待ち",
    [UI_TEXT_TITLE_CATEGORY_RECOVERING] = "復旧待ち",
    [UI_TEXT_CHIP_VIEW] = "閲覧",
    [UI_TEXT_CHIP_EDIT] = "編集",
    [UI_TEXT_PLACEHOLDER_FILTER] = "すべてのノートを検索",
    /* #86 で足した。索引の頭の帯の右に出す「一致 / 総数」（ADR 0024 の 2026-09-22 の補正 7）。 */
    [UI_TEXT_STATUS_FILTER_PREPARING] = "準備中",
    [UI_TEXT_STATUS_FILTER_COUNT] = "{k} / {n}",
    /* #1215: the count in the heading row says what it counts. */
    [UI_TEXT_STATUS_NOTE_UNIT] = "ノート",
    [UI_TEXT_STATUS_SEARCH_FORWARD] = "このノート内を検索 / Enter: 次へ",
    [UI_TEXT_STATUS_SEARCH_BACKWARD] = "このノート内を検索 / Enter: 前へ",
    [UI_TEXT_STATUS_SEARCH_MALFORMED] = "検索できない文字があります",
    [UI_TEXT_STATUS_SEARCH_BAD_SPAN] = "選択の範囲を読めません",
    [UI_TEXT_STATUS_SEARCH_NOT_FOUND] = "見つかりません",
    [UI_TEXT_STATUS_SEARCH_FOUND] = "{k} / {n} 件",
    [UI_TEXT_ACTION_SEARCH_PREVIOUS] = "◀ 前へ",
    [UI_TEXT_ACTION_SEARCH_NEXT] = "次へ ▶",
    [UI_TEXT_STATUS_REPLACE_POSITION] = " 位置 {offset}",
    [UI_TEXT_STATUS_REPLACE_COUNT] = "{name} / {k} 件",
    [UI_TEXT_ACTION_REPLACE_ONE] = "1 件",
    [UI_TEXT_ACTION_REPLACE_ALL] = "すべて",
    [UI_TEXT_STATUS_COMMAND_NOT_FOUND] = "一致する操作がありません。",
    [UI_TEXT_STATUS_PALETTE_CLICK] = "操作をクリックすると実行します。",
    [UI_TEXT_STATUS_PALETTE_FILTER] = "下の欄に名前を入力すると絞り込めます。",
    /* #69（main）が足したヘルプのページ送りの札。変更前の #74 の木には無く、
     * 連結で作っていた「1/2」を置換子に移した（取り込みのときの 1 件）。 */
    [UI_TEXT_STATUS_PALETTE_PAGES] = "{k}/{n}",
    [UI_TEXT_ACTION_KEYS_HIDE] = "キー操作を閉じる",
    [UI_TEXT_ACTION_KEYS_SHOW] = "キー操作を表示",
    [UI_TEXT_ACTION_PALETTE_PREVIOUS] = "↑ 前",
    [UI_TEXT_ACTION_PALETTE_NEXT] = "↓ 次",
    [UI_TEXT_ACTION_OPERATIONS] = "操作 ▾",
    [UI_TEXT_THEME_TITLE] = "テーマを選ぶ",
    [UI_TEXT_THEME_CHOOSE] = "テーマを選ぶ…",
    [UI_TEXT_THEME_FILTER] = "テーマ名で検索",
    [UI_TEXT_THEME_BACK] = "‹ 設定",
    [UI_TEXT_THEME_GUIDANCE] = "↑↓でプレビュー・Enterで確定・Escで戻す",
    [UI_TEXT_THEME_COUNT] = "{k} / {n} 件",
    [UI_TEXT_THEME_EMPTY] = "一致するテーマがありません",
    [UI_TEXT_THEME_SAMPLE] = "Aa",
    [UI_TEXT_SETTINGS_THEME] = "テーマ",
    [UI_TEXT_SETTINGS_THEME_SYSTEM] = "OS に従う",
    [UI_TEXT_SETTINGS_THEME_LIGHT] = "ライト",
    [UI_TEXT_SETTINGS_THEME_DARK] = "ダーク",
    [UI_TEXT_SETTINGS_LANGUAGE] = "言語",
    [UI_TEXT_SETTINGS_LANGUAGE_JA] = "日本語",
    [UI_TEXT_SETTINGS_LANGUAGE_EN] = "English",
    [UI_TEXT_SETTINGS_LANGUAGE_ZH_HANS] = "简体中文",
    [UI_TEXT_SETTINGS_NUMBER] = "行番号",
    [UI_TEXT_SETTINGS_NUMBER_ON] = "表示する",
    [UI_TEXT_SETTINGS_NUMBER_OFF] = "表示しない",
    [UI_TEXT_SETTINGS_GUIDANCE] = "矢印 / Tab 選択 · Enter / Space 採用 · Esc 閉じる",
    [UI_TEXT_SETTINGS_IMMEDIATE] = "保存先の変更は次回起動から反映",
    [UI_TEXT_SETTINGS_NUMBER_CHECK] = "行番号を表示",
    [UI_TEXT_SETTINGS_VERSION] = "Version {name}",
    [UI_TEXT_HISTORY_GUIDANCE] = "1 が最新 / ↑↓ 選択 / Enter 戻す / Esc 閉じる",
    [UI_TEXT_HISTORY_ROW] = "{n}  {name}",
    [UI_TEXT_HISTORY_ROW_UNREADABLE] = "{n}  （読めません）",
    [UI_TEXT_HISTORY_ROW_SAVED] = "{n}  {from}  {name}",
    [UI_TEXT_HISTORY_ROW_BEFORE] = "{n}  {from} より前  {name}",
    [UI_TEXT_HISTORY_ROW_UNREADABLE_SAVED] = "{n}  {from}  （読めません）",
    [UI_TEXT_HISTORY_ROW_UNREADABLE_BEFORE] = "{n}  {from} より前  （読めません）",
    [UI_TEXT_HISTORY_GUIDANCE_PREVIEW] =
        "1 が最新 / ↑↓ 選択 / Tab 違い ⇄ 全文 / PgUp PgDn 送り / Enter 戻す / Esc 閉じる",
    [UI_TEXT_HISTORY_PREVIEW_DIFF] = "いまとの違い（＋ 戻る {n} 行 / − 消える {k} 行）",
    [UI_TEXT_HISTORY_PREVIEW_FULL] = "この版の全文（＋ はいまの本文に無い行）",
    [UI_TEXT_HISTORY_PREVIEW_SAME] = "いまの本文と同じです",
    [UI_TEXT_HISTORY_PREVIEW_LARGE] = "違いが大きいため、全文だけを表示しています",
    [UI_TEXT_HISTORY_PREVIEW_UNREADABLE] = "この版は読めません",
    [UI_TEXT_APP_LOGO] = "NENE FOLIO",
    [UI_TEXT_TITLE_CATEGORIES] = "カテゴリ",
    [UI_TEXT_INDEX_COUNTS] = "カテゴリ {k} ・ ノート {n}",
    [UI_TEXT_PROMPT_PENDING_EXPLANATION] =
        "「再試行」で同じ名前変更を続けます。「閉じる」は取り消しではありません。",
    [UI_TEXT_PROMPT_PENDING_RENAME] = "{from} → {to}",
    [UI_TEXT_PROMPT_TITLE_LEAVE] = "保存しますか",
    [UI_TEXT_PROMPT_HINT_LEAVE] =
        "保存しますか。保存しないと内容は失われます。名前の末尾に .md を補います。",
    [UI_TEXT_PROMPT_DISCARD] = "保存しない(&D)",
    [UI_TEXT_PROMPT_TITLE_FIRST_SAVE] = "名前をつけて保存",
    [UI_TEXT_PROMPT_TITLE_SAVE_AS] = "別名で保存",
    [UI_TEXT_PROMPT_TITLE_RENAME] = "名前を変更",
    [UI_TEXT_PROMPT_TITLE_RENAME_CATEGORY] = "カテゴリ名を変更",
    [UI_TEXT_PROMPT_HINT_RENAME_CATEGORY] = "フォルダと履歴を新しい名前へ移します。",
    [UI_TEXT_PROMPT_HINT_RETRY_RENAME] =
        "先にこの名前変更を終えます。いま頼んだ操作はまだ始めていません。",
    [UI_TEXT_PROMPT_TITLE_NEW_CATEGORY] = "新しいカテゴリ",
    [UI_TEXT_PROMPT_HINT_PENDING] = "この名前変更はまだ完了していません。",
    [UI_TEXT_PROMPT_HINT_FIRST_SAVE] = "名前の末尾に .md を補います。",
    [UI_TEXT_PROMPT_HINT_SAVE_AS] = "元の保存内容を保ち、別の .md を作ります。",
    [UI_TEXT_PROMPT_HINT_RENAME] = "md と履歴を新しい名前へ移します。",
    [UI_TEXT_PROMPT_HINT_NEW_CATEGORY] = "data/ にカテゴリのフォルダを作ります。",
    [UI_TEXT_PROMPT_ACCEPT_RETRY] = "再試行",
    [UI_TEXT_PROMPT_ACCEPT_SAVE] = "保存(&S)",
    [UI_TEXT_PROMPT_ACCEPT_RENAME] = "変更",
    [UI_TEXT_PROMPT_ACCEPT_CREATE] = "作成",
    [UI_TEXT_PROMPT_OK] = "OK",
    [UI_TEXT_PROMPT_CLOSE_PENDING] = "閉じる",
    [UI_TEXT_PROMPT_CLOSE_CANCEL] = "キャンセル(&C)",
    [UI_TEXT_PROMPT_LABEL_NAME] = "名前",
    [UI_TEXT_PROMPT_LABEL_CATEGORY] = "保存先",
    [UI_TEXT_APP_NO_MODULE_PATH] = "実行ファイルの場所が長すぎるか、取得できません。",
    [UI_TEXT_APP_DATA_IN_USE] = "同じ data/ を別の NeNe Folio が使っています。先に閉じてください。",
    [UI_TEXT_APP_RECOVERY_LOCKED] = "名前変更の復旧記録（data/.rename.json）がありますが、data/ "
                                    "を占有できないので復旧できません。",
    [UI_TEXT_APP_OUT_OF_MEMORY] = "記憶域が足りません。",
    [UI_TEXT_APP_NO_WINDOW] = "窓を作れませんでした。",
    /* #349 で足した ID（期待表へ手で足した。3 言語は verify_action_bar_texts が見る）。 */
    [UI_TEXT_ACCESSIBLE_OPERATIONS] = "操作",
    [UI_TEXT_ACCESSIBLE_NOTE_ACTIONS] = "ノートの操作",
    [UI_TEXT_ACCESSIBLE_BREADCRUMB] = "{from} / {name}",
    [UI_TEXT_ACCESSIBLE_BREADCRUMB_UNSAVED] = "{from} / {name}（未保存）",
    [UI_TEXT_STATUS_UNSAVED] = "未保存の変更があります",
    [UI_TEXT_STATUS_SAVED] = "保存済み",
    [UI_TEXT_NOTIFY_SAVED] = "保存しました",
    [UI_TEXT_TOOLTIP_HELP] = "ヘルプとコマンド一覧（F1 / Ctrl+P）",
    [UI_TEXT_TOOLTIP_NEW_NOTE] = "新しいノート — {name}へ（{from}）",
    [UI_TEXT_NEW_NOTE_NO_CATEGORY] = "カテゴリがありません。先にカテゴリを作ります",
    [UI_TEXT_EMPTY_HEADING] = "ノートが選ばれていません",
    [UI_TEXT_EMPTY_BODY] = "左の一覧からノートを選ぶか、新しいノートを作ります",
    [UI_TEXT_EMPTY_KEYS] = "すべてのノートを検索: {from} ／ ヘルプ: {to}",
    [UI_TEXT_COMMAND_CAPTION] = "{name}",
    [UI_TEXT_COMMAND_INPUT_CAPTION] = "{name}…",
    [UI_TEXT_MENU_ACCESS_CAPTION] = "{name} ({from})",
    [UI_TEXT_KEY_SAVE_AS] = "Ctrl+Shift+S",
    [UI_TEXT_KEY_RENAME] = "F2",
    [UI_TEXT_KEY_PALETTE] = "Ctrl+P",
    [UI_TEXT_KEY_TOGGLE_MODE] = "Ctrl+E",
    [UI_TEXT_KEY_OPERATIONS] = "Ctrl+M",
    [UI_TEXT_KEY_FILTER] = "Ctrl+Shift+F",
    [UI_TEXT_KEY_DISCOVER] = "Ctrl+O",
    [UI_TEXT_KEY_SETTINGS] = "Ctrl+,",
    [UI_TEXT_KEY_SEARCH_FORWARD] = "F3",
    [UI_TEXT_KEY_SEARCH_BACKWARD] = "Shift+F3",
    [UI_TEXT_KEY_SEARCH_NEXT] = "Enter",
    [UI_TEXT_KEY_SEARCH_PREVIOUS] = "Shift+Enter",
    [UI_TEXT_KEY_SUBSTITUTE] = ":%s",
    [UI_TEXT_FAILURE_COMMAND_NOTE_REQUIRED] = "「{name}」はノートを開くと使えます。",
    [UI_TEXT_NOTIFY_NOTE_REMOVED] = "「{name}」を一覧から除きました。",
    [UI_TEXT_HELP_RECYCLE] = "ごみ箱へ移せたノートは Windows のごみ箱から戻せます。",
    [UI_TEXT_TOOLTIP_HELP_KEYS] = "ヘルプとコマンド一覧（{from} / {to}）",
    [UI_TEXT_MENU_SCROLL_UP] = "上に項目があります",
    [UI_TEXT_MENU_SCROLL_DOWN] = "下に項目があります",
    [UI_TEXT_MENU_LOCAL_KEY] = "{name}（メニュー内）",
    [UI_TEXT_KEY_CONTEXT_MENU] = "Shift+F10",
    [UI_TEXT_KEY_APPS] = "Apps",
    [UI_TEXT_FAILURE_NAME_UNCHANGED] = "同じ名前です。",
    [UI_TEXT_PROMPT_NAME_EMPTY] = "名前を入力してください。",
    [UI_TEXT_PROMPT_TITLE_UNTITLED] = "無題のノート",
    [UI_TEXT_PROMPT_CATEGORY_READONLY] = "{name}（変更できません）",
    [UI_TEXT_FAILURE_COMMAND_REASON] = "{name}\r\n{from}",
    [UI_TEXT_STATUS_REPLACE_COUNT_ONLY] = "{k} 件",
    [UI_TEXT_HELP_TAB_COMMANDS] = "操作",
    [UI_TEXT_HELP_TAB_KEYS] = "キー",
    [UI_TEXT_HELP_GROUP_NOTE] = "ノート",
    [UI_TEXT_HELP_GROUP_CATEGORY] = "カテゴリ",
    [UI_TEXT_HELP_GROUP_LAYOUT] = "表示",
    [UI_TEXT_HELP_GROUP_APP] = "アプリ",
    [UI_TEXT_HELP_GROUP_QUIT] = "終了",
    [UI_TEXT_MENU_EX_HINT] = ":{name}",
    [UI_TEXT_STORAGE_ENTRY] = "ノートの保存先…",
    [UI_TEXT_STORAGE_TITLE] = "ノートの保存先",
    [UI_TEXT_STORAGE_CURRENT] = "現在の保存先",
    [UI_TEXT_STORAGE_NEXT] = "次回起動の保存先",
    [UI_TEXT_STORAGE_FIRST_HINT] = "ノートを保存するフォルダーを選んでください。",
    [UI_TEXT_STORAGE_RUNTIME_HINT] = "変更は次回起動から反映します。既存のノートは移動しません。",
    [UI_TEXT_STORAGE_BROWSE] = "参照…",
    [UI_TEXT_STORAGE_DEFAULT] = "既定の場所",
    [UI_TEXT_STORAGE_ACCEPT] = "次回から使う",
    [UI_TEXT_STORAGE_FIRST_ACCEPT] = "この場所を使う",
    [UI_TEXT_STORAGE_PENDING] = "保存先の変更は次回起動から有効です。",
    [UI_TEXT_STORAGE_INVALID_PATH] =
        "フォルダーの絶対パスを入力してください。相対パスや「..」は使えません。",
    [UI_TEXT_STORAGE_LOCATION_UNAVAILABLE] = "保存先の初期位置を取得できませんでした。",
    [UI_TEXT_STORAGE_DIRECTORY_MISSING] =
        "保存先が見つかりません。接続を確認するか、使う場所を選んでください。",
    [UI_TEXT_STORAGE_DIRECTORY_UNREADABLE] =
        "このフォルダーを読み取れません。権限と接続を確認してください。",
    [UI_TEXT_STORAGE_DIRECTORY_UNWRITABLE] =
        "このフォルダーへ保存できません。書き込み権限と親フォルダーを確認してください。",
    [UI_TEXT_STORAGE_DIRECTORY_IN_USE] =
        "この保存先は別のNeNe Folioが使用中です。閉じてから選び直してください。",
    [UI_TEXT_STORAGE_SETTINGS_UNREADABLE] =
        "nenefolio-startup.jsonを読み取れません。起動設定の権限を確認してください。",
    [UI_TEXT_STORAGE_SETTINGS_MALFORMED] =
        "nenefolio-startup.jsonの形式が不正です。ファイルを保全して修復してください。",
    [UI_TEXT_STORAGE_SETTINGS_UNSUPPORTED] =
        "nenefolio-startup.jsonは未対応の版です。対応する新しいNeNe Folioで開いてください。",
    [UI_TEXT_STORAGE_SETTINGS_STORE_FAILED] =
        "保存先の設定を書き込めませんでした。以前の設定を保っています。",
    [UI_TEXT_STORAGE_SETTINGS_CHANGED] =
        "別の起動中アプリが保存先設定を変更しました。上書きせず、再起動して読み直してください。",
    [UI_TEXT_STORAGE_PICKER_FAILED] = "フォルダー選択を開けませんでした。パスを直接入力できます。",
    [UI_TEXT_ABOUT_ENTRY] = "このアプリについて…",
    [UI_TEXT_ABOUT_TITLE] = "このアプリについて",
    [UI_TEXT_ABOUT_DESCRIPTION] = "手元のフォルダーに置く Markdown ノート。",
    [UI_TEXT_ABOUT_LICENSE_HEADING] = "ライセンス",
    [UI_TEXT_ABOUT_LICENSE] = "MIT License © 2026 HideyukiMORI",
    [UI_TEXT_ABOUT_FONTS] =
        "同梱書体 Noto Sans JP / SC・IBM Plex Mono は SIL Open Font License 1.1 です。",
    [UI_TEXT_ABOUT_NOTICES] = "配色の出典と各ライセンスの全文は、同梱の THIRD_PARTY_NOTICES.txt と "
                              "fonts フォルダーにあります。",
    [UI_TEXT_ABOUT_LINKS_HEADING] = "リンク",
    [UI_TEXT_ABOUT_LINK_REPOSITORY] = "GitHub",
    [UI_TEXT_ABOUT_LINK_RELEASES] = "リリース",
    [UI_TEXT_ABOUT_LINK_STORE] = "Microsoft Store",
    [UI_TEXT_ABOUT_LINK_ISSUES] = "不具合の報告",
    [UI_TEXT_ABOUT_LINKS_HINT] = "リンクは既定のブラウザーで開きます。",
    [UI_TEXT_COMMAND_TOGGLE_FAVORITE] = "お気に入りの星を付け外しする",
    [UI_TEXT_COMMAND_TOGGLE_FAVORITES_ONLY] = "お気に入りだけの表示を切り替える",
    [UI_TEXT_COMMAND_TOGGLE_FAVORITES_FIRST] = "お気に入りの優先表示を切り替える",
    [UI_TEXT_FAILURE_MOVE_ROLLBACK_PENDING] =
        "ノートを移動できず、移動先の台帳も戻せませんでした。次の操作で台帳の同期を再試行します。",
    [UI_TEXT_SETTINGS_FAVORITES_FIRST] = "お気に入りを先に表示",
    [UI_TEXT_TITLE_FAVORITES] = "お気に入り",
    [UI_TEXT_FILTER_GROUP] = "絞り込み",
    [UI_TEXT_FILTER_CLEAR] = "× 解除",
    [UI_TEXT_FILTER_CLEAR_NAME] = "絞り込みを解除",
    [UI_TEXT_FILTER_TAGS] = "# タグ",
    [UI_TEXT_FILTER_TAG_LABEL] = "# {name}",
    [UI_TEXT_FILTER_TAG_REMOVE] = "タグ {name} を外す",
    [UI_TEXT_FILTER_MORE] = "+{n}",
    [UI_TEXT_FILTER_MORE_NAME] = "ほか {n} 個のタグ",
    [UI_TEXT_FILTER_MATCH_GROUP] = "タグの条件",
    [UI_TEXT_FILTER_MATCH_ALL] = "すべて含む",
    [UI_TEXT_FILTER_MATCH_ANY] = "いずれか",
    [UI_TEXT_SEARCH_SCOPE_GROUP] = "探す範囲",
    [UI_TEXT_SEARCH_SCOPE_LABEL] = "範囲",
    [UI_TEXT_SEARCH_SCOPE_ALL] = "すべてのノート",
    [UI_TEXT_SEARCH_SCOPE_FILTERED] = "絞り込みの中",
    [UI_TEXT_SEARCH_SCOPE_ALL_HELP] =
        "お気に入りとタグの条件を掛けずに、すべてのノートから探します",
    [UI_TEXT_SEARCH_SCOPE_FILTERED_HELP] = "お気に入りとタグの条件に合うノートの中から探します",
    [UI_TEXT_EMPTY_FAVORITES] = "お気に入りはありません。\nノートの星で追加できます。",
    [UI_TEXT_EMPTY_FAVORITES_FILTER] =
        "一致するお気に入りはありません。\n検索語を変えるか、絞り込みを解除します。",
    [UI_TEXT_NOTE_FAVORITE_ON] = "お気に入り",
    [UI_TEXT_NOTE_FAVORITE_OFF] = "お気に入りではありません",
    [UI_TEXT_COMMAND_TOGGLE_MINIMAP] = "ミニマップの表示を切り替える",
    [UI_TEXT_KEY_MINIMAP] = "Ctrl+Shift+M",
    [UI_TEXT_COMMAND_TOGGLE_OUTLINE] = "見出しの欄の表示を切り替える",
    [UI_TEXT_KEY_OUTLINE] = "Ctrl+Shift+O",
    [UI_TEXT_COMMAND_REVEAL_NOTE] = "エクスプローラーで表示",
    [UI_TEXT_COMMAND_REVEAL_CATEGORY] = "エクスプローラーで開く",
    [UI_TEXT_COMMAND_TOGGLE_NOTE_HEADER] = "ノートの上部の表示を切り替える",
    [UI_TEXT_KEY_NOTE_HEADER] = "Ctrl+Shift+H",
    [UI_TEXT_COMMAND_TOGGLE_BOOKMARK] = "いまの行のブックマークを付け外しする",
    [UI_TEXT_KEY_BOOKMARK] = "Ctrl+Shift+B",
    [UI_TEXT_BOOKMARK_ADDED] = "{n} 行目にブックマークを付けました。",
    [UI_TEXT_COMMAND_BOOKMARKS] = "ブックマークの一覧を開く",
    [UI_TEXT_KEY_BOOKMARKS] = "Ctrl+B",
    [UI_TEXT_COMMAND_GO_BACK] = "前に見ていた所へ戻る",
    [UI_TEXT_KEY_GO_BACK] = "Alt+←",
    [UI_TEXT_COMMAND_GO_FORWARD] = "戻る前の所へ進む",
    [UI_TEXT_KEY_GO_FORWARD] = "Alt+→",
    [UI_TEXT_COMMAND_TOGGLE_FULLSCREEN] = "全画面を切り替える",
    [UI_TEXT_KEY_FULLSCREEN] = "F11",
    [UI_TEXT_KEY_FULLSCREEN_ALT] = "Alt+Enter",
    [UI_TEXT_COMMAND_WINDOW_ADJUSTMENT] = "ウィンドウ調整",
    [UI_TEXT_KEY_WINDOW_ADJUSTMENT] = "Ctrl+W",
    [UI_TEXT_ADJUST_MOVE] = "移動",
    [UI_TEXT_ADJUST_LAYOUT] = "配置図",
    [UI_TEXT_ADJUST_LAYOUT_KEYS] = "1–9  /  Tab",
    [UI_TEXT_ADJUST_PAGES] = "PgUp / PgDn",
    [UI_TEXT_ADJUST_SELECT] = "領域を選択",
    [UI_TEXT_ADJUST_PLACE_KEYS] = "Enter / クリックで配置",
    [UI_TEXT_ADJUST_CANCEL_KEYS] = "Esc で閉じる",
    [UI_TEXT_ADJUST_LEFT] = "左",
    [UI_TEXT_ADJUST_RIGHT] = "右",
    [UI_TEXT_ADJUST_TOP] = "上",
    [UI_TEXT_ADJUST_BOTTOM] = "下",
    [UI_TEXT_ADJUST_MIDDLE] = "中央",
    [UI_TEXT_ADJUST_TL] = "左上",
    [UI_TEXT_ADJUST_TR] = "右上",
    [UI_TEXT_ADJUST_BL] = "左下",
    [UI_TEXT_ADJUST_BR] = "右下",
    [UI_TEXT_ADJUST_TARGET] = "{name}   {k} × {n} px",
    [UI_TEXT_ADJUST_SMALL] = "{k} × {n} px 以上の領域を選んでください",
    [UI_TEXT_ADJUST_SIZE] = "幅・高さ",
    [UI_TEXT_ADJUST_BOTH] = "拡大・縮小",
    [UI_TEXT_ADJUST_CENTER] = "中央へ",
    [UI_TEXT_ADJUST_MAXIMIZE] = "最大化",
    [UI_TEXT_ADJUST_RESTORE] = "元に戻す",
    [UI_TEXT_ADJUST_SCREEN] = "前 / 次の画面",
    [UI_TEXT_ADJUST_SCREEN_KEYS] = "P / N   ·   Ctrl+← / →",
    [UI_TEXT_ADJUST_SINGLE] = "移動先の画面がありません",
    [UI_TEXT_ADJUST_NO_FIT] = "移動先の作業領域が狭すぎます",
    [UI_TEXT_ADJUST_UNAVAILABLE] = "画面を確認できません。再試行してください",
    [UI_TEXT_ADJUST_DONE] = "終了",
    [UI_TEXT_ADJUST_MOVE_KEYS] = "←↓↑→  /  HJKL",
    [UI_TEXT_ADJUST_SIZE_KEYS] = "Shift + ←↓↑→  /  HJKL",
    [UI_TEXT_ADJUST_BOTH_KEYS] = "+  /  −",
    [UI_TEXT_ADJUST_CENTER_KEYS] = "C",
    [UI_TEXT_ADJUST_MAXIMIZE_KEYS] = "M",
    [UI_TEXT_ADJUST_RESTORE_KEYS] = "R",
    [UI_TEXT_ADJUST_DONE_KEYS] = "Enter  /  Esc  /  Ctrl+W",
    [UI_TEXT_ADJUST_DIMENSIONS] = "{k} × {n} px   ·   1歩 32 DIP",
    [UI_TEXT_ADJUST_RESTORE_FIRST] = "R で元に戻してから調整できます",
    [UI_TEXT_ADJUST_LIMIT] = "位置またはサイズが限界です",
    [UI_TEXT_ADJUST_FAILED] = "窓の位置を確認できません",
    [UI_TEXT_ADJUST_FULLSCREEN] = "F11 で全画面を終了してから調整できます",
    [UI_TEXT_TOOLTIP_LEAVE_FULLSCREEN] = "全画面を終える",
    [UI_TEXT_COMMAND_TOGGLE_TASK] = "タスクを完了にする／進行中に戻す",
    [UI_TEXT_COMMAND_HOLD_TASK] = "タスクを保留にする",
    [UI_TEXT_COMMAND_TOGGLE_TASK_LIST] = "このノートをタスクの一覧にする／やめる",
    [UI_TEXT_KEY_TOGGLE_TASK] = "Ctrl+Enter",
    [UI_TEXT_MENU_TASK_IN_PROGRESS] = "進行中にする",
    [UI_TEXT_MENU_TASK_ON_HOLD] = "保留にする",
    [UI_TEXT_MENU_TASK_DONE] = "完了にする",
    [UI_TEXT_TASK_NOW_IN_PROGRESS] = "{n} 行目のタスクを進行中に戻しました。",
    [UI_TEXT_TASK_NOW_ON_HOLD] = "{n} 行目のタスクを保留にしました。",
    [UI_TEXT_TASK_NOW_DONE] = "{n} 行目のタスクを完了にしました。",
    [UI_TEXT_TASK_LIST_ON] = "このノートをタスクの一覧にしました。",
    [UI_TEXT_TASK_LIST_OFF] = "このノートをふつうのノートに戻しました。",
    [UI_TEXT_ARCHIVE_NAME_WORD] = "アーカイブ",
    [UI_TEXT_FAILURE_NO_ARCHIVE] = "このノートのアーカイブはありません。",
    [UI_TEXT_FAILURE_TIDY_NONE] = "片付けられる完了のタスクはありません。",
    [UI_TEXT_FAILURE_TIDY_CHANGED] =
        "このノートかアーカイブの内容が変わったので、片付けていません。もう一度確認してください。",
    [UI_TEXT_FAILURE_TIDY_UNFIT] =
        "片付けるとほかの行の表示が変わってしまう書き方なので、片付けていま"
        "せん。このノートとアーカイブの原文を確認してください。",
    [UI_TEXT_FAILURE_TIDY_LEFT_BOTH] =
        "片付けが途中で止まりました。移すタスクは、このノートかアーカイブ、または両方にあります。失"
        "われた行はありません。両方のノートを確認してください。",
    [UI_TEXT_FAILURE_TIDY_UNDO_CHANGED] =
        "片付けた後にこのノートかアーカイブが変わったので、元に戻していません。",
    [UI_TEXT_FAILURE_ARCHIVE_NAME_TAKEN] =
        "アーカイブと同じ名前のノートがありますが、アーカイブの印（a"
        "rchive: true）が無いので、片付けていません。",
    [UI_TEXT_FAILURE_TIDY_NO_UNDO] = "元に戻せる片付けはありません。",
    [UI_TEXT_FAILURE_ARCHIVE_PLACE_TAKEN] =
        "アーカイブが付いて行けません。行き先に同じ名前のノートがあります（隠れたアーカイブは検索の"
        "末尾から開けます）。何も変えていません。",
    [UI_TEXT_FAILURE_ARCHIVE_NAME_INVALID] =
        "この名前にすると、アーカイブの名前が長くなりすぎます。ノートもアーカイブも変えていません。"
        "短い名前にしてください。",
    [UI_TEXT_FAILURE_ARCHIVE_PARTED] =
        "ノートを移動できず、先に移したアーカイブも戻せませんでした。アーカイブは移動先にあります。"
        "ノートをもう一度移動すると揃います。",
    [UI_TEXT_FAILURE_ARCHIVE_UNREADABLE] =
        "このノートのアーカイブを読めないため、何も変えていません。",
    [UI_TEXT_TRASHED_WITH_ARCHIVE] = "「{name}」とアーカイブをごみ箱へ移しました。",
    [UI_TEXT_FAILURE_TRASH_ARCHIVE_ONLY] =
        "アーカイブだけをごみ箱へ移しました。ノートは移せていません。もう一度ごみ箱へ移すか、"
        "Windows のごみ箱からアーカイブを戻してください。",
    [UI_TEXT_FAILURE_CATEGORY_HOLDS_ARCHIVES] =
        "このカテゴリには隠れたアーカイブが残っているので、削除していません。"
        "検索で名前を探すと、結果の末尾から開けます。",
    [UI_TEXT_FAILURE_ARCHIVE_NAME_LEFT] =
        "変えた後のアーカイブの名前のファイルか履歴が、保存先に残っています。別の名前にしてください"
        "。何も変えていません。",
    [UI_TEXT_COMMAND_TIDY_TASKS] = "完了を片付ける",
    [UI_TEXT_COMMAND_UNDO_TIDY] = "片付けを元に戻す",
    [UI_TEXT_TIDY_CONFIRM] = "完了した {k} 件（{n} 行）を、このノートのアーカイブへ移します。",
    [UI_TEXT_TIDY_CONFIRM_KEPT] =
        "完了した {k} 件（{n} 行）を、このノートのアーカイブへ移します。下に進行中か保留がある "
        "{offset} 件は残ります。",
    [UI_TEXT_TIDY_MOVE] = "移す",
    [UI_TEXT_TIDY_CANCEL] = "やめる",
    [UI_TEXT_TIDY_MOVE_HELP] = "完了のタスクをアーカイブへ移す (Enter)",
    [UI_TEXT_TIDY_CANCEL_HELP] = "移さずに閉じる (Esc)",
    [UI_TEXT_TIDY_MOVED] =
        "完了した {k} 件をアーカイブへ移しました。「片付けを元に戻す」で戻せます。",
    [UI_TEXT_TIDY_UNDONE] = "片付けを元に戻しました。",
    [UI_TEXT_FAILURE_TASKS_OFF] = "このノートはタスクの一覧ではありません。",
    [UI_TEXT_FAILURE_TASKS_UNREADABLE] =
        "前書きの tasks が true でも false でもないので、印を変えません。原文を確認してください。",
    [UI_TEXT_FAILURE_TASKS_UNAVAILABLE] =
        "このノートの前書きは書き換えられない形なので、印を変えません。原文を確認してください。",
    [UI_TEXT_FAILURE_TASK_NOT_FOUND] = "この行はタスクではありません。",
    [UI_TEXT_FAILURE_TASK_LIMIT] =
        "タスクが 1024 件を超えるので、このノートのタスクは変えられません。",
    [UI_TEXT_COMMAND_OPEN_ARCHIVE] = "アーカイブを開く",
    [UI_TEXT_ARCHIVES_OFFERED] = "アーカイブにも {n} 件",
    [UI_TEXT_ARCHIVES_LISTED] = "アーカイブ {n} 件",
    [UI_TEXT_ARCHIVES_LISTED_CUT] = "アーカイブ {n} 件、先頭の{k}件を表示",
    [UI_TEXT_ARCHIVES_SHOW] = "表示 ›",
    [UI_TEXT_ARCHIVES_HIDE] = "隠す ‹",
    [UI_TEXT_DISCOVERY_ARCHIVED] = "　＋ アーカイブに{n}件",
    [UI_TEXT_COMMAND_AGENDA] = "予定を開く",
    [UI_TEXT_KEY_AGENDA] = "Ctrl+T",
    [UI_TEXT_AGENDA_TITLE] = "予定",
    [UI_TEXT_AGENDA_SUMMARY] = "進行中 {k} 件・保留 {n} 件　／　完了は出しません",
    [UI_TEXT_AGENDA_OVERDUE] = "期限切れ",
    [UI_TEXT_AGENDA_TODAY] = "今日　{from}",
    [UI_TEXT_AGENDA_WEEK] = "7 日以内",
    [UI_TEXT_AGENDA_LATER] = "それより先",
    [UI_TEXT_AGENDA_UNDATED] = "日付なし",
    [UI_TEXT_AGENDA_ON_HOLD] = "保留",
    [UI_TEXT_AGENDA_HEADING] = "{name}　{n} 件",
    [UI_TEXT_AGENDA_ROW] = "{name}　{from}　{to}",
    [UI_TEXT_AGENDA_COLLECTING] = "ノートからタスクを集めています…",
    [UI_TEXT_AGENDA_NO_LISTS] =
        "タスクの一覧のノートはまだありません。ノートの「操作」の「このノートをタスクの一覧にする／"
        "やめる」"
        "で印を付け、「- [ ] 文 @2026-12-22」のように書くと、ここに集まります。",
    [UI_TEXT_AGENDA_NONE] =
        "進行中と保留のタスクはありません。タスクの一覧のノートに「- [ ] 文」の行を書くと、ここに"
        "並びます。",
    [UI_TEXT_AGENDA_FAILED] = "タスクを集められませんでした。予定を開き直すと、もう一度集めます。",
    [UI_TEXT_AGENDA_GUIDANCE] =
        "j k 選択 / Enter そのノートのその行へ / Ctrl+T カレンダー / Esc 閉じる",
    [UI_TEXT_AGENDA_DRAWER] = "予定　進行中 {n} 件",
    [UI_TEXT_AGENDA_NOTE_OPEN] = "進行中のタスク {n} 件",
    [UI_TEXT_AGENDA_DAY] = "{k}/{n}（{name}）",
    [UI_TEXT_AGENDA_DAY_YEAR] = "{offset}/{k}/{n}（{name}）",
    [UI_TEXT_AGENDA_RANGE] = "{from}–{to}",
    [UI_TEXT_AGENDA_DAY_TIME] = "{from} {to}",
    [UI_TEXT_AGENDA_ALL_DAY] = "終日",
    [UI_TEXT_AGENDA_UNREAD] = "読めなかったノートが {n} 件あります（そのタスクは出していません）",
    [UI_TEXT_AGENDA_OUTDATED] =
        "集め直せなかったため、前に集めた一覧を出しています。予定を開き直すと、もう一度集めます。",
    [UI_TEXT_WEEKDAY_MONDAY] = "月",
    [UI_TEXT_WEEKDAY_TUESDAY] = "火",
    [UI_TEXT_WEEKDAY_WEDNESDAY] = "水",
    [UI_TEXT_WEEKDAY_THURSDAY] = "木",
    [UI_TEXT_WEEKDAY_FRIDAY] = "金",
    [UI_TEXT_WEEKDAY_SATURDAY] = "土",
    [UI_TEXT_WEEKDAY_SUNDAY] = "日",
    [UI_TEXT_ASSIST_IN_PROGRESS] = "進行中",
    [UI_TEXT_ASSIST_ON_HOLD] = "保留",
    [UI_TEXT_ASSIST_DONE] = "完了",
    [UI_TEXT_ASSIST_TODAY] = "今日（{name}）",
    [UI_TEXT_ASSIST_TOMORROW] = "明日（{name}）",
    [UI_TEXT_ASSIST_WEEKEND] = "今週末（{name}）",
    [UI_TEXT_ASSIST_NEXT_MONDAY] = "来週の月曜",
    [UI_TEXT_ASSIST_PICK] = "日付を選ぶ…",
    [UI_TEXT_ASSIST_TIME] = "時刻を付ける",
    [UI_TEXT_ASSIST_RANGE] = "何日かにわたる",
    [UI_TEXT_ASSIST_HINT] = "Ctrl+J / Ctrl+K 選ぶ · Enter 入れる · そのまま打てば消える",
    [UI_TEXT_ASSIST_SAID] = "{from}、{to}",
    [UI_TEXT_MONTH_JANUARY] = "1月",
    [UI_TEXT_MONTH_FEBRUARY] = "2月",
    [UI_TEXT_MONTH_MARCH] = "3月",
    [UI_TEXT_MONTH_APRIL] = "4月",
    [UI_TEXT_MONTH_MAY] = "5月",
    [UI_TEXT_MONTH_JUNE] = "6月",
    [UI_TEXT_MONTH_JULY] = "7月",
    [UI_TEXT_MONTH_AUGUST] = "8月",
    [UI_TEXT_MONTH_SEPTEMBER] = "9月",
    [UI_TEXT_MONTH_OCTOBER] = "10月",
    [UI_TEXT_MONTH_NOVEMBER] = "11月",
    [UI_TEXT_MONTH_DECEMBER] = "12月",
    [UI_TEXT_MONTH_TITLE] = "{n}年 {name}",
    [UI_TEXT_MONTH_PREVIOUS] = "‹",
    [UI_TEXT_MONTH_NEXT] = "›",
    [UI_TEXT_MONTH_HINT_MOVE] = "h j k l 日を動く · H L 月を替える",
    [UI_TEXT_MONTH_HINT_PICK] = "Enter 入れる · . 何日かにわたる · q 閉じる",
    [UI_TEXT_MONTH_HINT_START] = "Enter 始まりを決める · q 閉じる",
    [UI_TEXT_MONTH_HINT_END] = "Enter 終わりを決めて入れる · . 1 日に戻す · q 閉じる",
    [UI_TEXT_MONTH_SAID] = "{from}（{to}）",
    [UI_TEXT_MONTH_START_SAID] = "{from} から。終わりの日を選んでください。",
    [UI_TEXT_MONTH_RANGE_SAID] = "{from} から {to}",
    [UI_TEXT_CALENDAR_VIEW_LIST] = "一覧",
    [UI_TEXT_CALENDAR_VIEW_MONTH] = "カレンダー",
    [UI_TEXT_CALENDAR_SUMMARY] = "{name}の予定 {n} 件{from}　／　日付なし {k} 件",
    [UI_TEXT_CALENDAR_SUMMARY_DETAIL] = "（期限切れ {n}・保留 {k}）",
    [UI_TEXT_CALENDAR_GUIDANCE_MONTH] =
        "h j k l 日 / H L 月 / t 今日 / Enter 右の一覧へ / Ctrl+T 閉じる",
    [UI_TEXT_CALENDAR_GUIDANCE_LIST] = "j k 選択 / Enter そのノートのその行へ / q 月へ戻る",
    [UI_TEXT_CALENDAR_LEGEND_RANGE] = "期間（日をまたぐ）",
    [UI_TEXT_CALENDAR_DONE_ROW] = "{name}（完了）　{from}　{to}",
    [UI_TEXT_CALENDAR_DAY_SAID] = "{from}　{n} 件",
    [UI_TEXT_CALENDAR_NONE] = "この日から先の予定はありません。",
    [UI_TEXT_COMMAND_TASK_GUIDE] = "タスクの書き方",
    [UI_TEXT_TASK_GUIDE_STATES] = "状態（行の頭）",
    [UI_TEXT_TASK_GUIDE_DATES] = "日付（行の中のどこでも）",
    [UI_TEXT_TASK_GUIDE_WORDS] = "文",
    [UI_TEXT_TASK_GUIDE_DAY] = "その日",
    [UI_TEXT_TASK_GUIDE_TIME] = "時刻つき",
    [UI_TEXT_TASK_GUIDE_SPAN] = "時間の幅",
    [UI_TEXT_TASK_GUIDE_ROW] = "{name}　{to}",
    [UI_TEXT_TASK_GUIDE_GUIDANCE] = "j k 選択 / Enter いまの行に入れる / q 閉じる",
    [UI_TEXT_TASK_GUIDE_AGENDA] = "予定を開く Ctrl+T",
    [UI_TEXT_TASK_GUIDE_NEEDS_EDIT] = "タスクの一覧のノートを編集しているときに入ります。",
    [UI_TEXT_TASK_GUIDE_ALREADY] = "この行にはもう状態の印があります。",
    [UI_TEXT_TASK_GUIDE_FRONT] = "前書き（先頭の --- の間）の行には入れられません。",
    [UI_TEXT_TASK_GUIDE_PUT] = "{name} を入れました。",
    [UI_TEXT_GO_NOWHERE_BACK] = "戻る先がありません。",
    [UI_TEXT_GO_NOWHERE_FORWARD] = "進む先がありません。",
    [UI_TEXT_TOOLTIP_GO_BACK] = "{name} {n} 行目へ戻る ({from})",
    [UI_TEXT_TOOLTIP_GO_FORWARD] = "{name} {n} 行目へ進む ({from})",
    [UI_TEXT_BOOKMARKS_TITLE] = "ブックマーク",
    [UI_TEXT_BOOKMARK_ROW] = "{name}:{n}  {to}",
    [UI_TEXT_BOOKMARK_GUIDANCE] = "↑↓ 選択 / Enter 開く / Delete 外す / Esc 閉じる",
    [UI_TEXT_BOOKMARK_GUIDANCE_PREVIEW] =
        "↑↓ 選択 / PgUp PgDn 送り / Enter 開く / Delete 外す / Esc 閉じる",
    [UI_TEXT_BOOKMARK_PREVIEW] = "{from} / {name}（{n} 行目）",
    [UI_TEXT_BOOKMARK_PREVIEW_MISSING] = "このノートは見つかりません。Delete で外せます。",
    [UI_TEXT_BOOKMARK_PREVIEW_UNREADABLE] = "このノートは読めません。",
    [UI_TEXT_BOOKMARKS_EMPTY] =
        "ブックマークはまだありません。Ctrl+Shift+B で、いまの行に付けられます。",
    [UI_TEXT_BOOKMARK_HEADING] = "{from} / {name}",
    [UI_TEXT_BOOKMARK_FILTER] = "字・ノート名・カテゴリで絞り込む",
    [UI_TEXT_BOOKMARK_COUNT] = "{n} 件",
    [UI_TEXT_BOOKMARK_COUNT_OF] = "{k} / {n} 件",
    [UI_TEXT_BOOKMARK_MISSING] = "見つかりません",
    [UI_TEXT_BOOKMARK_BLANK] = "（字の無い行）",
    [UI_TEXT_BOOKMARK_NO_MATCH] = "合うブックマークはありません。",
    [UI_TEXT_BOOKMARK_NONE_LEFT] = "ブックマークはありません。",
    [UI_TEXT_BOOKMARK_UNDO] = "ブックマークを外しました。Ctrl+Z か、この行を押すと元に戻せます。",
    [UI_TEXT_BOOKMARK_REMOVED] = "{n} 行目のブックマークを外しました。",
    [UI_TEXT_COMMAND_COLLAPSE_ALL] = "すべてのカテゴリを畳む",
    [UI_TEXT_COMMAND_EXPAND_ALL] = "すべてのカテゴリを開く",
    [UI_TEXT_KEY_COLLAPSE_ALL] = "Ctrl+Shift+[",
    [UI_TEXT_KEY_EXPAND_ALL] = "Ctrl+Shift+]",
    [UI_TEXT_NOTE_HEADER_HIDE] = "ノートの上部を隠す",
    [UI_TEXT_NOTE_HEADER_SHOW] = "ノートの上部を表示",
    [UI_TEXT_OUTLINE] = "見出し",
    [UI_TEXT_OUTLINE_HELP] =
        "行を押すとその見出しへ移ります。ホイールで欄を送れます。狭い窓と編集表示では隠れます。",
    [UI_TEXT_OUTLINE_EMPTY] = "見出しはありません",
    [UI_TEXT_SETTINGS_MINIMAP] = "ミニマップを表示",
    [UI_TEXT_SETTINGS_MOTION] = "動きの演出",
    [UI_TEXT_SETTINGS_CARET_MOTION] = "キャレットを滑らかに動かす",
    [UI_TEXT_SETTINGS_CARET_TIME] = "動きの時間",
    [UI_TEXT_SETTINGS_CARET_SPARKS] = "打ったときに粒を出す",
    [UI_TEXT_SETTINGS_WINDOW] = "前回の窓の位置と大きさで開く",
    [UI_TEXT_MOTION_HELP] =
        "「ノートを探す」の枠・選択・検索中に光を動かします。操作や結果は変わりません。",
    [UI_TEXT_MOTION_STATIC] =
        "「ノートを探す」の演出は現在静止中です。Windowsの設定がオフ、コントラスト "
        "テーマ、または設定を確認できないためです。選択は保持されます。",
    [UI_TEXT_MINIMAP] = "ミニマップ",
    [UI_TEXT_MINIMAP_HELP] = "クリック・ドラッグ・ホイールで移動。↑↓、PageUp/Down、Home/"
                             "Endでも移動できます。狭い窓では自動で隠れます。",
    [UI_TEXT_COMMAND_EDIT_TAGS] = "タグを編集",
    [UI_TEXT_COMMAND_FILTER_TAGS] = "タグで絞り込み",
    [UI_TEXT_TAG_EDIT_TITLE] = "このノートのタグ",
    [UI_TEXT_TAG_FILTER_TITLE] = "タグで絞り込み",
    [UI_TEXT_TAG_FILTER_TARGET] = "ノートの一覧",
    [UI_TEXT_TAG_SURFACE_HEADING] = "{from} — {to}",
    [UI_TEXT_TAG_SURFACE_TARGET] = " — {name}",
    [UI_TEXT_TAG_ROW_COUNT] = "{n}",
    [UI_TEXT_TAG_ROW_ATTACHED] = "付いている",
    [UI_TEXT_TAG_ROW_DETACHED] = "付いていない",
    [UI_TEXT_TAG_ROW_FILTERING] = "絞り込み中",
    [UI_TEXT_TAG_ROW_NOT_FILTERING] = "絞り込んでいない",
    [UI_TEXT_TAG_EDIT_INPUT] = "タグを探す・新しい名前を入力",
    [UI_TEXT_TAG_FILTER_INPUT] = "タグを探す",
    [UI_TEXT_TAG_ATTACH_NEW] = "＋「{name}」を新しいタグとして付ける",
    [UI_TEXT_TAG_ATTACHED] = "付けました: {name}",
    [UI_TEXT_TAG_DETACHED] = "外しました: {name}",
    [UI_TEXT_TAG_CLEAR] = "条件を解除",
    [UI_TEXT_TAG_ALL] = "すべて含む",
    [UI_TEXT_TAG_ANY] = "いずれか含む",
    [UI_TEXT_TAG_CLEAR_HINT] = "タグ・検索語・お気に入りの条件をまとめて外します",
    [UI_TEXT_TAG_ALL_HINT] = "選んだタグをすべて持つノートだけを出します",
    [UI_TEXT_TAG_ANY_HINT] = "選んだタグのどれかを持つノートを出します",
    [UI_TEXT_TAG_SELECTED] = "選択中 {n} 個",
    [UI_TEXT_TAG_FILTER_MATCHING] = "選択中 {n} 個 ・ 該当 {k} 件",
    [UI_TEXT_TAG_FILTER_COUNTING] = "選択中 {n} 個 ・ 数えています…",
    [UI_TEXT_TAG_USAGE] = "{name} — 保存済み {n} 件",
    [UI_TEXT_TAG_PREPARING] = "保存済みノートのタグを準備中…",
    [UI_TEXT_TAG_UNAVAILABLE] = "{n} 件のタグを取得できません。使用数は不完全です。",
    [UI_TEXT_TAG_EMPTY] = "保存済みのタグはまだありません。",
    [UI_TEXT_TAG_NO_MATCH] = "一致するタグがありません。",
    [UI_TEXT_TAG_EDIT_HINT] = "名前を打って Enter で付ける。札を押すと外れる。",
    [UI_TEXT_TAG_FILTER_HINT] = "選択するとすぐ絞り込みます。検索・お気に入りも使えます。",
    [UI_TEXT_TAG_STRIP_EMPTY] = "タグを追加…",
    [UI_TEXT_TAG_STRIP_COUNT] = "タグ {n} 個を編集…",
    [UI_TEXT_TAG_FILTER_EMPTY] = "タグで絞り込み…",
    [UI_TEXT_TAG_FILTER_COUNT] = "タグ {n} 個 · {name}",
    [UI_TEXT_TAG_STRIP_UNAVAILABLE] = "タグを取得できません",
    [UI_TEXT_TAG_STRIP_ADD] = "＋ タグ",
    [UI_TEXT_FAILURE_TAG_INVALID] = "タグ名が空か、使えない文字を含んでいます。",
    [UI_TEXT_FAILURE_TAG_LIMIT] = "タグの長さ・個数、またはメタデータの上限を超えます。",
    [UI_TEXT_FAILURE_TAGS_UNAVAILABLE] =
        "このメタデータのタグは編集できません。原文を確認してください。",
    [UI_TEXT_FAILURE_TAGS_STALE] = "本文か保存先が変わりました。タグの編集を開き直してください。",
    [UI_TEXT_FAILURE_NOTE_SOURCE_CHANGED] =
        "外部で変更されたため、保存していません。別名で保存するか、編集を破棄して読み直せます。",

};

constexpr size_t expected_count = sizeof expected / sizeof expected[0];
/* 置換子は 6 つだけ（決定 3）。表の全 ID がこの集合に収まることを固定する。 */
static const char *_Nonnull const known_placeholders[] = {"{k}",    "{n}",    "{offset}",
                                                          "{name}", "{from}", "{to}"};

static size_t utf16_units_of(const char *_Nonnull utf8)
{
    char16_t units[ui_text_unit_limit];
    size_t written = 0;
    require(utf16_text_fill(utf8, units, ui_text_unit_limit, &written) == UTF16_TEXT_FILL_READY,
            "every catalog line fits ui_text_unit_limit");
    return written;
}

/* 表の全 ID が、変更前と 1 字も違わないこと（同一性）。 */
static void verify_identity(void)
{
    require(expected_count == UI_TEXT_CODE_COPY_DONE + 1,
            "the expected table covers every id in the enumeration");
    for (size_t index = 0; index < expected_count; ++index)
    {
        const char *_Nonnull actual = ui_text_line((enum ui_text)index, FOLIO_LANGUAGE_JA);
        require(same_text(actual, expected[index]), "the catalog line is byte for byte the same");
    }
}

/* 空なのは UI_TEXT_EMPTY だけ。全 ID × 全言語が上限に収まる（ADR 0032 の検証）。 */
static void verify_lines(void)
{
    for (size_t index = 0; index < expected_count; ++index)
    {
        for (size_t column = 0; column < folio_language_count; ++column)
        {
            const char *_Nonnull line =
                ui_text_line((enum ui_text)index, (enum folio_language)column);
            require((index == UI_TEXT_EMPTY) == (line[0] == '\0'),
                    "only UI_TEXT_EMPTY is the empty string, in every column");
            require(utf16_units_of(line) <= ui_text_unit_limit, "the line fits in UTF-16");
            /* 窓の状態の文の入れ物は、小さいもので256バイト。置換子の無い行は、そこへ切られずに
             * 入る長さにしておく（切り詰めは落ちないが、文が途中で終わる。#1133）。 */
            require(strlen(line) < 256, "the line fits a 256-byte destination whole");
        }
    }
}

/* `{` は置換子の始まりにしか現れない（決定 3）。 */
static bool known_at(const char *_Nonnull line, size_t at)
{
    for (size_t index = 0; index < sizeof known_placeholders / sizeof known_placeholders[0];
         ++index)
    {
        size_t width = strlen(known_placeholders[index]);
        if (strncmp(line + at, known_placeholders[index], width) == 0)
        {
            return true;
        }
    }
    return false;
}

static void verify_braces_of(const char *_Nonnull line)
{
    for (size_t at = 0; line[at] != '\0'; ++at)
    {
        require(line[at] != '}' || at > 0, "a closing brace never starts a line");
        require(line[at] != '{' || known_at(line, at),
                "every brace in the catalog starts one of the six placeholders");
    }
}

static void verify_placeholders(void)
{
    for (size_t index = 0; index < expected_count; ++index)
    {
        for (size_t column = 0; column < folio_language_count; ++column)
        {
            verify_braces_of(ui_text_line((enum ui_text)index, (enum folio_language)column));
        }
    }
}

static struct ui_text_request request_for(enum ui_text id)
{
    struct ui_text_request request = {.id = id,
                                      .language = FOLIO_LANGUAGE_JA,
                                      .k = 0,
                                      .n = 0,
                                      .offset = 0,
                                      .name = nullptr,
                                      .from = nullptr,
                                      .to = nullptr};
    return request;
}

static void expect_format(const struct ui_text_request *_Nonnull request,
                          const char *_Nonnull wanted)
{
    char line[512];
    require(ui_text_format(request, line, sizeof line) == UI_TEXT_FORMAT_READY, "the phrase fits");
    require(same_text(line, wanted), "the filled phrase");
}

static void verify_format(void)
{
    /* 置換子の無い句はそのまま写る。 */
    struct ui_text_request plain = request_for(UI_TEXT_STATUS_SEARCH_NOT_FOUND);
    expect_format(&plain, "見つかりません");
    /* 数は 10 進・先頭のゼロ無し・0 は "0"（append_number と同じ規則）。 */
    struct ui_text_request found = request_for(UI_TEXT_STATUS_SEARCH_FOUND);
    found.k = 3;
    found.n = 12;
    expect_format(&found, "3 / 12 件");
    found.k = 0;
    found.n = 0;
    expect_format(&found, "0 / 0 件");
    found.k = 1000000;
    found.n = 4294967296;
    expect_format(&found, "1000000 / 4294967296 件");
    /* NULL の name は空文字列。 */
    struct ui_text_request count = request_for(UI_TEXT_STATUS_REPLACE_COUNT);
    count.k = 2;
    expect_format(&count, " / 2 件");
    count.name = "覚え書き";
    expect_format(&count, "覚え書き / 2 件");
    /* 埋めた内容は再走査しない: `{k}` という名前でも壊れない。 */
    count.name = "{k}";
    expect_format(&count, "{k} / 2 件");
    /* 同じ句に置換子が 2 回（{from} と {to}）。 */
    struct ui_text_request renamed = request_for(UI_TEXT_PROMPT_PENDING_RENAME);
    renamed.from = "旧";
    renamed.to = "新";
    expect_format(&renamed, "旧 → 新");
    /* 位置の句は先頭のスペース込み。 */
    struct ui_text_request position = request_for(UI_TEXT_STATUS_REPLACE_POSITION);
    position.offset = 7;
    expect_format(&position, " 位置 7");
}

static void verify_format_limits(void)
{
    struct ui_text_request found = request_for(UI_TEXT_STATUS_SEARCH_FOUND);
    found.k = 3;
    found.n = 12;
    char exact[11]; /* "3 / 12 件" は 10 バイト＋終端 */
    require(ui_text_format(&found, exact, sizeof exact) == UI_TEXT_FORMAT_READY,
            "a phrase that fits exactly is written");
    require(same_text(exact, "3 / 12 件"), "the phrase that fits exactly");
    char tight[10];
    require(ui_text_format(&found, tight, sizeof tight) == UI_TEXT_FORMAT_TOO_LONG,
            "one byte short is refused");
    require(tight[0] == '\0', "a refused phrase leaves the empty string");
    char none[1];
    require(ui_text_format(&found, none, sizeof none) == UI_TEXT_FORMAT_TOO_LONG,
            "only the terminator does not fit either");
    require(none[0] == '\0', "the empty string still fits");
    /* ノート名は 255 バイトまで来るので、実行時に溢れうる（決定 3）。 */
    struct ui_text_request count = request_for(UI_TEXT_STATUS_REPLACE_COUNT);
    static char long_name[300];
    for (size_t index = 0; index + 1 < sizeof long_name; ++index)
    {
        long_name[index] = 'a';
    }
    count.name = long_name;
    char room[64];
    require(ui_text_format(&count, room, sizeof room) == UI_TEXT_FORMAT_TOO_LONG,
            "a long note name overflows the caller's buffer");
    require(room[0] == '\0', "and leaves the empty string");
}

static void verify_fill(void)
{
    char16_t units[8];
    size_t written = 99;
    require(utf16_text_fill("", units, 8, &written) == UTF16_TEXT_FILL_READY, "the empty string");
    require(written == 0 && units[0] == u'\0', "writes only the terminator");
    require(utf16_text_fill("abc", units, 4, &written) == UTF16_TEXT_FILL_READY, "exactly fits");
    require(written == 3 && units[3] == u'\0', "three units and a terminator");
    written = 99;
    require(utf16_text_fill("abcd", units, 4, &written) == UTF16_TEXT_FILL_TOO_LONG,
            "one unit over is refused");
    require(written == 99, "a refused fill does not touch written");
    /* サロゲートペア（U+1F600）は 2 単位。 */
    require(utf16_text_fill("\xF0\x9F\x98\x80", units, 8, &written) == UTF16_TEXT_FILL_READY,
            "a supplementary code point");
    require(written == 2 && units[0] == 0xD83D && units[1] == 0xDE00, "is a surrogate pair");
    require(utf16_text_fill("\xF0\x9F\x98\x80", units, 2, &written) == UTF16_TEXT_FILL_TOO_LONG,
            "and needs room for both units");
    written = 99;
    require(utf16_text_fill("\xC3", units, 8, &written) == UTF16_TEXT_FILL_MALFORMED,
            "a truncated sequence is refused");
    require(written == 99, "a malformed fill does not touch written");
}

/* 訳してはいけない鍵の名前（ADR 0032 の決定 3 の一覧）。語順や区切りは訳してよいが、
 * この綴りが ja の行にあれば en と zh-Hans の同じ行にも無ければならない。 */
static const char *_Nonnull const key_names[] = {
    "Ctrl+h/j/k/l",
    "Ctrl++",
    "Ctrl+-",
    "Ctrl+0",
    "Ctrl+P",
    "Ctrl+F",
    "Ctrl+Shift+F",
    "Ctrl+N",
    "Ctrl+S",
    "Ctrl+Shift+S",
    "Ctrl+Shift+M",
    "Ctrl+Shift+O",
    "Ctrl+Shift+H",
    "Ctrl+Shift+B",
    "Ctrl+B",
    "Delete",
    "Ctrl+Enter",
    "F1",
    "F2",
    "F3",
    "Shift+F3",
    "Shift+Enter",
    "PgUp",
    "PgDn",
    "Esc",
    "Enter",
    "Tab",
    "gg",
    "G",
    "j",
    "k",
    "h",
    "l",
    "n",
    "N",
    "i",
    ":",
    "/",
    "?",
    "↑",
    "↓",
    "←",
    "→",
    "↑↓",
};

/* `:set` の語。folio_command.c の options[] が正本なので、綴りは parse で確かめてから使う
 * （表から語を消すとこの単体が先に落ちる）。 */
static const char *_Nonnull const option_words[] = {
    "number",       "nu",
    "nonumber",     "nonu",
    "number!",      "nu!",
    "invnumber",    "invnu",
    "theme=system", "theme=light",
    "theme=dark",   "language=ja",
    "language=en",  "language=zh-Hans",
};

static bool holds(const char *_Nonnull line, const char *_Nonnull word)
{
    return strstr(line, word) != nullptr;
}

/* ja の行にある語彙は、同じ行の en と zh-Hans にも現れる（決定 3）。 */
static void expect_vocabulary(enum ui_text id, const char *_Nonnull word)
{
    if (!holds(ui_text_line(id, FOLIO_LANGUAGE_JA), word))
    {
        return;
    }
    require(holds(ui_text_line(id, FOLIO_LANGUAGE_EN), word),
            "a word of the closed vocabulary survives into English");
    require(holds(ui_text_line(id, FOLIO_LANGUAGE_ZH_HANS), word),
            "a word of the closed vocabulary survives into simplified Chinese");
}

static void verify_vocabulary_of(enum ui_text id)
{
    for (size_t index = 0; index < sizeof key_names / sizeof key_names[0]; ++index)
    {
        expect_vocabulary(id, key_names[index]);
    }
    for (size_t index = 0; index < sizeof option_words / sizeof option_words[0]; ++index)
    {
        expect_vocabulary(id, option_words[index]);
    }
    for (size_t item = 0; item < folio_command_count(); ++item)
    {
        enum folio_command command = folio_command_at(item);
        for (size_t alias = 0; alias < folio_command_alias_count(command); ++alias)
        {
            expect_vocabulary(id, folio_command_alias(command, alias));
        }
    }
}

/* #1564: タスクの「保留」は、どの面でも同じ語で言う（簡体字で 2 通りになっていた）。予定の面の
 * 群の見出しの語が、状態を言うほかの行にも出る。 */
static void verify_on_hold_word(void)
{
    static const enum ui_text lines[] = {
        UI_TEXT_COMMAND_HOLD_TASK, UI_TEXT_MENU_TASK_ON_HOLD, UI_TEXT_TASK_NOW_ON_HOLD,
        UI_TEXT_TIDY_CONFIRM_KEPT, UI_TEXT_AGENDA_SUMMARY,    UI_TEXT_AGENDA_NONE,
        UI_TEXT_STATUS_TASKS,
    };
    static const enum folio_language languages[] = {FOLIO_LANGUAGE_JA, FOLIO_LANGUAGE_ZH_HANS};
    for (size_t language = 0; language < sizeof languages / sizeof languages[0]; ++language)
    {
        const char *_Nonnull word = ui_text_line(UI_TEXT_AGENDA_ON_HOLD, languages[language]);
        for (size_t index = 0; index < sizeof lines / sizeof lines[0]; ++index)
        {
            require(holds(ui_text_line(lines[index], languages[language]), word),
                    "the on hold state is the same word wherever it is said");
        }
    }
}

/* 表は言語ごとの列を持ち、閉じた語彙は訳さない（ADR 0032 の決定 2・3）。 */
static void verify_language(void)
{
    require(folio_language_count == 3, "the catalog has three columns");
    require(strcmp(ui_text_line(UI_TEXT_COMMAND_SAVE, FOLIO_LANGUAGE_EN),
                   ui_text_line(UI_TEXT_COMMAND_SAVE, FOLIO_LANGUAGE_JA)) != 0,
            "the English column is a different line");
    /* 言語の名前は各言語の自称なので 3 列とも同じである（決定 7）。 */
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        require(same_text(ui_text_line(UI_TEXT_SETTINGS_LANGUAGE_JA, (enum folio_language)column),
                          ui_text_line(UI_TEXT_SETTINGS_LANGUAGE_JA, FOLIO_LANGUAGE_JA)),
                "the endonym does not change with the column");
    }
    /* `:set` の語は folio_command が解けるものだけを語彙に置く。 */
    for (size_t index = 0; index < sizeof option_words / sizeof option_words[0]; ++index)
    {
        enum folio_option option = FOLIO_OPTION_NUMBER_SHOW;
        enum folio_theme_choice theme = FOLIO_THEME_CHOICE_SYSTEM;
        size_t length = strlen(option_words[index]);
        require(folio_command_parse_option(option_words[index], length, &option) ||
                    folio_command_parse_theme(option_words[index], length, &theme),
                "every word of the vocabulary is a word folio_command knows");
    }
    for (size_t id = UI_TEXT_COMMAND_SAVE; id <= UI_TEXT_COMMAND_DISCARD_EDITS; ++id)
    {
        verify_vocabulary_of((enum ui_text)id);
    }
    verify_vocabulary_of(UI_TEXT_SETTINGS_GUIDANCE);
    /* 入力後も残る対象表示は、どの言語でもEnterの動きを明記する（ADR0052）。 */
    verify_vocabulary_of(UI_TEXT_STATUS_SEARCH_FORWARD);
    verify_vocabulary_of(UI_TEXT_STATUS_SEARCH_BACKWARD);
}

static void verify_trash_notice(void)
{
    const char *const lines[] = {"一覧から除きました。", "Removed from the list.",
                                 "已从列表移除。"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        require(same_text(ui_text_line(UI_TEXT_TRASH_NOTE_COMPLETED, (enum folio_language)column),
                          lines[column]),
                "the notice reports removal from the list without asserting a move");
    }
    verify_vocabulary_of(UI_TEXT_KEYS_DESC_TRASH);
}

/* 履歴の行は、3 言語とも「{n}」と空白 2 つで始まる。描く側（draw_history_text）が、行の頭の
 * 数字と空白を等幅で描くので、訳が形を変えたら、ここで気づく（#1262）。 */
static void verify_history_row_shape(void)
{
    const enum ui_text rows[] = {UI_TEXT_HISTORY_ROW,
                                 UI_TEXT_HISTORY_ROW_UNREADABLE,
                                 UI_TEXT_HISTORY_ROW_SAVED,
                                 UI_TEXT_HISTORY_ROW_BEFORE,
                                 UI_TEXT_HISTORY_ROW_UNREADABLE_SAVED,
                                 UI_TEXT_HISTORY_ROW_UNREADABLE_BEFORE};
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; ++row)
    {
        for (size_t column = 0; column < folio_language_count; ++column)
        {
            const char *line = ui_text_line(rows[row], (enum folio_language)column);
            require(strncmp(line, "{n}  ", 5) == 0 && line[5] != ' ',
                    "a history row starts with its number and two spaces");
        }
    }
}

static void verify_opened_in_view_notice(void)
{
    const char *const lines[] = {"閲覧で開きました。編集で保てない文字があります。",
                                 "Opened in view mode. It has characters the editor cannot keep.",
                                 "已在阅读视图中打开。正文含有编辑时无法保留的字符。"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        require(same_text(ui_text_line(UI_TEXT_NOTE_OPENED_IN_VIEW, (enum folio_language)column),
                          lines[column]),
                "the notice states the note opened in view mode and why");
    }
}

static void verify_category_not_selected(void)
{
    const char *const lines[] = {"カテゴリを選んでください。", "Select a category.",
                                 "请选择分类。"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        require(same_text(ui_text_line(UI_TEXT_FAILURE_CATEGORY_NOT_SELECTED,
                                       (enum folio_language)column),
                          lines[column]),
                "the targetless category operation asks for a category in each language");
    }
    verify_vocabulary_of(UI_TEXT_KEYS_DESC_DELETE_CATEGORY);
    verify_vocabulary_of(UI_TEXT_KEYS_KEY_SHIFT_F6);
}

static void verify_rename_vocabulary(void)
{
    const enum ui_text ids[] = {UI_TEXT_TITLE_CATEGORY_RECOVERING, UI_TEXT_FAILURE_REPLACE_STALE,
                                UI_TEXT_FAILURE_RENAME_PENDING,
                                UI_TEXT_FAILURE_RENAME_JOURNAL_BROKEN};
    const char *const lines[][folio_language_count] = {
        {"復旧待ち", "Recovering", "等待恢复"},
        {"下見が古くなりました。もう一度入力してください。",
         "The preview is out of date. Type again.", "预览已过期。请重新输入。"},
        {"名前の変更が途中で止まっています。「名前を変更」から再試行してください。",
         "A rename stopped halfway. Open Rename to retry.", "重命名中途停止。请打开“重命名”重试。"},
        {"名前変更の記録（data/.rename.json）の版か形を読めません。記録は残しています。",
         "The rename record (data/.rename.json) has an unreadable version or format. The record "
         "was kept.",
         "无法读取重命名记录（data/.rename.json）的版本或形式。记录已保留。"},
    };
    for (size_t row = 0; row < sizeof ids / sizeof ids[0]; ++row)
    {
        for (size_t column = 0; column < folio_language_count; ++column)
        {
            require(
                same_text(ui_text_line(ids[row], (enum folio_language)column), lines[row][column]),
                "rename/STALE wording describes both kinds in all three languages");
        }
    }
}

static void verify_product_version(void)
{
    const char *const expected_lines[] = {"Version 65535.65535.65535.65535",
                                          "Version 65535.65535.65535.65535",
                                          "Version 65535.65535.65535.65535"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        struct ui_text_request request = {.id = UI_TEXT_SETTINGS_VERSION,
                                          .language = (enum folio_language)column,
                                          .name = "65535.65535.65535.65535"};
        char line[64];
        require(ui_text_format(&request, line, sizeof line) == UI_TEXT_FORMAT_READY,
                "the maximum Windows version fits the settings display");
        require(same_text(line, expected_lines[column]),
                "the product version label reads Version in every language");
    }
}

/* #349: 本文操作帯・保存状態・空状態の文言を 3 言語で固定し、組み立ての完成形を見る。 */
static void verify_action_bar_texts(void)
{
    const enum ui_text ids[] = {UI_TEXT_TITLE_UNTITLED,
                                UI_TEXT_CHIP_VIEW,
                                UI_TEXT_ACCESSIBLE_OPERATIONS,
                                UI_TEXT_ACCESSIBLE_NOTE_ACTIONS,
                                UI_TEXT_STATUS_UNSAVED,
                                UI_TEXT_STATUS_SAVED,
                                UI_TEXT_NOTIFY_SAVED,
                                UI_TEXT_TOOLTIP_HELP,
                                UI_TEXT_NEW_NOTE_NO_CATEGORY,
                                UI_TEXT_EMPTY_HEADING,
                                UI_TEXT_EMPTY_BODY,
                                UI_TEXT_EMPTY_KEYS};
    const char *const lines[][folio_language_count] = {
        {"無題", "Untitled", "无标题"},
        {"閲覧", "Read", "阅读"},
        {"操作", "Actions", "操作"},
        {"ノートの操作", "Note actions", "笔记操作"},
        {"未保存の変更があります", "Unsaved changes", "有未保存的更改"},
        {"保存済み", "Saved", "已保存"},
        {"保存しました", "Saved.", "已保存。"},
        {"ヘルプとコマンド一覧（F1 / Ctrl+P）", "Help and command list (F1 / Ctrl+P)",
         "帮助和命令列表（F1 / Ctrl+P）"},
        {"カテゴリがありません。先にカテゴリを作ります",
         "There are no categories. Create a category first", "没有分类。请先创建分类"},
        {"ノートが選ばれていません", "No note is selected", "未选择笔记"},
        {"左の一覧からノートを選ぶか、新しいノートを作ります",
         "Choose a note from the list on the left, or create a new note",
         "从左侧列表选择笔记，或新建笔记"},
        {"すべてのノートを検索: {from} ／ ヘルプ: {to}", "Search all notes: {from} / Help: {to}",
         "搜索全部笔记: {from} ／ 帮助: {to}"},
    };
    for (size_t row = 0; row < sizeof ids / sizeof ids[0]; ++row)
    {
        for (size_t column = 0; column < folio_language_count; ++column)
        {
            require(
                same_text(ui_text_line(ids[row], (enum folio_language)column), lines[row][column]),
                "the action bar and save state wording is fixed in all three languages");
        }
    }
}

/* 組み立ての完成形と、外した語（題の「未保存」と UIA 名の▾）。 */
static void verify_action_bar_formats(void)
{
    /* 無題の印は丸と UIA 名が持つので、題には「未保存」を書かない（ADR0060 の決定 8）。 */
    require(!holds(ui_text_line(UI_TEXT_TITLE_UNTITLED, FOLIO_LANGUAGE_JA), "未保存"),
            "the untitled title no longer carries the unsaved word");
    /* ▾は表示だけの記号で、UIA 名の元には入れない。 */
    require(!holds(ui_text_line(UI_TEXT_ACCESSIBLE_OPERATIONS, FOLIO_LANGUAGE_EN), "▾"),
            "the operations name has no chevron");
    const char *const tooltips[] = {"新しいノート — 仕事へ（Ctrl+N）",
                                    "New note — in 仕事 (Ctrl+N)", "新建笔记 — 放入仕事（Ctrl+N）"};
    const char *const crumbs[] = {"仕事 / メモ（未保存）", "仕事 / メモ (unsaved)",
                                  "仕事 / メモ（未保存）"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        struct ui_text_request request = {.id = UI_TEXT_TOOLTIP_NEW_NOTE,
                                          .language = (enum folio_language)column,
                                          .name = "仕事",
                                          .from = "Ctrl+N"};
        char line[256];
        require(ui_text_format(&request, line, sizeof line) == UI_TEXT_FORMAT_READY &&
                    same_text(line, tooltips[column]),
                "the new note tooltip names the destination category and the key");
        request = (struct ui_text_request){.id = UI_TEXT_ACCESSIBLE_BREADCRUMB_UNSAVED,
                                           .language = (enum folio_language)column,
                                           .name = "メモ",
                                           .from = "仕事"};
        require(ui_text_format(&request, line, sizeof line) == UI_TEXT_FORMAT_READY &&
                    same_text(line, crumbs[column]),
                "the breadcrumb name carries the unsaved word only in the unsaved form");
        request.id = UI_TEXT_ACCESSIBLE_BREADCRUMB;
        require(ui_text_format(&request, line, sizeof line) == UI_TEXT_FORMAT_READY &&
                    same_text(line, "仕事 / メモ"),
                "the saved breadcrumb name is the category and the note");
        /* #1253: the guide's key line takes its key names from the binding table. The finished
         * line is the one the catalogue used to spell out. */
        const char *const keys[] = {"すべてのノートを検索: Ctrl+Shift+F ／ ヘルプ: F1",
                                    "Search all notes: Ctrl+Shift+F / Help: F1",
                                    "搜索全部笔记: Ctrl+Shift+F ／ 帮助: F1"};
        request = (struct ui_text_request){
            .id = UI_TEXT_EMPTY_KEYS,
            .language = (enum folio_language)column,
            .from = folio_shortcut_action_hint(FOLIO_SHORTCUT_ACTION_FILTER,
                                               (enum folio_language)column),
            .to = folio_shortcut_command_hint(FOLIO_COMMAND_HELP, (enum folio_language)column)};
        require(ui_text_format(&request, line, sizeof line) == UI_TEXT_FORMAT_READY &&
                    same_text(line, keys[column]),
                "the guide's key line names the search key and the help key from the bindings");
    }
}

/* 帯の件数は長い対象名を複製せず、箱とreadonly欄は語を欠落させない。 */
static void verify_surface_formats(void)
{
    require(same_text(ui_text_line(UI_TEXT_ACCESSIBLE_PATTERN, FOLIO_LANGUAGE_EN), "Regex pattern"),
            "the persistent replacement label explicitly says that the pattern is a regex");
    const char *const counts[] = {"12 件", "12 matches", "12 处"};
    const char *const categories[] = {"仕事（変更できません）", "仕事 (cannot be changed)",
                                      "仕事（无法更改）"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        struct ui_text_request request = {.id = UI_TEXT_STATUS_REPLACE_COUNT_ONLY,
                                          .language = (enum folio_language)column,
                                          .k = 12,
                                          .name = "an unrelated long target name"};
        expect_format(&request, counts[column]);
        request = (struct ui_text_request){.id = UI_TEXT_PROMPT_CATEGORY_READONLY,
                                           .language = (enum folio_language)column,
                                           .name = "仕事"};
        expect_format(&request, categories[column]);
        request = (struct ui_text_request){.id = UI_TEXT_FAILURE_COMMAND_REASON,
                                           .language = (enum folio_language)column,
                                           .name = "operation",
                                           .from = "reason"};
        expect_format(&request, "operation\r\nreason");
    }
}

/* 3言語のnative captionが同じS/D/Cを一意に持つ。global shortcutを増やす表ではない。 */
static void verify_prompt_mnemonics(void)
{
    const enum ui_text ids[] = {UI_TEXT_PROMPT_ACCEPT_SAVE, UI_TEXT_PROMPT_DISCARD,
                                UI_TEXT_PROMPT_CLOSE_CANCEL};
    const char keys[] = {'S', 'D', 'C'};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        for (size_t index = 0; index < sizeof ids / sizeof ids[0]; ++index)
        {
            const char *_Nonnull line = ui_text_line(ids[index], (enum folio_language)column);
            const char *_Nullable marker = strchr(line, '&');
            require(marker != nullptr && marker[1] == keys[index] &&
                        strchr(marker + 1, '&') == nullptr,
                    "native prompt captions have one matching S/D/C mnemonic in every language");
        }
    }
}

void run_ui_text_tests(void)
{
    verify_on_hold_word();
    verify_surface_formats();
    verify_prompt_mnemonics();
    verify_action_bar_texts();
    verify_action_bar_formats();
    verify_identity();
    verify_lines();
    verify_placeholders();
    verify_format();
    verify_format_limits();
    verify_fill();
    verify_language();
    verify_trash_notice();
    verify_history_row_shape();
    verify_opened_in_view_notice();
    verify_category_not_selected();
    verify_rename_vocabulary();
    verify_product_version();
}
