#include "ui_text.h"

#include "ui_text_request.h"

#include <string.h>

/* 利用者に見える文言の唯一の表（ADR 0030 の決定 1・ADR 0032 の決定 2）。
 * 行が ID・列が言語（ja / en / zh-Hans の順で、正本は enum folio_language の並び）。
 * 日本語の列は #74 の前のソースから機械的に写したもので、**この単位で字面が変わるのは
 * 構文の見本を ASCII に揃えた 2 件だけ**（UI_TEXT_KEYS_KEY_SUBSTITUTE と
 * UI_TEXT_COMMAND_SUBSTITUTE のパターン／置換）である。
 * 1 字でも変えるときは同じコミットで tests/unit/ui_text_tests.c の期待表も変える。
 * 列の網羅（訳し忘れと空の列）は CNF-011 が字句で守る。**简体中文は母語話者の確認を
 * 得ていない**（ADR 0032 の決定 3。後日この 1 列だけを直せる）。 */
static const char *_Nonnull const catalog[][folio_language_count] = {
    [UI_TEXT_COMMAND_DISCOVER_NOTES] = {"ノートを探す", "Find a note", "查找笔记"},
    [UI_TEXT_COMMAND_MOVE_NOTE] = {"カテゴリを移動", "Move to category", "移动到分类"},
    [UI_TEXT_MOVE_TITLE] = {"移動先のカテゴリを選ぶ", "Choose a category to move to",
                            "选择要移动到的分类"},
    [UI_TEXT_MOVE_FILTER] = {"カテゴリ名で検索", "Search category names", "搜索分类名称"},
    [UI_TEXT_MOVE_GUIDANCE] = {"↑↓で選ぶ・Enterで移動・Escでやめる",
                               "↑↓ Choose · Enter Move · Esc Cancel",
                               "↑↓ 选择 · Enter 移动 · Esc 取消"},
    [UI_TEXT_MOVE_COUNT] = {"{k} / {n} 件", "{k} / {n} categories", "{k} / {n} 个分类"},
    [UI_TEXT_MOVE_EMPTY] = {"一致するカテゴリがありません", "No matching categories",
                            "没有匹配的分类"},
    [UI_TEXT_MOVE_SOURCE] = {"移すノート: {from} / {name}", "Note to move: {from} / {name}",
                             "要移动的笔记：{from} / {name}"},
    [UI_TEXT_MOVE_CURRENT] = {"{name}（いまのカテゴリ）", "{name} (current)", "{name}（当前分类）"},
    [UI_TEXT_DISCOVERY_INPUT] = {"名前・カテゴリ（文字を飛ばしても当たる）",
                                 "Names, fuzzy (letters may be skipped)",
                                 "名称・分类（可跳过字符）"},
    [UI_TEXT_DISCOVERY_CONDITIONS] = {"この検索だけ: {from} / タグ{n}件 ({name}) / {to}",
                                      "This search only: {from} / {n} tags ({name}) / {to}",
                                      "仅此次搜索：{from} / {n}个标签（{name}）/ {to}"},
    [UI_TEXT_DISCOVERY_ALL] = {"すべてのノート", "All notes", "全部笔记"},
    [UI_TEXT_DISCOVERY_FAVORITES] = {"お気に入りのみ", "Favorites only", "仅收藏"},
    [UI_TEXT_DISCOVERY_MANUAL] = {"手動順", "Manual order", "手动顺序"},
    [UI_TEXT_DISCOVERY_FAVORITES_FIRST] = {"お気に入り優先", "Favorites first", "收藏优先"},
    [UI_TEXT_DISCOVERY_TAG_REMOVE] = {"{name} を解除 ({k}/{n})", "{name}: remove {k}/{n}",
                                      "{name}：移除 ({k}/{n})"},
    [UI_TEXT_DISCOVERY_STAR_CLEAR] = {"星の条件を解除", "Clear favorites", "清除收藏筛选"},
    [UI_TEXT_DISCOVERY_CLEAR] = {"条件を全解除", "Clear filters", "清除筛选"},
    [UI_TEXT_DISCOVERY_PREVIOUS_TAG] = {"前のタグ", "Previous tag", "上一个标签"},
    [UI_TEXT_DISCOVERY_NEXT_TAG] = {"次のタグ", "Next tag", "下一个标签"},
    [UI_TEXT_DISCOVERY_OPEN] = {"開く", "Open", "打开"},
    [UI_TEXT_DISCOVERY_RESULTS] = {"結果を見る", "Show results", "显示结果"},
    [UI_TEXT_DISCOVERY_PREVIEW] = {"原文を見る", "Show source", "显示原文"},
    [UI_TEXT_DISCOVERY_PREPARING] = {"保存済み本文を確認中 {k}/{n}", "Checking saved notes {k}/{n}",
                                     "正在检查已保存的笔记 {k}/{n}"},
    [UI_TEXT_DISCOVERY_MATCHING] = {"名前を検索中…", "Searching names…", "正在搜索名称…"},
    [UI_TEXT_DISCOVERY_READY] = {"{n}件の一致、{k}件を表示{from}", "{n} matches, showing {k}{from}",
                                 "{n}项匹配，显示{k}项{from}"},
    [UI_TEXT_DISCOVERY_RANKED] =
        {"{n}件の一致、上位{k}件を表示（完全→前方→部分→あいまいの順）{from}",
         "{n} matches, showing the top {k} (exact, prefix, contains, fuzzy){from}",
         "{n}项匹配，显示前{k}项（完全→前缀→包含→模糊）{from}"},
    [UI_TEXT_DISCOVERY_FIRST] = {"{n}件の一致、先頭の{k}件を表示{from}",
                                 "{n} matches, showing the first {k}{from}",
                                 "{n}项匹配，显示前{k}项{from}"},
    [UI_TEXT_DISCOVERY_INCOMPLETE] = {" / 読取不能{k}件・タグ解析不可{n}件",
                                      " / {k} unreadable, {n} unsupported tags",
                                      " / {k}项无法读取，{n}项标签不受支持"},
    [UI_TEXT_DISCOVERY_PREVIEW_NONE] = {"候補を選ぶと保存済み原文を表示します。",
                                        "Select a result to preview its saved source.",
                                        "选择结果以预览已保存的原文。"},
    [UI_TEXT_DISCOVERY_PREVIEW_WAIT] = {"原文を読み込み中…", "Loading source…", "正在读取原文…"},
    [UI_TEXT_DISCOVERY_PREVIEW_UNREADABLE] = {"このノートの保存済み本文を読み取れません。",
                                              "The saved source of this note cannot be read.",
                                              "无法读取此笔记已保存的原文。"},
    [UI_TEXT_DISCOVERY_PREVIEW_TITLE] = {"{from} / {name}", "{from} / {name}", "{from} / {name}"},
    [UI_TEXT_DISCOVERY_FULL] = {"原文 {n}行", "Source: {n} lines", "原文：{n}行"},
    [UI_TEXT_DISCOVERY_LINE_LIMIT] = {"原文の先頭{n}行を表示（行数上限）",
                                      "First {n} source lines (line limit)",
                                      "显示原文前{n}行（行数上限）"},
    [UI_TEXT_DISCOVERY_BYTE_LIMIT] = {"原文の先頭{n}行までを表示（16KiB上限）",
                                      "Source through line {n} (16 KiB limit)",
                                      "显示原文至第{n}行（16 KiB上限）"},
    [UI_TEXT_DISCOVERY_ROW] = {"{from} / {name} — {to}", "{from} / {name} — {to}",
                               "{from} / {name} — {to}"},
    [UI_TEXT_DISCOVERY_MATCH_ALL] = {"全件", "All", "全部"},
    [UI_TEXT_DISCOVERY_NAME_EXACT] = {"名前の完全一致", "Exact note name", "笔记名完全匹配"},
    [UI_TEXT_DISCOVERY_NAME_PREFIX] = {"名前の前方一致", "Note name prefix", "笔记名前缀匹配"},
    [UI_TEXT_DISCOVERY_NAME_CONTAINS] = {"名前の部分一致", "Note name contains query",
                                         "笔记名包含搜索词"},
    [UI_TEXT_DISCOVERY_NAME_SUBSEQUENCE] = {"名前のあいまい一致", "Fuzzy note name",
                                            "笔记名模糊匹配"},
    [UI_TEXT_DISCOVERY_CATEGORY_EXACT] = {"カテゴリの完全一致", "Exact category name",
                                          "分类名完全匹配"},
    [UI_TEXT_DISCOVERY_CATEGORY_PREFIX] = {"カテゴリの前方一致", "Category name prefix",
                                           "分类名前缀匹配"},
    [UI_TEXT_DISCOVERY_CATEGORY_CONTAINS] = {"カテゴリの部分一致", "Category contains query",
                                             "分类名包含搜索词"},
    [UI_TEXT_DISCOVERY_CATEGORY_SUBSEQUENCE] = {"カテゴリのあいまい一致", "Fuzzy category name",
                                                "分类名模糊匹配"},
    [UI_TEXT_DISCOVERY_HINT] =
        {"候補の移動はプレビューだけ。Enterで開く、Ctrl+Enterで編集表示で開く、Escで閉じる。",
         "Selection only previews. Enter opens; Ctrl+Enter opens in editing view; Esc closes.",
         "选择仅显示预览。Enter打开，Ctrl+Enter在编辑视图中打开，Esc关闭。"},
    [UI_TEXT_DISCOVERY_MODE_LABEL] = {"検索対象", "Search in", "搜索范围"},
    [UI_TEXT_DISCOVERY_MODE_NAMES] = {"名前", "Names", "名称"},
    [UI_TEXT_DISCOVERY_MODE_BODY] = {"本文", "Body", "正文"},
    [UI_TEXT_DISCOVERY_BODY_INPUT] = {"保存済み本文（書いたとおりに探す）",
                                      "Saved source, exact text", "已保存原文（按原样查找）"},
    [UI_TEXT_DISCOVERY_BODY_EMPTY] = {"本文の検索語を入力してください。",
                                      "Enter a term to search saved source.",
                                      "请输入要在已保存原文中搜索的词。"},
    [UI_TEXT_DISCOVERY_BODY_MATCHING] = {"本文を検索中…", "Searching source…", "正在搜索原文…"},
    [UI_TEXT_DISCOVERY_BODY_OPEN] = {"一致行を開く", "Open match", "打开匹配行"},
    [UI_TEXT_DISCOVERY_EDIT_OPEN] = {"編集で開く", "Edit", "编辑"},
    /* ボタンとタブの名前の右に、等幅で添えるキーの名前（ADR 0036・#1458）。 */
    [UI_TEXT_DISCOVERY_KEY_OPEN] = {"Enter", "Enter", "Enter"},
    [UI_TEXT_DISCOVERY_KEY_EDIT] = {"Ctrl+Enter", "Ctrl+Enter", "Ctrl+Enter"},
    [UI_TEXT_DISCOVERY_KEY_NAMES] = {"Alt+←", "Alt+←", "Alt+←"},
    [UI_TEXT_DISCOVERY_KEY_BODY] = {"Alt+→", "Alt+→", "Alt+→"},
    [UI_TEXT_DISCOVERY_BODY_FIRST] = {"本文の最初の一致", "First source match", "原文中的首次匹配"},
    [UI_TEXT_DISCOVERY_BODY_SNIPPET] = {"最初の一致 {k}行: {from}{name}{to}",
                                        "First match, line {k}: {from}{name}{to}",
                                        "首次匹配，第{k}行：{from}{name}{to}"},
    [UI_TEXT_DISCOVERY_BODY_RANGE] = {"原文 {k}–{n}行{from}{to}{name}",
                                      "Source lines {k}–{n}{from}{to}{name}",
                                      "原文第{k}–{n}行{from}{to}{name}"},
    [UI_TEXT_DISCOVERY_BODY_LEADING] = {" / 先頭行の一部を省略", " / first line clipped",
                                        " / 首行部分已省略"},
    [UI_TEXT_DISCOVERY_BODY_TRAILING] = {" / 末尾行の一部を省略", " / last line clipped",
                                         " / 末行部分已省略"},
    [UI_TEXT_DISCOVERY_BODY_LINE_LIMIT] = {" / 80行上限", " / 80-line limit", " / 最多80行"},
    [UI_TEXT_DISCOVERY_BODY_BYTE_LIMIT] = {" / 16KiB上限", " / 16 KiB limit", " / 最大16 KiB"},
    [UI_TEXT_DISCOVERY_BODY_HINT] =
        {"保存済み本文の最初の一致。Enterで閲覧表示、Ctrl+Enterで編集表示へ開きます。",
         "First match in saved source. Enter opens it in reading view; Ctrl+Enter in editing view.",
         "已保存原文中的首次匹配。Enter在阅读视图中打开，Ctrl+Enter在编辑视图中打开。"},
    [UI_TEXT_DISCOVERY_CHANGED] =
        {"保存内容が検索時から変わったため、一致箇所へは移動していません。",
         "The saved source changed after searching. The note opened without moving to the match.",
         "保存内容在搜索后发生了变化。已打开笔记，但未跳转到匹配位置。"},
    [UI_TEXT_DISCOVERY_ELLIPSIS] = {"…", "…", "…"},
    [UI_TEXT_OPEN_LINK_INVALID] = {"リンクの形が正しくないため、開けませんでした。",
                                   "This link isn't in a form NeNe Folio can open.",
                                   "链接格式不正确，无法打开。"},
    [UI_TEXT_OPEN_LINK_BUSY] =
        {"ほかの操作の途中です。終えてから、もう一度リンクを開いてください。",
         "Another task is in progress. Finish it, then open the link again.",
         "正在进行其他操作。完成后请再次打开链接。"},
    [UI_TEXT_OPEN_LINK_NO_CATEGORY] =
        {"リンクのカテゴリが見つかりません。何も開いていません。",
         "The category in this link wasn't found. Nothing was opened.",
         "找不到链接中的分类，未打开任何笔记。"},
    [UI_TEXT_OPEN_LINK_NO_NOTE] = {"リンクのノートが見つかりません。何も開いていません。",
                                   "The note in this link wasn't found. Nothing was opened.",
                                   "找不到链接中的笔记，未打开任何笔记。"},
    [UI_TEXT_OPEN_LINK_LINES] =
        {"指定の文は見つかりませんでした。指定の行を選んでいます。",
         "The quoted text wasn't found. The given lines are selected instead.",
         "未找到指定的文字，已选中指定的行。"},
    [UI_TEXT_OPEN_LINK_ELSEWHERE] =
        {"指定の行の近くには無く、ノート内の別の場所の文を選んでいます。",
         "The text wasn't near the given lines. A match elsewhere in the note is selected.",
         "指定行附近没有该文字，已选中笔记中其他位置的匹配。"},
    [UI_TEXT_OPEN_LINK_NO_PLACE] = {"指定の箇所は見つかりませんでした。ノートを開きました。",
                                    "The place in this link wasn't found. The note is open.",
                                    "未找到指定的位置，已打开笔记。"},
    [UI_TEXT_OUTSIDE_RELOADED] = {"外部の変更を読み込みました。",
                                  "Changes made outside NeNe Folio were loaded.",
                                  "已载入外部的更改。"},
    [UI_TEXT_DISCARD_KEPT] = {"ファイルを読み直せなかったため、最後に読んだ本文に戻しました。",
                              "The file could not be reloaded, so the last text read was restored.",
                              "无法重新载入文件，已恢复为上次读取的正文。"},
    [UI_TEXT_IMAGE_DROP_VIEWING] =
        {"編集表示で落としてください。閲覧表示では画像を取り込みません。",
         "Drop images in edit mode. View mode does not add them.",
         "请在编辑视图中拖入图片。阅读视图中不会添加。"},
    [UI_TEXT_IMAGE_DROP_UNTITLED] = {"名前を付けて保存してから、画像を落としてください。",
                                     "Save the note with a name first, then drop the images.",
                                     "请先命名并保存笔记，再拖入图片。"},
    [UI_TEXT_IMAGE_DROP_NO_NOTE] = {"ノートを開いてから、画像を落としてください。",
                                    "Open a note first, then drop the images.",
                                    "请先打开笔记，再拖入图片。"},
    [UI_TEXT_IMAGE_DROP_BUSY] = {"前の画像を取り込んでいます。終わってから落としてください。",
                                 "Still adding the previous images. Drop again when it finishes.",
                                 "正在添加之前的图片。请等完成后再拖入。"},
    [UI_TEXT_IMAGE_DROP_PROGRESS] = {"画像を取り込んでいます（{k}/{n}）", "Adding images ({k}/{n})",
                                     "正在添加图片（{k}/{n}）"},
    [UI_TEXT_IMAGE_DROP_TAKEN] = {"{n}件の画像を取り込みました。", "Images added: {n}.",
                                  "已添加 {n} 张图片。"},
    [UI_TEXT_IMAGE_DROP_SOME_NOT_IMAGE] =
        {"{n}件を取り込みました。{k}件はPNGでもJPEGでもないため、取り込んでいません。",
         "Images added: {n}. Not added: {k} (not PNG or JPEG).",
         "已添加 {n} 张。{k} 个文件不是 PNG 或 JPEG，未添加。"},
    [UI_TEXT_IMAGE_DROP_SOME_TOO_LARGE] =
        {"{n}件を取り込みました。{k}件は16MBを超えるため、取り込んでいません。",
         "Images added: {n}. Not added: {k} (over 16 MB).",
         "已添加 {n} 张。{k} 个文件超过 16MB，未添加。"},
    [UI_TEXT_IMAGE_DROP_SOME_UNREADABLE] =
        {"{n}件を取り込みました。{k}件は読めないため、取り込んでいません。",
         "Images added: {n}. Not added: {k} (could not be read).",
         "已添加 {n} 张。{k} 个文件无法读取，未添加。"},
    [UI_TEXT_IMAGE_DROP_SOME_NOT_STORED] =
        {"{n}件を取り込みました。{k}件はimagesフォルダへ書けないため、取り込んでいません。",
         "Images added: {n}. Not added: {k} (could not write to the images folder).",
         "已添加 {n} 张。{k} 个文件无法写入 images 文件夹，未添加。"},
    [UI_TEXT_IMAGE_DROP_SOME_BEYOND] =
        {"{n}件を取り込みました。1回に取り込めるのは{offset}件までで、残りの{k}"
         "件は取り込んでいません。",
         "Images added: {n}. Only {offset} can be added at a time; {k} were left out.",
         "已添加 {n} 张。一次最多添加 {offset} 张，其余 {k} 个文件未添加。"},
    [UI_TEXT_IMAGE_DROP_SOME_MIXED] =
        {"{n}件を取り込みました。{k}"
         "件は取り込んでいません（画像でない・大きすぎる・読めない・上限を超えたなど）。",
         "Images added: {n}. Not added: {k} (not an image, too large, unreadable, or over the "
         "limit).",
         "已添加 {n} 张。{k} 个文件未添加（不是图片、过大、无法读取或超出上限等）。"},
    [UI_TEXT_IMAGE_DROP_NONE_NOT_IMAGE] =
        {"取り込んでいません。PNGかJPEGの画像を落としてください。",
         "Nothing was added. Drop PNG or JPEG images.", "未添加。请拖入 PNG 或 JPEG 图片。"},
    [UI_TEXT_IMAGE_DROP_NONE_TOO_LARGE] = {"取り込んでいません。1枚は16MBまでです。",
                                           "Nothing was added. Each image can be up to 16 MB.",
                                           "未添加。每张图片最大 16MB。"},
    [UI_TEXT_IMAGE_DROP_NONE_UNREADABLE] = {"取り込んでいません。ファイルを読めません。",
                                            "Nothing was added. The files could not be read.",
                                            "未添加。无法读取文件。"},
    [UI_TEXT_IMAGE_DROP_NONE_NOT_STORED] =
        {"取り込んでいません。imagesフォルダへ書けません。",
         "Nothing was added. Could not write to the images folder.",
         "未添加。无法写入 images 文件夹。"},
    [UI_TEXT_IMAGE_DROP_NONE_MIXED] =
        {"取り込んでいません。画像でない・大きすぎる・読めないファイルでした。",
         "Nothing was added. The files were not images, too large, or unreadable.",
         "未添加。文件不是图片、过大或无法读取。"},
    [UI_TEXT_IMAGE_DROP_NOT_WRITTEN] =
        {"{n}件をimagesフォルダへ写しましたが、ノートが切り替わったため本文には書いていません。",
         "Copied {n} to the images folder, but the note changed, so nothing was written into the "
         "text.",
         "已将 {n} 张复制到 images 文件夹，但笔记已切换，未写入正文。"},
    [UI_TEXT_IMAGE_DROP_NOT_INSERTED] =
        {"{n}件をimagesフォルダへ写しましたが、本文へ書き込めませんでした。",
         "Copied {n} to the images folder, but could not write them into the text.",
         "已将 {n} 张复制到 images 文件夹，但未能写入正文。"},
    [UI_TEXT_IMAGE_DROP_STOPPED] = {"ノートが切り替わったため、画像を取り込んでいません。",
                                    "The note changed, so no images were added.",
                                    "笔记已切换，未添加图片。"},
    [UI_TEXT_REQUEST_PROMPT_TITLE] = {"ノートを開く依頼", "Request to open a note",
                                      "打开笔记的请求"},
    [UI_TEXT_REQUEST_PROMPT_MESSAGE] =
        {"「{name}」を開く依頼が来ました。「{from}」に、保存していない変更があります。",
         "A request to open “{name}” arrived. “{from}” has unsaved changes.",
         "收到打开“{name}”的请求。“{from}”有未保存的更改。"},
    [UI_TEXT_REQUEST_PROMPT_SAVE] = {"保存して開く(&S)", "&Save and open", "保存并打开(&S)"},
    [UI_TEXT_REQUEST_PROMPT_SAVE_HINT] = {"「{from}」を保存してから開きます。",
                                          "Saves “{from}”, then opens the note.",
                                          "先保存“{from}”，再打开。"},
    [UI_TEXT_REQUEST_PROMPT_KEEP] = {"別の名前で残して開く(&K)", "&Keep a copy and open",
                                     "另存后打开(&K)"},
    [UI_TEXT_REQUEST_PROMPT_KEEP_HINT] =
        {"編集中の本文を「{to}」として保存します。「{from}」のファイルは変えません。",
         "Saves your edits as “{to}”. The file of “{from}” is not changed.",
         "将正在编辑的正文保存为“{to}”。不更改“{from}”的文件。"},
    [UI_TEXT_REQUEST_PROMPT_DECLINE] = {"開かない(&N)", "Do&n't open", "不打开(&N)"},
    [UI_TEXT_REQUEST_PROMPT_DECLINE_HINT] = {"このまま編集を続けます。", "Keeps editing this note.",
                                             "继续编辑当前笔记。"},
    /* #1365: 編集中のノートが外で変わった。いちばん上（Enter）は、何も失わない「残す」。 */
    [UI_TEXT_OUTSIDE_PROMPT_TITLE] = {"外部で変更されたノート", "Note changed outside",
                                      "笔记已在外部更改"},
    [UI_TEXT_OUTSIDE_PROMPT_MESSAGE] =
        {"「{from}」のファイルが、NeNe Folio "
         "の外で変更されました。編集中の変更は、まだ保存していません。",
         "The file of “{from}” was changed outside NeNe Folio. Your edits are not saved yet.",
         "“{from}”的文件已在 NeNe Folio 之外被更改。正在编辑的更改尚未保存。"},
    [UI_TEXT_OUTSIDE_PROMPT_KEEP] = {"編集中の本文を別の名前で残す(&K)",
                                     "&Keep my edits as a new note", "将正在编辑的正文另存(&K)"},
    [UI_TEXT_OUTSIDE_PROMPT_KEEP_HINT] =
        {"編集中の本文を「{to}」として保存します。「{from}」は外部の版のままです。",
         "Saves your edits as “{to}”. “{from}” keeps the outside version.",
         "将正在编辑的正文保存为“{to}”。“{from}”保留外部的版本。"},
    [UI_TEXT_OUTSIDE_PROMPT_RELOAD] = {"外部の変更を読み込む(&R)", "&Reload the outside version",
                                       "载入外部的更改(&R)"},
    [UI_TEXT_OUTSIDE_PROMPT_RELOAD_HINT] = {"編集中の変更を捨てて、ファイルから読み直します。",
                                            "Discards your edits and reads the file again.",
                                            "放弃正在编辑的更改，重新读取文件。"},
    [UI_TEXT_OUTSIDE_PROMPT_CONTINUE] = {"このまま編集を続ける(&C)", "&Continue editing",
                                         "继续编辑(&C)"},
    [UI_TEXT_OUTSIDE_PROMPT_CONTINUE_HINT] = {"保存すると、また聞きます。", "Saving asks again.",
                                              "保存时会再次询问。"},
    [UI_TEXT_REQUEST_KEPT] = {"編集中の本文を「{to}」として残しました。",
                              "Your edits were kept as “{to}”.",
                              "已将正在编辑的正文保存为“{to}”。"},
    [UI_TEXT_OUTSIDE_CHANGED] =
        {"このノートは外部で変更されました。編集中の本文はそのままです。",
         "This note was changed outside NeNe Folio. Your edits are untouched.",
         "此笔记已在外部被更改。正在编辑的内容保持不变。"},
    [UI_TEXT_FAILURE_DISCOVERY_QUERY_INVALID] =
        {"検索できない文字があります。検索語を入力し直してください。",
         "The query contains invalid characters. Enter it again.",
         "搜索词包含无效字符。请重新输入。"},
    [UI_TEXT_FAILURE_DISCOVERY_QUERY_LIMIT] = {"検索語は256文字以内で入力してください。",
                                               "Enter a search query of 256 characters or fewer.",
                                               "请输入不超过256个字符的搜索词。"},
    [UI_TEXT_COMMAND_MANAGE_TAGS] = {"タグを管理", "Manage tags", "管理标签"},
    [UI_TEXT_TAG_MANAGE_SOURCE] = {"対象のタグ: {name}", "Selected tag: {name}",
                                   "所选标签：{name}"},
    [UI_TEXT_TAG_MANAGE_CHANGE] = {"変更内容", "Change", "更改内容"},
    [UI_TEXT_CODE_COPY] = {"コピー", "Copy", "复制"},
    [UI_TEXT_CODE_COPIED] = {"コードをコピーしました。", "Code copied.", "已复制代码。"},
    [UI_TEXT_FAILURE_CODE_COPY_REJECTED] = {"このコードブロックはコピーできません。",
                                            "This code block cannot be copied.",
                                            "无法复制此代码块。"},
    [UI_TEXT_FAILURE_SOURCE_UNMAPPED] = {"この場所の原文を特定できません。",
                                         "The Markdown source of this place cannot be found.",
                                         "无法确定此处的 Markdown 原文。"},
    [UI_TEXT_FAILURE_LEDGER_CHANGED_OUTSIDE] =
        {"一覧がアプリの外で変わっていたので読み直しました。操作は行っていません。",
         "The list was changed outside the app and has been reloaded. Nothing was done.",
         "列表已在应用外被更改，已重新加载。未执行操作。"},
    [UI_TEXT_FAILURE_LEDGER_REFRESHED] = {"アプリの外で変わった一覧を読み直しました。",
                                          "Reloaded the list that was changed outside the app.",
                                          "已重新加载在应用外更改的列表。"},
    [UI_TEXT_FAILURE_CLIPBOARD_BUSY] =
        {"ほかのアプリがクリップボードを使用中です。もう一度お試しください。",
         "Another app is using the clipboard. Try again.", "其他应用正在使用剪贴板。请重试。"},
    [UI_TEXT_FAILURE_CLIPBOARD_UNAVAILABLE] = {"クリップボードへコピーできませんでした。",
                                               "Could not copy to the clipboard.",
                                               "无法复制到剪贴板。"},
    [UI_TEXT_CODE_COPY_DONE] = {"完了", "Done", "完成"},
    [UI_TEXT_TAG_MANAGE_TITLE] = {"タグの全体管理", "Manage tags across notes",
                                  "管理全部笔记的标签"},
    [UI_TEXT_TAG_MANAGE_TOTAL] = {"{n} 個", "{n} total", "{n} 个"},
    [UI_TEXT_TAG_MANAGE_RENAME] = {"名前を変える", "Rename", "重命名"},
    [UI_TEXT_TAG_MANAGE_REMOVE] = {"削除…", "Delete…", "删除…"},
    [UI_TEXT_TAG_MANAGE_TARGET] = {"「{name}」を", "Tag \"{name}\":", "标签“{name}”："},
    [UI_TEXT_TAG_MANAGE_KEY_DELETE] = {"Del", "Del", "Del"},
    [UI_TEXT_TAG_MANAGE_PREPARE] = {"対象を確認", "Review affected notes", "查看受影响的笔记"},
    [UI_TEXT_TAG_MANAGE_APPLY] = {"変更を実行", "Apply changes", "应用更改"},
    [UI_TEXT_TAG_MANAGE_STOP] = {"中止", "Stop", "停止"},
    [UI_TEXT_TAG_MANAGE_RETRY] = {"残りを確認し直す", "Review remaining notes", "重新查看剩余笔记"},
    [UI_TEXT_TAG_MANAGE_BACK] = {"戻る", "Back", "返回"},
    [UI_TEXT_TAG_MANAGE_CLOSE] = {"閉じる", "Close", "关闭"},
    [UI_TEXT_TAG_MANAGE_NAME] = {"新しいタグ名", "New tag name", "新标签名称"},
    [UI_TEXT_TAG_MANAGE_SCOPE] =
        {"全カテゴリの保存済みノートが対象です。検索・星・タグの絞り込みに関係なく変更します。",
         "Changes affect saved notes in every category, regardless of search, favorite or tag "
         "filters.",
         "更改影响所有分类中已保存的笔记，不受搜索、收藏或标签筛选影响。"},
    [UI_TEXT_TAG_MANAGE_INTENT_RENAME] = {"「{from}」→「{to}」", "“{from}” → “{to}”",
                                          "“{from}” → “{to}”"},
    [UI_TEXT_TAG_MANAGE_INTENT_REMOVE] = {"「{name}」を解除（ノートは残ります）",
                                          "Remove “{name}” (keep the notes)",
                                          "移除“{name}”（保留笔记）"},
    [UI_TEXT_TAG_MANAGE_MERGE] =
        {"既存のタグへ統合します。元の二つのタグへの一括取り消しはできません。",
         "Merge into an existing tag. This cannot be undone as one operation.",
         "合并到现有标签。无法一次撤销整个操作。"},
    [UI_TEXT_TAG_MANAGE_PREPARING] = {"対象を確認中 {k} / {n}", "Reviewing notes {k} / {n}",
                                      "正在检查笔记 {k} / {n}"},
    [UI_TEXT_TAG_MANAGE_PREVIEW] = {"変更対象 {k}件 ・ 見送り {n}件",
                                    "To change: {k} · Skipped: {n}", "待更改：{k} · 跳过：{n}"},
    [UI_TEXT_TAG_MANAGE_APPLYING] = {"変更済み {k}件 ・ 未処理 {n}件",
                                     "Changed: {k} · Remaining: {n}", "已更改：{k} · 未处理：{n}"},
    [UI_TEXT_TAG_MANAGE_RESULT] = {"変更済み {k}件 ・ 見送り {n}件 ・ 失敗 {offset}件",
                                   "Changed: {k} · Skipped: {n} · Failed: {offset}",
                                   "已更改：{k} · 跳过：{n} · 失败：{offset}"},
    [UI_TEXT_TAG_MANAGE_PENDING] = {"未処理 {n}件。変更済みのノートは元に戻りません。",
                                    "{n} notes remain unprocessed. Completed changes are kept.",
                                    "还有 {n} 篇未处理。已完成的更改将保留。"},
    [UI_TEXT_TAG_MANAGE_STOPPED] = {"中止しました。変更済みのノートは元に戻りません。",
                                    "Stopped. Completed changes are kept.",
                                    "已停止。已完成的更改将保留。"},
    [UI_TEXT_TAG_MANAGE_ROW] = {"{from} / {name} — {to}", "{from} / {name} — {to}",
                                "{from} / {name} — {to}"},
    [UI_TEXT_TAG_MANAGE_READY] = {"変更予定", "Ready to change", "待更改"},
    [UI_TEXT_TAG_MANAGE_CHANGED] = {"変更済み", "Changed", "已更改"},
    [UI_TEXT_TAG_MANAGE_UNCHANGED] = {"変更なし", "Unchanged", "未更改"},
    [UI_TEXT_TAG_MANAGE_UNREADABLE] = {"読み取れません", "Could not read", "无法读取"},
    [UI_TEXT_TAG_MANAGE_UNAVAILABLE] = {"タグを解釈できません", "Unsupported tags", "无法解析标签"},
    [UI_TEXT_TAG_MANAGE_LIMIT] = {"更新後に上限を超えます", "Change exceeds a limit",
                                  "更改后超出限制"},
    [UI_TEXT_TAG_MANAGE_CONFLICT] = {"確認後に変更・削除されています",
                                     "Changed or removed since review", "检查后已被更改或删除"},
    [UI_TEXT_TAG_MANAGE_HISTORY_FAILED] = {"履歴を保存できません", "Could not save history",
                                           "无法保存历史"},
    [UI_TEXT_TAG_MANAGE_WRITE_FAILED] = {"本文を保存できません", "Could not save the note",
                                         "无法保存笔记"},
    [UI_TEXT_TAG_MANAGE_MEMORY_FAILED] = {"メモリ不足", "Not enough memory", "内存不足"},
    [UI_TEXT_TAG_MANAGE_UNPROCESSED] = {"未処理", "Unprocessed", "未处理"},
    [UI_TEXT_FAILURE_EXPORT_IMAGES] =
        {"画像を同梱できませんでした。画像の参照先と読み取り権限を確認してください。",
         "Images could not be included. Check their locations and read permissions.",
         "无法包含图片。请检查图片路径和读取权限。"},
    [UI_TEXT_IMAGES_READING] = {"画像を読み込んでいます", "Loading images", "正在读取图片"},
    [UI_TEXT_IMAGES_RESIZING] = {"画像を加工しています", "Resizing images", "正在缩放图片"},
    [UI_TEXT_DIAGRAM_PARSING] = {"図を読み取っています", "Reading diagram", "正在解析图表"},
    [UI_TEXT_DIAGRAM_LAYOUT] = {"図を配置しています", "Laying out diagram", "正在布局图表"},
    [UI_TEXT_DIAGRAM_DRAWING] = {"図を描画しています", "Drawing diagram", "正在绘制图表"},
    [UI_TEXT_DIAGRAM_FAILED] =
        {"図を表示できません。編集でMermaidの原文を確認できます。",
         "A diagram could not be shown. Its Mermaid source is available in Edit.",
         "无法显示图表。可在编辑视图中查看 Mermaid 源码。"},
    [UI_TEXT_DIAGRAM_UNSUPPORTED] =
        {"図に未対応の種類または構文があります。対応範囲はMarkdownの利用案内を参照してください。",
         "A diagram uses an unsupported type or syntax. See the Markdown guide for supported "
         "features.",
         "图表包含不支持的类型或语法。支持范围请参阅 Markdown 使用指南。"},
    [UI_TEXT_DIAGRAM_TOO_LARGE] =
        {"図が表示上限を超えています。いくつかの図に分けてください。",
         "A diagram exceeds the display limits. Split it into smaller diagrams.",
         "图表超出显示限制。请将其拆分为较小的图表。"},
    [UI_TEXT_MEDIA_LIMIT] =
        {"画像と図の表示数が上限を超えています。ノートを分けてください。",
         "This note exceeds the image and diagram display limit. Split it into separate notes.",
         "此笔记的图片和图表数量超出显示限制。请拆分笔记。"},
    [UI_TEXT_IMAGES_ADVISORY] =
        {"ローカル画像は、このノートのフォルダー内の images/ に置くと持ち出しやすくなります。",
         "Keep local images in images/ beside the note for portable exports.",
         "将本地图片放在笔记旁的 images/ 文件夹中，便于导出。"},
    [UI_TEXT_IMAGES_FAILED] =
        {"一部の画像を表示できません。編集から閲覧へ戻ると再試行します。",
         "Some images could not be shown. Switch to Edit and back to Read to retry.",
         "部分图片无法显示。切换到编辑再返回阅读可重试。"},
    [UI_TEXT_IMAGES_EXPORT_EXTERNAL] =
        {"images/ "
         "外のローカル画像もZIPへ同梱しますか？参照の変更は書き出すコピーだけに適用します。",
         "Include local images outside images/ in the ZIP? Only exported copies will have their "
         "references updated.",
         "是否将 images/ 之外的本地图片也包含在 ZIP 中？仅修改导出副本中的引用。"},
    [UI_TEXT_KEYS_GROUP_BASIC] = {"よく使う操作", "Everyday actions", "常用操作"},
    [UI_TEXT_KEYS_DESC_MODE] = {"閲覧・編集を切り替える\n閲覧へ戻るときに保存します。",
                                "Switch between Read and Edit.\nReturning to Read saves the note.",
                                "切换阅读与编辑。\n返回阅读时保存笔记。"},
    [UI_TEXT_KEYS_DESC_MENU] = {"このノートの操作メニューを開く",
                                "Open the actions menu for this note", "打开此笔记的操作菜单"},
    [UI_TEXT_KEYS_DESC_FILTER] = {"すべてのノートを検索\n名前と本文で一覧を絞り込みます。",
                                  "Search all notes.\nFilter the list by name and body text.",
                                  "搜索全部笔记。\n按名称与正文筛选列表。"},
    [UI_TEXT_KEYS_DESC_PALETTE] = {"操作を名前で探す", "Find an action by name", "按名称查找操作"},
    [UI_TEXT_KEYS_DESC_FILE_SCOPE] = {"新規・保存・別名保存は、入力欄からも使えます。",
                                      "New, Save and Save As also work from input fields.",
                                      "新建、保存、另存为也可在输入栏中使用。"},
    [UI_TEXT_KEYS_GROUP_VIEW] = {"表示と区画の移動", "View and focus", "显示与焦点"},
    [UI_TEXT_KEYS_DESC_DRAWER] = {"一覧だけを表示\n窓を細くします。",
                                  "Show only the list.\nNarrows the window.",
                                  "仅显示列表。\n窗口变窄。"},
    [UI_TEXT_KEYS_KEY_F6] = {"F6", "F6", "F6"},
    [UI_TEXT_KEYS_DESC_F6] = {"次の区画へ移る", "Move to the next region", "移到下一个区域"},
    [UI_TEXT_KEYS_KEY_SHIFT_F6] = {"Shift+F6", "Shift+F6", "Shift+F6"},
    [UI_TEXT_KEYS_DESC_SHIFT_F6] = {"前の区画へ移る", "Move to the previous region",
                                    "移到上一个区域"},
    [UI_TEXT_KEYS_KEY_TAB] = {"Tab", "Tab", "Tab"},
    [UI_TEXT_KEYS_DESC_TAB] = {"区画内の次の操作へ移る", "Move to the next control in a region",
                               "移到区域内的下一个控件"},
    [UI_TEXT_KEYS_KEY_SHIFT_TAB] = {"Shift+Tab", "Shift+Tab", "Shift+Tab"},
    [UI_TEXT_KEYS_DESC_SHIFT_TAB] = {"区画内の前の操作へ移る",
                                     "Move to the previous control in a region",
                                     "移到区域内的上一个控件"},
    [UI_TEXT_KEYS_GROUP_NOTE] = {"ノート本文", "Note body", "笔记正文"},
    [UI_TEXT_KEYS_KEY_ESC] = {"Esc", "Esc", "Esc"},
    [UI_TEXT_KEYS_DESC_ESC] = {"保存して一覧へ戻る\n編集モードは維持します。",
                               "Save and return to the list.\nEdit mode stays active.",
                               "保存并返回列表。\n保持编辑视图。"},
    [UI_TEXT_KEYS_KEY_ZOOM_WHEEL] = {"Ctrl+ホイール", "Ctrl+Wheel", "Ctrl+滚轮"},
    [UI_TEXT_KEYS_DESC_ZOOM_WHEEL] = {"本文を拡大・縮小する", "Zoom the note body in or out",
                                      "放大或缩小正文"},
    [UI_TEXT_KEYS_KEY_ZOOM_IN] = {"Ctrl++", "Ctrl++", "Ctrl++"},
    [UI_TEXT_KEYS_DESC_ZOOM_IN] = {"本文を拡大する", "Zoom the note body in", "放大正文"},
    [UI_TEXT_KEYS_KEY_ZOOM_OUT] = {"Ctrl+-", "Ctrl+-", "Ctrl+-"},
    [UI_TEXT_KEYS_DESC_ZOOM_OUT] = {"本文を縮小する", "Zoom the note body out", "缩小正文"},
    [UI_TEXT_KEYS_KEY_ZOOM_RESET] = {"Ctrl+0", "Ctrl+0", "Ctrl+0"},
    [UI_TEXT_KEYS_DESC_ZOOM_RESET] = {"本文の倍率を100%に戻す", "Reset the note body to 100%",
                                      "将正文缩放重置为100%"},
    [UI_TEXT_KEYS_KEY_EDIT_LEFT] = {"Ctrl+h", "Ctrl+h", "Ctrl+h"},
    [UI_TEXT_KEYS_DESC_EDIT_LEFT] = {"編集中のカーソルを左へ動かす", "Move the editor caret left",
                                     "编辑时将光标向左移动"},
    [UI_TEXT_KEYS_KEY_EDIT_DOWN] = {"Ctrl+j", "Ctrl+j", "Ctrl+j"},
    [UI_TEXT_KEYS_DESC_EDIT_DOWN] = {"編集中のカーソルを下へ動かす", "Move the editor caret down",
                                     "编辑时将光标向下移动"},
    [UI_TEXT_KEYS_KEY_EDIT_UP] = {"Ctrl+k", "Ctrl+k", "Ctrl+k"},
    [UI_TEXT_KEYS_DESC_EDIT_UP] = {"編集中のカーソルを上へ動かす", "Move the editor caret up",
                                   "编辑时将光标向上移动"},
    [UI_TEXT_KEYS_KEY_EDIT_RIGHT] = {"Ctrl+l", "Ctrl+l", "Ctrl+l"},
    [UI_TEXT_KEYS_DESC_EDIT_RIGHT] = {"編集中のカーソルを右へ動かす", "Move the editor caret right",
                                      "编辑时将光标向右移动"},
    [UI_TEXT_KEYS_GROUP_INDEX] = {"ノート一覧", "Note list", "笔记列表"},
    [UI_TEXT_KEYS_KEY_INDEX_NEXT] = {"j", "j", "j"},
    [UI_TEXT_KEYS_DESC_INDEX_NEXT] = {"一覧の次の項目へ", "Next item in the list",
                                      "列表中的下一项"},
    [UI_TEXT_KEYS_KEY_INDEX_PREVIOUS] = {"k", "k", "k"},
    [UI_TEXT_KEYS_DESC_INDEX_PREVIOUS] = {"一覧の前の項目へ", "Previous item in the list",
                                          "列表中的上一项"},
    [UI_TEXT_KEYS_KEY_INDEX_FIRST] = {"gg", "gg", "gg"},
    [UI_TEXT_KEYS_DESC_INDEX_FIRST] = {"先頭へ（gを2回）", "First item (press g twice)",
                                       "首项（按两次g）"},
    [UI_TEXT_KEYS_KEY_INDEX_LAST] = {"G", "G", "G"},
    [UI_TEXT_KEYS_DESC_INDEX_LAST] = {"末尾へ（Shift+g）", "Last item (Shift+g)",
                                      "末项（Shift+g）"},
    [UI_TEXT_KEYS_KEY_INDEX_FOLD] = {"h", "h", "h"},
    [UI_TEXT_KEYS_DESC_INDEX_FOLD] = {"カテゴリを折り畳む", "Collapse the category", "折叠分类"},
    [UI_TEXT_KEYS_KEY_INDEX_UNFOLD] = {"l", "l", "l"},
    [UI_TEXT_KEYS_DESC_INDEX_UNFOLD] = {"カテゴリを展開する", "Expand the category", "展开分类"},
    [UI_TEXT_KEYS_DESC_BODY] = {"一覧から本文へ移る", "Move from the list to the note body",
                                "从列表移到正文"},
    [UI_TEXT_KEYS_KEY_SCROLL] = {"↑ / ↓", "↑ / ↓", "↑ / ↓"},
    [UI_TEXT_KEYS_DESC_SCROLL] = {"一覧をスクロールする", "Scroll the list", "滚动列表"},
    [UI_TEXT_KEYS_KEY_PAGES] = {"PgUp / PgDn", "PgUp / PgDn", "PgUp / PgDn"},
    [UI_TEXT_KEYS_DESC_INDEX_PAGES] = {"一覧をページ単位でスクロールする",
                                       "Scroll the list by a page", "按页滚动列表"},
    [UI_TEXT_KEYS_GROUP_SEARCH] = {"検索欄と検索結果", "Find and filter", "查找与筛选"},
    [UI_TEXT_KEYS_DESC_NEXT_MATCH] = {"次の一致へ\n検索の向きは変えません。",
                                      "Go to the next match.\nKeeps the search direction.",
                                      "转到下一处匹配。\n不改变搜索方向。"},
    [UI_TEXT_KEYS_DESC_PREVIOUS_MATCH] = {"前の一致へ\n検索の向きは変えません。",
                                          "Go to the previous match.\nKeeps the search direction.",
                                          "转到上一处匹配。\n不改变搜索方向。"},
    [UI_TEXT_KEYS_DESC_SEARCH_ENTER] =
        {"ノート内検索欄で、現在の向きの次の一致へ",
         "In the find field, move to the next match in the current direction",
         "在笔记内查找栏中，沿当前方向转到下一处匹配"},
    [UI_TEXT_KEYS_DESC_SEARCH_SHIFT_ENTER] =
        {"ノート内検索欄で、逆向きの一致へ",
         "In the find field, move to a match in the opposite direction",
         "在笔记内查找栏中，沿反方向转到匹配处"},
    [UI_TEXT_KEYS_DESC_SEARCH_ESCAPE] = {"ノート内検索を閉じる\n一致の選択は残ります。",
                                         "Close find in note.\nThe match stays selected.",
                                         "关闭笔记内查找。\n保留匹配项的选择。"},
    [UI_TEXT_KEYS_KEY_FILTER_RETURN] = {"Esc / Enter", "Esc / Enter", "Esc / Enter"},
    [UI_TEXT_KEYS_DESC_FILTER_RETURN] =
        {"全ノート検索欄から一覧へ戻る\n絞り込みは残ります。",
         "Return from the all-notes search field to the list.\nThe filter stays active.",
         "从全部笔记搜索栏返回列表。\n保留筛选。"},
    [UI_TEXT_KEYS_DESC_FILTER_CLEAR] =
        {"全ノート検索欄を空にすると絞り込みを解除します。絞り込み中は並び替えと折り畳み・展開がで"
         "きません。色の変更・保存・編集は使えます。",
         "Clear the all-notes search field to remove the filter. Reordering and folding are "
         "unavailable while filtering; color, save and edit remain available.",
         "清空全部笔记搜索栏即可取消筛选。筛选时不能排序或折叠、展开；仍可更改颜色、保存和编辑。"},
    [UI_TEXT_KEYS_GROUP_VIEW_KEYS] = {"一覧・閲覧中の文字キー", "Character keys in list or Read",
                                      "列表或阅读时的字符键"},
    [UI_TEXT_KEYS_KEY_COLON] = {":", ":", ":"},
    [UI_TEXT_KEYS_DESC_COLON] = {"コマンド入力を開く", "Open command input", "打开命令输入"},
    [UI_TEXT_KEYS_KEY_EDIT] = {"i", "i", "i"},
    [UI_TEXT_KEYS_DESC_EDIT] = {"編集を始める", "Start editing", "开始编辑"},
    [UI_TEXT_KEYS_KEY_FIND_FORWARD] = {"/", "/", "/"},
    [UI_TEXT_KEYS_DESC_FIND_FORWARD] = {"前方へ検索を始める", "Start a forward search",
                                        "开始向前搜索"},
    [UI_TEXT_KEYS_KEY_FIND_BACKWARD] = {"?", "?", "?"},
    [UI_TEXT_KEYS_DESC_FIND_BACKWARD] = {"後方へ検索を始める", "Start a backward search",
                                         "开始向后搜索"},
    [UI_TEXT_KEYS_KEY_REPEAT] = {"n", "n", "n"},
    [UI_TEXT_KEYS_DESC_REPEAT] = {"同じ向きで検索を繰り返す",
                                  "Repeat the search in the same direction", "沿相同方向重复搜索"},
    [UI_TEXT_KEYS_KEY_REVERSE] = {"N", "N", "N"},
    [UI_TEXT_KEYS_DESC_REVERSE] = {"逆向きで検索を繰り返す（Shift+n）",
                                   "Repeat the search in reverse (Shift+n)",
                                   "反方向重复搜索（Shift+n）"},
    [UI_TEXT_KEYS_GROUP_VIEW_MOVE] = {"閲覧の本文の移動", "Moving in the Read view",
                                      "阅读视图中的移动"},
    [UI_TEXT_KEYS_KEY_MOVE_HJKL] = {"h / j / k / l", "h / j / k / l", "h / j / k / l"},
    [UI_TEXT_KEYS_DESC_MOVE_HJKL] = {"左・下・上・右へ（前に数を打つと、その回数）",
                                     "Left, down, up, right (type a number first to repeat)",
                                     "向左、下、上、右移动（先输入数字可重复）"},
    [UI_TEXT_KEYS_KEY_MOVE_WORD] = {"w / b", "w / b", "w / b"},
    [UI_TEXT_KEYS_DESC_MOVE_WORD] = {"次の語・前の語へ", "Next word, previous word",
                                     "下一个词、上一个词"},
    [UI_TEXT_KEYS_KEY_MOVE_LINE] = {"0 / $", "0 / $", "0 / $"},
    [UI_TEXT_KEYS_DESC_MOVE_LINE] = {"行の頭・行の終わりへ", "Start of line, end of line",
                                     "行首、行尾"},
    [UI_TEXT_KEYS_KEY_MOVE_DOCUMENT] = {"gg / G", "gg / G", "gg / G"},
    [UI_TEXT_KEYS_DESC_MOVE_DOCUMENT] = {"ノートの先頭・末尾へ", "Top of note, end of note",
                                         "笔记开头、结尾"},
    [UI_TEXT_KEYS_KEY_MOVE_NUMBER] = {"12G / :12", "12G / :12", "12G / :12"},
    [UI_TEXT_KEYS_DESC_MOVE_NUMBER] = {"原文のその行へ（:$ は最後の行）",
                                       "To that line of the source (:$ is the last line)",
                                       "跳到原文的该行（:$ 为最后一行）"},
    [UI_TEXT_KEYS_KEY_MOVE_JUMP] = {"s", "s", "s"},
    [UI_TEXT_KEYS_DESC_MOVE_JUMP] =
        {"見えている所へ札で跳ぶ（行の札、次に語の札。Esc でやめる）",
         "Jump by labels to a visible place (line label, then word label; Esc cancels)",
         "用标签跳到可见位置（先选行，再选词；Esc 取消）"},
    [UI_TEXT_KEYS_KEY_MOVE_HALF] = {"d / u", "d / u", "d / u"},
    [UI_TEXT_KEYS_DESC_MOVE_HALF] = {"半画面ぶん下・上へ（Ctrl+d / Ctrl+u も同じ）",
                                     "Half a screen down, up (also Ctrl+d / Ctrl+u)",
                                     "向下、向上半屏（Ctrl+d / Ctrl+u 相同）"},
    [UI_TEXT_KEYS_KEY_MOVE_SCREEN] = {"H / M / L", "H / M / L", "H / M / L"},
    [UI_TEXT_KEYS_DESC_MOVE_SCREEN] = {"見えている上・中・下の行へ",
                                       "Top, middle, bottom visible line",
                                       "可见区域的顶部、中间、底部行"},
    [UI_TEXT_KEYS_KEY_MOVE_CENTER] = {"zt / zz / zb", "zt / zz / zb", "zt / zz / zb"},
    [UI_TEXT_KEYS_DESC_MOVE_CENTER] = {"いまの行を画面の上・中・下へ送る",
                                       "Scroll the current line to top, middle, bottom",
                                       "将当前行滚动到顶部、中间、底部"},
    [UI_TEXT_KEYS_GROUP_REPLACE] = {"置換欄", "Replace fields", "替换栏"},
    [UI_TEXT_KEYS_DESC_REPLACE_TAB] = {"パターン欄と置換欄を移る",
                                       "Move between pattern and replacement fields",
                                       "在模式栏与替换栏之间移动"},
    [UI_TEXT_KEYS_DESC_REPLACE_ONE] = {"1件置き換える", "Replace one match", "替换一处匹配"},
    [UI_TEXT_KEYS_KEY_REPLACE_ALL] = {"Ctrl+Enter", "Ctrl+Enter", "Ctrl+Enter"},
    [UI_TEXT_KEYS_DESC_REPLACE_ALL] = {"すべて置き換える", "Replace all matches", "替换全部匹配"},
    [UI_TEXT_KEYS_DESC_REPLACE_CLOSE] = {"置換欄を閉じる", "Close the replace fields",
                                         "关闭替换栏"},
    [UI_TEXT_KEYS_GROUP_HELP] = {"ヘルプ内の操作", "Inside Help", "帮助内的操作"},
    [UI_TEXT_KEYS_DESC_HELP_TAB] = {"「操作」と「キー」を切り替える",
                                    "Switch between Actions and Keys", "切换“操作”和“按键”"},
    [UI_TEXT_KEYS_DESC_HELP_PAGES] = {"「キー」の前・次のページへ", "Previous or next page in Keys",
                                      "在“按键”中翻到上一页或下一页"},
    [UI_TEXT_KEYS_DESC_HELP_SELECT] = {"「操作」の候補を選ぶ", "Select a candidate in Actions",
                                       "在“操作”中选择候选项"},
    [UI_TEXT_KEYS_DESC_HELP_RUN] = {"「操作」の選んだ候補を実行する",
                                    "Run the selected candidate in Actions",
                                    "执行“操作”中选中的候选项"},
    [UI_TEXT_KEYS_DESC_HELP_CLOSE] = {"ヘルプを閉じる", "Close Help", "关闭帮助"},
    [UI_TEXT_KEYS_GROUP_WIDTH] = {"一覧と本文の境界", "List and note boundary", "列表与正文的边界"},
    [UI_TEXT_KEYS_DESC_WIDTH_FOCUS] =
        {"「両方」で使えます。F6で一覧へ移り、Tabで境界へ移動します。ドラッグでも幅を変えられます。"
         "幅は今回の起動中だけ保持します。",
         "Available in Both view. Use F6 for the list, then Tab for the boundary. You can also "
         "drag it. Width lasts for this session.",
         "在“双栏”视图中可用。按F6移到列表，再按Tab移到边界，也可拖动调整。宽度仅在本次运行期间保留"
         "。"},
    [UI_TEXT_KEYS_KEY_WIDTH_ARROWS] = {"← / →", "← / →", "← / →"},
    [UI_TEXT_KEYS_DESC_WIDTH_ARROWS] = {"幅を少しずつ調整する", "Adjust the width in small steps",
                                        "小幅调整宽度"},
    [UI_TEXT_KEYS_DESC_WIDTH_PAGES] = {"幅を大きく調整する", "Adjust the width in larger steps",
                                       "大幅调整宽度"},
    [UI_TEXT_KEYS_KEY_WIDTH_LIMIT] = {"Home / End", "Home / End", "Home / End"},
    [UI_TEXT_KEYS_DESC_WIDTH_LIMIT] = {"最小・最大の幅へ", "Minimum or maximum width",
                                       "最小或最大宽度"},
    [UI_TEXT_KEYS_DESC_WIDTH_CANCEL] = {"ドラッグ中の幅変更を取り消す", "Cancel a width drag",
                                        "取消拖动调整宽度"},
    [UI_TEXT_KEYS_GROUP_EX] = {"コマンド入力（Ex）", "Command input (Ex)", "命令输入（Ex）"},
    [UI_TEXT_KEYS_KEY_NUMBER_ON] = {":set number", ":set number", ":set number"},
    [UI_TEXT_KEYS_DESC_NUMBER_ON] = {"編集本文の行番号を表示する",
                                     "Show line numbers in the editor", "显示编辑正文的行号"},
    [UI_TEXT_KEYS_KEY_NUMBER_OFF] = {":set nonumber", ":set nonumber", ":set nonumber"},
    [UI_TEXT_KEYS_DESC_NUMBER_OFF] = {"編集本文の行番号を隠す", "Hide line numbers in the editor",
                                      "隐藏编辑正文的行号"},
    [UI_TEXT_KEYS_KEY_NUMBER_TOGGLE] = {":set nu!", ":set nu!", ":set nu!"},
    [UI_TEXT_KEYS_DESC_NUMBER_TOGGLE] = {"編集本文の行番号を切り替える",
                                         "Toggle line numbers in the editor", "切换编辑正文的行号"},
    [UI_TEXT_KEYS_KEY_THEME_DRACULA] = {":set theme=dracula", ":set theme=dracula",
                                        ":set theme=dracula"},
    [UI_TEXT_KEYS_DESC_THEME_DRACULA] = {"テーマをDraculaにする", "Use the Dracula theme",
                                         "使用Dracula主题"},
    [UI_TEXT_KEYS_KEY_THEME_SYSTEM] = {":set theme=system", ":set theme=system",
                                       ":set theme=system"},
    [UI_TEXT_KEYS_DESC_THEME_SYSTEM] = {"テーマをOSに合わせる", "Follow the system theme",
                                        "跟随系统主题"},
    [UI_TEXT_KEYS_KEY_LANGUAGE_JA] = {":set language=ja", ":set language=ja", ":set language=ja"},
    [UI_TEXT_KEYS_DESC_LANGUAGE_JA] = {"表示を日本語にする", "Use Japanese for the interface",
                                       "界面使用日语"},
    [UI_TEXT_KEYS_KEY_LANGUAGE_EN] = {":set language=en", ":set language=en", ":set language=en"},
    [UI_TEXT_KEYS_DESC_LANGUAGE_EN] = {"表示を英語にする", "Use English for the interface",
                                       "界面使用英语"},
    [UI_TEXT_KEYS_KEY_LANGUAGE_ZH] = {":set language=zh-Hans", ":set language=zh-Hans",
                                      ":set language=zh-Hans"},
    [UI_TEXT_KEYS_DESC_LANGUAGE_ZH] = {"表示を簡体字中国語にする",
                                       "Use Simplified Chinese for the interface",
                                       "界面使用简体中文"},
    [UI_TEXT_KEYS_KEY_SUBSTITUTE] = {":%s/pattern/replacement/[g]", ":%s/pattern/replacement/[g]",
                                     ":%s/pattern/replacement/[g]"},
    [UI_TEXT_KEYS_DESC_SUBSTITUTE] =
        {"正規表現で置き換える\ngあり: すべて。gなし: 各行の最初の一致。",
         "Replace using a regular expression.\nWith g: all matches. Without g: first match per "
         "line.",
         "用正则表达式替换。\n有g：全部匹配。无g：每行第一处匹配。"},
    [UI_TEXT_KEYS_DESC_RENAME_CATEGORY] =
        {"カテゴリ名を変更する\n名前を続けて入力するか、名前入力面で指定します。",
         "Rename a category.\nAppend a name or enter it in the name dialog.",
         "重命名分类。\n在命令后输入名称，或在名称对话框中指定。"},
    [UI_TEXT_KEYS_DESC_TRASH] =
        {"ノートと履歴をごみ箱へ移す\n確認なしで実行します。",
         "Move the note and its history to the Recycle Bin.\nRuns without confirmation.",
         "将笔记和历史移到回收站。\n无需确认即执行。"},
    [UI_TEXT_KEYS_DESC_DELETE_CATEGORY] = {"空のカテゴリを削除する\n確認なしで実行します。",
                                           "Delete an empty category.\nRuns without confirmation.",
                                           "删除空分类。\n无需确认即执行。"},
    [UI_TEXT_KEYS_EX_ALIASES] = {":{name} / :{from}", ":{name} / :{from}", ":{name} / :{from}"},
    [UI_TEXT_KEYS_VALUE] = {"{name}", "{name}", "{name}"},
    [UI_TEXT_KEYS_NAME] = {"{name} — {from}: {to}", "{name} — {from}: {to}",
                           "{name} — {from}: {to}"},
    [UI_TEXT_KEYS_NOTE_NAME] = {"{name} — {to}", "{name} — {to}", "{name} — {to}"},

    [UI_TEXT_COMMAND_IMPORT] = {"このカテゴリへMarkdownを取り込む",
                                "Import Markdown into this category", "导入 Markdown 到此分类"},
    [UI_TEXT_COMMAND_EXPORT_NOTE] = {"このノートを書き出す", "Export this note", "导出此笔记"},
    [UI_TEXT_COMMAND_EXPORT_CATEGORY] = {"保存済みカテゴリをZIPに書き出す",
                                         "Export saved category as ZIP", "导出已保存的分类为 ZIP"},
    [UI_TEXT_COMMAND_EXPORT_ALL] = {"保存済み全ノートをZIPに書き出す",
                                    "Export all saved notes as ZIP", "导出全部已保存的笔记为 ZIP"},
    [UI_TEXT_IMPORT_TITLE] = {"「{name}」へ取り込み（同名はスキップ）",
                              "Import into {name} (skip existing names)",
                              "导入到“{name}”（跳过同名文件）"},
    [UI_TEXT_EXPORT_NOTE_TITLE] = {"Markdownを書き出す（編集中の内容を含む）",
                                   "Export Markdown (including unsaved edits)",
                                   "导出 Markdown（包含未保存的编辑）"},
    [UI_TEXT_EXPORT_ZIP_TITLE] = {"保存済みノートを書き出す（設定・履歴を除く）",
                                  "Export saved notes (without settings or history)",
                                  "导出已保存的笔记（不含设置和历史）"},
    [UI_TEXT_IMPORT_RESULT] = {"{n}件を追加、同名{k}件をスキップ、残り{offset}件。\n{from}",
                               "Added {n}, skipped {k} existing names, {offset} remaining.\n{from}",
                               "已添加 {n} 项，跳过同名 {k} 项，剩余 {offset} 项。\n{from}"},
    [UI_TEXT_EXPORT_DONE] = {"書き出しました。元のノートはそのままです。",
                             "Exported. The original notes are unchanged.",
                             "已导出，原笔记保持不变。"},
    [UI_TEXT_FAILURE_EXPORT_TOO_LARGE] =
        {"ZIPの上限は128MiB・65,534ファイル・画像参照4,096件です。画像1枚は16MiBまでです。",
         "ZIP limits: 128 MiB, 65,534 files, 4,096 image references; 16 MiB per image.",
         "ZIP 上限：128 MiB、65,534 个文件、4,096 个图片引用；每张图片最多 16 MiB。"},
    [UI_TEXT_FAILURE_EXPORT_EXISTS] = {"その名前のファイルがあります。別の名前を指定してください。",
                                       "A file with that name exists. Choose a different name.",
                                       "同名文件已存在，请使用其他名称。"},
    [UI_TEXT_FAILURE_EXPORT_FAILED] =
        {"書き出せませんでした。保存先の場所と書き込み権限を確認してください。",
         "Export failed. Check the destination and write permission.",
         "导出失败，请检查目标位置和写入权限。"},
    [UI_TEXT_FAILURE_TRANSFER_UNAVAILABLE] =
        {"ファイル選択画面を開けないか、選んだ場所を扱えませんでした。",
         "The file picker or the selected path is unavailable.",
         "无法打开文件选择窗口或处理所选路径。"},
    [UI_TEXT_FILTER_MARKDOWN] = {"Markdown (*.md)", "Markdown (*.md)", "Markdown (*.md)"},
    [UI_TEXT_FILTER_ZIP] = {"ZIP (*.zip)", "ZIP (*.zip)", "ZIP (*.zip)"},

    [UI_TEXT_FAILURE_WEB_LINK_REJECTED] = {"このリンクは開けません。",
                                           "This link cannot be opened.", "无法打开此链接。"},
    [UI_TEXT_FAILURE_REVEAL_UNAVAILABLE] = {"エクスプローラーで開けませんでした。",
                                            "Could not open File Explorer.",
                                            "无法在资源管理器中打开。"},
    [UI_TEXT_FAILURE_REVEAL_ABSENT] =
        {"ファイルが見つからないので、エクスプローラーで開けませんでした。",
         "The file was not found, so File Explorer was not opened.",
         "找不到文件，因此无法在资源管理器中打开。"},
    [UI_TEXT_FAILURE_WEB_LINK_UNAVAILABLE] = {"既定のブラウザーでリンクを開けませんでした。",
                                              "Could not open the link in the default browser.",
                                              "无法在默认浏览器中打开此链接。"},
    [UI_TEXT_ACCESSIBLE_COMMAND] = {"コマンド入力", "Command input", "命令输入"},
    [UI_TEXT_ACCESSIBLE_PALETTE] = {"コマンド一覧", "Command palette", "命令列表"},
    [UI_TEXT_ACCESSIBLE_PATTERN] = {"検索する正規表現", "Regex pattern", "搜索正则表达式"},
    [UI_TEXT_ACCESSIBLE_REPLACEMENT] = {"置換文字列", "Replacement text", "替换文本"},
    [UI_TEXT_ACCESSIBLE_CURRENT] = {"現在の設定", "Current setting", "当前设置"},
    [UI_TEXT_ACCESSIBLE_NO_RESULTS] = {"候補がありません。", "No results.", "没有候选项。"},
    [UI_TEXT_ACCESSIBLE_HEADER] = {"共通操作", "Main toolbar", "主工具栏"},
    [UI_TEXT_ACCESSIBLE_PANE_TOOLS] = {"本文の操作帯", "Note toolbar", "笔记工具栏"},
    [UI_TEXT_ACCESSIBLE_MODE] = {"ノートのモード", "Note mode", "笔记模式"},
    [UI_TEXT_ACCESSIBLE_BODY] = {"ノート本文", "Note body", "笔记正文"},
    [UI_TEXT_DRAWER_WIDTH] = {"一覧の幅", "List width", "列表宽度"},
    [UI_TEXT_DRAWER_WIDTH_HELP] =
        {"境界をドラッグして幅を調整。F6で一覧、Tabで境界へ。左右キーで微調整、PageUp/"
         "PageDownで大きく移動、Home/Endで最小/"
         "最大。ドラッグ中のEscで取消。幅は起動中だけ保持します。",
         "Drag the boundary to resize. Use F6 for the list and Tab for the boundary. Left/Right "
         "adjust the width; PageUp/PageDown take larger steps; Home/End reach the minimum/maximum. "
         "Esc cancels a drag. The width is kept for this session.",
         "拖动边界调整宽度。用F6进入列表，Tab移至边界。左右键微调，PageUp/PageDown大幅调整，Home/"
         "End设为最小/最大。拖动时按Esc取消。宽度仅在本次运行期间保留。"},
    [UI_TEXT_ACCESSIBLE_NAMED_BODY] = {"{name} — ノート本文", "{name} — Note body",
                                       "{name} — 笔记正文"},
    [UI_TEXT_EMPTY] = {"", "", ""},
    [UI_TEXT_FAILURE_DATA_UNREADABLE] = {"data/ を読めませんでした。", "Could not read data/.",
                                         "无法读取 data/。"},
    [UI_TEXT_FAILURE_LEDGER_MALFORMED] =
        {"data/ の台帳（categories.json / index.json）が版 1 の形ではありません。",
         "The ledgers in data/ (categories.json / index.json) are not in the version 1 format.",
         "data/ 的台账（categories.json / index.json）不是版本 1 的形式。"},
    [UI_TEXT_FAILURE_STORE_FAILED] =
        {"data/ の台帳（categories.json / "
         "index.json）に書き戻せませんでした。表示は変えていません。",
         "Could not write back to the ledgers in data/ (categories.json / index.json). "
         "The display is unchanged.",
         "无法写回 data/ 的台账（categories.json / index.json）。显示未改变。"},
    [UI_TEXT_FAILURE_NO_SUCH_CATEGORY] = {"索引に無いカテゴリが操作されました。",
                                          "A category that is not in the index was used.",
                                          "操作了不在索引中的分类。"},
    [UI_TEXT_FAILURE_NO_SUCH_NOTE] = {"索引に無いノートが操作されました。",
                                      "A note that is not in the index was used.",
                                      "操作了不在索引中的笔记。"},
    [UI_TEXT_FAILURE_NOTE_UNREADABLE] = {"ノートを読めませんでした。表示は変えていません。",
                                         "Could not read the note. The display is unchanged.",
                                         "无法读取笔记。显示未改变。"},
    [UI_TEXT_FAILURE_NOTHING_SELECTED] = {"ノートを選んでから編集してください。",
                                          "Select a note before editing.", "请先选择笔记再编辑。"},
    [UI_TEXT_FAILURE_NOT_EDITING] = {"編集モードではありません。", "Not in edit mode.",
                                     "当前不是编辑视图。"},
    [UI_TEXT_FAILURE_NOTE_TOO_LARGE] =
        {"本文が大きすぎて保存できません。上限は 16 MiB です。本文を減らしてから保存してください。",
         "This note is too large to save. The limit is 16 MiB. Shorten the note, then save again.",
         "笔记过大，无法保存。上限为 16 MiB。请缩短内容后再保存。"},
    [UI_TEXT_FAILURE_NOTE_UNEDITABLE] =
        {"この本文には編集で保てない文字（U+0007・U+2028・U+"
         "2029）があります。閲覧のままにしました。",
         "This note contains characters the editor cannot keep (U+0007, U+2028 or U+2029). It "
         "stays in view mode.",
         "正文包含编辑时无法保留的字符（U+0007、U+2028 或 U+2029），已保持为阅读视图。"},
    [UI_TEXT_FAILURE_NOTE_MALFORMED] =
        {"編集中の本文に壊れた文字、または扱えない文字があります。保存していません。",
         "The body being edited has invalid or unsupported characters. It was not saved.",
         "编辑中的正文含有无效或不支持的字符。未保存。"},
    [UI_TEXT_FAILURE_NOTE_STORE_FAILED] =
        {"ノートを書き戻せませんでした。編集中の本文はそのままです。"
         "別名で保存するか、編集を破棄して読み直せます。",
         "Could not write the note back. The body being edited is kept. "
         "Save it under another name, or discard the edits and reload.",
         "无法写回笔记。编辑中的正文保持不变。可另存为其他名称，或放弃编辑并重新载入。"},
    [UI_TEXT_FAILURE_HISTORY_FAILED] =
        {"履歴を書けなかったので保存していません。編集中の本文は残っています。"
         "編集を破棄して読み直せます。",
         "The history could not be written, so nothing was saved. The body being edited is kept. "
         "Discard the edits and reload.",
         "无法写入历史，因此未保存。编辑中的正文仍然保留。可放弃编辑并重新载入。"},
    [UI_TEXT_FAILURE_UNSAVED_CHANGES] =
        {"未保存の変更があります。保存するか、未保存変更を破棄して終了してください。",
         "There are unsaved changes. Save, or discard them and quit.",
         "有未保存的更改。请保存，或放弃未保存的更改后退出。"},
    [UI_TEXT_FAILURE_NAME_TAKEN] =
        {"同じ名前のノートがあります。別の名前を指定してください。既存ファイルは変更していません。",
         "A note with that name exists. Give another name. The existing file is unchanged.",
         "已存在同名笔记。请指定其他名称。现有文件未改变。"},
    [UI_TEXT_FAILURE_LEDGER_STALE] =
        {"mdは反映しましたが、台帳（index."
         "json）を書き戻せませんでした。保存を再試行するか、次回の起動で揃います。",
         "The md was written, but the ledger (index.json) was not. "
         "Retry the save, or the next start will align them.",
         "md 已写入，但无法写回台账（index.json）。请重试保存；否则将在下次启动时自动对齐。"},
    [UI_TEXT_FAILURE_LEDGER_UNSYNCED] =
        {"前回の台帳（index."
         "json）をまだ書き戻せていません。今回の操作は行っていないので、保存を再試行してください。",
         "The previous ledger (index.json) has not been written back yet. "
         "This action was not run; retry the save.",
         "上次的台账（index.json）尚未写回。本次操作未执行，请重试保存。"},
    [UI_TEXT_FAILURE_RENAME_PENDING] =
        {"名前の変更が途中で止まっています。「名前を変更」から再試行してください。",
         "A rename stopped halfway. Open Rename to retry.", "重命名中途停止。请打开“重命名”重试。"},
    [UI_TEXT_FAILURE_RENAME_UNLOCKED] =
        {"data/ に書けないため名前を変更できません。名前は変更していません。",
         "Cannot rename because data/ is not writable. The name was not changed.",
         "因无法写入 data/，不能重命名。名称未更改。"},
    [UI_TEXT_FAILURE_RENAME_UNSUPPORTED] =
        {"この data/ では名前を変更できません（ローカルの "
         "NTFS 以外、またはシンボリックリンク／junction）。",
         "Names cannot be changed in this data/ (not local NTFS, "
         "or a symbolic link / junction).",
         "在此 data/ 中无法更改名称（非本地 NTFS，或为符号链接／junction）。"},
    [UI_TEXT_FAILURE_RENAME_IDENTITY_FAILED] =
        {"元のファイルやカテゴリを確かめられないので名前を変更できません。名前は変更していません。",
         "Cannot verify the original file or category, so the name was not changed.",
         "无法确认原文件或分类，因此不能重命名。名称未更改。"},
    [UI_TEXT_FAILURE_RENAME_JOURNAL_FAILED] =
        {"名前変更の記録（data/.rename.json）を書けませんでした。名前は変更していません。",
         "Could not write the rename record (data/.rename.json). The name was not changed.",
         "无法写入重命名记录（data/.rename.json）。名称未更改。"},
    [UI_TEXT_FAILURE_RENAME_JOURNAL_BROKEN] =
        {"名前変更の記録（data/.rename.json）の版か形を読めません。記録は残しています。",
         "The rename record (data/.rename.json) has an unreadable version or format. "
         "The record was kept.",
         "无法读取重命名记录（data/.rename.json）的版本或形式。记录已保留。"},
    [UI_TEXT_FAILURE_RENAME_HALTED] =
        {"名前変更の記録と実ファイルが一致しません。data/.rename.json "
         "と data/<カテゴリ>/ を確認してください。",
         "The rename record and the actual files do not match. "
         "Check data/.rename.json and data/<category>/.",
         "重命名记录与实际文件不一致。请检查 data/.rename.json 与 data/<分类>/。"},
    [UI_TEXT_FAILURE_SEARCH_MALFORMED] = {"検索する語に壊れた文字があります。語は前のままです。",
                                          "The search term has broken characters. "
                                          "The term is unchanged.",
                                          "查找词中有损坏的字符。查找词保持不变。"},
    [UI_TEXT_FAILURE_FILTERED] =
        {"絞り込み中はこの操作ができません。絞り込みを解いてからやり直してください。",
         "This cannot run while filtering. Clear the filter and try again.",
         "筛选中无法执行此操作。请清除筛选后重试。"},
    [UI_TEXT_FAILURE_SETTINGS_UNREADABLE] =
        {"設定（data/settings.json）を読めません。既定値で始め、直すまで上書きしません。",
         "Cannot read data/settings.json. Using defaults without overwriting it.",
         "无法读取设置（data/settings.json）。以默认值启动，且不会覆盖。"},
    [UI_TEXT_FAILURE_APPEARANCE_UNAVAILABLE] =
        {"Windowsの外観を取得できません。前の配色（初回は通常配色）を保ちます。",
         "Windows appearance is unavailable. Keeping the previous colors (standard colors at "
         "startup).",
         "无法获取 Windows 外观。保留之前的配色（首次启动时使用标准配色）。"},
    [UI_TEXT_HIGH_CONTRAST_ACTIVE] = {"Windowsの高コントラストを適用中",
                                      "Windows high contrast is active",
                                      "正在使用 Windows 高对比度"},
    [UI_TEXT_FAILURE_SETTINGS_STORE_FAILED] =
        {"設定（data/settings.json）を書けませんでした。設定は変えていません。",
         "Could not write data/settings.json. The settings are unchanged.",
         "无法写入设置（data/settings.json）。设置未改变。"},
    [UI_TEXT_FAILURE_PANE_LOAD_FAILED] = {"本文読込失敗。同じモードで再試行。",
                                          "Load failed. Retry the current mode.",
                                          "正文加载失败。请重试当前模式。"},
    [UI_TEXT_FAILURE_PANE_RECOLOR_FAILED] =
        {"本文の配色を更新できませんでした。本文は保持しています。テーマの再選択で再試行できます。",
         "Could not update the body colors. Your text is kept. Select a theme again to retry.",
         "无法更新正文配色。正文已保留。重新选择主题即可重试。"},
    [UI_TEXT_FAILURE_PANE_UNAVAILABLE] = {"表示中の本文を取り出せませんでした。探していません。",
                                          "Could not read the displayed body. "
                                          "Nothing was searched.",
                                          "无法取出正在显示的正文。未进行查找。"},
    [UI_TEXT_FAILURE_REPLACE_NO_PATTERN] = {"置換するパターンを入れてください。",
                                            "Enter a pattern to replace.", "请输入要替换的模式。"},
    [UI_TEXT_FAILURE_REPLACE_BAD_PATTERN] = {"正規表現の書き方が違います。",
                                             "The regular expression is not valid.",
                                             "正则表达式的写法有误。"},
    [UI_TEXT_FAILURE_REPLACE_BAD_TEMPLATE] =
        {"置換後の文字列の書き方が違います。使えるのは & \\0〜\\9 \\r \\n \\\\ \\& \\/ です。",
         "The replacement text is not valid. Allowed: & \\0-\\9 \\r \\n \\\\ \\& \\/",
         "替换文本的写法有误。可用：& \\0～\\9 \\r \\n \\\\ \\& \\/"},
    [UI_TEXT_FAILURE_REPLACE_TIMED_OUT] =
        {"このパターンは時間がかかりすぎるので止めました。本文は変えていません。",
         "That pattern took too long, so it was stopped. The body is unchanged.",
         "该模式耗时过长，已停止。正文未改变。"},
    [UI_TEXT_FAILURE_REPLACE_TOO_COMPLEX] =
        {"このパターンは複雑すぎて当てられません。本文は変えていません。",
         "That pattern is too complex to apply. The body is unchanged.",
         "该模式过于复杂，无法应用。正文未改变。"},
    [UI_TEXT_FAILURE_REPLACE_TOO_MANY] = {"一致が多すぎます。パターンを狭めてください。",
                                          "Too many matches. Narrow the pattern.",
                                          "匹配过多。请缩小模式范围。"},
    [UI_TEXT_FAILURE_REPLACE_TOO_LARGE] = {"置き換えた本文が大きすぎます。本文は変えていません。",
                                           "The replaced body is too large. "
                                           "The body is unchanged.",
                                           "替换后的正文过大。正文未改变。"},
    [UI_TEXT_FAILURE_REPLACE_STALE] = {"下見が古くなりました。もう一度入力してください。",
                                       "The preview is out of date. Type again.",
                                       "预览已过期。请重新输入。"},
    [UI_TEXT_FAILURE_REPLACE_BAD_SPAN] = {"選択範囲が正しくありません。本文は変えていません。",
                                          "The selection range is not valid. "
                                          "The body is unchanged.",
                                          "选择范围不正确。正文未改变。"},
    [UI_TEXT_FAILURE_OUT_OF_MEMORY] = {"記憶域が足りません。", "Out of memory.", "内存不足。"},
    [UI_TEXT_COMMAND_EDIT_TAGS] = {"タグを編集", "Edit tags", "编辑标签"},
    [UI_TEXT_COMMAND_FILTER_TAGS] = {"タグで絞り込み", "Filter by tags", "按标签筛选"},
    [UI_TEXT_TAG_EDIT_TITLE] = {"このノートのタグ", "Tags for this note", "此笔记的标签"},
    [UI_TEXT_TAG_FILTER_TITLE] = {"タグで絞り込み", "Filter by tags", "按标签筛选"},
    /* 2つのタグの面の題の後ろに、何を触っているかを書く（#1316）。編集の面はノートの名前。 */
    [UI_TEXT_TAG_FILTER_TARGET] = {"ノートの一覧", "Note list", "笔记列表"},
    [UI_TEXT_TAG_SURFACE_HEADING] = {"{from} — {to}", "{from} — {to}", "{from} — {to}"},
    [UI_TEXT_TAG_SURFACE_TARGET] = {" — {name}", " — {name}", " — {name}"},
    [UI_TEXT_TAG_ROW_COUNT] = {"{n}", "{n}", "{n}"},
    [UI_TEXT_TAG_ROW_ATTACHED] = {"付いている", "Attached", "已添加"},
    [UI_TEXT_TAG_ROW_DETACHED] = {"付いていない", "Not attached", "未添加"},
    [UI_TEXT_TAG_ROW_FILTERING] = {"絞り込み中", "Filtering", "正在筛选"},
    [UI_TEXT_TAG_ROW_NOT_FILTERING] = {"絞り込んでいない", "Not filtering", "未筛选"},
    [UI_TEXT_TAG_EDIT_INPUT] = {"タグを探す・新しい名前を入力", "Find a tag or enter a new name",
                                "查找标签或输入新名称"},
    [UI_TEXT_TAG_FILTER_INPUT] = {"タグを探す", "Find a tag", "查找标签"},
    [UI_TEXT_TAG_ATTACH_NEW] = {"＋「{name}」を新しいタグとして付ける",
                                "+ Attach \"{name}\" as a new tag", "＋ 将“{name}”作为新标签添加"},
    [UI_TEXT_TAG_ATTACHED] = {"付けました: {name}", "Attached: {name}", "已添加: {name}"},
    [UI_TEXT_TAG_DETACHED] = {"外しました: {name}", "Removed: {name}", "已移除: {name}"},
    /* 狭い面でも1行に収める（#1341）。英語は最小の窓でも折れない Reset（#1348）。 */
    [UI_TEXT_TAG_CLEAR] = {"条件を解除", "Reset", "清除筛选"},
    [UI_TEXT_TAG_ALL] = {"すべて含む", "All selected", "包含全部"},
    [UI_TEXT_TAG_ANY] = {"いずれか含む", "Any selected", "包含任一"},
    /* 釦の説明（tooltip と HelpText・#1345）。解除は tag_clear_filters の外すもの全部。 */
    [UI_TEXT_TAG_CLEAR_HINT] = {"タグ・検索語・お気に入りの条件をまとめて外します",
                                "Removes the tag, search and favorites conditions together",
                                "一并清除标签、搜索词和收藏条件"},
    [UI_TEXT_TAG_ALL_HINT] = {"選んだタグをすべて持つノートだけを出します",
                              "Shows only notes that have every selected tag",
                              "仅显示包含全部所选标签的笔记"},
    [UI_TEXT_TAG_ANY_HINT] = {"選んだタグのどれかを持つノートを出します",
                              "Shows notes that have any of the selected tags",
                              "显示包含任一所选标签的笔记"},
    [UI_TEXT_TAG_SELECTED] = {"選択中 {n} 個", "{n} selected", "已选择 {n} 个"},
    /* 絞り込みの面だけに出す（#1281）。{k} は、いま一覧に見えているノートの数。 */
    [UI_TEXT_TAG_FILTER_MATCHING] = {"選択中 {n} 個 ・ 該当 {k} 件", "{n} selected · {k} matching",
                                     "已选择 {n} 个 ・ 符合 {k} 篇"},
    [UI_TEXT_TAG_FILTER_COUNTING] = {"選択中 {n} 個 ・ 数えています…", "{n} selected · counting…",
                                     "已选择 {n} 个 ・ 正在统计…"},
    [UI_TEXT_TAG_USAGE] = {"{name} — 保存済み {n} 件", "{name} — saved notes: {n}",
                           "{name} — {n} 篇已保存笔记"},
    [UI_TEXT_TAG_PREPARING] = {"保存済みノートのタグを準備中…", "Preparing tags from saved notes…",
                               "正在准备已保存笔记的标签…"},
    /* 英語は数で形が変わらない言い方（#1348。前は「1 notes」になった）。 */
    [UI_TEXT_TAG_UNAVAILABLE] = {"{n} 件のタグを取得できません。使用数は不完全です。",
                                 "Notes with unreadable tags: {n}. Counts are incomplete.",
                                 "无法获取 {n} 篇笔记的标签，使用数不完整。"},
    [UI_TEXT_TAG_EMPTY] = {"保存済みのタグはまだありません。", "No saved tags yet.",
                           "尚无已保存的标签。"},
    [UI_TEXT_TAG_NO_MATCH] = {"一致するタグがありません。", "No matching tags.",
                              "没有匹配的标签。"},
    [UI_TEXT_TAG_EDIT_HINT] = {"名前を打って Enter で付ける。札を押すと外れる。",
                               "Type a name and press Enter to attach. Press a label to remove it.",
                               "输入名称后按 Enter 添加。点按标签可移除。"},
    [UI_TEXT_TAG_FILTER_HINT] =
        {"選択するとすぐ絞り込みます。検索・お気に入りも使えます。",
         "Selections filter immediately, together with search and favorites.",
         "选择后立即筛选，可与搜索和收藏一起使用。"},
    [UI_TEXT_TAG_STRIP_EMPTY] = {"タグを追加…", "Add tags…", "添加标签…"},
    [UI_TEXT_TAG_STRIP_COUNT] = {"タグ {n} 個を編集…", "Edit {n} tags…", "编辑 {n} 个标签…"},
    [UI_TEXT_TAG_FILTER_EMPTY] = {"タグで絞り込み…", "Filter by tags…", "按标签筛选…"},
    [UI_TEXT_TAG_FILTER_COUNT] = {"タグ {n} 個 · {name}", "{n} tags · {name}",
                                  "{n} 个标签 · {name}"},
    [UI_TEXT_TAG_STRIP_UNAVAILABLE] = {"タグを取得できません", "Tags unavailable", "无法获取标签"},
    /* ノートのタグの行の右の釦の字（#1263）。読み上げの名前は TAG_STRIP_EMPTY / COUNT のまま。 */
    [UI_TEXT_TAG_STRIP_ADD] = {"＋ タグ", "+ Tag", "＋ 标签"},
    [UI_TEXT_FAILURE_TAG_INVALID] = {"タグ名が空か、使えない文字を含んでいます。",
                                     "The tag name is empty or contains unsupported characters.",
                                     "标签名为空或含有不支持的字符。"},
    [UI_TEXT_FAILURE_TAG_LIMIT] = {"タグの長さ・個数、またはメタデータの上限を超えます。",
                                   "The tag length, count, or metadata limit would be exceeded.",
                                   "将超出标签长度、数量或元数据的限制。"},
    [UI_TEXT_FAILURE_TAGS_UNAVAILABLE] =
        {"このメタデータのタグは編集できません。原文を確認してください。",
         "Tags in this metadata cannot be edited. Check the source text.",
         "无法编辑此元数据的标签。请检查原文。"},
    [UI_TEXT_FAILURE_NOTE_SOURCE_CHANGED] =
        {"外部で変更されたため、保存していません。別名で保存するか、編集を破棄して読み直せます。",
         "Changed outside, so not saved. Save under another name, or discard edits and reload.",
         "已在外部被更改，未保存。可另存为其他名称，或放弃编辑并重新载入。"},
    [UI_TEXT_FAILURE_TAGS_STALE] = {"本文か保存先が変わりました。タグの編集を開き直してください。",
                                    "The text or destination changed. Reopen tag editing.",
                                    "正文或保存位置已改变。请重新打开标签编辑。"},
    [UI_TEXT_FAILURE_NAME_REQUIRED] =
        {"無題のノートに名前をつけて保存してください。本文は残っています。",
         "Give the untitled note a name and save it. The body is kept.",
         "请为无标题笔记命名后保存。正文仍然保留。"},
    [UI_TEXT_FAILURE_INVALID_NAME] =
        {"使えない名前です。予約名・末尾の空白やピリオド・区切りを避け"
         "、.mdを含め255バイト以内で指定してください。",
         "That name cannot be used. Avoid reserved names, trailing spaces or periods, "
         "and separators; max 255 bytes with .md.",
         "该名称不可用。请避开保留名、末尾的空格或句点以及分隔符，并将名称控制在包含 .md 的 255 "
         "字节以内。"},
    [UI_TEXT_FAILURE_ALREADY_NAMED] =
        {"このノートには名前があります。別名保存（:"
         "saveas）または名前変更（:rename）を使ってください。",
         "This note already has a name. "
         "Use Save as (:saveas) or Rename (:rename).",
         "此笔记已有名称。请使用另存为（:saveas）或重命名（:rename）。"},
    [UI_TEXT_FAILURE_FONT_BUNDLE_UNAVAILABLE] =
        {"同梱の書体を読めなかったので、OS の書体で表示します。",
         "The bundled fonts could not be loaded, so the OS fonts are used.",
         "无法载入随附的字体，因此使用系统字体显示。"},
    [UI_TEXT_FAILURE_HISTORY_EMPTY] = {"履歴はありません。", "No history.", "没有历史记录。"},
    [UI_TEXT_FAILURE_HISTORY_UNREADABLE] = {"その版は読めません。", "That version cannot be read.",
                                            "无法读取该版本。"},
    [UI_TEXT_FAILURE_BOOKMARKS_UNREADABLE] =
        {"ブックマークのファイルを読めません。直すまで、ブックマークは変えられません。",
         "The bookmarks file cannot be read. Bookmarks cannot be changed until it is fixed.",
         "无法读取书签文件。修复之前无法更改书签。"},
    [UI_TEXT_FAILURE_BOOKMARKS_FULL] = {"ブックマークは 256 件までです。",
                                        "Bookmarks are limited to 256.", "书签最多 256 个。"},
    [UI_TEXT_FAILURE_CATEGORY_NAME_INVALID] =
        {"使えないカテゴリ名です。先頭のピリオド・予約名・末尾の空白やピリオド・区切りを避け、"
         "255バイト以内で指定してください。",
         "Invalid category name. Avoid leading periods, reserved names, trailing "
         "spaces or periods, and separators; max 255 bytes.",
         "该分类名不可用。请避开开头的句点、保留名、末尾的空格或句点以及分隔符，并将名称控制在 "
         "255 字节以内。"},
    [UI_TEXT_FAILURE_CATEGORY_NAME_TAKEN] =
        {"同じ名前のカテゴリがあります。別の名前を指定してください。何も変えていません。",
         "A category with that name exists. Give another name. Nothing was changed.",
         "已存在同名分类。请指定其他名称。未做任何改变。"},
    [UI_TEXT_FAILURE_CATEGORY_NOT_CREATED] =
        {"カテゴリのフォルダを作れませんでした。何も変えていません。"
         "data/ に書き込めるか確かめてください。",
         "Could not create the category folder. Nothing was changed. Check that data/ is "
         "writable.",
         "无法创建分类文件夹。未做任何改变。请确认 data/ 可以写入。"},
    [UI_TEXT_FAILURE_CATEGORY_LEDGER_STALE] =
        {"カテゴリは反映しましたが、台帳（categories.json）を書き戻せませんでした。"
         "表示はフォルダに従い、次に台帳を書くときに揃います。",
         "Category applied, but categories.json could not be written back. "
         "The index follows the folders until the next write.",
         "分类已应用，但无法写回台账（categories.json）。"
         "显示以文件夹为准，下次写入台账时将自动对齐。"},
    [UI_TEXT_FAILURE_TRASH_UNAVAILABLE] =
        {"この場所ではごみ箱を使えないため、ノートを移していません。",
         "The Recycle Bin is unavailable here. The note was not moved.",
         "此位置无法使用回收站。笔记未移动。"},
    [UI_TEXT_FAILURE_TRASH_BUSY] = {"ほかのプログラムが使用中のため、ノートを移していません。",
                                    "Another program is using it. The note was not moved.",
                                    "其他程序正在使用它。笔记未移动。"},
    [UI_TEXT_FAILURE_TRASH_FAILED] =
        {"ごみ箱への移動を確認できませんでした。ファイルとごみ箱を確認してください。"
         "履歴だけ移っている場合があります。",
         "Could not confirm the move to the Recycle Bin. Check the files and Recycle Bin; "
         "history may have moved first.",
         "无法确认是否已移入回收站。请检查文件和回收站，历史记录可能已先行移动。"},
    [UI_TEXT_FAILURE_CATEGORY_NOT_EMPTY] =
        {"ノートが残っているカテゴリや、無題のノートの保存先は削除できません。",
         "Cannot remove a category with notes or the destination of an untitled note.",
         "无法删除仍有笔记的分类或无标题笔记的保存位置。"},
    [UI_TEXT_FAILURE_CATEGORY_HAS_FILES] =
        {"フォルダにほかのファイルが残っているので削除していません。フォルダを確認してください。",
         "The folder has other files and was not removed. Check the folder.",
         "文件夹中仍有其他文件，因此未删除。请检查文件夹。"},
    [UI_TEXT_FAILURE_CATEGORY_HISTORY_NOT_RECYCLED] =
        {"履歴のごみ箱への移動を確認できないため、カテゴリのフォルダを削除していません。"
         "履歴とごみ箱を確認してください。",
         "Could not confirm history recycling, so the category folder was not removed. "
         "Check the history and Recycle Bin.",
         "无法确认历史记录是否已移入回收站，因此未删除分类文件夹。请检查历史记录和回收站。"},
    [UI_TEXT_FAILURE_CATEGORY_REMOVE_FAILED] =
        {"カテゴリのフォルダの削除を確認できませんでした。フォルダとごみ箱を確認してください。"
         "履歴や索引だけ処理済みの場合があります。",
         "Category folder removal is unconfirmed. Check the folder and Recycle Bin; "
         "history or the index may already be processed.",
         "无法确认分类文件夹是否已删除。请检查文件夹和回收站，历史记录或索引可能已处理。"},
    [UI_TEXT_COMMAND_SAVE] = {"保存", "Save", "保存"},
    [UI_TEXT_COMMAND_QUIT] = {"保存済みなら終了", "Quit if saved", "已保存则退出"},
    [UI_TEXT_COMMAND_SAVE_QUIT] = {"保存して終了", "Save and quit", "保存并退出"},
    [UI_TEXT_COMMAND_FORCE_QUIT] = {"未保存変更を破棄して終了", "Discard changes and quit",
                                    "放弃未保存的更改并退出"},
    [UI_TEXT_COMMAND_HELP] = {"ヘルプ", "Help", "帮助"},
    [UI_TEXT_COMMAND_EDIT] = {"編集", "Edit", "编辑"},
    [UI_TEXT_COMMAND_VIEW] = {"保存して閲覧", "Save and view", "保存并阅读"},
    [UI_TEXT_COMMAND_NEW] = {"新しいノート", "New note", "新建笔记"},
    [UI_TEXT_COMMAND_SAVE_AS] = {"別名で保存", "Save as", "另存为"},
    [UI_TEXT_COMMAND_RENAME] = {"名前を変更", "Rename", "重命名"},
    [UI_TEXT_COMMAND_RENAME_CATEGORY] = {"カテゴリ名を変更", "Rename category", "重命名分类"},
    [UI_TEXT_MENU_RENAME_CATEGORY] = {"カテゴリ名を変更…", "Rename category…", "重命名分类…"},
    [UI_TEXT_COMMAND_FIND] = {"このノート内を検索", "Find in this note", "在本笔记中查找"},
    [UI_TEXT_COMMAND_SET] = {"設定を変える（:set number）", "Change a setting (:set number)",
                             "更改设置（:set number）"},
    [UI_TEXT_COMMAND_TOGGLE_FAVORITE] = {"お気に入りの星を付け外しする", "Toggle favorite",
                                         "切换收藏"},
    [UI_TEXT_COMMAND_TOGGLE_FAVORITES_ONLY] = {"お気に入りだけの表示を切り替える",
                                               "Toggle favorites only", "切换仅显示收藏"},
    [UI_TEXT_COMMAND_TOGGLE_FAVORITES_FIRST] = {"お気に入りの優先表示を切り替える",
                                                "Toggle favorites first", "切换收藏优先"},
    [UI_TEXT_FAILURE_MOVE_ROLLBACK_PENDING] =
        {"ノートを移動できず、移動先の台帳も戻せませんでした。次の操作で台帳の同期を再試行します。",
         "The note was not moved, and the destination index was not restored. The next action "
         "will retry the index sync.",
         "笔记未移动，目标索引也未能还原。下次操作将重试同步索引。"},
    [UI_TEXT_SETTINGS_FAVORITES_FIRST] = {"お気に入りを先に表示", "Show favorites first",
                                          "优先显示收藏"},
    [UI_TEXT_TITLE_FAVORITES] = {"お気に入り", "Favorites", "收藏"},
    /* 左の欄の絞り込みの札（#1199・ADR0122）。群の名前、解除の字、解除の名前と説明。 */
    [UI_TEXT_FILTER_GROUP] = {"絞り込み", "Filters", "筛选"},
    [UI_TEXT_FILTER_CLEAR] = {"× 解除", "× Clear", "× 清除"},
    [UI_TEXT_FILTER_CLEAR_NAME] = {"絞り込みを解除", "Clear filters", "清除筛选"},
    /* タグの面を開く札の字。右の ▾ は絵で描く。名前と説明は別（タグで絞り込み）。 */
    [UI_TEXT_FILTER_TAGS] = {"# タグ", "# Tags", "# 标签"},
    /* タグごとの札（#1247）。札の字（右の × は絵）、札の名前と説明、畳んだ分の札の字と名前。 */
    [UI_TEXT_FILTER_TAG_LABEL] = {"# {name}", "# {name}", "# {name}"},
    [UI_TEXT_FILTER_TAG_REMOVE] = {"タグ {name} を外す", "Remove tag {name}", "移除标签 {name}"},
    [UI_TEXT_FILTER_MORE] = {"+{n}", "+{n}", "+{n}"},
    [UI_TEXT_FILTER_MORE_NAME] = {"ほか {n} 個のタグ", "{n} more tags", "另外 {n} 个标签"},
    /* タグが 2 つ以上のときの 2 択（#1249）。群の名前と、行に描く短い字。読み上げの名前と説明は、
     * タグの面と同じ UI_TEXT_TAG_ALL / UI_TEXT_TAG_ANY。 */
    [UI_TEXT_FILTER_MATCH_GROUP] = {"タグの条件", "Tag match", "标签条件"},
    [UI_TEXT_FILTER_MATCH_ALL] = {"すべて含む", "All", "全部"},
    [UI_TEXT_FILTER_MATCH_ANY] = {"いずれか", "Any", "任一"},
    /* 検索の範囲の 2 択（#1292・ADR0122 の決定 6）。見出し（群の名前）、行に描く字（読み上げの
     * 名前も同じ）、説明。条件と検索語の両方があるあいだだけ出る。 */
    [UI_TEXT_SEARCH_SCOPE_GROUP] = {"探す範囲", "Search in", "搜索范围"},
    /* 行に描く見出しは短い字（日本語の既定の幅 240 でも 2 択と 1 行に入る）。 */
    [UI_TEXT_SEARCH_SCOPE_LABEL] = {"範囲", "Search in", "范围"},
    [UI_TEXT_SEARCH_SCOPE_ALL] = {"すべてのノート", "All notes", "全部笔记"},
    [UI_TEXT_SEARCH_SCOPE_FILTERED] = {"絞り込みの中", "Filtered notes", "筛选结果中"},
    [UI_TEXT_SEARCH_SCOPE_ALL_HELP] =
        {"お気に入りとタグの条件を掛けずに、すべてのノートから探します",
         "Searches all notes, ignoring the favorites and tag filters",
         "不套用收藏和标签条件，在全部笔记中搜索"},
    [UI_TEXT_SEARCH_SCOPE_FILTERED_HELP] =
        {"お気に入りとタグの条件に合うノートの中から探します",
         "Searches only the notes that match the favorites and tag filters",
         "只在符合收藏和标签条件的笔记中搜索"},
    [UI_TEXT_EMPTY_FAVORITES] = {"お気に入りはありません。\nノートの星で追加できます。",
                                 "No favorites yet.\nAdd one with the star beside a note.",
                                 "还没有收藏。\n点击笔记旁的星标即可添加。"},
    [UI_TEXT_EMPTY_FAVORITES_FILTER] =
        {"一致するお気に入りはありません。\n検索語を変えるか、絞り込みを解除します。",
         "No matching favorites.\nChange the search or clear the filters.",
         "没有匹配的收藏。\n更改搜索词或清除筛选。"},
    [UI_TEXT_NOTE_FAVORITE_ON] = {"お気に入り", "Favorite", "已收藏"},
    [UI_TEXT_NOTE_FAVORITE_OFF] = {"お気に入りではありません", "Not a favorite", "未收藏"},
    [UI_TEXT_COMMAND_TOGGLE_MINIMAP] = {"ミニマップの表示を切り替える", "Toggle minimap",
                                        "切换缩略图"},
    [UI_TEXT_KEY_MINIMAP] = {"Ctrl+Shift+M", "Ctrl+Shift+M", "Ctrl+Shift+M"},
    [UI_TEXT_COMMAND_TOGGLE_OUTLINE] = {"見出しの欄の表示を切り替える", "Toggle headings",
                                        "切换标题栏"},
    [UI_TEXT_KEY_OUTLINE] = {"Ctrl+Shift+O", "Ctrl+Shift+O", "Ctrl+Shift+O"},
    /* #1264: ノートの上部を畳む。HIDE / SHOW は畳む釦・戻す釦の名前。 */
    [UI_TEXT_COMMAND_REVEAL_NOTE] = {"エクスプローラーで表示", "Show in Explorer",
                                     "在资源管理器中显示"},
    [UI_TEXT_COMMAND_REVEAL_CATEGORY] = {"エクスプローラーで開く", "Open in Explorer",
                                         "在资源管理器中打开"},
    [UI_TEXT_COMMAND_TOGGLE_NOTE_HEADER] = {"ノートの上部の表示を切り替える", "Toggle note header",
                                            "切换笔记顶部"},
    [UI_TEXT_KEY_NOTE_HEADER] = {"Ctrl+Shift+H", "Ctrl+Shift+H", "Ctrl+Shift+H"},
    [UI_TEXT_COMMAND_TOGGLE_BOOKMARK] = {"いまの行のブックマークを付け外しする",
                                         "Toggle the bookmark on this line", "切换当前行的书签"},
    [UI_TEXT_KEY_BOOKMARK] = {"Ctrl+Shift+B", "Ctrl+Shift+B", "Ctrl+Shift+B"},
    [UI_TEXT_BOOKMARK_ADDED] = {"{n} 行目にブックマークを付けました。", "Bookmarked line {n}.",
                                "已为第 {n} 行添加书签。"},
    [UI_TEXT_COMMAND_BOOKMARKS] = {"ブックマークの一覧を開く", "Open the bookmarks",
                                   "打开书签列表"},
    [UI_TEXT_KEY_BOOKMARKS] = {"Ctrl+B", "Ctrl+B", "Ctrl+B"},
    [UI_TEXT_COMMAND_GO_BACK] = {"前に見ていた所へ戻る", "Go back", "后退"},
    [UI_TEXT_KEY_GO_BACK] = {"Alt+←", "Alt+←", "Alt+←"},
    [UI_TEXT_COMMAND_GO_FORWARD] = {"戻る前の所へ進む", "Go forward", "前进"},
    [UI_TEXT_KEY_GO_FORWARD] = {"Alt+→", "Alt+→", "Alt+→"},
    [UI_TEXT_COMMAND_TOGGLE_FULLSCREEN] = {"全画面を切り替える", "Toggle full screen", "切换全屏"},
    [UI_TEXT_KEY_FULLSCREEN] = {"F11", "F11", "F11"},
    [UI_TEXT_KEY_FULLSCREEN_ALT] = {"Alt+Enter", "Alt+Enter", "Alt+Enter"},
    [UI_TEXT_TOOLTIP_LEAVE_FULLSCREEN] = {"全画面を終える", "Exit full screen", "退出全屏"},
    [UI_TEXT_COMMAND_TOGGLE_TASK] = {"タスクを完了にする／進行中に戻す",
                                     "Mark the task done or in progress",
                                     "将任务设为完成或改回进行中"},
    [UI_TEXT_COMMAND_HOLD_TASK] = {"タスクを保留にする", "Put the task on hold", "将任务设为暂缓"},
    [UI_TEXT_COMMAND_TOGGLE_TASK_LIST] = {"このノートをタスクの一覧にする／やめる",
                                          "Make this note a task list, or stop",
                                          "将此笔记设为任务列表或取消"},
    [UI_TEXT_KEY_TOGGLE_TASK] = {"Ctrl+Enter", "Ctrl+Enter", "Ctrl+Enter"},
    [UI_TEXT_MENU_TASK_IN_PROGRESS] = {"進行中にする", "In progress", "设为进行中"},
    [UI_TEXT_MENU_TASK_ON_HOLD] = {"保留にする", "On hold", "设为暂缓"},
    [UI_TEXT_MENU_TASK_DONE] = {"完了にする", "Done", "设为完成"},
    [UI_TEXT_TASK_NOW_IN_PROGRESS] = {"{n} 行目のタスクを進行中に戻しました。",
                                      "The task on line {n} is back in progress.",
                                      "第 {n} 行的任务已恢复为进行中。"},
    [UI_TEXT_TASK_NOW_ON_HOLD] = {"{n} 行目のタスクを保留にしました。",
                                  "The task on line {n} is on hold.", "第 {n} 行的任务已暂缓。"},
    [UI_TEXT_TASK_NOW_DONE] = {"{n} 行目のタスクを完了にしました。",
                               "The task on line {n} is done.", "第 {n} 行的任务已完成。"},
    [UI_TEXT_TASK_LIST_ON] = {"このノートをタスクの一覧にしました。",
                              "This note is now a task list.", "此笔记已设为任务列表。"},
    [UI_TEXT_TASK_LIST_OFF] = {"このノートをふつうのノートに戻しました。",
                               "This note is an ordinary note again.", "此笔记已改回普通笔记。"},
    [UI_TEXT_ARCHIVE_NAME_WORD] = {"アーカイブ", "Archive", "归档"},
    [UI_TEXT_FAILURE_NO_ARCHIVE] = {"このノートのアーカイブはありません。",
                                    "This note has no archive.", "此笔记没有归档。"},
    [UI_TEXT_FAILURE_TIDY_NONE] = {"片付けられる完了のタスクはありません。",
                                   "There are no done tasks to put away.",
                                   "没有可以整理的已完成任务。"},
    [UI_TEXT_FAILURE_TIDY_CHANGED] =
        {"このノートかアーカイブの内容が変わったので、片付けていません。もう一度確認してください。",
         "This note or its archive has changed, so nothing was moved. Please check again.",
         "此笔记或其归档的内容已更改，因此未整理。请重新确认。"},
    [UI_TEXT_FAILURE_TIDY_UNFIT] =
        {"片付けるとほかの行の表示が変わってしまう書き方なので、片付けていません。このノートとアー"
         "カイブの原文を確認してください。",
         "Nothing was moved, because other lines would then be shown differently. Check the source "
         "text of this note and its archive.",
         "整理后其他行的显示会改变，因此未整理。请检查此笔记及其归档的原文。"},
    [UI_TEXT_FAILURE_TIDY_LEFT_BOTH] =
        {"片付けが途中で止まりました。移すタスクは、このノートかアーカイブ、または両方にあります。"
         "失われた行はありません。両方のノートを確認してください。",
         "The move stopped partway. The tasks are in this note, in its archive, or in both. No "
         "lines were lost. Please check both notes.",
         "整理中途停止。要移动的任务在此笔记、归档或两者之中。没有丢失任何行。请检查这两个笔记。"},
    [UI_TEXT_FAILURE_TIDY_UNDO_CHANGED] =
        {"片付けた後にこのノートかアーカイブが変わったので、元に戻していません。",
         "This note or its archive has changed since, so the move was not undone.",
         "整理后此笔记或其归档已更改，因此未撤销。"},
    [UI_TEXT_FAILURE_ARCHIVE_NAME_TAKEN] =
        {"アーカイブと同じ名前のノートがありますが、アーカイブの印（archive: "
         "true）が無いので、片付けていません。",
         "A note already has the archive's name but is not marked archive: true, so nothing was "
         "moved.",
         "已有与归档同名的笔记，但没有归档标记（archive: true），因此未整理。"},
    [UI_TEXT_FAILURE_TIDY_NO_UNDO] = {"元に戻せる片付けはありません。",
                                      "There is no move of done tasks to undo.",
                                      "没有可以撤销的整理。"},
    [UI_TEXT_FAILURE_ARCHIVE_PLACE_TAKEN] =
        {"アーカイブが付いて行けません。行き先に同じ名前のノートがあります（隠れたアーカイブは検索"
         "の末尾から開けます）。何も変えていません。",
         "The archive cannot follow: its name is taken there, perhaps by a hidden archive (search "
         "lists those last). Nothing changed.",
         "归档无法跟随：目标处已有同名笔记（隐藏的归档可从搜索结果末尾打开）。未作任何更改。"},
    [UI_TEXT_FAILURE_ARCHIVE_NAME_INVALID] =
        {"この名前にすると、アーカイブの名前が長くなりすぎます。ノートもアーカイブも変えていません"
         "。短い名前にしてください。",
         "With this name the archive's name would be too long. Neither was changed. Please use a "
         "shorter name.",
         "使用此名称时，归档的名称会过长。笔记和归档均未更改。请使用较短的名称。"},
    [UI_TEXT_FAILURE_ARCHIVE_PARTED] =
        {"ノートを移動できず、先に移したアーカイブも戻せませんでした。アーカイブは移動先にあります"
         "。ノートをもう一度移動すると揃います。",
         "The note was not moved, and its archive could not be moved back. It is in the "
         "destination: move the note there again.",
         "笔记未移动，先移动的归档也未能移回。归档在目标分类中。请再次把笔记移动到该分类。"},
    [UI_TEXT_FAILURE_ARCHIVE_UNREADABLE] =
        {"このノートのアーカイブを読めないため、何も変えていません。",
         "This note's archive could not be read, so nothing was changed.",
         "无法读取此笔记的归档，因此未作任何更改。"},
    [UI_TEXT_TRASHED_WITH_ARCHIVE] = {"「{name}」とアーカイブをごみ箱へ移しました。",
                                      "Moved {name} and its archive to the Recycle Bin.",
                                      "已将“{name}”及其归档移到回收站。"},
    [UI_TEXT_FAILURE_TRASH_ARCHIVE_ONLY] =
        {"アーカイブだけをごみ箱へ移しました。ノートは移せていません。もう一度ごみ箱へ移すか、"
         "Windows のごみ箱からアーカイブを戻してください。",
         "Only the archive went to the Recycle Bin; the note was not moved. Move the note again, "
         "or restore the archive from the Recycle Bin.",
         "只有归档移到了回收站，笔记未移动。请再次移动笔记，或从 Windows 回收站还原归档。"},
    [UI_TEXT_FAILURE_CATEGORY_HOLDS_ARCHIVES] =
        {"このカテゴリには隠れたアーカイブが残っているので、削除していません。"
         "検索で名前を探すと、結果の末尾から開けます。",
         "This category still holds hidden archives, so it was not removed. Search for their "
         "names: they open from the end of the results.",
         "此分类中仍有隐藏的归档，因此未删除。搜索其名称后，可从结果末尾打开。"},
    [UI_TEXT_FAILURE_ARCHIVE_NAME_LEFT] =
        {"変えた後のアーカイブの名前のファイルか履歴が、保存先に残っています。別の名前にしてくださ"
         "い。何も変えていません。",
         "A file or history under the archive's new name is left in the data folder. Use another "
         "name. Nothing was changed.",
         "数据文件夹中留有归档新名称的文件或历史。请使用其他名称。未作任何更改。"},
    [UI_TEXT_COMMAND_TIDY_TASKS] = {"完了を片付ける", "Put done tasks away", "整理已完成的任务"},
    [UI_TEXT_COMMAND_UNDO_TIDY] = {"片付けを元に戻す", "Undo putting done tasks away", "撤销整理"},
    [UI_TEXT_TIDY_CONFIRM] = {"完了した {k} 件（{n} 行）を、このノートのアーカイブへ移します。",
                              "Move {k} done tasks ({n} lines) to this note's archive.",
                              "将 {k} 个已完成的任务（{n} 行）移到此笔记的归档。"},
    [UI_TEXT_TIDY_CONFIRM_KEPT] =
        {"完了した {k} 件（{n} 行）を、このノートのアーカイブへ移します。下に進行中か保留がある "
         "{offset} 件は残ります。",
         "Move {k} done tasks ({n} lines) to this note's archive. {offset} with a task under them "
         "that is not done stay.",
         "将 {k} 个已完成的任务（{n} 行）移到此笔记的归档。下面有进行中或暂缓任务的 {offset} "
         "个会保留。"},
    [UI_TEXT_TIDY_MOVE] = {"移す", "Move", "移动"},
    [UI_TEXT_TIDY_CANCEL] = {"やめる", "Cancel", "取消"},
    [UI_TEXT_TIDY_MOVE_HELP] = {"完了のタスクをアーカイブへ移す (Enter)",
                                "Move the done tasks to the archive (Enter)",
                                "将已完成的任务移到归档 (Enter)"},
    [UI_TEXT_TIDY_CANCEL_HELP] = {"移さずに閉じる (Esc)", "Close without moving (Esc)",
                                  "不移动并关闭 (Esc)"},
    [UI_TEXT_TIDY_MOVED] =
        {"完了した {k} 件をアーカイブへ移しました。「片付けを元に戻す」で戻せます。",
         "Moved {k} done tasks to the archive. \"Undo putting done tasks away\" brings them back.",
         "已将 {k} 个已完成的任务移到归档。可用“撤销整理”恢复。"},
    [UI_TEXT_TIDY_UNDONE] = {"片付けを元に戻しました。", "The done tasks are back in this note.",
                             "已撤销整理。"},
    [UI_TEXT_FAILURE_TASKS_OFF] = {"このノートはタスクの一覧ではありません。",
                                   "This note is not a task list.", "此笔记不是任务列表。"},
    [UI_TEXT_FAILURE_TASKS_UNREADABLE] =
        {"前書きの tasks が true でも false でもないので、印を変えません。原文を確認してください。",
         "The front matter's tasks is neither true nor false, so the mark stays. Check the source "
         "text.",
         "前言中的 tasks 既不是 true 也不是 false，因此不更改标记。请检查原文。"},
    [UI_TEXT_FAILURE_TASKS_UNAVAILABLE] =
        {"このノートの前書きは書き換えられない形なので、印を変えません。原文を確認してください。",
         "This note's front matter cannot be rewritten, so the mark stays. Check the source text.",
         "此笔记的前言无法改写，因此不更改标记。请检查原文。"},
    [UI_TEXT_FAILURE_TASK_NOT_FOUND] = {"この行はタスクではありません。",
                                        "This line is not a task.", "此行不是任务。"},
    [UI_TEXT_FAILURE_TASK_LIMIT] =
        {"タスクが 1024 件を超えるので、このノートのタスクは変えられません。",
         "This note has more than 1024 tasks, so its tasks cannot be changed.",
         "此笔记的任务超过 1024 个，无法更改。"},
    [UI_TEXT_GO_NOWHERE_BACK] = {"戻る先がありません。", "There is nowhere to go back to.",
                                 "没有可后退的位置。"},
    [UI_TEXT_GO_NOWHERE_FORWARD] = {"進む先がありません。", "There is nowhere to go forward to.",
                                    "没有可前进的位置。"},
    [UI_TEXT_TOOLTIP_GO_BACK] = {"{name} {n} 行目へ戻る ({from})",
                                 "Back to {name}, line {n} ({from})",
                                 "后退到 {name} 第 {n} 行 ({from})"},
    [UI_TEXT_TOOLTIP_GO_FORWARD] = {"{name} {n} 行目へ進む ({from})",
                                    "Forward to {name}, line {n} ({from})",
                                    "前进到 {name} 第 {n} 行 ({from})"},
    [UI_TEXT_COMMAND_OPEN_ARCHIVE] = {"アーカイブを開く", "Open the archive", "打开归档"},
    [UI_TEXT_ARCHIVES_OFFERED] = {"アーカイブにも {n} 件", "{n} more in archives",
                                  "归档中还有 {n} 项"},
    [UI_TEXT_ARCHIVES_LISTED] = {"アーカイブ {n} 件", "Archives: {n}", "归档 {n} 项"},
    [UI_TEXT_ARCHIVES_LISTED_CUT] = {"アーカイブ {n} 件、先頭の{k}件を表示",
                                     "Archives: {n}, first {k} shown", "归档 {n} 项，显示前{k}项"},
    [UI_TEXT_ARCHIVES_SHOW] = {"表示 ›", "Show ›", "显示 ›"},
    [UI_TEXT_ARCHIVES_HIDE] = {"隠す ‹", "Hide ‹", "隐藏 ‹"},
    [UI_TEXT_DISCOVERY_ARCHIVED] = {"　＋ アーカイブに{n}件", " + {n} in archives",
                                    "　＋ 归档中{n}项"},
    [UI_TEXT_COMMAND_AGENDA] = {"予定を開く", "Open the agenda", "打开日程"},
    [UI_TEXT_KEY_AGENDA] = {"Ctrl+T", "Ctrl+T", "Ctrl+T"},
    [UI_TEXT_AGENDA_TITLE] = {"予定", "Agenda", "日程"},
    [UI_TEXT_AGENDA_SUMMARY] = {"進行中 {k} 件・保留 {n} 件　／　完了は出しません",
                                "{k} in progress · {n} on hold  /  Done tasks are not shown",
                                "进行中 {k} 项・暂缓 {n} 项　／　不显示已完成的任务"},
    [UI_TEXT_AGENDA_OVERDUE] = {"期限切れ", "Overdue", "已逾期"},
    [UI_TEXT_AGENDA_TODAY] = {"今日　{from}", "Today  {from}", "今天　{from}"},
    [UI_TEXT_AGENDA_WEEK] = {"7 日以内", "Within 7 days", "7 天以内"},
    [UI_TEXT_AGENDA_LATER] = {"それより先", "Later", "更晚"},
    [UI_TEXT_AGENDA_UNDATED] = {"日付なし", "No date", "无日期"},
    [UI_TEXT_AGENDA_ON_HOLD] = {"保留", "On hold", "暂缓"},
    [UI_TEXT_AGENDA_HEADING] = {"{name}　{n} 件", "{name}, {n}", "{name}　{n} 项"},
    [UI_TEXT_AGENDA_ROW] = {"{name}　{from}　{to}", "{name}  {from}  {to}", "{name}　{from}　{to}"},
    [UI_TEXT_AGENDA_COLLECTING] = {"ノートからタスクを集めています…",
                                   "Collecting the tasks from the notes…", "正在从笔记中收集任务…"},
    [UI_TEXT_AGENDA_NO_LISTS] =
        {"タスクの一覧のノートはまだありません。ノートの「操作」の「このノートをタスクの一覧にする"
         "／やめる」"
         "で印を付け、「- [ ] 文 @2026-12-22」のように書くと、ここに集まります。",
         "No note is a task list yet. Choose “Make this note a task list, or stop” in a note’s "
         "actions, then write lines like “- [ ] words @2026-12-22” to collect them here.",
         "还没有任务列表笔记。在笔记的“操作”中选择“将此笔记设为任务列表或取消”，"
         "再写下“- [ ] 内容 @2026-12-22”这样的行，任务就会汇集到这里。"},
    [UI_TEXT_AGENDA_NONE] =
        {"進行中と保留のタスクはありません。タスクの一覧のノートに「- [ ] 文」の行を書くと、ここに"
         "並びます。",
         "There are no tasks in progress or on hold. Write a line like “- [ ] words” in a task "
         "list "
         "note to see it here.",
         "没有进行中或暂缓的任务。在任务列表笔记中写下“- [ ] 内容”这样的行，就会显示在这里。"},
    [UI_TEXT_AGENDA_FAILED] = {"タスクを集められませんでした。予定を開き直すと、もう一度集めます。",
                               "The tasks could not be collected. Open the agenda again to retry.",
                               "无法收集任务。重新打开日程即可再试一次。"},
    [UI_TEXT_AGENDA_GUIDANCE] =
        {"j k 選択 / Enter そのノートのその行へ / Ctrl+T カレンダー / Esc 閉じる",
         "j k Select / Enter Go to the line / Ctrl+T Calendar / Esc Close",
         "j k 选择 / Enter 转到该行 / Ctrl+T 日历 / Esc 关闭"},
    [UI_TEXT_AGENDA_DRAWER] = {"予定　進行中 {n} 件", "Agenda, {n} in progress",
                               "日程　进行中 {n} 项"},
    [UI_TEXT_AGENDA_NOTE_OPEN] = {"進行中のタスク {n} 件", "{n} tasks in progress",
                                  "进行中的任务 {n} 项"},
    [UI_TEXT_AGENDA_DAY] = {"{k}/{n}（{name}）", "{name} {k}/{n}", "{k}/{n}（{name}）"},
    [UI_TEXT_AGENDA_DAY_YEAR] = {"{offset}/{k}/{n}（{name}）", "{name} {k}/{n}/{offset}",
                                 "{offset}/{k}/{n}（{name}）"},
    [UI_TEXT_AGENDA_RANGE] = {"{from}–{to}", "{from}–{to}", "{from}–{to}"},
    [UI_TEXT_AGENDA_DAY_TIME] = {"{from} {to}", "{from} {to}", "{from} {to}"},
    [UI_TEXT_AGENDA_ALL_DAY] = {"終日", "All day", "全天"},
    [UI_TEXT_AGENDA_UNREAD] = {"読めなかったノートが {n} 件あります（そのタスクは出していません）",
                               "Notes that could not be read: {n} (their tasks are not shown)",
                               "有 {n} 篇笔记无法读取（不显示其中的任务）"},
    [UI_TEXT_AGENDA_OUTDATED] =
        {"集め直せなかったため、前に集めた一覧を出しています。予定を開き直すと、もう一度集めます。",
         "The tasks could not be collected again: this is the earlier list. Open the agenda again "
         "to retry.",
         "无法重新收集任务，这里显示的是之前的列表。重新打开日程即可再试一次。"},
    [UI_TEXT_WEEKDAY_MONDAY] = {"月", "Mon", "周一"},
    [UI_TEXT_WEEKDAY_TUESDAY] = {"火", "Tue", "周二"},
    [UI_TEXT_WEEKDAY_WEDNESDAY] = {"水", "Wed", "周三"},
    [UI_TEXT_WEEKDAY_THURSDAY] = {"木", "Thu", "周四"},
    [UI_TEXT_WEEKDAY_FRIDAY] = {"金", "Fri", "周五"},
    [UI_TEXT_WEEKDAY_SATURDAY] = {"土", "Sat", "周六"},
    [UI_TEXT_WEEKDAY_SUNDAY] = {"日", "Sun", "周日"},
    [UI_TEXT_ASSIST_IN_PROGRESS] = {"進行中", "In progress", "进行中"},
    [UI_TEXT_ASSIST_ON_HOLD] = {"保留", "On hold", "暂缓"},
    [UI_TEXT_ASSIST_DONE] = {"完了", "Done", "已完成"},
    [UI_TEXT_ASSIST_TODAY] = {"今日（{name}）", "Today ({name})", "今天（{name}）"},
    [UI_TEXT_ASSIST_TOMORROW] = {"明日（{name}）", "Tomorrow ({name})", "明天（{name}）"},
    [UI_TEXT_ASSIST_WEEKEND] = {"今週末（{name}）", "This weekend ({name})", "本周末（{name}）"},
    [UI_TEXT_ASSIST_NEXT_MONDAY] = {"来週の月曜", "Next Monday", "下周一"},
    [UI_TEXT_ASSIST_PICK] = {"日付を選ぶ…", "Pick a date…", "选择日期…"},
    [UI_TEXT_ASSIST_TIME] = {"時刻を付ける", "Add a time", "添加时间"},
    [UI_TEXT_ASSIST_RANGE] = {"何日かにわたる", "Several days", "跨多天"},
    [UI_TEXT_ASSIST_HINT] = {"Ctrl+J / Ctrl+K 選ぶ · Enter 入れる · そのまま打てば消える",
                             "Ctrl+J / Ctrl+K choose · Enter insert · keep typing to dismiss",
                             "Ctrl+J / Ctrl+K 选择 · Enter 插入 · 继续输入即可关闭"},
    [UI_TEXT_ASSIST_SAID] = {"{from}、{to}", "{from}, {to}", "{from}，{to}"},
    [UI_TEXT_MONTH_JANUARY] = {"1月", "January", "1月"},
    [UI_TEXT_MONTH_FEBRUARY] = {"2月", "February", "2月"},
    [UI_TEXT_MONTH_MARCH] = {"3月", "March", "3月"},
    [UI_TEXT_MONTH_APRIL] = {"4月", "April", "4月"},
    [UI_TEXT_MONTH_MAY] = {"5月", "May", "5月"},
    [UI_TEXT_MONTH_JUNE] = {"6月", "June", "6月"},
    [UI_TEXT_MONTH_JULY] = {"7月", "July", "7月"},
    [UI_TEXT_MONTH_AUGUST] = {"8月", "August", "8月"},
    [UI_TEXT_MONTH_SEPTEMBER] = {"9月", "September", "9月"},
    [UI_TEXT_MONTH_OCTOBER] = {"10月", "October", "10月"},
    [UI_TEXT_MONTH_NOVEMBER] = {"11月", "November", "11月"},
    [UI_TEXT_MONTH_DECEMBER] = {"12月", "December", "12月"},
    [UI_TEXT_MONTH_TITLE] = {"{n}年 {name}", "{name} {n}", "{n}年{name}"},
    [UI_TEXT_MONTH_PREVIOUS] = {"‹", "‹", "‹"},
    [UI_TEXT_MONTH_NEXT] = {"›", "›", "›"},
    [UI_TEXT_MONTH_HINT_MOVE] = {"h j k l 日を動く · H L 月を替える",
                                 "h j k l move · H L change month",
                                 "h j k l 移动日期 · H L 切换月份"},
    [UI_TEXT_MONTH_HINT_PICK] = {"Enter 入れる · . 何日かにわたる · q 閉じる",
                                 "Enter insert · . several days · q close",
                                 "Enter 插入 · . 跨多天 · q 关闭"},
    [UI_TEXT_MONTH_HINT_START] = {"Enter 始まりを決める · q 閉じる",
                                  "Enter set the first day · q close", "Enter 确定开始日 · q 关闭"},
    [UI_TEXT_MONTH_HINT_END] = {"Enter 終わりを決めて入れる · . 1 日に戻す · q 閉じる",
                                "Enter set the last day and insert · . single day · q close",
                                "Enter 确定结束日并插入 · . 改回单日 · q 关闭"},
    [UI_TEXT_MONTH_SAID] = {"{from}（{to}）", "{from} ({to})", "{from}（{to}）"},
    [UI_TEXT_MONTH_START_SAID] = {"{from} から。終わりの日を選んでください。",
                                  "From {from}. Choose the last day.",
                                  "从 {from} 开始。请选择结束日。"},
    [UI_TEXT_MONTH_RANGE_SAID] = {"{from} から {to}", "{from} to {to}", "{from} 至 {to}"},
    [UI_TEXT_CALENDAR_VIEW_LIST] = {"一覧", "List", "列表"},
    [UI_TEXT_CALENDAR_VIEW_MONTH] = {"カレンダー", "Calendar", "日历"},
    [UI_TEXT_CALENDAR_SUMMARY] = {"{name}の予定 {n} 件{from}　／　日付なし {k} 件",
                                  "{name}: {n}{from}  /  {k} without a date",
                                  "{name}的任务 {n} 项{from}　／　无日期 {k} 项"},
    [UI_TEXT_CALENDAR_SUMMARY_DETAIL] = {"（期限切れ {n}・保留 {k}）",
                                         " ({n} overdue, {k} on hold)", "（已逾期 {n}・暂缓 {k}）"},
    [UI_TEXT_CALENDAR_GUIDANCE_MONTH] =
        {"h j k l 日 / H L 月 / t 今日 / Enter 右の一覧へ / Ctrl+T 閉じる",
         "h j k l Day / H L Month / t Today / Enter To the list / Ctrl+T Close",
         "h j k l 日 / H L 月 / t 今天 / Enter 转到列表 / Ctrl+T 关闭"},
    [UI_TEXT_CALENDAR_GUIDANCE_LIST] = {"j k 選択 / Enter そのノートのその行へ / q 月へ戻る",
                                        "j k Select / Enter Go to the line / q Back to the month",
                                        "j k 选择 / Enter 转到该行 / q 返回月份"},
    [UI_TEXT_CALENDAR_LEGEND_RANGE] = {"期間（日をまたぐ）", "Several days", "跨多日"},
    [UI_TEXT_CALENDAR_DONE_ROW] = {"{name}（完了）　{from}　{to}", "{name} (done)  {from}  {to}",
                                   "{name}（已完成）　{from}　{to}"},
    [UI_TEXT_CALENDAR_DAY_SAID] = {"{from}　{n} 件", "{from}, {n}", "{from}　{n} 项"},
    [UI_TEXT_CALENDAR_NONE] = {"この日から先の予定はありません。", "Nothing from this day on.",
                               "从这一天起没有任务。"},
    [UI_TEXT_COMMAND_TASK_GUIDE] = {"タスクの書き方", "How to write tasks", "任务的写法"},
    [UI_TEXT_TASK_GUIDE_STATES] = {"状態（行の頭）", "State (at the line's head)", "状态（行首）"},
    [UI_TEXT_TASK_GUIDE_DATES] = {"日付（行の中のどこでも）", "Date (anywhere in the line)",
                                  "日期（行内任意位置）"},
    [UI_TEXT_TASK_GUIDE_WORDS] = {"文", "text", "文字"},
    [UI_TEXT_TASK_GUIDE_DAY] = {"その日", "A day", "某一天"},
    [UI_TEXT_TASK_GUIDE_TIME] = {"時刻つき", "With a time", "带时刻"},
    [UI_TEXT_TASK_GUIDE_SPAN] = {"時間の幅", "From a time to a time", "时间段"},
    [UI_TEXT_TASK_GUIDE_ROW] = {"{name}　{to}", "{name}  {to}", "{name}　{to}"},
    [UI_TEXT_TASK_GUIDE_GUIDANCE] = {"j k 選択 / Enter いまの行に入れる / q 閉じる",
                                     "j k Select / Enter Put in the current line / q Close",
                                     "j k 选择 / Enter 放入当前行 / q 关闭"},
    [UI_TEXT_TASK_GUIDE_AGENDA] = {"予定を開く Ctrl+T", "Open the agenda Ctrl+T",
                                   "打开日程 Ctrl+T"},
    [UI_TEXT_TASK_GUIDE_NEEDS_EDIT] = {"タスクの一覧のノートを編集しているときに入ります。",
                                       "A sample goes in while a task list is being edited.",
                                       "编辑任务列表的笔记时才能放入。"},
    [UI_TEXT_TASK_GUIDE_ALREADY] = {"この行にはもう状態の印があります。",
                                    "This line already has a state.", "这一行已经有状态标记。"},
    [UI_TEXT_TASK_GUIDE_FRONT] = {"前書き（先頭の --- の間）の行には入れられません。",
                                  "A sample cannot go into the front matter.",
                                  "不能放入前言（开头的 --- 之间）的行。"},
    [UI_TEXT_TASK_GUIDE_PUT] = {"{name} を入れました。", "Put {name} in.", "已放入 {name}。"},
    [UI_TEXT_BOOKMARKS_TITLE] = {"ブックマーク", "Bookmarks", "书签"},
    [UI_TEXT_BOOKMARK_ROW] = {"{name}:{n}  {to}", "{name}:{n}  {to}", "{name}:{n}  {to}"},
    [UI_TEXT_BOOKMARK_GUIDANCE] = {"↑↓ 選択 / Enter 開く / Delete 外す / Esc 閉じる",
                                   "↑↓ Select / Enter Open / Delete Remove / Esc Close",
                                   "↑↓ 选择 / Enter 打开 / Delete 移除 / Esc 关闭"},
    [UI_TEXT_BOOKMARK_GUIDANCE_PREVIEW] =
        {"↑↓ 選択 / PgUp PgDn 送り / Enter 開く / Delete 外す / Esc 閉じる",
         "↑↓ Select / PgUp PgDn Scroll / Enter Open / Delete Remove / Esc Close",
         "↑↓ 选择 / PgUp PgDn 滚动 / Enter 打开 / Delete 移除 / Esc 关闭"},
    [UI_TEXT_BOOKMARK_PREVIEW] = {"{from} / {name}（{n} 行目）", "{from} / {name} (line {n})",
                                  "{from} / {name}（第 {n} 行）"},
    [UI_TEXT_BOOKMARK_PREVIEW_MISSING] = {"このノートは見つかりません。Delete で外せます。",
                                          "This note cannot be found. Delete removes the bookmark.",
                                          "找不到该笔记。按 Delete 可移除书签。"},
    [UI_TEXT_BOOKMARK_PREVIEW_UNREADABLE] = {"このノートは読めません。",
                                             "This note cannot be read.", "无法读取该笔记。"},
    [UI_TEXT_BOOKMARKS_EMPTY] =
        {"ブックマークはまだありません。Ctrl+Shift+B で、いまの行に付けられます。",
         "There are no bookmarks yet. Ctrl+Shift+B bookmarks the current line.",
         "还没有书签。按 Ctrl+Shift+B 可为当前行添加书签。"},
    [UI_TEXT_BOOKMARK_HEADING] = {"{from} / {name}", "{from} / {name}", "{from} / {name}"},
    [UI_TEXT_BOOKMARK_FILTER] = {"字・ノート名・カテゴリで絞り込む",
                                 "Filter by text, note or category", "按文字、笔记或分类筛选"},
    [UI_TEXT_BOOKMARK_COUNT] = {"{n} 件", "{n} in all", "共 {n} 条"},
    [UI_TEXT_BOOKMARK_COUNT_OF] = {"{k} / {n} 件", "{k} / {n}", "{k} / {n} 条"},
    [UI_TEXT_BOOKMARK_MISSING] = {"見つかりません", "Not found", "找不到"},
    [UI_TEXT_BOOKMARK_BLANK] = {"（字の無い行）", "(blank line)", "（空行）"},
    [UI_TEXT_BOOKMARK_NO_MATCH] = {"合うブックマークはありません。", "No bookmark matches.",
                                   "没有匹配的书签。"},
    [UI_TEXT_BOOKMARK_NONE_LEFT] = {"ブックマークはありません。", "There are no bookmarks.",
                                    "没有书签。"},
    [UI_TEXT_BOOKMARK_UNDO] = {"ブックマークを外しました。Ctrl+Z か、この行を押すと元に戻せます。",
                               "Bookmark removed. Press Ctrl+Z or click this line to undo.",
                               "已移除书签。按 Ctrl+Z 或点击此行可撤销。"},
    [UI_TEXT_BOOKMARK_REMOVED] = {"{n} 行目のブックマークを外しました。",
                                  "Removed the bookmark from line {n}.", "已移除第 {n} 行的书签。"},
    [UI_TEXT_COMMAND_COLLAPSE_ALL] = {"すべてのカテゴリを畳む", "Collapse all categories",
                                      "折叠所有分类"},
    [UI_TEXT_COMMAND_EXPAND_ALL] = {"すべてのカテゴリを開く", "Expand all categories",
                                    "展开所有分类"},
    [UI_TEXT_KEY_COLLAPSE_ALL] = {"Ctrl+Shift+[", "Ctrl+Shift+[", "Ctrl+Shift+["},
    [UI_TEXT_KEY_EXPAND_ALL] = {"Ctrl+Shift+]", "Ctrl+Shift+]", "Ctrl+Shift+]"},
    [UI_TEXT_NOTE_HEADER_HIDE] = {"ノートの上部を隠す", "Hide note header", "隐藏笔记顶部"},
    [UI_TEXT_NOTE_HEADER_SHOW] = {"ノートの上部を表示", "Show note header", "显示笔记顶部"},
    [UI_TEXT_OUTLINE] = {"見出し", "Headings", "标题"},
    [UI_TEXT_OUTLINE_HELP] =
        {"行を押すとその見出しへ移ります。ホイールで欄を送れます。狭い窓と編集表示では隠れます。",
         "Click a row to go to that heading. Use the wheel to scroll the column. Hidden in "
         "narrow windows and while editing.",
         "点击一行可跳到该标题。可用滚轮滚动此栏。窗口较窄或编辑时会隐藏。"},
    [UI_TEXT_OUTLINE_EMPTY] = {"見出しはありません", "No headings", "没有标题"},
    [UI_TEXT_SETTINGS_MINIMAP] = {"ミニマップを表示", "Show minimap", "显示缩略图"},
    [UI_TEXT_SETTINGS_MOTION] = {"動きの演出", "Motion effects", "动态效果"},
    [UI_TEXT_SETTINGS_CARET_MOTION] = {"キャレットを滑らかに動かす", "Glide the caret",
                                       "平滑移动光标"},
    [UI_TEXT_SETTINGS_CARET_TIME] = {"動きの時間", "Glide time", "移动时间"},
    [UI_TEXT_SETTINGS_CARET_SPARKS] = {"打ったときに粒を出す", "Sparks while typing",
                                       "输入时显示粒子"},
    [UI_TEXT_SETTINGS_WINDOW] = {"前回の窓の位置と大きさで開く",
                                 "Open at the last window position and size",
                                 "以上次的窗口位置和大小打开"},
    [UI_TEXT_MOTION_HELP] =
        {"「ノートを探す」の枠・選択・検索中に光を動かします。操作や結果は変わりません。",
         "Moving light in Find a note when opening, selecting and searching. Actions and results "
         "stay the same.",
         "在“查找笔记”打开、选择和搜索时显示动态光线。操作和结果保持不变。"},
    [UI_TEXT_MOTION_STATIC] =
        {"「ノートを探す」の演出は現在静止中です。Windowsの設定がオフ、コントラスト "
         "テーマ、または設定を確認できないためです。選択は保持されます。",
         "Find a note is currently static: Windows animations are off, a contrast theme is active, "
         "or settings are unavailable. Your choice is kept.",
         "“查找笔记”当前为静态：Windows动画已关闭、对比度主题已启用或无法读取设置。此处的选择会保留"
         "。"},
    [UI_TEXT_MINIMAP] = {"ミニマップ", "Minimap", "缩略图"},
    [UI_TEXT_MINIMAP_HELP] =
        {"クリック・ドラッグ・ホイールで移動。↑↓、PageUp/Down、Home/"
         "Endでも移動できます。狭い窓では自動で隠れます。",
         "Click, drag or use the wheel to scroll. Use ↑↓, PageUp/Down or Home/End. Hidden "
         "automatically "
         "in narrow windows.",
         "单击、拖动或使用滚轮以滚动。也可使用 ↑↓、PageUp/Down 或 Home/End。窄窗口中自动隐藏。"},
    [UI_TEXT_COMMAND_TOGGLE_NUMBER] = {"行番号の表示を切り替える", "Toggle line numbers",
                                       "切换行号显示"},
    [UI_TEXT_COMMAND_REPLACE] = {"置換", "Replace", "替换"},
    [UI_TEXT_COMMAND_SUBSTITUTE] = {"正規表現で置換（:%s/pattern/replacement/g）",
                                    "Replace with regex (:%s/pattern/replacement/g)",
                                    "用正则替换（:%s/pattern/replacement/g）"},
    [UI_TEXT_COMMAND_SETTINGS] = {"設定", "Settings", "设置"},
    [UI_TEXT_COMMAND_LAYOUT_DRAWER] = {"一覧のみ表示", "Show list only", "仅显示列表"},
    [UI_TEXT_COMMAND_LAYOUT_BOTH] = {"一覧とノートを表示", "Show list and note", "显示列表和笔记"},
    [UI_TEXT_COMMAND_LAYOUT_NOTE] = {"ノートのみ表示", "Show note only", "仅显示笔记"},
    [UI_TEXT_LAYOUT_BUTTON_DRAWER] = {"一覧", "List", "列表"},
    [UI_TEXT_LAYOUT_BUTTON_BOTH] = {"両方", "Both", "双栏"},
    [UI_TEXT_LAYOUT_BUTTON_NOTE] = {"ノート", "Note", "笔记"},
    [UI_TEXT_LAYOUT_GROUP] = {"表示", "View", "显示"},
    [UI_TEXT_LAYOUT_KEY_DRAWER] = {"Ctrl+Shift+1", "Ctrl+Shift+1", "Ctrl+Shift+1"},
    [UI_TEXT_LAYOUT_KEY_BOTH] = {"Ctrl+Shift+2", "Ctrl+Shift+2", "Ctrl+Shift+2"},
    [UI_TEXT_LAYOUT_KEY_NOTE] = {"Ctrl+Shift+3", "Ctrl+Shift+3", "Ctrl+Shift+3"},
    [UI_TEXT_LAYOUT_NARROW_HINT] = {"\n窓を細くします。", "\nNarrows the window.", "\n缩窄窗口。"},
    [UI_TEXT_TOOLTIP_NAMED_KEY] = {"{name}\n{from}{to}", "{name}\n{from}{to}",
                                   "{name}\n{from}{to}"},
    [UI_TEXT_LAYOUT_MENU] = {"{name}\t{from}", "{name}\t{from}", "{name}\t{from}"},
    [UI_TEXT_LAYOUT_HELP] = {"{from}  {name}", "{from}  {name}", "{from}  {name}"},
    [UI_TEXT_TOOLTIP_SETTINGS] = {"設定を開く", "Open settings", "打开设置"},
    [UI_TEXT_TOOLTIP_CLOSE] = {"閉じる", "Close", "关闭"},
    [UI_TEXT_TOOLTIP_MINIMIZE] = {"最小化", "Minimize", "最小化"},
    [UI_TEXT_TOOLTIP_MAXIMIZE] = {"最大化", "Maximize", "最大化"},
    [UI_TEXT_TOOLTIP_RESTORE] = {"元に戻す", "Restore", "还原"},
    [UI_TEXT_LAYOUT_CHOOSER] = {"表示: {name}", "View: {name}", "显示: {name}"},
    [UI_TEXT_TOOLTIP_KEY] = {"{from}{to}", "{from}{to}", "{from}{to}"},
    [UI_TEXT_TOOLTIP_OPERATIONS] = {"このノートの操作", "Actions for this note", "本笔记的操作"},
    [UI_TEXT_TOOLTIP_EDIT] = {"本文の編集を始める", "Start editing the note", "开始编辑正文"},
    [UI_TEXT_TOOLTIP_TOGGLE_MODE] = {"閲覧・編集を切り替える", "Switch between Read and Edit",
                                     "切换阅读和编辑"},
    [UI_TEXT_TOOLTIP_DESCRIPTION_KEY] = {"{name} ({from})", "{name} ({from})", "{name} ({from})"},
    [UI_TEXT_KEY_NEW] = {"Ctrl+N", "Ctrl+N", "Ctrl+N"},
    [UI_TEXT_KEY_SAVE] = {"Ctrl+S", "Ctrl+S", "Ctrl+S"},
    [UI_TEXT_KEY_HELP] = {"F1", "F1", "F1"},
    [UI_TEXT_KEY_FIND] = {"Ctrl+F", "Ctrl+F", "Ctrl+F"},
    [UI_TEXT_KEY_CLOSE] = {"Alt+F4", "Alt+F4", "Alt+F4"},
    [UI_TEXT_COMMAND_DISCARD_EDITS] = {"編集を破棄して読み直す", "Discard edits and reload",
                                       "放弃编辑并重新载入"},
    [UI_TEXT_COMMAND_HISTORY] = {"履歴から戻す", "Restore from history", "从历史恢复"},
    [UI_TEXT_COMMAND_TRASH_NOTE] = {"ノートをごみ箱へ移す", "Move note to Recycle Bin",
                                    "将笔记移到回收站"},
    [UI_TEXT_MENU_TRASH_NOTE] = {"ごみ箱へ移す", "Move to Recycle Bin", "移到回收站"},
    [UI_TEXT_TRASH_NOTE_COMPLETED] = {"一覧から除きました。", "Removed from the list.",
                                      "已从列表移除。"},
    [UI_TEXT_NOTE_OPENED_IN_VIEW] =
        {"閲覧で開きました。編集で保てない文字があります。",
         "Opened in view mode. It has characters the editor cannot keep.",
         "已在阅读视图中打开。正文含有编辑时无法保留的字符。"},
    [UI_TEXT_COMMAND_NEW_CATEGORY] = {"新しいカテゴリ", "New category", "新建分类"},
    [UI_TEXT_COMMAND_DELETE_CATEGORY] = {"カテゴリを削除", "Delete category", "删除分类"},
    [UI_TEXT_MENU_DELETE_CATEGORY] = {"カテゴリを削除", "Delete category", "删除分类"},
    [UI_TEXT_FAILURE_CATEGORY_NOT_SELECTED] = {"カテゴリを選んでください。", "Select a category.",
                                               "请选择分类。"},
    [UI_TEXT_MENU_RECOLOR] = {"色を変える…", "Change color…", "更改颜色…"},
    [UI_TEXT_MENU_UNDO] = {"元に戻す", "Undo", "撤销"},
    [UI_TEXT_MENU_CUT] = {"切り取り", "Cut", "剪切"},
    [UI_TEXT_MENU_COPY] = {"コピー", "Copy", "复制"},
    [UI_TEXT_MENU_PASTE] = {"貼り付け", "Paste", "粘贴"},
    [UI_TEXT_MENU_SELECT_ALL] = {"すべて選択", "Select all", "全选"},
    [UI_TEXT_MENU_OPEN_LINK] = {"リンクを開く", "Open link", "打开链接"},
    [UI_TEXT_MENU_COPY_LINK] = {"リンクをコピー", "Copy link", "复制链接"},
    [UI_TEXT_MENU_EDIT_HERE] = {"ここを編集", "Edit here", "在此编辑"},
    [UI_TEXT_MENU_COPY_MARKDOWN] = {"Markdownとしてコピー", "Copy as Markdown", "复制为 Markdown"},
    [UI_TEXT_MENU_RENAME_NOTE] = {"名前を変更…", "Rename…", "重命名…"},
    [UI_TEXT_MENU_NEW_CATEGORY] = {"新しいカテゴリ…", "New category…", "新建分类…"},
    [UI_TEXT_MENU_NEW_NOTE_IN_CATEGORY] = {"このカテゴリに新しいノート",
                                           "New note in this category", "在此分类中新建笔记"},
    [UI_TEXT_SESSION_UNTITLED] = {"無題のノートを保存してから終了してください。",
                                  "Save the untitled note to close.",
                                  "请先保存未命名笔记再结束会话。"},
    [UI_TEXT_SESSION_RENAME_PENDING] = {"名前変更の復旧を完了してから終了してください。",
                                        "Finish rename recovery to close.",
                                        "请先完成重命名恢复再结束会话。"},
    [UI_TEXT_SESSION_COMPOSING] = {"文字の変換を確定してから終了してください。",
                                   "Finish text input to close.", "请先完成文字输入再结束会话。"},
    [UI_TEXT_SESSION_BUSY] = {"開いている操作を終えてから終了してください。",
                              "Finish the current operation.", "请先完成当前操作再结束会话。"},
    [UI_TEXT_SESSION_SAVE_INCOMPLETE] = {"保存処理が未完了です。保存を再試行してください。",
                                         "Saving incomplete. Please retry.",
                                         "保存尚未完成。请重试保存。"},
    [UI_TEXT_TITLE_UNTITLED] = {"無題", "Untitled", "无标题"},
    [UI_TEXT_TITLE_RECOVERING] = {"名前変更の復旧待ち", "Rename recovery pending",
                                  "等待重命名恢复"},
    [UI_TEXT_TITLE_CATEGORY_RECOVERING] = {"復旧待ち", "Recovering", "等待恢复"},
    [UI_TEXT_CHIP_VIEW] = {"閲覧", "Read", "阅读"},
    [UI_TEXT_CHIP_EDIT] = {"編集", "Edit", "编辑"},
    [UI_TEXT_PLACEHOLDER_FILTER] = {"すべてのノートを検索", "Search all notes", "搜索全部笔记"},
    /* 絞り込み中の件数（#86）。数だけなので 3 列とも同じ。 */
    [UI_TEXT_STATUS_FILTER_PREPARING] = {"準備中", "Loading", "准备中"},
    [UI_TEXT_STATUS_FILTER_COUNT] = {"{k} / {n}", "{k} / {n}", "{k} / {n}"},
    /* 見出しの行の右の数の単位（#1215・ADR0122）。見出しは「カテゴリ」なので、何の数かを
     * 数の左に言う。数とは別の書体で描くので、数は入れない。 */
    [UI_TEXT_STATUS_NOTE_UNIT] = {"ノート", "Notes", "笔记"},
    [UI_TEXT_STATUS_SEARCH_FORWARD] = {"このノート内を検索 / Enter: 次へ",
                                       "Find in this note / Enter: Next",
                                       "在本笔记中查找 / Enter: 下一个"},
    [UI_TEXT_STATUS_SEARCH_BACKWARD] = {"このノート内を検索 / Enter: 前へ",
                                        "Find in this note / Enter: Previous",
                                        "在本笔记中查找 / Enter: 上一个"},
    [UI_TEXT_STATUS_SEARCH_MALFORMED] = {"検索できない文字があります",
                                         "Invalid characters in search text",
                                         "查找词中有无法查找的字符"},
    [UI_TEXT_STATUS_SEARCH_BAD_SPAN] = {"選択の範囲を読めません", "Cannot read the selection range",
                                        "无法读取选择范围"},
    [UI_TEXT_STATUS_SEARCH_NOT_FOUND] = {"見つかりません", "Not found", "未找到"},
    [UI_TEXT_STATUS_SEARCH_FOUND] = {"{k} / {n} 件", "{k} / {n}", "{k} / {n} 处"},
    [UI_TEXT_ACTION_SEARCH_PREVIOUS] = {"◀ 前へ", "◀ Prev", "◀ 上一个"},
    [UI_TEXT_ACTION_SEARCH_NEXT] = {"次へ ▶", "Next ▶", "下一个 ▶"},
    [UI_TEXT_STATUS_REPLACE_POSITION] = {" 位置 {offset}", " at {offset}", " 位置 {offset}"},
    [UI_TEXT_STATUS_REPLACE_COUNT] = {"{name} / {k} 件", "{name} / {k}", "{name} / {k} 处"},
    [UI_TEXT_ACTION_REPLACE_ONE] = {"1 件", "One", "1 处"},
    [UI_TEXT_ACTION_REPLACE_ALL] = {"すべて", "All", "全部"},
    [UI_TEXT_STATUS_COMMAND_NOT_FOUND] = {"一致する操作がありません。", "No matching command.",
                                          "没有匹配的操作。"},
    [UI_TEXT_STATUS_PALETTE_CLICK] = {"操作をクリックすると実行します。",
                                      "Click a command to run it.", "点击操作即可执行。"},
    [UI_TEXT_STATUS_PALETTE_FILTER] = {"下の欄に名前を入力すると絞り込めます。",
                                       "Type a name in the box below to filter.",
                                       "在下方栏中输入名称可筛选。"},
    [UI_TEXT_STATUS_PALETTE_PAGES] = {"{k}/{n}", "{k}/{n}", "{k}/{n}"},
    [UI_TEXT_ACTION_KEYS_HIDE] = {"キー操作を閉じる", "Hide keys", "隐藏按键"},
    [UI_TEXT_ACTION_KEYS_SHOW] = {"キー操作を表示", "Show keys", "显示按键"},
    [UI_TEXT_ACTION_PALETTE_PREVIOUS] = {"↑ 前", "↑ Prev", "↑ 上"},
    [UI_TEXT_ACTION_PALETTE_NEXT] = {"↓ 次", "↓ Next", "↓ 下"},
    [UI_TEXT_ACTION_OPERATIONS] = {"操作 ▾", "Actions ▾", "操作 ▾"},
    [UI_TEXT_THEME_TITLE] = {"テーマを選ぶ", "Choose a theme", "选择主题"},
    [UI_TEXT_THEME_CHOOSE] = {"テーマを選ぶ…", "Choose a theme…", "选择主题…"},
    [UI_TEXT_THEME_FILTER] = {"テーマ名で検索", "Search theme names", "搜索主题名称"},
    [UI_TEXT_THEME_BACK] = {"‹ 設定", "‹ Settings", "‹ 设置"},
    [UI_TEXT_THEME_GUIDANCE] = {"↑↓でプレビュー・Enterで確定・Escで戻す",
                                "↑↓ Preview · Enter Confirm · Esc Cancel",
                                "↑↓ 预览 · Enter 确认 · Esc 取消"},
    [UI_TEXT_THEME_COUNT] = {"{k} / {n} 件", "{k} / {n} themes", "{k} / {n} 个主题"},
    [UI_TEXT_THEME_EMPTY] = {"一致するテーマがありません", "No matching themes", "没有匹配的主题"},
    [UI_TEXT_THEME_SAMPLE] = {"Aa", "Aa", "Aa"},
    [UI_TEXT_SETTINGS_THEME] = {"テーマ", "Theme", "主题"},
    [UI_TEXT_SETTINGS_THEME_SYSTEM] = {"OS に従う", "Follow the OS", "跟随系统"},
    [UI_TEXT_SETTINGS_THEME_LIGHT] = {"ライト", "Light", "浅色"},
    [UI_TEXT_SETTINGS_THEME_DARK] = {"ダーク", "Dark", "深色"},
    [UI_TEXT_SETTINGS_LANGUAGE] = {"言語", "Language", "语言"},
    /* 言語の名前は各言語の自称なので 3 列とも同じである（ADR 0032 の決定 7）。 */
    [UI_TEXT_SETTINGS_LANGUAGE_JA] = {"日本語", "日本語", "日本語"},
    [UI_TEXT_SETTINGS_LANGUAGE_EN] = {"English", "English", "English"},
    [UI_TEXT_SETTINGS_LANGUAGE_ZH_HANS] = {"简体中文", "简体中文", "简体中文"},
    [UI_TEXT_SETTINGS_NUMBER] = {"行番号", "Line numbers", "行号"},
    [UI_TEXT_SETTINGS_NUMBER_ON] = {"表示する", "Show", "显示"},
    [UI_TEXT_SETTINGS_NUMBER_OFF] = {"表示しない", "Hide", "隐藏"},
    [UI_TEXT_SETTINGS_VERSION] = {"Version {name}", "Version {name}", "Version {name}"},
    [UI_TEXT_SETTINGS_GUIDANCE] = {"矢印 / Tab 選択 · Enter / Space 採用 · Esc 閉じる",
                                   "Arrows / Tab select · Enter / Space apply · Esc close",
                                   "方向键 / Tab 选择 · Enter / Space 应用 · Esc 关闭"},
    [UI_TEXT_SETTINGS_IMMEDIATE] = {"保存先の変更は次回起動から反映",
                                    "Storage changes apply on next launch",
                                    "保存位置更改将在下次启动时生效"},
    [UI_TEXT_SETTINGS_NUMBER_CHECK] = {"行番号を表示", "Show line numbers", "显示行号"},
    [UI_TEXT_HISTORY_GUIDANCE] = {"1 が最新 / ↑↓ 選択 / Enter 戻す / Esc 閉じる",
                                  "1 is newest / ↑↓ Select / Enter Restore / Esc Close",
                                  "1 为最新 / ↑↓ 选择 / Enter 恢复 / Esc 关闭"},
    /* 履歴の 1 行（ADR 0038 の決定 12）。{n} は版番号・{name} は本文の最初の空でない行。 */
    [UI_TEXT_HISTORY_ROW] = {"{n}  {name}", "{n}  {name}", "{n}  {name}"},
    [UI_TEXT_HISTORY_ROW_UNREADABLE] = {"{n}  （読めません）", "{n}  (cannot be read)",
                                        "{n}  （无法读取）"},
    /* 時刻の付いた行（#1419）。{from} は「YYYY-MM-DD HH:mm」。SAVED はその版が保存された時刻、
     * BEFORE は保存の時刻が分からない版（いちばん古い版）の「この時刻より前」。 */
    [UI_TEXT_HISTORY_ROW_SAVED] = {"{n}  {from}  {name}", "{n}  {from}  {name}",
                                   "{n}  {from}  {name}"},
    [UI_TEXT_HISTORY_ROW_BEFORE] = {"{n}  {from} より前  {name}", "{n}  before {from}  {name}",
                                    "{n}  {from} 之前  {name}"},
    [UI_TEXT_HISTORY_ROW_UNREADABLE_SAVED] = {"{n}  {from}  （読めません）",
                                              "{n}  {from}  (cannot be read)",
                                              "{n}  {from}  （无法读取）"},
    [UI_TEXT_HISTORY_ROW_UNREADABLE_BEFORE] = {"{n}  {from} より前  （読めません）",
                                               "{n}  before {from}  (cannot be read)",
                                               "{n}  {from} 之前  （无法读取）"},
    /* 履歴の面のプレビュー（#1413 / ADR 0131）。{n} はこの版にだけある行（戻すと戻る行）、
     * {k} はいまの本文にだけある行（戻すと消える行）の数。 */
    [UI_TEXT_HISTORY_GUIDANCE_PREVIEW] =
        {"1 が最新 / ↑↓ 選択 / Tab 違い ⇄ 全文 / PgUp PgDn 送り / Enter 戻す / Esc 閉じる",
         "1 is newest / ↑↓ Select / Tab Changes ⇄ Full / PgUp PgDn Scroll / Enter Restore / Esc "
         "Close",
         "1 为最新 / ↑↓ 选择 / Tab 差异 ⇄ 全文 / PgUp PgDn 滚动 / Enter 恢复 / Esc 关闭"},
    [UI_TEXT_HISTORY_PREVIEW_DIFF] = {"いまとの違い（＋ 戻る {n} 行 / − 消える {k} 行）",
                                      "Changes from now (+ {n} restored / − {k} removed)",
                                      "与当前的差异（＋ 恢复 {n} 行 / − 移除 {k} 行）"},
    [UI_TEXT_HISTORY_PREVIEW_FULL] =
        {"この版の全文（＋ はいまの本文に無い行）",
         "This version in full (+ marks lines not in the current text)",
         "此版本全文（＋ 为当前正文中没有的行）"},
    [UI_TEXT_HISTORY_PREVIEW_SAME] = {"いまの本文と同じです", "Same as the current text",
                                      "与当前正文相同"},
    [UI_TEXT_HISTORY_PREVIEW_LARGE] = {"違いが大きいため、全文だけを表示しています",
                                       "Too different to compare; showing the full text only",
                                       "差异过大，仅显示全文"},
    [UI_TEXT_HISTORY_PREVIEW_UNREADABLE] = {"この版は読めません", "This version cannot be read",
                                            "无法读取此版本"},
    [UI_TEXT_APP_LOGO] = {"NENE FOLIO", "NENE FOLIO", "NENE FOLIO"},
    [UI_TEXT_TITLE_CATEGORIES] = {"カテゴリ", "Categories", "分类"},
    /* 見出しの行の説明と、読み上げの数の要素の名前（#1199・ADR0122）。絞り込み中も全体の数。 */
    [UI_TEXT_INDEX_COUNTS] = {"カテゴリ {k} ・ ノート {n}", "Categories {k} · Notes {n}",
                              "分类 {k} ・ 笔记 {n}"},
    [UI_TEXT_PROMPT_PENDING_EXPLANATION] =
        {"「再試行」で同じ名前変更を続けます。「閉じる」は取り消しではありません。",
         "Retry continues the same rename. Close does not cancel it.",
         "“重试”继续同一次重命名。“关闭”不是取消。"},
    [UI_TEXT_PROMPT_PENDING_RENAME] = {"{from} → {to}", "{from} → {to}", "{from} → {to}"},
    [UI_TEXT_PROMPT_TITLE_LEAVE] = {"保存しますか", "Save this note?", "要保存吗？"},
    [UI_TEXT_PROMPT_HINT_LEAVE] =
        {"保存しますか。保存しないと内容は失われます。名前の末尾に .md を補います。",
         "Save this note? Unsaved text will be lost. .md is added to the name.",
         "要保存吗？不保存的话，内容将会丢失。名称末尾会补上 .md。"},
    [UI_TEXT_PROMPT_DISCARD] = {"保存しない(&D)", "&Don't save", "不保存(&D)"},
    [UI_TEXT_PROMPT_TITLE_FIRST_SAVE] = {"名前をつけて保存", "Name and save", "命名并保存"},
    [UI_TEXT_PROMPT_TITLE_SAVE_AS] = {"別名で保存", "Save as", "另存为"},
    [UI_TEXT_PROMPT_TITLE_RENAME] = {"名前を変更", "Rename", "重命名"},
    [UI_TEXT_PROMPT_TITLE_RENAME_CATEGORY] = {"カテゴリ名を変更", "Rename category", "重命名分类"},
    [UI_TEXT_PROMPT_HINT_RENAME_CATEGORY] = {"フォルダと履歴を新しい名前へ移します。",
                                             "Moves the folder and its history to the new name.",
                                             "将文件夹及其历史移到新名称。"},
    [UI_TEXT_PROMPT_HINT_RETRY_RENAME] =
        {"先にこの名前変更を終えます。いま頼んだ操作はまだ始めていません。",
         "Finish this rename first. The action you asked for has not started.",
         "先完成这次重命名。您请求的操作尚未开始。"},
    [UI_TEXT_PROMPT_TITLE_NEW_CATEGORY] = {"新しいカテゴリ", "New category", "新建分类"},
    [UI_TEXT_PROMPT_HINT_PENDING] = {"この名前変更はまだ完了していません。",
                                     "This rename is not finished yet.", "这次重命名尚未完成。"},
    [UI_TEXT_PROMPT_HINT_FIRST_SAVE] = {"名前の末尾に .md を補います。",
                                        ".md is added to the end of the name.",
                                        "名称末尾会补上 .md。"},
    [UI_TEXT_PROMPT_HINT_SAVE_AS] = {"元の保存内容を保ち、別の .md を作ります。",
                                     "Keeps the saved note and creates another .md.",
                                     "保留原有保存内容，另建一个 .md。"},
    [UI_TEXT_PROMPT_HINT_RENAME] = {"md と履歴を新しい名前へ移します。",
                                    "Moves the md and its history to the new name.",
                                    "将 md 与历史移到新名称。"},
    [UI_TEXT_PROMPT_HINT_NEW_CATEGORY] = {"data/ にカテゴリのフォルダを作ります。",
                                          "Creates a folder for the category in data/.",
                                          "在 data/ 中为该分类创建文件夹。"},
    [UI_TEXT_PROMPT_ACCEPT_RETRY] = {"再試行", "Retry", "重试"},
    [UI_TEXT_PROMPT_ACCEPT_SAVE] = {"保存(&S)", "&Save", "保存(&S)"},
    [UI_TEXT_PROMPT_ACCEPT_RENAME] = {"変更", "Rename", "重命名"},
    [UI_TEXT_PROMPT_ACCEPT_CREATE] = {"作成", "Create", "创建"},
    [UI_TEXT_PROMPT_OK] = {"OK", "OK", "确定"},
    [UI_TEXT_PROMPT_CLOSE_PENDING] = {"閉じる", "Close", "关闭"},
    [UI_TEXT_PROMPT_CLOSE_CANCEL] = {"キャンセル(&C)", "&Cancel", "取消(&C)"},
    [UI_TEXT_PROMPT_LABEL_NAME] = {"名前", "Name", "名称"},
    [UI_TEXT_PROMPT_LABEL_CATEGORY] = {"保存先", "Save to", "保存到"},
    [UI_TEXT_APP_NO_MODULE_PATH] = {"実行ファイルの場所が長すぎるか、取得できません。",
                                    "The program path is too long or cannot be read.",
                                    "可执行文件的路径过长或无法获取。"},
    [UI_TEXT_APP_DATA_IN_USE] =
        {"同じ data/ を別の NeNe Folio が使っています。先に閉じてください。",
         "Another NeNe Folio is using the same data/. Close it first.",
         "另一个 NeNe Folio 正在使用同一个 data/。请先关闭它。"},
    [UI_TEXT_APP_RECOVERY_LOCKED] = {"名前変更の復旧記録（data/.rename.json）がありますが、data/ "
                                     "を占有できないので復旧できません。",
                                     "A rename record (data/.rename.json) exists, but data/ "
                                     "cannot be locked, so it cannot be recovered.",
                                     "存在重命名的恢复记录（data/.rename.json），"
                                     "但无法独占 data/，因此无法恢复。"},
    [UI_TEXT_APP_OUT_OF_MEMORY] = {"記憶域が足りません。", "Out of memory.", "内存不足。"},
    [UI_TEXT_APP_NO_WINDOW] = {"窓を作れませんでした。", "Could not create the window.",
                               "无法创建窗口。"},
    /* 本文操作帯と保存状態（#349・ADR0060 の決定 8〜14）。▾は表示だけの記号で UIA 名に入れない。 */
    [UI_TEXT_ACCESSIBLE_OPERATIONS] = {"操作", "Actions", "操作"},
    [UI_TEXT_ACCESSIBLE_NOTE_ACTIONS] = {"ノートの操作", "Note actions", "笔记操作"},
    [UI_TEXT_ACCESSIBLE_BREADCRUMB] = {"{from} / {name}", "{from} / {name}", "{from} / {name}"},
    [UI_TEXT_ACCESSIBLE_BREADCRUMB_UNSAVED] = {"{from} / {name}（未保存）",
                                               "{from} / {name} (unsaved)",
                                               "{from} / {name}（未保存）"},
    [UI_TEXT_STATUS_UNSAVED] = {"未保存の変更があります", "Unsaved changes", "有未保存的更改"},
    [UI_TEXT_STATUS_SAVED] = {"保存済み", "Saved", "已保存"},
    [UI_TEXT_STATUS_NOTE_TIMES] = {"更新 {from}  ·  作成 {to}", "Updated {from}  ·  Created {to}",
                                   "更新 {from}  ·  创建 {to}"},
    [UI_TEXT_STATUS_NOTE_UPDATED] = {"更新 {from}", "Updated {from}", "更新 {from}"},
    [UI_TEXT_STATUS_TIMES_UNAVAILABLE] = {"日時を取得できません", "File times unavailable",
                                          "无法获取文件时间"},
    [UI_TEXT_STATUS_KEYS] = {"{from} ヘルプ  ·  {to} コマンド", "{from} Help  ·  {to} Commands",
                             "{from} 帮助  ·  {to} 命令"},
    [UI_TEXT_STATUS_HELP] = {"{from} ヘルプ", "{from} Help", "{from} 帮助"},
    [UI_TEXT_STATUS_CONTENT] = {"{name}  |  {from}", "{name}  |  {from}", "{name}  |  {from}"},
    [UI_TEXT_STATUS_TASKS] = {"タスク  進行中 {from}  保留 {to}  完了 {name}",
                              "Tasks  In progress {from}  On hold {to}  Done {name}",
                              "任务  进行中 {from}  暂缓 {to}  已完成 {name}"},
    [UI_TEXT_STATUS_WITH_TASKS] = {"{name}  ·  {from}", "{name}  ·  {from}", "{name}  ·  {from}"},
    [UI_TEXT_TASK_LIST_BADGE] = {"タスク", "Tasks", "任务"},
    [UI_TEXT_ACCESSIBLE_WITH_BADGE] = {"{name}（{from}）", "{name} ({from})", "{name}（{from}）"},
    [UI_TEXT_NOTIFY_SAVED] = {"保存しました", "Saved.", "已保存。"},
    [UI_TEXT_TOOLTIP_HELP] = {"ヘルプとコマンド一覧（F1 / Ctrl+P）",
                              "Help and command list (F1 / Ctrl+P)",
                              "帮助和命令列表（F1 / Ctrl+P）"},
    [UI_TEXT_TOOLTIP_NEW_NOTE] = {"新しいノート — {name}へ（{from}）",
                                  "New note — in {name} ({from})",
                                  "新建笔记 — 放入{name}（{from}）"},
    [UI_TEXT_NEW_NOTE_NO_CATEGORY] = {"カテゴリがありません。先にカテゴリを作ります",
                                      "There are no categories. Create a category first",
                                      "没有分类。请先创建分类"},
    [UI_TEXT_EMPTY_HEADING] = {"ノートが選ばれていません", "No note is selected", "未选择笔记"},
    [UI_TEXT_EMPTY_BODY] = {"左の一覧からノートを選ぶか、新しいノートを作ります",
                            "Choose a note from the list on the left, or create a new note",
                            "从左侧列表选择笔记，或新建笔记"},
    /* キーの名前は、キーの割り当ての表から差し込む（{from} は検索、{to} はヘルプ・#1253）。 */
    [UI_TEXT_EMPTY_KEYS] = {"すべてのノートを検索: {from} ／ ヘルプ: {to}",
                            "Search all notes: {from} / Help: {to}",
                            "搜索全部笔记: {from} ／ 帮助: {to}"},
    [UI_TEXT_COMMAND_CAPTION] = {"{name}", "{name}", "{name}"},
    [UI_TEXT_COMMAND_INPUT_CAPTION] = {"{name}…", "{name}…", "{name}…"},
    [UI_TEXT_MENU_ACCESS_CAPTION] = {"{name} ({from})", "{name} ({from})", "{name} ({from})"},
    [UI_TEXT_KEY_SAVE_AS] = {"Ctrl+Shift+S", "Ctrl+Shift+S", "Ctrl+Shift+S"},
    [UI_TEXT_KEY_RENAME] = {"F2", "F2", "F2"},
    [UI_TEXT_KEY_PALETTE] = {"Ctrl+P", "Ctrl+P", "Ctrl+P"},
    [UI_TEXT_KEY_TOGGLE_MODE] = {"Ctrl+E", "Ctrl+E", "Ctrl+E"},
    [UI_TEXT_KEY_OPERATIONS] = {"Ctrl+M", "Ctrl+M", "Ctrl+M"},
    [UI_TEXT_KEY_FILTER] = {"Ctrl+Shift+F", "Ctrl+Shift+F", "Ctrl+Shift+F"},
    [UI_TEXT_KEY_DISCOVER] = {"Ctrl+O", "Ctrl+O", "Ctrl+O"},
    [UI_TEXT_KEY_SETTINGS] = {"Ctrl+,", "Ctrl+,", "Ctrl+,"},
    [UI_TEXT_KEY_SEARCH_FORWARD] = {"F3", "F3", "F3"},
    [UI_TEXT_KEY_SEARCH_BACKWARD] = {"Shift+F3", "Shift+F3", "Shift+F3"},
    [UI_TEXT_KEY_SEARCH_NEXT] = {"Enter", "Enter", "Enter"},
    [UI_TEXT_KEY_SEARCH_PREVIOUS] = {"Shift+Enter", "Shift+Enter", "Shift+Enter"},
    [UI_TEXT_KEY_SUBSTITUTE] = {":%s", ":%s", ":%s"},
    [UI_TEXT_FAILURE_COMMAND_NOTE_REQUIRED] = {"「{name}」はノートを開くと使えます。",
                                               "Open a note to use {name}.",
                                               "打开笔记后即可使用“{name}”。"},
    [UI_TEXT_NOTIFY_NOTE_REMOVED] = {"「{name}」を一覧から除きました。",
                                     "Removed {name} from the list.", "已将“{name}”从列表中移除。"},
    [UI_TEXT_HELP_RECYCLE] =
        {"ごみ箱へ移せたノートは Windows のごみ箱から戻せます。",
         "Notes moved to the Recycle Bin can be restored from the Windows Recycle Bin.",
         "移入回收站的笔记可以从 Windows 回收站还原。"},
    [UI_TEXT_TOOLTIP_HELP_KEYS] = {"ヘルプとコマンド一覧（{from} / {to}）",
                                   "Help and command list ({from} / {to})",
                                   "帮助和命令列表（{from} / {to}）"},
    [UI_TEXT_MENU_SCROLL_UP] = {"上に項目があります", "More items above", "上方还有项目"},
    [UI_TEXT_MENU_SCROLL_DOWN] = {"下に項目があります", "More items below", "下方还有项目"},

    [UI_TEXT_KEY_CONTEXT_MENU] = {"Shift+F10", "Shift+F10", "Shift+F10"},
    [UI_TEXT_KEY_APPS] = {"Apps", "Apps", "Apps"},
    [UI_TEXT_MENU_LOCAL_KEY] = {"{name}（メニュー内）", "{name} (menu)", "{name}（菜单内）"},

    [UI_TEXT_FAILURE_NAME_UNCHANGED] = {"同じ名前です。", "The name is unchanged.", "名称相同。"},
    [UI_TEXT_PROMPT_NAME_EMPTY] = {"名前を入力してください。", "Enter a name.", "请输入名称。"},
    [UI_TEXT_PROMPT_TITLE_UNTITLED] = {"無題のノート", "Untitled note", "无标题笔记"},
    [UI_TEXT_PROMPT_CATEGORY_READONLY] = {"{name}（変更できません）", "{name} (cannot be changed)",
                                          "{name}（无法更改）"},
    [UI_TEXT_FAILURE_COMMAND_REASON] = {"{name}\r\n{from}", "{name}\r\n{from}", "{name}\r\n{from}"},
    [UI_TEXT_STATUS_REPLACE_COUNT_ONLY] = {"{k} 件", "{k} matches", "{k} 处"},
    [UI_TEXT_HELP_TAB_COMMANDS] = {"操作", "Actions", "操作"},
    [UI_TEXT_HELP_TAB_KEYS] = {"キー", "Keys", "按键"},
    [UI_TEXT_HELP_GROUP_NOTE] = {"ノート", "Note", "笔记"},
    [UI_TEXT_HELP_GROUP_CATEGORY] = {"カテゴリ", "Category", "分类"},
    [UI_TEXT_HELP_GROUP_LAYOUT] = {"表示", "View", "显示"},
    [UI_TEXT_HELP_GROUP_APP] = {"アプリ", "App", "应用"},
    [UI_TEXT_HELP_GROUP_QUIT] = {"終了", "Quit", "退出"},
    [UI_TEXT_MENU_EX_HINT] = {":{name}", ":{name}", ":{name}"},
    [UI_TEXT_STORAGE_ENTRY] = {"ノートの保存先…", "Note storage…", "笔记保存位置…"},
    [UI_TEXT_STORAGE_TITLE] = {"ノートの保存先", "Note storage", "笔记保存位置"},
    [UI_TEXT_STORAGE_CURRENT] = {"現在の保存先", "Current folder", "当前文件夹"},
    [UI_TEXT_STORAGE_NEXT] = {"次回起動の保存先", "Folder for next launch", "下次启动的文件夹"},
    [UI_TEXT_STORAGE_FIRST_HINT] = {"ノートを保存するフォルダーを選んでください。",
                                    "Choose a folder for your notes.", "请选择笔记的保存文件夹。"},
    [UI_TEXT_STORAGE_RUNTIME_HINT] =
        {"変更は次回起動から反映します。既存のノートは移動しません。",
         "Changes take effect on the next launch. Existing notes will stay where they are.",
         "更改将在下次启动时生效。现有笔记不会被移动。"},
    [UI_TEXT_STORAGE_BROWSE] = {"参照…", "Browse…", "浏览…"},
    [UI_TEXT_STORAGE_DEFAULT] = {"既定の場所", "Default folder", "默认文件夹"},
    [UI_TEXT_STORAGE_ACCEPT] = {"次回から使う", "Use on next launch", "下次启动时使用"},
    [UI_TEXT_STORAGE_FIRST_ACCEPT] = {"この場所を使う", "Use this folder", "使用此文件夹"},
    [UI_TEXT_STORAGE_PENDING] = {"保存先の変更は次回起動から有効です。",
                                 "The new folder will be used on the next launch.",
                                 "新的保存位置将在下次启动时使用。"},
    [UI_TEXT_STORAGE_INVALID_PATH] =
        {"フォルダーの絶対パスを入力してください。相対パスや「..」は使えません。",
         "Enter an absolute folder path. Relative paths and '..' are not supported.",
         "请输入文件夹的绝对路径。不支持相对路径和“..”。"},
    [UI_TEXT_STORAGE_LOCATION_UNAVAILABLE] =
        {"保存先の初期位置を取得できませんでした。",
         "The default storage location could not be determined.", "无法获取默认保存位置。"},
    [UI_TEXT_STORAGE_DIRECTORY_MISSING] =
        {"保存先が見つかりません。接続を確認するか、使う場所を選んでください。",
         "The folder is missing. Check its connection or choose another location.",
         "找不到保存文件夹。请检查连接或选择其他位置。"},
    [UI_TEXT_STORAGE_DIRECTORY_UNREADABLE] =
        {"このフォルダーを読み取れません。権限と接続を確認してください。",
         "This folder cannot be read. Check permissions and the connection.",
         "无法读取此文件夹。请检查权限和连接。"},
    [UI_TEXT_STORAGE_DIRECTORY_UNWRITABLE] =
        {"このフォルダーへ保存できません。書き込み権限と親フォルダーを確認してください。",
         "This folder is not writable. Check write permissions and its parent folder.",
         "无法写入此文件夹。请检查写入权限和上级文件夹。"},
    [UI_TEXT_STORAGE_DIRECTORY_IN_USE] =
        {"この保存先は別のNeNe Folioが使用中です。閉じてから選び直してください。",
         "Another NeNe Folio is using this folder. Close it before choosing the folder again.",
         "另一个NeNe Folio正在使用此文件夹。请先关闭它，再重新选择。"},
    [UI_TEXT_STORAGE_SETTINGS_UNREADABLE] =
        {"nenefolio-startup.jsonを読み取れません。起動設定の権限を確認してください。",
         "nenefolio-startup.json cannot be read. Check its permissions.",
         "无法读取nenefolio-startup.json。请检查权限。"},
    [UI_TEXT_STORAGE_SETTINGS_MALFORMED] =
        {"nenefolio-startup.jsonの形式が不正です。ファイルを保全して修復してください。",
         "nenefolio-startup.json is invalid. Preserve the file before repairing it.",
         "nenefolio-startup.json格式无效。请保留文件后再修复。"},
    [UI_TEXT_STORAGE_SETTINGS_UNSUPPORTED] =
        {"nenefolio-startup.jsonは未対応の版です。対応する新しいNeNe Folioで開いてください。",
         "This version of nenefolio-startup.json is not supported. Use a compatible newer NeNe "
         "Folio.",
         "不支持此版本的nenefolio-startup.json。请使用兼容的新版NeNe Folio。"},
    [UI_TEXT_STORAGE_SETTINGS_STORE_FAILED] =
        {"保存先の設定を書き込めませんでした。以前の設定を保っています。",
         "The storage setting could not be saved. The previous setting is unchanged.",
         "无法保存存储设置。原设置未更改。"},
    [UI_TEXT_STORAGE_SETTINGS_CHANGED] =
        {"別の起動中アプリが保存先設定を変更しました。上書きせず、再起動して読み直してください。",
         "Another running instance changed the storage setting. Restart to reload it; it was not "
         "overwritten.",
         "另一个实例更改了保存位置。未覆盖该设置，请重启以重新读取。"},
    [UI_TEXT_STORAGE_PICKER_FAILED] =
        {"フォルダー選択を開けませんでした。パスを直接入力できます。",
         "The folder picker could not be opened. You can enter the path directly.",
         "无法打开文件夹选择窗口。可以直接输入路径。"},
    /* 「このアプリについて」（ADR0097）。固有名とファイル名は訳さない。 */
    [UI_TEXT_ABOUT_ENTRY] = {"このアプリについて…", "About this app…", "关于本应用…"},
    [UI_TEXT_ABOUT_TITLE] = {"このアプリについて", "About this app", "关于本应用"},
    [UI_TEXT_ABOUT_DESCRIPTION] = {"手元のフォルダーに置く Markdown ノート。",
                                   "Markdown notes that stay in your own folder.",
                                   "保存在自己目录中的 Markdown 笔记。"},
    [UI_TEXT_ABOUT_LICENSE_HEADING] = {"ライセンス", "License", "许可"},
    [UI_TEXT_ABOUT_LICENSE] = {"MIT License © 2026 HideyukiMORI", "MIT License © 2026 HideyukiMORI",
                               "MIT License © 2026 HideyukiMORI"},
    [UI_TEXT_ABOUT_FONTS] =
        {"同梱書体 Noto Sans JP / SC・IBM Plex Mono は SIL Open Font License 1.1 です。",
         "Bundled fonts Noto Sans JP / SC and IBM Plex Mono are under the SIL Open Font License "
         "1.1.",
         "随附字体 Noto Sans JP / SC、IBM Plex Mono 采用 SIL Open Font License 1.1。"},
    [UI_TEXT_ABOUT_NOTICES] =
        {"配色の出典と各ライセンスの全文は、同梱の THIRD_PARTY_NOTICES.txt と fonts "
         "フォルダーにあります。",
         "Theme color sources and full license texts are in the bundled "
         "THIRD_PARTY_NOTICES.txt and the fonts folder.",
         "配色来源与各许可全文见随附的 THIRD_PARTY_NOTICES.txt 和 fonts 目录。"},
    [UI_TEXT_ABOUT_LINKS_HEADING] = {"リンク", "Links", "链接"},
    [UI_TEXT_ABOUT_LINK_REPOSITORY] = {"GitHub", "GitHub", "GitHub"},
    [UI_TEXT_ABOUT_LINK_RELEASES] = {"リリース", "Releases", "发布"},
    [UI_TEXT_ABOUT_LINK_STORE] = {"Microsoft Store", "Microsoft Store", "Microsoft Store"},
    [UI_TEXT_ABOUT_LINK_ISSUES] = {"不具合の報告", "Report an issue", "报告问题"},
    [UI_TEXT_ABOUT_LINKS_HINT] = {"リンクは既定のブラウザーで開きます。",
                                  "Links open in your default browser.",
                                  "链接将在默认浏览器中打开。"},
};

