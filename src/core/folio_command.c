#include "folio_command.h"

#include "ascii_fold.h"
#include "ui_text.h"
#include "ui_text_request.h"

#include <string.h>

constexpr size_t alias_limit = 2;

static const struct
{
    enum folio_command command;
    enum ui_text label;
    size_t aliases;
    const char *_Nonnull names[alias_limit];
    /* #1517: where the command acts and what it takes. Every row names both, so a missing one
     * fails -Wmissing-field-initializers; two exhaustive switches no longer fit C-012. */
    enum folio_command_scope scope;
    enum folio_argument_kind argument;
} catalog[] = {
    [FOLIO_COMMAND_DISCOVER_NOTES] = {FOLIO_COMMAND_DISCOVER_NOTES,
                                      UI_TEXT_COMMAND_DISCOVER_NOTES,
                                      0,
                                      {"", ""},
                                      FOLIO_COMMAND_SCOPE_APP,
                                      FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_MOVE_NOTE] = {FOLIO_COMMAND_MOVE_NOTE,
                                 UI_TEXT_COMMAND_MOVE_NOTE,
                                 0,
                                 {"", ""},
                                 FOLIO_COMMAND_SCOPE_NOTE,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_MANAGE_TAGS] = {FOLIO_COMMAND_MANAGE_TAGS,
                                   UI_TEXT_COMMAND_MANAGE_TAGS,
                                   0,
                                   {"", ""},
                                   FOLIO_COMMAND_SCOPE_APP,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EDIT_TAGS] = {FOLIO_COMMAND_EDIT_TAGS,
                                 UI_TEXT_COMMAND_EDIT_TAGS,
                                 0,
                                 {"", ""},
                                 FOLIO_COMMAND_SCOPE_NOTE,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_FILTER_TAGS] = {FOLIO_COMMAND_FILTER_TAGS,
                                   UI_TEXT_COMMAND_FILTER_TAGS,
                                   0,
                                   {"", ""},
                                   FOLIO_COMMAND_SCOPE_APP,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_IMPORT] = {FOLIO_COMMAND_IMPORT,
                              UI_TEXT_COMMAND_IMPORT,
                              0,
                              {"", ""},
                              FOLIO_COMMAND_SCOPE_CATEGORY,
                              FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EXPORT_NOTE] = {FOLIO_COMMAND_EXPORT_NOTE,
                                   UI_TEXT_COMMAND_EXPORT_NOTE,
                                   0,
                                   {"", ""},
                                   FOLIO_COMMAND_SCOPE_NOTE,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EXPORT_CATEGORY] = {FOLIO_COMMAND_EXPORT_CATEGORY,
                                       UI_TEXT_COMMAND_EXPORT_CATEGORY,
                                       0,
                                       {"", ""},
                                       FOLIO_COMMAND_SCOPE_CATEGORY,
                                       FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EXPORT_ALL] = {FOLIO_COMMAND_EXPORT_ALL,
                                  UI_TEXT_COMMAND_EXPORT_ALL,
                                  0,
                                  {"", ""},
                                  FOLIO_COMMAND_SCOPE_APP,
                                  FOLIO_ARGUMENT_NONE},

    [FOLIO_COMMAND_SAVE] = {FOLIO_COMMAND_SAVE,
                            UI_TEXT_COMMAND_SAVE,
                            2,
                            {"w", "write"},
                            FOLIO_COMMAND_SCOPE_NOTE,
                            FOLIO_ARGUMENT_NAME},
    [FOLIO_COMMAND_QUIT] = {FOLIO_COMMAND_QUIT,
                            UI_TEXT_COMMAND_QUIT,
                            2,
                            {"q", "quit"},
                            FOLIO_COMMAND_SCOPE_QUIT,
                            FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_SAVE_QUIT] = {FOLIO_COMMAND_SAVE_QUIT,
                                 UI_TEXT_COMMAND_SAVE_QUIT,
                                 2,
                                 {"wq", "x"},
                                 FOLIO_COMMAND_SCOPE_QUIT,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_FORCE_QUIT] = {FOLIO_COMMAND_FORCE_QUIT,
                                  UI_TEXT_COMMAND_FORCE_QUIT,
                                  1,
                                  {"q!", ""},
                                  FOLIO_COMMAND_SCOPE_QUIT,
                                  FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_HELP] = {FOLIO_COMMAND_HELP,
                            UI_TEXT_COMMAND_HELP,
                            2,
                            {"help", "h"},
                            FOLIO_COMMAND_SCOPE_APP,
                            FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EDIT] = {FOLIO_COMMAND_EDIT,
                            UI_TEXT_COMMAND_EDIT,
                            1,
                            {"startinsert", ""},
                            FOLIO_COMMAND_SCOPE_NOTE,
                            FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_VIEW] = {FOLIO_COMMAND_VIEW,
                            UI_TEXT_COMMAND_VIEW,
                            0,
                            {"", ""},
                            FOLIO_COMMAND_SCOPE_NOTE,
                            FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_NEW] = {FOLIO_COMMAND_NEW,
                           UI_TEXT_COMMAND_NEW,
                           1,
                           {"enew", ""},
                           FOLIO_COMMAND_SCOPE_NOTE,
                           FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_SAVE_AS] = {FOLIO_COMMAND_SAVE_AS,
                               UI_TEXT_COMMAND_SAVE_AS,
                               1,
                               {"saveas", ""},
                               FOLIO_COMMAND_SCOPE_NOTE,
                               FOLIO_ARGUMENT_NAME},
    [FOLIO_COMMAND_RENAME] = {FOLIO_COMMAND_RENAME,
                              UI_TEXT_COMMAND_RENAME,
                              1,
                              {"rename", ""},
                              FOLIO_COMMAND_SCOPE_NOTE,
                              FOLIO_ARGUMENT_NAME},
    /* GUI 専用操作（ADR 0018）。`/` `?` `n` `N` と Ctrl+F が同じ ID を実行する（ADR 0023）。 */
    [FOLIO_COMMAND_FIND] = {FOLIO_COMMAND_FIND,
                            UI_TEXT_COMMAND_FIND,
                            0,
                            {"", ""},
                            FOLIO_COMMAND_SCOPE_NOTE,
                            FOLIO_ARGUMENT_NONE},
    /* 語を要る Ex の文法（ADR 0026 の決定 8）。パレットとメニューには出ない。 */
    [FOLIO_COMMAND_SET] = {FOLIO_COMMAND_SET,
                           UI_TEXT_COMMAND_SET,
                           2,
                           {"set", "se"},
                           FOLIO_COMMAND_SCOPE_APP,
                           FOLIO_ARGUMENT_OPTION},
    [FOLIO_COMMAND_TOGGLE_FAVORITE] = {FOLIO_COMMAND_TOGGLE_FAVORITE,
                                       UI_TEXT_COMMAND_TOGGLE_FAVORITE,
                                       1,
                                       {"favorite", ""},
                                       FOLIO_COMMAND_SCOPE_NOTE,
                                       FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_FAVORITES_ONLY] = {FOLIO_COMMAND_TOGGLE_FAVORITES_ONLY,
                                             UI_TEXT_COMMAND_TOGGLE_FAVORITES_ONLY,
                                             1,
                                             {"favorites", ""},
                                             FOLIO_COMMAND_SCOPE_APP,
                                             FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_FAVORITES_FIRST] = {FOLIO_COMMAND_TOGGLE_FAVORITES_FIRST,
                                              UI_TEXT_COMMAND_TOGGLE_FAVORITES_FIRST,
                                              1,
                                              {"favoritesfirst", ""},
                                              FOLIO_COMMAND_SCOPE_APP,
                                              FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_MINIMAP] = {FOLIO_COMMAND_TOGGLE_MINIMAP,
                                      UI_TEXT_COMMAND_TOGGLE_MINIMAP,
                                      0,
                                      {"", ""},
                                      FOLIO_COMMAND_SCOPE_APP,
                                      FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_OUTLINE] = {FOLIO_COMMAND_TOGGLE_OUTLINE,
                                      UI_TEXT_COMMAND_TOGGLE_OUTLINE,
                                      0,
                                      {"", ""},
                                      FOLIO_COMMAND_SCOPE_APP,
                                      FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_NOTE_HEADER] = {FOLIO_COMMAND_TOGGLE_NOTE_HEADER,
                                          UI_TEXT_COMMAND_TOGGLE_NOTE_HEADER,
                                          0,
                                          {"", ""},
                                          FOLIO_COMMAND_SCOPE_APP,
                                          FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_COLLAPSE_ALL] = {FOLIO_COMMAND_COLLAPSE_ALL,
                                    UI_TEXT_COMMAND_COLLAPSE_ALL,
                                    0,
                                    {"", ""},
                                    FOLIO_COMMAND_SCOPE_APP,
                                    FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_EXPAND_ALL] = {FOLIO_COMMAND_EXPAND_ALL,
                                  UI_TEXT_COMMAND_EXPAND_ALL,
                                  0,
                                  {"", ""},
                                  FOLIO_COMMAND_SCOPE_APP,
                                  FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_REVEAL_NOTE] = {FOLIO_COMMAND_REVEAL_NOTE,
                                   UI_TEXT_COMMAND_REVEAL_NOTE,
                                   0,
                                   {"", ""},
                                   FOLIO_COMMAND_SCOPE_NOTE,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_REVEAL_CATEGORY] = {FOLIO_COMMAND_REVEAL_CATEGORY,
                                       UI_TEXT_COMMAND_REVEAL_CATEGORY,
                                       0,
                                       {"", ""},
                                       FOLIO_COMMAND_SCOPE_CATEGORY,
                                       FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_NUMBER] = {FOLIO_COMMAND_TOGGLE_NUMBER,
                                     UI_TEXT_COMMAND_TOGGLE_NUMBER,
                                     0,
                                     {"", ""},
                                     FOLIO_COMMAND_SCOPE_APP,
                                     FOLIO_ARGUMENT_NONE},
    /* GUI 専用操作（ADR 0028 の決定 8(a)）。置換の欄を開くだけで、モードは変えない。 */
    [FOLIO_COMMAND_REPLACE] = {FOLIO_COMMAND_REPLACE,
                               UI_TEXT_COMMAND_REPLACE,
                               0,
                               {"", ""},
                               FOLIO_COMMAND_SCOPE_NOTE,
                               FOLIO_ARGUMENT_NONE},
    /* 区切りで引数を取る Ex の文法（決定 8(b)）。別名の照合ではなく parse の特例で解ける。 */
    [FOLIO_COMMAND_SUBSTITUTE] = {FOLIO_COMMAND_SUBSTITUTE,
                                  UI_TEXT_COMMAND_SUBSTITUTE,
                                  0,
                                  {"", ""},
                                  FOLIO_COMMAND_SCOPE_NOTE,
                                  FOLIO_ARGUMENT_SUBSTITUTE},
    /* GUI 専用操作（ADR 0031 の決定 8(b)）。設定画面を開くだけで、モードは変えない。 */
    [FOLIO_COMMAND_SETTINGS] = {FOLIO_COMMAND_SETTINGS,
                                UI_TEXT_COMMAND_SETTINGS,
                                0,
                                {"", ""},
                                FOLIO_COMMAND_SCOPE_APP,
                                FOLIO_ARGUMENT_NONE},
    /* 保存済みの本文（メモリ上）へ戻す。ディスクは読み直さない（ADR 0016 の補正 4）。 */
    [FOLIO_COMMAND_DISCARD_EDITS] = {FOLIO_COMMAND_DISCARD_EDITS,
                                     UI_TEXT_COMMAND_DISCARD_EDITS,
                                     2,
                                     {"e!", "edit!"},
                                     FOLIO_COMMAND_SCOPE_NOTE,
                                     FOLIO_ARGUMENT_NONE},
    /* 履歴の一覧を開く（ADR 0038 の決定 11）。無題・未選択は application が欄の 1 行で断る。 */
    [FOLIO_COMMAND_HISTORY] = {FOLIO_COMMAND_HISTORY,
                               UI_TEXT_COMMAND_HISTORY,
                               2,
                               {"history", "hist"},
                               FOLIO_COMMAND_SCOPE_NOTE,
                               FOLIO_ARGUMENT_NONE},
    /* カテゴリを作る（ADR 0039 の決定 10）。引数があれば面を開かずに作る。 */
    [FOLIO_COMMAND_NEW_CATEGORY] = {FOLIO_COMMAND_NEW_CATEGORY,
                                    UI_TEXT_COMMAND_NEW_CATEGORY,
                                    2,
                                    {"newcategory", "newcat"},
                                    FOLIO_COMMAND_SCOPE_CATEGORY,
                                    FOLIO_ARGUMENT_NAME},
    [FOLIO_COMMAND_TRASH_NOTE] = {FOLIO_COMMAND_TRASH_NOTE,
                                  UI_TEXT_COMMAND_TRASH_NOTE,
                                  2,
                                  {"trashnote", "trash"},
                                  FOLIO_COMMAND_SCOPE_NOTE,
                                  FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_DELETE_CATEGORY] = {FOLIO_COMMAND_DELETE_CATEGORY,
                                       UI_TEXT_COMMAND_DELETE_CATEGORY,
                                       2,
                                       {"deletecategory", "delcat"},
                                       FOLIO_COMMAND_SCOPE_CATEGORY,
                                       FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_RENAME_CATEGORY] = {FOLIO_COMMAND_RENAME_CATEGORY,
                                       UI_TEXT_COMMAND_RENAME_CATEGORY,
                                       2,
                                       {"renamecategory", "rencat"},
                                       FOLIO_COMMAND_SCOPE_CATEGORY,
                                       FOLIO_ARGUMENT_NAME},
    [FOLIO_COMMAND_LAYOUT_DRAWER] = {FOLIO_COMMAND_LAYOUT_DRAWER,
                                     UI_TEXT_COMMAND_LAYOUT_DRAWER,
                                     1,
                                     {"listonly", ""},
                                     FOLIO_COMMAND_SCOPE_LAYOUT,
                                     FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_LAYOUT_BOTH] = {FOLIO_COMMAND_LAYOUT_BOTH,
                                   UI_TEXT_COMMAND_LAYOUT_BOTH,
                                   1,
                                   {"both", ""},
                                   FOLIO_COMMAND_SCOPE_LAYOUT,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_LAYOUT_NOTE] = {FOLIO_COMMAND_LAYOUT_NOTE,
                                   UI_TEXT_COMMAND_LAYOUT_NOTE,
                                   1,
                                   {"noteonly", ""},
                                   FOLIO_COMMAND_SCOPE_LAYOUT,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_BOOKMARK] = {FOLIO_COMMAND_TOGGLE_BOOKMARK,
                                       UI_TEXT_COMMAND_TOGGLE_BOOKMARK,
                                       1,
                                       {"bookmark", ""},
                                       FOLIO_COMMAND_SCOPE_NOTE,
                                       FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_BOOKMARKS] = {FOLIO_COMMAND_BOOKMARKS,
                                 UI_TEXT_COMMAND_BOOKMARKS,
                                 1,
                                 {"bookmarks", ""},
                                 FOLIO_COMMAND_SCOPE_APP,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_GO_BACK] = {FOLIO_COMMAND_GO_BACK,
                               UI_TEXT_COMMAND_GO_BACK,
                               1,
                               {"back", ""},
                               FOLIO_COMMAND_SCOPE_APP,
                               FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_GO_FORWARD] = {FOLIO_COMMAND_GO_FORWARD,
                                  UI_TEXT_COMMAND_GO_FORWARD,
                                  1,
                                  {"forward", ""},
                                  FOLIO_COMMAND_SCOPE_APP,
                                  FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_WINDOW_ADJUSTMENT] = {FOLIO_COMMAND_WINDOW_ADJUSTMENT,
                                         UI_TEXT_COMMAND_WINDOW_ADJUSTMENT,
                                         1,
                                         {"winadjust", ""},
                                         FOLIO_COMMAND_SCOPE_APP,
                                         FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_FULLSCREEN] = {FOLIO_COMMAND_TOGGLE_FULLSCREEN,
                                         UI_TEXT_COMMAND_TOGGLE_FULLSCREEN,
                                         1,
                                         {"fullscreen", ""},
                                         FOLIO_COMMAND_SCOPE_APP,
                                         FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_TASK] = {FOLIO_COMMAND_TOGGLE_TASK,
                                   UI_TEXT_COMMAND_TOGGLE_TASK,
                                   1,
                                   {"task", ""},
                                   FOLIO_COMMAND_SCOPE_NOTE,
                                   FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_HOLD_TASK] = {FOLIO_COMMAND_HOLD_TASK,
                                 UI_TEXT_COMMAND_HOLD_TASK,
                                 1,
                                 {"taskhold", ""},
                                 FOLIO_COMMAND_SCOPE_NOTE,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TOGGLE_TASK_LIST] = {FOLIO_COMMAND_TOGGLE_TASK_LIST,
                                        UI_TEXT_COMMAND_TOGGLE_TASK_LIST,
                                        1,
                                        {"tasklist", ""},
                                        FOLIO_COMMAND_SCOPE_NOTE,
                                        FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_AGENDA] = {FOLIO_COMMAND_AGENDA,
                              UI_TEXT_COMMAND_AGENDA,
                              1,
                              {"agenda", ""},
                              FOLIO_COMMAND_SCOPE_APP,
                              FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_OPEN_ARCHIVE] = {FOLIO_COMMAND_OPEN_ARCHIVE,
                                    UI_TEXT_COMMAND_OPEN_ARCHIVE,
                                    1,
                                    {"archive", ""},
                                    FOLIO_COMMAND_SCOPE_NOTE,
                                    FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TIDY_TASKS] = {FOLIO_COMMAND_TIDY_TASKS,
                                  UI_TEXT_COMMAND_TIDY_TASKS,
                                  1,
                                  {"tidy", ""},
                                  FOLIO_COMMAND_SCOPE_NOTE,
                                  FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_UNDO_TIDY] = {FOLIO_COMMAND_UNDO_TIDY,
                                 UI_TEXT_COMMAND_UNDO_TIDY,
                                 1,
                                 {"tidyundo", ""},
                                 FOLIO_COMMAND_SCOPE_NOTE,
                                 FOLIO_ARGUMENT_NONE},
    [FOLIO_COMMAND_TASK_GUIDE] = {FOLIO_COMMAND_TASK_GUIDE,
                                  UI_TEXT_COMMAND_TASK_GUIDE,
                                  1,
                                  {"taskguide", ""},
                                  FOLIO_COMMAND_SCOPE_APP,
                                  FOLIO_ARGUMENT_NONE},

};
/* 1 つの命令に 1 行。行の数が命令の数と違えばコンパイルが落ちる。途中の書き忘れ（空の行）は
 * 単体試験が行の命令と添字を比べて見つける。 */
