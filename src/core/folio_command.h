/* Ex・操作パレット・既存ショートカットが共有する安定した操作 ID と登録表（ADR 0016）。
 * 表示名と Ex 別名は同じ静的な登録表から読み、UI は ID だけを実行する。
 * command 引数にはこの列挙型の値だけを渡す。文字入力は parse で検証し、整数から作らない。 */
#ifndef NENEFOLIO_FOLIO_COMMAND_H
#define NENEFOLIO_FOLIO_COMMAND_H

#include "ex_substitute.h"
#include "folio_argument_kind.h"
#include "folio_command_scope.h"
#include "folio_language.h"
#include "folio_option.h"
#include "folio_theme_choice.h"
#include "ui_text_format_outcome.h"

#include <stddef.h>

enum folio_command : unsigned char
{
    FOLIO_COMMAND_SAVE,

    FOLIO_COMMAND_QUIT,
    FOLIO_COMMAND_SAVE_QUIT,
    FOLIO_COMMAND_FORCE_QUIT,
    FOLIO_COMMAND_HELP,
    FOLIO_COMMAND_EDIT,
    FOLIO_COMMAND_VIEW,
    FOLIO_COMMAND_NEW,
    FOLIO_COMMAND_SAVE_AS,
    FOLIO_COMMAND_RENAME,
    FOLIO_COMMAND_FIND,
    FOLIO_COMMAND_SET,
    FOLIO_COMMAND_TOGGLE_NUMBER,
    FOLIO_COMMAND_REPLACE,         /* 置換の欄を開く（ADR 0028 の決定 8(a)） */
    FOLIO_COMMAND_SUBSTITUTE,      /* `:%s/…/…/[g]` を欄を開かず直接適用する（決定 8(b)） */
    FOLIO_COMMAND_SETTINGS,        /* 設定画面を開く（ADR 0031 の決定 7・8(b)） */
    FOLIO_COMMAND_DISCARD_EDITS,   /* 編集を破棄して保存済みの本文に戻す（ADR 0016 の補正 4） */
    FOLIO_COMMAND_HISTORY,         /* 履歴の一覧を開き、選んだ版を編集中の本文へ戻す（ADR 0038） */
    FOLIO_COMMAND_NEW_CATEGORY,    /* カテゴリを作る。引数が無ければ名前入力面を開く（ADR 0039） */
    FOLIO_COMMAND_TRASH_NOTE,      /* 名前付きの文書をごみ箱へ移す（ADR 0039 の補正 4） */
    FOLIO_COMMAND_DELETE_CATEGORY, /* 空カテゴリを削除する（ADR 0039 の補正 6） */
    FOLIO_COMMAND_RENAME_CATEGORY, /* 明示対象のカテゴリ名を変更する（ADR0041） */
    FOLIO_COMMAND_LAYOUT_DRAWER,
    FOLIO_COMMAND_LAYOUT_BOTH,
    FOLIO_COMMAND_LAYOUT_NOTE,
    FOLIO_COMMAND_IMPORT,
    FOLIO_COMMAND_EXPORT_NOTE,
    FOLIO_COMMAND_EXPORT_CATEGORY,
    FOLIO_COMMAND_EXPORT_ALL,
    FOLIO_COMMAND_TOGGLE_MINIMAP,
    FOLIO_COMMAND_TOGGLE_FAVORITE,
    FOLIO_COMMAND_TOGGLE_FAVORITES_ONLY,
    FOLIO_COMMAND_TOGGLE_FAVORITES_FIRST,
    FOLIO_COMMAND_EDIT_TAGS,
    FOLIO_COMMAND_FILTER_TAGS,
    FOLIO_COMMAND_MANAGE_TAGS,
    FOLIO_COMMAND_DISCOVER_NOTES,
    /* #941: 開いているノートを別のカテゴリへ移す。移動先は面で選ぶ。 */
    FOLIO_COMMAND_MOVE_NOTE,
    /* #975 / ADR0114: 閲覧表示の横の「見出し」の欄を開く・閉じる。 */
    FOLIO_COMMAND_TOGGLE_OUTLINE,
    /* #1264: ノートの上部（題・タグ・道具の行）を畳む・戻す。設定に覚える。 */
    FOLIO_COMMAND_TOGGLE_NOTE_HEADER,
    /* #1388: 左の欄のカテゴリを、すべて畳む・すべて開く。開いているノートは変えない。 */
    FOLIO_COMMAND_COLLAPSE_ALL,
    FOLIO_COMMAND_EXPAND_ALL,
    /* #1417: いまの行のブックマークを付け外しする（ADR 0132）。 */
    FOLIO_COMMAND_TOGGLE_BOOKMARK,
    /* #1425: ブックマークの一覧＋プレビューの面を開く（ADR 0132）。 */
    FOLIO_COMMAND_BOOKMARKS,
    /* #1447: 前に見ていた所へ戻る・戻った所から進む（ADR 0134）。 */
    FOLIO_COMMAND_GO_BACK,
    FOLIO_COMMAND_GO_FORWARD,
    /* #1381 / ADR0125: ノートの .md を選んだ状態でエクスプローラーを開く。 */
    FOLIO_COMMAND_REVEAL_NOTE,
    /* #1381 / ADR0125: カテゴリのフォルダーをエクスプローラーで開く。 */
    FOLIO_COMMAND_REVEAL_CATEGORY,
    /* #1504 / ADR 0136: 窓を全画面にする・全画面を終える。 */
    FOLIO_COMMAND_TOGGLE_FULLSCREEN,
    /* #1517 / ADR0137 decision 3: the task on the caret's line, done or back in progress. */
    FOLIO_COMMAND_TOGGLE_TASK,
    /* #1517: the task on the caret's line, on hold. */
    FOLIO_COMMAND_HOLD_TASK,
    /* #1517 / ADR0137 decision 1: make the current note a task list, or an ordinary note again. */
    FOLIO_COMMAND_TOGGLE_TASK_LIST,
    /* #1518 / ADR0137 decision 4: the agenda of every task list's tasks, in the note's place. */
    FOLIO_COMMAND_AGENDA,
    /* #1543 / ADR0137 decision 9: the archive of the note. */
    FOLIO_COMMAND_OPEN_ARCHIVE,
    /* #1544 / ADR0137 decision 6: the note's done tasks go to its archive, after a confirmation. */
    FOLIO_COMMAND_TIDY_TASKS,
    /* #1544: the last putting away is undone, while it still can be. */
    FOLIO_COMMAND_UNDO_TIDY,
    /* #1622 / ADR0137 decision 16: the guide of a task list's writing, over the note. */
    FOLIO_COMMAND_TASK_GUIDE,
    FOLIO_COMMAND_WINDOW_ADJUSTMENT,

};