/* 置換子の綴り。**並びが意味を決める**: 先頭の 3 つが数（k / n / offset）、残りが文字列
 * （name / from / to）。表の文言に現れてよい `{` はこの 6 つだけで、単体が全 ID を回して固定する。
 */
static const char *_Nonnull const placeholders[] = {"{k}",    "{n}",    "{offset}",
                                                    "{name}", "{from}", "{to}"};

constexpr size_t placeholder_count = sizeof placeholders / sizeof placeholders[0];
constexpr size_t placeholder_numbers = 3;
/* 10 進の桁を組む場所。size_t は 20 桁で足りる（append_number と同じ見積り）。 */
constexpr size_t digit_capacity = 20;

const char *_Nonnull ui_text_line(enum ui_text id, enum folio_language language)
{
    /* 行が ID・列が言語。どちらも閉じた列挙なので表の外へは落ちない（決定 2）。 */
    return catalog[id][language];
}

/* out が nullptr なら数えるだけ。書く量と数える量が同じ道を通る（note_replace と同じ 2 段）。 */
static size_t put(char *_Nullable out, size_t at, const char *_Nonnull bytes, size_t length)
{
    if (out != nullptr)
    {
        memcpy(out + at, bytes, length);
    }
    return at + length;
}

/* 10 進・先頭のゼロ無し・桁区切り無し・0 は "0"（append_number と同じ規則・決定 3）。 */
static size_t put_number(char *_Nullable out, size_t at, size_t value)
{
    char digits[digit_capacity];
    size_t count = 0;
    do
    {
        digits[count] = (char)('0' + value % 10);
        count += 1;
        value /= 10;
    } while (value > 0 && count < digit_capacity);
    char ordered[digit_capacity];
    for (size_t index = 0; index < count; ++index)
    {
        ordered[index] = digits[count - 1 - index];
    }
    return put(out, at, ordered, count);
}