static_assert(sizeof catalog / sizeof catalog[0] == folio_command_total,
              "every command has a row in the catalog");

/* 設定の語（ADR 0026 の決定 8）。効果を実装した語だけを並べる。 */
static const struct
{
    const char *_Nonnull name;
    enum folio_option option;
} options[] = {
    {"number", FOLIO_OPTION_NUMBER_SHOW},
    {"nu", FOLIO_OPTION_NUMBER_SHOW},
    {"nonumber", FOLIO_OPTION_NUMBER_HIDE},
    {"nonu", FOLIO_OPTION_NUMBER_HIDE},
    {"number!", FOLIO_OPTION_NUMBER_TOGGLE},
    {"nu!", FOLIO_OPTION_NUMBER_TOGGLE},
    {"invnumber", FOLIO_OPTION_NUMBER_TOGGLE},
    {"invnu", FOLIO_OPTION_NUMBER_TOGGLE},
    {"language=ja", FOLIO_OPTION_LANGUAGE_JA},
    {"language=en", FOLIO_OPTION_LANGUAGE_EN},
    {"language=zh-Hans", FOLIO_OPTION_LANGUAGE_ZH_HANS},
};

/* 引数の種類（ADR0020 / ADR0022 / ADR 0026）。閉じた集合なので増えたらここで落ちる。 */
static enum folio_argument_kind argument_kind(enum folio_command command)
{
    return catalog[command].argument;
}