/* 命令の数。末尾に命令を足したら、ここも末尾の名前へ替える。folio_command.c の表は
 * static_assert でこの数と行の数を合わせる（#1517 のレビュー）。 */
constexpr size_t folio_command_total = (size_t)FOLIO_COMMAND_WINDOW_ADJUSTMENT + 1;

[[nodiscard]] size_t folio_command_count(void);
/* index は 0 <= index < folio_command_count()。 */
[[nodiscard]] enum folio_command folio_command_at(size_t index);
/* 日本語の表示名。#38 で同じ ID の翻訳表へ移す。 */
[[nodiscard]] const char *_Nonnull folio_command_label(enum folio_command command,
                                                       enum folio_language language);
/* GUI専用操作は0個。未実装という意味ではない（ADR 0018）。 */
[[nodiscard]] size_t folio_command_alias_count(enum folio_command command);
/* index は 0 <= index < folio_command_alias_count(command)。 */
[[nodiscard]] const char *_Nonnull folio_command_alias(enum folio_command command, size_t index);
/* 登録表の別名を解釈。名前引数を許す操作は閉じた集合で決め、その開始位置を返す。無しならlength。
 * 名前の途中/末尾の空白は保持し、名前型で検証する（ADR0020）。 */
[[nodiscard]] bool folio_command_parse(const char *_Nonnull text, size_t length,
                                       enum folio_command *_Nonnull out, size_t *_Nonnull argument);
/* パレットの絞り込み。空なら全件。表示名または Ex 別名の部分一致。 */
[[nodiscard]] bool folio_command_matches(enum folio_command command, const char *_Nonnull text,
                                         size_t length, enum folio_language language);
/* 操作パレットと「操作」メニューに出す操作か（ADR 0016 の決定 1 / ADR 0018 の決定 2 の補正）。
 * 引数を渡せない面なので、語を要る Ex の文法（`:set`）だけが偽になる。
 * 新しい操作を足すたびに閉じた switch が決めさせる。 */
[[nodiscard]] bool folio_command_listed(enum folio_command command);
/* パレットの箱の高さを決める、出す操作の数（ADR 0026 の補正 9）。
 * 登録表の総数ではないので、出さない操作を足しても箱に空の行が増えない。 */
[[nodiscard]] size_t folio_command_listed_count(void);
/* `:set` の語を解く（ADR 0026 の決定 8）。空白で切った 1 語の完全一致だけを受ける。
 * 語なし・未知の語・余計な語があれば false で out は触らない。 */
[[nodiscard]] bool folio_command_parse_option(const char *_Nonnull text, size_t length,
                                              enum folio_option *_Nonnull out);
/* theme=<ID> uses the same fixed identifier catalog as settings.json (ADR0049). */
[[nodiscard]] bool folio_command_parse_theme(const char *_Nonnull text, size_t length,
                                             enum folio_theme_choice *_Nonnull out);
/* `:%s` の後ろを解く（ADR 0028 の決定 8(b)）。text は folio_command_parse が返した argument の
 * 位置から渡す。区切りは `/` だけで、`\` の次の 1 文字は区切りにならない（`\/` はそのまま残す）。
 * 旗は `g` だけ。区切りの不足・空のパターン・知らない旗は false で out は触らない。 */
[[nodiscard]] bool folio_command_parse_substitute(const char *_Nonnull text, size_t length,
                                                  struct ex_substitute *_Nonnull out);

/* 引数なしGUI入口の属性と、全ての一覧が共有する装飾済みの名前（ADR0060）。 */
[[nodiscard]] enum folio_command_scope folio_command_scope(enum folio_command command);
[[nodiscard]] bool folio_command_destructive(enum folio_command command);
[[nodiscard]] bool folio_command_needs_input(enum folio_command command);
[[nodiscard]] enum ui_text_format_outcome folio_command_caption(enum folio_command command,
                                                                enum folio_language language,
                                                                char *_Nonnull out,
                                                                size_t capacity);

#endif