static size_t number_of(const struct ui_text_request *_Nonnull request, size_t index)
{
    if (index == 0)
    {
        return request->k;
    }
    return index == 1 ? request->n : request->offset;
}

static const char *_Nonnull text_of(const struct ui_text_request *_Nonnull request, size_t index)
{
    const char *_Nullable value = request->name;
    if (index == placeholder_numbers + 1)
    {
        value = request->from;
    }
    if (index == placeholder_numbers + 2)
    {
        value = request->to;
    }
    return value == nullptr ? "" : value;
}

/* at の位置で始まる置換子。無ければ placeholder_count。 */
static size_t placeholder_at(const char *_Nonnull line, size_t at)
{
    for (size_t index = 0; index < placeholder_count; ++index)
    {
        if (strncmp(line + at, placeholders[index], strlen(placeholders[index])) == 0)
        {
            return index;
        }
    }
    return placeholder_count;
}

static size_t put_value(char *_Nullable out, size_t at,
                        const struct ui_text_request *_Nonnull request, size_t index)
{
    if (index < placeholder_numbers)
    {
        return put_number(out, at, number_of(request, index));
    }
    const char *_Nonnull value = text_of(request, index);
    return put(out, at, value, strlen(value));
}

/* 表の文言を左から 1 パスでたどる。埋めた内容は二度と読まない（決定 3）。 */
static size_t sweep(const struct ui_text_request *_Nonnull request, char *_Nullable out)
{
    const char *_Nonnull line = ui_text_line(request->id, request->language);
    size_t written = 0;
    size_t at = 0;
    while (line[at] != '\0')
    {
        size_t index = line[at] == '{' ? placeholder_at(line, at) : placeholder_count;
        if (index == placeholder_count)
        {
            written = put(out, written, line + at, 1);
            at += 1;
            continue;
        }
        written = put_value(out, written, request, index);
        at += strlen(placeholders[index]);
    }
    return written;
}

enum ui_text_format_outcome ui_text_format(const struct ui_text_request *_Nonnull request,
                                           char *_Nonnull out, size_t capacity)
{
    size_t needed = sweep(request, nullptr);
    if (capacity == 0)
    {
        return UI_TEXT_FORMAT_TOO_LONG;
    }
    if (needed + 1 > capacity)
    {
        out[0] = '\0';
        return UI_TEXT_FORMAT_TOO_LONG;
    }
    out[sweep(request, out)] = '\0';
    return UI_TEXT_FORMAT_READY;
}