/* 一覧に出さないのは、打った引数が無いと動けない操作だけ（名前は面が尋ねる）。 */
bool folio_command_listed(enum folio_command command)
{
    switch (argument_kind(command))
    {
    case FOLIO_ARGUMENT_OPTION:
    case FOLIO_ARGUMENT_SUBSTITUTE:
        return false;
    case FOLIO_ARGUMENT_NONE:
    case FOLIO_ARGUMENT_NAME:
        return true;
    }
    return true;
}

size_t folio_command_listed_count(void)
{
    size_t listed = 0;
    for (size_t item = 0; item < folio_command_count(); ++item)
    {
        if (folio_command_listed(catalog[item].command))
        {
            listed += 1;
        }
    }
    return listed;
}

static bool ascii_space(char value)
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n' || value == '\f' ||
           value == '\v';
}

static void trim(const char *_Nonnull text, size_t length, size_t *_Nonnull begin,
                 size_t *_Nonnull end)
{
    *begin = 0;
    while (*begin < length && ascii_space(text[*begin]))
    {
        *begin += 1;
    }
    *end = length;
    while (*end > *begin && ascii_space(text[*end - 1]))
    {
        *end -= 1;
    }
}

static bool same_span(const char *_Nonnull text, size_t length, const char *_Nonnull expected)
{
    size_t expected_length = strlen(expected);
    return length == expected_length && memcmp(text, expected, length) == 0;
}

static size_t skip_spaces(const char *_Nonnull text, size_t begin, size_t end)
{
    while (begin < end && ascii_space(text[begin]))
    {
        begin += 1;
    }
    return begin;
}

static bool item_has_alias(size_t item, const char *_Nonnull text, size_t length)
{
    for (size_t alias = 0; alias < catalog[item].aliases; ++alias)
    {
        if (same_span(text, length, catalog[item].names[alias]))
        {
            return true;
        }
    }
    return false;
}

static bool ascii_alnum(char value)
{
    return (value >= '0' && value <= '9') || (value >= 'A' && value <= 'Z') ||
           (value >= 'a' && value <= 'z');
}

/* `%s` で始まり、その直後が英数字でないトークンだけを `:%s` と見る（ADR 0028 の決定 8(b)）。
 * 別名の照合より**前**に判定するが、他の別名の照合規則は何も変えない。
 * `:s`（`%` なし・行の範囲）はこの単位では意図して未対応で、別名に無いので解けない。 */
static bool substitute_token(const char *_Nonnull text, size_t begin, size_t token_end)
{
    if (token_end - begin < 2 || text[begin] != '%' || text[begin + 1] != 's')
    {
        return false;
    }
    return token_end - begin == 2 || !ascii_alnum(text[begin + 2]);
}

static bool find_alias(const char *_Nonnull text, size_t length, enum folio_command *_Nonnull out)
{
    for (size_t item = 0; item < folio_command_count(); ++item)
    {
        if (item_has_alias(item, text, length))
        {
            *out = catalog[item].command;
            return true;
        }
    }
    return false;
}

/* at の位置から query が始まるか。ASCII の英字だけ大小を無視する（ADR 0032 の決定 8）。 */
static bool folded_at(const char *_Nonnull text, const char *_Nonnull query, size_t query_length,
                      size_t at)
{
    for (size_t index = 0; index < query_length; ++index)
    {
        if (ascii_fold_byte(text[at + index]) != ascii_fold_byte(query[index]))
        {
            return false;
        }
    }
    return true;
}

/* パレットの部分一致（label と別名）。空の語は全件。Ex の完全一致は大小を区別したままで、
 * ここは通らない（ADR 0016 の 2026-09-22 の補正 3）。 */
static bool contains_span(const char *_Nonnull text, size_t length, const char *_Nonnull query,
                          size_t query_length)
{
    if (query_length == 0)
    {
        return true;
    }
    if (query_length > length)
    {
        return false;
    }
    for (size_t index = 0; index <= length - query_length; ++index)
    {
        if (folded_at(text, query, query_length, index))
        {
            return true;
        }
    }
    return false;
}

size_t folio_command_count(void)
{
    return sizeof catalog / sizeof catalog[0];
}

enum folio_command folio_command_at(size_t index)
{
    return catalog[index].command;
}

const char *_Nonnull folio_command_label(enum folio_command command, enum folio_language language)
{
    return ui_text_line(catalog[command].label, language);
}

size_t folio_command_alias_count(enum folio_command command)
{
    return catalog[command].aliases;
}

const char *_Nonnull folio_command_alias(enum folio_command command, size_t index)
{
    return catalog[command].names[index];
}

bool folio_command_parse(const char *_Nonnull text, size_t length, enum folio_command *_Nonnull out,
                         size_t *_Nonnull argument)
{
    size_t begin = 0;
    size_t end = 0;
    trim(text, length, &begin, &end);
    if (begin < end && text[begin] == ':')
    {
        begin = skip_spaces(text, begin + 1, end);
    }
    size_t token_end = begin;
    while (token_end < end && !ascii_space(text[token_end]))
    {
        token_end += 1;
    }
    if (substitute_token(text, begin, token_end))
    {
        *out = FOLIO_COMMAND_SUBSTITUTE;
        *argument = begin + 2; /* 区切り文字の位置。分けるのは parse_substitute */
        return true;
    }
    enum folio_command command = FOLIO_COMMAND_SAVE;
    if (!find_alias(text + begin, token_end - begin, &command))
    {
        return false;
    }
    size_t name = skip_spaces(text, token_end, length);
    if (name < length && argument_kind(command) == FOLIO_ARGUMENT_NONE)
    {
        return false;
    }
    *out = command;
    *argument = name;
    return true;
}

bool folio_command_parse_option(const char *_Nonnull text, size_t length,
                                enum folio_option *_Nonnull out)
{
    size_t begin = 0;
    size_t end = 0;
    trim(text, length, &begin, &end);
    for (size_t at = begin; at < end; ++at)
    {
        if (ascii_space(text[at]))
        {
            return false; /* 余計な語。語は 1 つだけ（ADR 0026 の決定 8） */
        }
    }
    for (size_t item = 0; item < sizeof options / sizeof options[0]; ++item)
    {
        if (same_span(text + begin, end - begin, options[item].name))
        {
            *out = options[item].option;
            return true;
        }
    }
    return false;
}

bool folio_command_parse_theme(const char *_Nonnull text, size_t length,
                               enum folio_theme_choice *_Nonnull out)
{
    size_t begin = 0;
    size_t end = 0;
    trim(text, length, &begin, &end);
    static const char prefix[] = "theme=";
    size_t prefix_length = sizeof prefix - 1;
    if (end - begin <= prefix_length || memcmp(text + begin, prefix, prefix_length) != 0)
    {
        return false;
    }
    return folio_theme_choice_parse(text + begin + prefix_length, end - begin - prefix_length,
                                    out) == FOLIO_THEME_LOOKUP_FOUND;
}

/* エスケープされていない次の区切り。`\` の次の 1 文字は区切りにならない。無ければ length。
 * UTF-8 の後続バイトは最上位ビットが立っているので、多バイト文字を誤って切らない。 */
static size_t next_delimiter(const char *_Nonnull text, size_t at, size_t length)
{
    while (at < length)
    {
        if (text[at] == '\\')
        {
            at += 2;
            continue;
        }
        if (text[at] == '/')
        {
            return at;
        }
        at += 1;
    }
    return length;
}

/* 旗は `g` だけ（ADR 0028 の決定 8(b)）。前後の空白は `:set` と同じ流儀で落とす。 */
static bool substitute_flags(const char *_Nonnull text, size_t length, bool *_Nonnull global)
{
    size_t begin = 0;
    size_t end = 0;
    trim(text, length, &begin, &end);
    if (begin == end)
    {
        *global = false;
        return true;
    }
    if (end - begin != 1 || text[begin] != 'g')
    {
        return false;
    }
    *global = true;
    return true;
}

bool folio_command_parse_substitute(const char *_Nonnull text, size_t length,
                                    struct ex_substitute *_Nonnull out)
{
    if (length == 0 || text[0] != '/')
    {
        return false;
    }
    size_t first = next_delimiter(text, 1, length);
    if (first == length || first == 1)
    {
        return false; /* 区切りが足りない、または空のパターン */
    }
    size_t second = next_delimiter(text, first + 1, length);
    if (second == length)
    {
        return false;
    }
    bool global = false;
    if (!substitute_flags(text + second + 1, length - second - 1, &global))
    {
        return false;
    }
    out->pattern = 1;
    out->pattern_length = first - 1;
    out->replacement = first + 1;
    out->replacement_length = second - first - 1;
    out->global = global;
    return true;
}

bool folio_command_matches(enum folio_command command, const char *_Nonnull text, size_t length,
                           enum folio_language language)
{
    size_t item = command;
    const char *_Nonnull label = folio_command_label(command, language);
    if (contains_span(label, strlen(label), text, length))
    {
        return true;
    }
    for (size_t alias = 0; alias < catalog[item].aliases; ++alias)
    {
        const char *_Nonnull name = catalog[item].names[alias];
        if (contains_span(name, strlen(name), text, length))
        {
            return true;
        }
    }
    return false;
}

enum folio_command_scope folio_command_scope(enum folio_command command)
{
    return catalog[command].scope;
}

bool folio_command_destructive(enum folio_command command)
{
    return command == FOLIO_COMMAND_DISCARD_EDITS || command == FOLIO_COMMAND_TRASH_NOTE ||
           command == FOLIO_COMMAND_DELETE_CATEGORY || command == FOLIO_COMMAND_FORCE_QUIT;
}

bool folio_command_needs_input(enum folio_command command)
{
    return command == FOLIO_COMMAND_IMPORT || command == FOLIO_COMMAND_EXPORT_NOTE ||
           command == FOLIO_COMMAND_EXPORT_CATEGORY || command == FOLIO_COMMAND_EXPORT_ALL ||
           command == FOLIO_COMMAND_SAVE_AS || command == FOLIO_COMMAND_RENAME ||
           command == FOLIO_COMMAND_REPLACE || command == FOLIO_COMMAND_HISTORY ||
           command == FOLIO_COMMAND_EDIT_TAGS || command == FOLIO_COMMAND_FILTER_TAGS ||
           command == FOLIO_COMMAND_MANAGE_TAGS || command == FOLIO_COMMAND_DISCOVER_NOTES ||
           command == FOLIO_COMMAND_MOVE_NOTE || command == FOLIO_COMMAND_NEW_CATEGORY ||
           command == FOLIO_COMMAND_RENAME_CATEGORY;
}

enum ui_text_format_outcome folio_command_caption(enum folio_command command,
                                                  enum folio_language language, char *_Nonnull out,
                                                  size_t capacity)
{
    struct ui_text_request request = {.id = folio_command_needs_input(command)
                                                ? UI_TEXT_COMMAND_INPUT_CAPTION
                                                : UI_TEXT_COMMAND_CAPTION,
                                      .language = language,
                                      .name = folio_command_label(command, language)};
    return ui_text_format(&request, out, capacity);
}
