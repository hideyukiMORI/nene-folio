#include "ascii_fold.h"
#include "folio_command.h"
#include "folio_language.h"
#include "folio_menu_action.h"
#include "folio_shortcut.h"
#include "jump_label.h"
#include "key_guide.h"
#include "line_place.h"
#include "unit_tests.h"
#include "view_motion.h"

#include <string.h>

static void expect_command(const char *_Nonnull text, enum folio_command expected,
                           const char *_Nonnull description)
{
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(folio_command_parse(text, strlen(text), &command, &argument) && command == expected,
            description);
}

static bool listed_in(enum folio_command command, const enum folio_command *_Nonnull set,
                      size_t count)
{
    for (size_t at = 0; at < count; ++at)
        if (set[at] == command)
            return true;
    return false;
}

/* Which commands ask before they destroy something, and which open a surface for more input
 * (the ellipsis in a menu): exactly these, over the whole catalog. */
static void verify_command_kinds(void)
{
    static const enum folio_command destructive[] = {
        FOLIO_COMMAND_DISCARD_EDITS, FOLIO_COMMAND_TRASH_NOTE, FOLIO_COMMAND_DELETE_CATEGORY,
        FOLIO_COMMAND_FORCE_QUIT};
    static const enum folio_command asking[] = {
        FOLIO_COMMAND_IMPORT,      FOLIO_COMMAND_EXPORT_NOTE,  FOLIO_COMMAND_EXPORT_CATEGORY,
        FOLIO_COMMAND_EXPORT_ALL,  FOLIO_COMMAND_SAVE_AS,      FOLIO_COMMAND_RENAME,
        FOLIO_COMMAND_REPLACE,     FOLIO_COMMAND_HISTORY,      FOLIO_COMMAND_EDIT_TAGS,
        FOLIO_COMMAND_FILTER_TAGS, FOLIO_COMMAND_MANAGE_TAGS,  FOLIO_COMMAND_DISCOVER_NOTES,
        FOLIO_COMMAND_MOVE_NOTE,   FOLIO_COMMAND_NEW_CATEGORY, FOLIO_COMMAND_RENAME_CATEGORY};
    for (size_t index = 0; index < folio_command_count(); ++index)
    {
        enum folio_command command = folio_command_at(index);
        require(
            folio_command_destructive(command) ==
                    listed_in(command, destructive, sizeof destructive / sizeof destructive[0]) &&
                folio_command_needs_input(command) ==
                    listed_in(command, asking, sizeof asking / sizeof asking[0]),
            "a command destroys or asks for more exactly when the catalog says so");
    }
}

/* Any ASCII white space around a command is dropped; `%s` is the substitute command only when no
 * letter or digit follows it. */
static void verify_command_edges(void)
{
    expect_command("  w\r\n", FOLIO_COMMAND_SAVE, "spaces, a carriage return and a line feed");
    expect_command("\fw\v", FOLIO_COMMAND_SAVE, "a form feed and a vertical tab");
    expect_command("\tw\t", FOLIO_COMMAND_SAVE, "tabs");
    expect_command("%s/a/b/", FOLIO_COMMAND_SUBSTITUTE, "a delimiter after %s");
    static const char *const refused[] = {"%sx/a/b/", "%s9/a/b/", "%sZ", "%", "s/a/b/", "trash x"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; ++index)
    {
        enum folio_command command = FOLIO_COMMAND_HELP;
        size_t argument = 0;
        require(!folio_command_parse(refused[index], strlen(refused[index]), &command, &argument),
                refused[index]);
    }
}

static void verify_aliases(void)
{
    verify_command_kinds();
    verify_command_edges();
    expect_command("w", FOLIO_COMMAND_SAVE, "w");
    expect_command(":write", FOLIO_COMMAND_SAVE, ":write");
    expect_command(" q ", FOLIO_COMMAND_QUIT, "trim q");
    expect_command(": quit\t", FOLIO_COMMAND_QUIT, "trim :quit");
    expect_command("wq", FOLIO_COMMAND_SAVE_QUIT, "wq");
    expect_command(":x", FOLIO_COMMAND_SAVE_QUIT, ":x");
    expect_command("q!", FOLIO_COMMAND_FORCE_QUIT, "q!");
    expect_command(":e!", FOLIO_COMMAND_DISCARD_EDITS, ":e! discards the edits");
    expect_command(" :edit! ", FOLIO_COMMAND_DISCARD_EDITS, ":edit! is the same command");
    expect_command(":history", FOLIO_COMMAND_HISTORY, ":history opens the history list");
    expect_command(":deletecategory", FOLIO_COMMAND_DELETE_CATEGORY, "delete the target category");
    expect_command(" :delcat ", FOLIO_COMMAND_DELETE_CATEGORY, "delcat shares the same ID");
    expect_command(":trashnote", FOLIO_COMMAND_TRASH_NOTE, ":trashnote names the open note");
    expect_command(" :trash ", FOLIO_COMMAND_TRASH_NOTE, ":trash is the same command");
    expect_command(":hist", FOLIO_COMMAND_HISTORY, ":hist is the same command");
    expect_command(":newcategory", FOLIO_COMMAND_NEW_CATEGORY,
                   ":newcategory alone opens the name prompt");
    expect_command(":newcat", FOLIO_COMMAND_NEW_CATEGORY, ":newcat is the same command");
    expect_command(":renamecategory", FOLIO_COMMAND_RENAME_CATEGORY,
                   "category rename opens the form");
    expect_command(":rencat 新しい 名前.md", FOLIO_COMMAND_RENAME_CATEGORY,
                   "category rename accepts a name argument");
    expect_command(":help", FOLIO_COMMAND_HELP, ":help");
    expect_command(":h", FOLIO_COMMAND_HELP, ":h uses the same help command");
    expect_command(":startinsert", FOLIO_COMMAND_EDIT, "startinsert begins editing");
    expect_command(":saveas 別の 名前.md", FOLIO_COMMAND_SAVE_AS, "saveas with Japanese name");
    expect_command(":saveas", FOLIO_COMMAND_SAVE_AS, "saveas opens the common name form");
    expect_command(":enew", FOLIO_COMMAND_NEW, "enew creates an untitled note");
    expect_command(":rename 新しい 名前.md", FOLIO_COMMAND_RENAME, "rename with a Japanese name");
    expect_command("rename", FOLIO_COMMAND_RENAME, "rename opens the common name form");
    expect_command(":set number", FOLIO_COMMAND_SET, ":set takes an option word");
    expect_command(":se nu!", FOLIO_COMMAND_SET, ":se is the same command");
    expect_command(":set", FOLIO_COMMAND_SET, ":set alone parses; the word is refused later");
    expect_command(":%s/a/b/", FOLIO_COMMAND_SUBSTITUTE, ":%s is read before the alias table");
    expect_command("%s/a/b/g", FOLIO_COMMAND_SUBSTITUTE, "the leading colon is optional");
    expect_command(":%s/a b/c d/g", FOLIO_COMMAND_SUBSTITUTE, "spaces inside the arguments");
    expect_command(":%s", FOLIO_COMMAND_SUBSTITUTE,
                   ":%s alone parses; the delimiters are refused later");
}

/* `:%s/パターン/置換/[g]` の分解（ADR 0028 の決定 8(b)）。 */
static void expect_substitute(const char *_Nonnull line, const char *_Nonnull pattern,
                              const char *_Nonnull replacement, bool global)
{
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(folio_command_parse(line, strlen(line), &command, &argument) &&
                command == FOLIO_COMMAND_SUBSTITUTE,
            "the substitute grammar parses");
    struct ex_substitute parts = {.pattern = 0,
                                  .pattern_length = 0,
                                  .replacement = 0,
                                  .replacement_length = 0,
                                  .global = false};
    const char *_Nonnull tail = line + argument;
    require(folio_command_parse_substitute(tail, strlen(line) - argument, &parts),
            "the delimiters split");
    require(parts.pattern_length == strlen(pattern) &&
                memcmp(tail + parts.pattern, pattern, parts.pattern_length) == 0,
            "the pattern is the first field");
    require(parts.replacement_length == strlen(replacement) &&
                memcmp(tail + parts.replacement, replacement, parts.replacement_length) == 0,
            "the replacement is the second field");
    require(parts.global == global, "the g flag decides whether every match is replaced");
}

static void verify_substitute(void)
{
    expect_substitute(":%s/a/b/", "a", "b", false);
    expect_substitute(":%s/a/b/g", "a", "b", true);
    expect_substitute(":%s/a/b/g  ", "a", "b", true);
    expect_substitute(":%s/a/b/ ", "a", "b", false);
    expect_substitute(":%s/a//", "a", "", false);
    /* パターンの `\/` はそのまま渡す（ICU で `/`）。置換の `\/` は replace_template が解く。 */
    expect_substitute(":%s/a\\/b/c\\/d/g", "a\\/b", "c\\/d", true);
    expect_substitute(":%s/\\\\/x/", "\\\\", "x", false);
    expect_substitute(":%s/日本語/にほんご/g", "日本語", "にほんご", true);
    expect_substitute(":%s/ a / b /g", " a ", " b ", true);
    /* 区切りの不足・空のパターン・知らない旗は、未知のコマンドと同じ 1 行になる（決定 8(b)）。 */
    static const char *const refused[] = {"",        "/a/b",   "/a/b/x", "//b/",
                                          "/a/b/gg", "a/b/c/", "/a\\/b", "/"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; ++index)
    {
        struct ex_substitute parts = {.pattern = 1,
                                      .pattern_length = 1,
                                      .replacement = 1,
                                      .replacement_length = 1,
                                      .global = true};
        require(!folio_command_parse_substitute(refused[index], strlen(refused[index]), &parts),
                "an ill formed substitute is refused");
        require(parts.pattern == 1 && parts.global, "a refused line leaves the result alone");
    }
}

/* `:set` の語（ADR 0026 の決定 8）。引数の開始位置は folio_command_parse が答える。 */
static void expect_option(const char *_Nonnull line, enum folio_option expected,
                          const char *_Nonnull description)
{
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(folio_command_parse(line, strlen(line), &command, &argument) &&
                command == FOLIO_COMMAND_SET,
            description);
    enum folio_option option = FOLIO_OPTION_NUMBER_HIDE;
    require(folio_command_parse_option(line + argument, strlen(line) - argument, &option) &&
                option == expected,
            description);
}

static void verify_options(void)
{
    expect_option(":set number", FOLIO_OPTION_NUMBER_SHOW, "number shows");
    expect_option(":set nu", FOLIO_OPTION_NUMBER_SHOW, "nu shows");
    expect_option(":se nonumber", FOLIO_OPTION_NUMBER_HIDE, "nonumber hides");
    expect_option(":set nonu", FOLIO_OPTION_NUMBER_HIDE, "nonu hides");
    expect_option(":set number!", FOLIO_OPTION_NUMBER_TOGGLE, "number! toggles");
    expect_option(":set nu!", FOLIO_OPTION_NUMBER_TOGGLE, "nu! toggles");
    expect_option(":set invnumber", FOLIO_OPTION_NUMBER_TOGGLE, "invnumber toggles");
    expect_option(":set invnu ", FOLIO_OPTION_NUMBER_TOGGLE, "invnu toggles and is trimmed");
    enum folio_theme_choice theme = FOLIO_THEME_CHOICE_SYSTEM;
    require(folio_command_parse_theme(" theme=dark ", 12, &theme) &&
                theme == FOLIO_THEME_CHOICE_DARK,
            "the legacy theme spelling is trimmed by the shared theme parser");
    /* 言語の 3 語（ADR 0032 の決定 7）。theme= と同じ完全一致の表である。 */
    expect_option(":set language=ja", FOLIO_OPTION_LANGUAGE_JA, "language=ja");
    expect_option(":se language=en", FOLIO_OPTION_LANGUAGE_EN, "language=en");
    expect_option(":set language=zh-Hans ", FOLIO_OPTION_LANGUAGE_ZH_HANS,
                  "language=zh-Hans is trimmed");
    static const char *const refused[] = {"",
                                          " ",
                                          "numbers",
                                          "NUMBER",
                                          "no",
                                          "number no",
                                          "nu nu",
                                          "!number",
                                          "invisible",
                                          "theme",
                                          "theme=",
                                          "theme=blue",
                                          "theme = dark",
                                          "language",
                                          "language=",
                                          "language=fr",
                                          "language=zh-hans",
                                          "language = ja"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; ++index)
    {
        enum folio_option option = FOLIO_OPTION_NUMBER_SHOW;
        require(!folio_command_parse_option(refused[index], strlen(refused[index]), &option),
                "an unknown, missing or extra option word is refused");
        require(option == FOLIO_OPTION_NUMBER_SHOW, "a refused word leaves the option alone");
    }
}

/* パレットと「操作」メニューに出るのは、語を渡せる面で意味のある操作だけ（決定 8 の補正）。 */
static void verify_listed(void)
{
    require(!folio_command_listed(FOLIO_COMMAND_SET) &&
                !folio_command_listed(FOLIO_COMMAND_SUBSTITUTE),
            "the Ex grammars that need an argument are not listed");
    for (size_t index = 0; index < folio_command_count(); ++index)
    {
        enum folio_command command = folio_command_at(index);
        require(folio_command_listed(command) ==
                    (command != FOLIO_COMMAND_SET && command != FOLIO_COMMAND_SUBSTITUTE),
                "every other operation stays listed");
    }
    require(folio_command_alias_count(FOLIO_COMMAND_TOGGLE_NUMBER) == 0 &&
                same_text(folio_command_label(FOLIO_COMMAND_TOGGLE_NUMBER, FOLIO_LANGUAGE_JA),
                          "行番号の表示を切り替える"),
            "the toggle is a listed operation with a Japanese label and no alias");
    require(folio_command_matches(FOLIO_COMMAND_TOGGLE_NUMBER, "行番号", strlen("行番号"),
                                  FOLIO_LANGUAGE_JA),
            "the palette finds the toggle by label");
    /* パレットの箱の高さはlisted数で決まり、Ex専用の2操作は数えない（補正9）。 */
    require(folio_command_listed_count() == 56, "fifty-six operations are offered on a surface");
    require(folio_command_listed_count() == folio_command_count() - 2,
            "exactly the two unlisted Ex grammars are left out");
    require(folio_command_alias_count(FOLIO_COMMAND_REPLACE) == 0 &&
                same_text(folio_command_label(FOLIO_COMMAND_REPLACE, FOLIO_LANGUAGE_JA), "置換"),
            "replace is a listed GUI operation with a Japanese label and no alias");
    require(folio_command_matches(FOLIO_COMMAND_REPLACE, "置換", strlen("置換"), FOLIO_LANGUAGE_JA),
            "the palette finds replace by label");
    require(folio_command_alias_count(FOLIO_COMMAND_SETTINGS) == 0 &&
                same_text(folio_command_label(FOLIO_COMMAND_SETTINGS, FOLIO_LANGUAGE_JA), "設定"),
            "settings is a listed GUI operation with a Japanese label and no alias");
    require(
        folio_command_matches(FOLIO_COMMAND_SETTINGS, "設定", strlen("設定"), FOLIO_LANGUAGE_JA),
        "the palette finds settings by label");
}

/* `:newcategory 名前` と `:newcat 名前`（ADR 0039 の決定 10）。名前の途中と末尾の空白は保つ。 */
static void expect_category_argument(const char *_Nonnull line, const char *_Nonnull name)
{
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(folio_command_parse(line, strlen(line), &command, &argument) &&
                command == FOLIO_COMMAND_NEW_CATEGORY,
            "the new category command parses with a name");
    require(strlen(line) - argument == strlen(name) &&
                memcmp(line + argument, name, strlen(name)) == 0,
            "the argument starts at the category name");
}

static void verify_new_category(void)
{
    expect_category_argument(":newcategory 仕事", "仕事");
    expect_category_argument(":newcat 仕事", "仕事");
    expect_category_argument("newcat 日々の メモ ", "日々の メモ ");
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(folio_command_parse(":newcat", strlen(":newcat"), &command, &argument) &&
                command == FOLIO_COMMAND_NEW_CATEGORY && argument == strlen(":newcat"),
            "without a name the argument is at the end");
    require(folio_command_listed(FOLIO_COMMAND_NEW_CATEGORY),
            "new category is offered on the palette and the operations menu");
    require(folio_command_alias_count(FOLIO_COMMAND_NEW_CATEGORY) == 2 &&
                same_text(folio_command_alias(FOLIO_COMMAND_NEW_CATEGORY, 0), "newcategory") &&
                same_text(folio_command_alias(FOLIO_COMMAND_NEW_CATEGORY, 1), "newcat"),
            "new category has the two Ex aliases");
    require(same_text(folio_command_label(FOLIO_COMMAND_NEW_CATEGORY, FOLIO_LANGUAGE_JA),
                      "新しいカテゴリ") &&
                same_text(folio_command_label(FOLIO_COMMAND_NEW_CATEGORY, FOLIO_LANGUAGE_EN),
                          "New category") &&
                same_text(folio_command_label(FOLIO_COMMAND_NEW_CATEGORY, FOLIO_LANGUAGE_ZH_HANS),
                          "新建分类"),
            "new category has a label in each language");
    require(folio_command_matches(FOLIO_COMMAND_NEW_CATEGORY, "カテゴリ", strlen("カテゴリ"),
                                  FOLIO_LANGUAGE_JA),
            "the palette finds new category by label");
}

static void verify_trash_note(void)
{
    require(folio_command_listed(FOLIO_COMMAND_TRASH_NOTE), "trash is a listed operation");
    require(folio_command_alias_count(FOLIO_COMMAND_TRASH_NOTE) == 2 &&
                same_text(folio_command_alias(FOLIO_COMMAND_TRASH_NOTE, 0), "trashnote") &&
                same_text(folio_command_alias(FOLIO_COMMAND_TRASH_NOTE, 1), "trash"),
            "the two aliases have one command ID");
    const char *const labels[] = {"ノートをごみ箱へ移す", "Move note to Recycle Bin",
                                  "将笔记移到回收站"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        enum folio_language language = (enum folio_language)column;
        require(same_text(folio_command_label(FOLIO_COMMAND_TRASH_NOTE, language), labels[column]),
                "the command label names its destination in three languages");
        require(folio_command_matches(FOLIO_COMMAND_TRASH_NOTE, "TRASH", 5, language),
                "palette filtering finds the alias in every language");
    }
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 42;
    require(!folio_command_parse(":trash file", 11, &command, &argument) &&
                command == FOLIO_COMMAND_HELP && argument == 42,
            "a refused argument leaves both outputs untouched");
}

static void verify_delete_category(void)
{
    require(folio_command_listed(FOLIO_COMMAND_DELETE_CATEGORY), "delete category is listed");
    require(
        folio_command_alias_count(FOLIO_COMMAND_DELETE_CATEGORY) == 2 &&
            same_text(folio_command_alias(FOLIO_COMMAND_DELETE_CATEGORY, 0), "deletecategory") &&
            same_text(folio_command_alias(FOLIO_COMMAND_DELETE_CATEGORY, 1), "delcat"),
        "delete category has exactly two aliases");
    const char *const labels[] = {"カテゴリを削除", "Delete category", "删除分类"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        enum folio_language language = (enum folio_language)column;
        require(
            same_text(folio_command_label(FOLIO_COMMAND_DELETE_CATEGORY, language), labels[column]),
            "delete category label has three translations");
        require(folio_command_matches(FOLIO_COMMAND_DELETE_CATEGORY, "DELCAT", 6, language),
                "the palette finds the category deletion alias in each language");
    }
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 42;
    require(!folio_command_parse(":delcat name", 12, &command, &argument) &&
                command == FOLIO_COMMAND_HELP && argument == 42,
            "refusing a category deletion argument preserves both outputs");
}

static void verify_rename_category(void)
{
    require(folio_command_listed(FOLIO_COMMAND_RENAME_CATEGORY), "category rename is listed");
    require(
        folio_command_alias_count(FOLIO_COMMAND_RENAME_CATEGORY) == 2 &&
            same_text(folio_command_alias(FOLIO_COMMAND_RENAME_CATEGORY, 0), "renamecategory") &&
            same_text(folio_command_alias(FOLIO_COMMAND_RENAME_CATEGORY, 1), "rencat"),
        "category rename has exactly two aliases");
    const char *const labels[] = {"カテゴリ名を変更", "Rename category", "重命名分类"};
    for (size_t column = 0; column < folio_language_count; ++column)
    {
        enum folio_language language = (enum folio_language)column;
        require(
            same_text(folio_command_label(FOLIO_COMMAND_RENAME_CATEGORY, language), labels[column]),
            "category rename labels agree in three languages");
        require(folio_command_matches(FOLIO_COMMAND_RENAME_CATEGORY, "RENCAT", 6, language),
                "palette finds category rename alias in every language");
    }
    const char *input = ":rencat  new name.md ";
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 42;
    require(
        folio_command_parse(input, strlen(input), &command, &argument) &&
            command == FOLIO_COMMAND_RENAME_CATEGORY && same_text(input + argument, "new name.md "),
        "category rename preserves internal and trailing argument spaces for its name boundary");
    command = FOLIO_COMMAND_HELP;
    argument = 42;
    require(!folio_command_parse(":Rencat bad", 11, &command, &argument) &&
                command == FOLIO_COMMAND_HELP && argument == 42,
            "rejected alias preserves both outputs");
}

static void verify_rejections(void)
{
    static const char *const rejected[] = {"",
                                           ":",
                                           "W",
                                           "quit!",
                                           "enew now",
                                           "unknown",
                                           ":e",
                                           ":edit",
                                           ":e! now",
                                           ":view",
                                           ":startinsert file",
                                           "保存して閲覧",
                                           ":trashnote file",
                                           ":trash file",
                                           ":trash!",
                                           ":Trash",
                                           ":trashnote\tfile"};
    for (size_t index = 0; index < sizeof rejected / sizeof rejected[0]; ++index)
    {
        enum folio_command command = FOLIO_COMMAND_HELP;
        size_t argument = 0;
        require(!folio_command_parse(rejected[index], strlen(rejected[index]), &command, &argument),
                "invalid Ex input is rejected");
    }
}

/* カタログの並び（列挙の順）。関数の行数の上限に収めるため、表は外に置く。 */
static const enum folio_command catalog_order[] = {FOLIO_COMMAND_SAVE,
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
                                                   FOLIO_COMMAND_REPLACE,
                                                   FOLIO_COMMAND_SUBSTITUTE,
                                                   FOLIO_COMMAND_SETTINGS,
                                                   FOLIO_COMMAND_DISCARD_EDITS,
                                                   FOLIO_COMMAND_HISTORY,
                                                   FOLIO_COMMAND_NEW_CATEGORY,
                                                   FOLIO_COMMAND_TRASH_NOTE,
                                                   FOLIO_COMMAND_DELETE_CATEGORY,
                                                   FOLIO_COMMAND_RENAME_CATEGORY,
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
                                                   FOLIO_COMMAND_MOVE_NOTE,
                                                   FOLIO_COMMAND_TOGGLE_OUTLINE,
                                                   FOLIO_COMMAND_TOGGLE_NOTE_HEADER,
                                                   FOLIO_COMMAND_COLLAPSE_ALL,
                                                   FOLIO_COMMAND_EXPAND_ALL,
                                                   FOLIO_COMMAND_TOGGLE_BOOKMARK,
                                                   FOLIO_COMMAND_BOOKMARKS,
                                                   FOLIO_COMMAND_GO_BACK,
                                                   FOLIO_COMMAND_GO_FORWARD,
                                                   FOLIO_COMMAND_REVEAL_NOTE,
                                                   FOLIO_COMMAND_REVEAL_CATEGORY,
                                                   FOLIO_COMMAND_TOGGLE_FULLSCREEN,
                                                   FOLIO_COMMAND_TOGGLE_TASK,
                                                   FOLIO_COMMAND_HOLD_TASK,
                                                   FOLIO_COMMAND_TOGGLE_TASK_LIST,
                                                   FOLIO_COMMAND_AGENDA,
                                                   FOLIO_COMMAND_OPEN_ARCHIVE,
                                                   FOLIO_COMMAND_TIDY_TASKS,
                                                   FOLIO_COMMAND_UNDO_TIDY,
                                                   FOLIO_COMMAND_TASK_GUIDE,
                                                   FOLIO_COMMAND_WINDOW_ADJUSTMENT};

static void verify_catalog(void)
{
    require(folio_command_count() == 58, "only implemented commands are registered");
    for (size_t index = 0; index < folio_command_count(); ++index)
    {
        enum folio_command command = folio_command_at(index);
        require(command == catalog_order[index], "catalog order is stable");
        /* #1517 review: the rows are indexed by the command, and none is a blank row. */
        require((size_t)command == index, "each command's row is at its own index");
        require(strlen(folio_command_label(command, FOLIO_LANGUAGE_JA)) > 0 &&
                    strlen(folio_command_label(command, FOLIO_LANGUAGE_EN)) > 0 &&
                    strlen(folio_command_label(command, FOLIO_LANGUAGE_ZH_HANS)) > 0,
                "palette label comes from catalog");
        for (size_t alias = 0; alias < folio_command_alias_count(command); ++alias)
        {
            enum folio_command parsed = FOLIO_COMMAND_HELP;
            size_t argument = 0;
            const char *_Nonnull name = folio_command_alias(command, alias);
            require(folio_command_parse(name, strlen(name), &parsed, &argument) &&
                        parsed == command,
                    "every catalog alias parses to its command");
        }
    }
}

static void verify_catalog_matches(void)
{
    require(folio_command_matches(FOLIO_COMMAND_SAVE, "", 0, FOLIO_LANGUAGE_JA),
            "empty palette query shows all");
    require(folio_command_matches(FOLIO_COMMAND_SAVE_QUIT, "wq", 2, FOLIO_LANGUAGE_JA),
            "palette finds an alias");
    require(
        folio_command_matches(FOLIO_COMMAND_FORCE_QUIT, "破棄", strlen("破棄"), FOLIO_LANGUAGE_JA),
        "palette finds a display label");
    require(!folio_command_matches(FOLIO_COMMAND_HELP, "quit", 4, FOLIO_LANGUAGE_JA),
            "palette excludes a mismatch");
    require(folio_command_alias_count(FOLIO_COMMAND_VIEW) == 0,
            "GUI view has no misleading Vim alias");
    require(folio_command_matches(FOLIO_COMMAND_VIEW, "閲覧", strlen("閲覧"), FOLIO_LANGUAGE_JA),
            "GUI-only command can be found by Japanese label");
    require(folio_command_matches(FOLIO_COMMAND_RENAME, "名前", strlen("名前"), FOLIO_LANGUAGE_JA),
            "rename is found by its Japanese label");
    /* `?` はヘルプではなく後方検索になった（ADR 0023 の決定 6）。ヘルプは F1 / :h / Ctrl+P。 */
    require(folio_command_alias_count(FOLIO_COMMAND_FIND) == 0 &&
                same_text(folio_command_label(FOLIO_COMMAND_FIND, FOLIO_LANGUAGE_JA),
                          "このノート内を検索"),
            "in-note search is a GUI-only operation with a Japanese label");
    require(folio_command_matches(FOLIO_COMMAND_FIND, "検索", strlen("検索"), FOLIO_LANGUAGE_JA),
            "the operations menu finds it by label");
}

/* ASCII の英字だけ大小を無視する（ADR 0032 の決定 8）。3 か所が引く唯一の規則である。 */
static void verify_ascii_fold(void)
{
    require(ascii_fold_byte('A') == 'a' && ascii_fold_byte('Z') == 'z', "upper folds to lower");
    require(ascii_fold_contains("Schedule 予定", "SCHED", 5) &&
                ascii_fold_contains("Schedule 予定", "予定", strlen("予定")) &&
                ascii_fold_contains("Schedule", "", 0) && !ascii_fold_contains("Sch", "Sched", 5) &&
                !ascii_fold_contains("Schedule", "x", 1),
            "contains ignores ASCII case only; an empty query matches; a longer query does not");
    require(ascii_fold_byte('a') == 'a' && ascii_fold_byte('0') == '0' &&
                ascii_fold_byte('@') == '@' && ascii_fold_byte('[') == '[',
            "the neighbours of the letters are untouched");
    require(ascii_fold_byte((char)0xE6) == (char)0xE6,
            "a byte of a multi-byte sequence is untouched");
    require(ascii_fold_unit(u'A') == u'a' && ascii_fold_unit(u'z') == u'z' &&
                ascii_fold_unit(u'0') == u'0',
            "the UTF-16 unit folds the same way");
    require(ascii_fold_unit(0x00C0) == 0x00C0, "a non-ASCII unit is untouched");
}

/* パレットの部分一致は ASCII の英字だけ大小を無視する。Ex の完全一致は区別したまま
 * （ADR 0016 の 2026-09-22 の補正 3）。 */
static void verify_case_insensitive_palette(void)
{
    require(
        folio_command_matches(FOLIO_COMMAND_SAVE_AS, "SAVEAS", strlen("SAVEAS"), FOLIO_LANGUAGE_JA),
        "an alias matches whatever the case");
    require(folio_command_matches(FOLIO_COMMAND_SAVE, "save", strlen("save"), FOLIO_LANGUAGE_EN),
            "the English label matches a lower case query");
    require(folio_command_matches(FOLIO_COMMAND_SAVE, "SAVE", strlen("SAVE"), FOLIO_LANGUAGE_EN),
            "and an upper case query");
    require(!folio_command_matches(FOLIO_COMMAND_SAVE, "zz", strlen("zz"), FOLIO_LANGUAGE_EN),
            "a mismatch is still a mismatch");
    /* 完全一致は区別する: `W` は別名ではない（verify_rejections も同じ行を持つ）。 */
    enum folio_command command = FOLIO_COMMAND_HELP;
    size_t argument = 0;
    require(!folio_command_parse("W", 1, &command, &argument),
            "the Ex parser still tells the case apart");
}

static void verify_layout_commands(void)
{
    static const struct
    {
        const char *_Nonnull alias;
        enum folio_command command;
        const char *_Nonnull refused;
    } modes[] = {
        {":listonly", FOLIO_COMMAND_LAYOUT_DRAWER, ":listonly extra"},
        {":both", FOLIO_COMMAND_LAYOUT_BOTH, ":both extra"},
        {":noteonly", FOLIO_COMMAND_LAYOUT_NOTE, ":noteonly extra"},
    };
    for (size_t index = 0; index < sizeof modes / sizeof modes[0]; ++index)
    {
        expect_command(modes[index].alias, modes[index].command, "layout alias shares one ID");
        require(folio_command_listed(modes[index].command), "layout is offered by the catalog");
        enum folio_command command = FOLIO_COMMAND_HELP;
        size_t argument = 42;
        require(!folio_command_parse(modes[index].refused, strlen(modes[index].refused), &command,
                                     &argument) &&
                    command == FOLIO_COMMAND_HELP && argument == 42,
                "layout commands reject arguments without changing outputs");
    }
}

static void verify_menu_catalog(void);
static void verify_menu_shortcuts(void);
static void verify_key_guide_language(enum folio_language language)
{
    bool save_as = false;
    bool mode = false;
    bool menu = false;
    bool ex = false;
    bool note = false;
    for (size_t index = 0; index < key_guide_count(); ++index)
    {
        const struct key_guide *entry = key_guide_at(index);
        char key[1024];
        char name[1024];
        require(key_guide_key(entry, language, key, sizeof key) == UI_TEXT_FORMAT_READY,
                "a key is complete in every language");
        require(key_guide_name(entry, language, name, sizeof name) == UI_TEXT_FORMAT_READY &&
                    strstr(name, ui_text_line(key_guide_group(entry), language)) != nullptr &&
                    strstr(name, key_guide_description(entry, language)) != nullptr &&
                    strstr(name, key) != nullptr,
                "the reader receives scope, key and complete explanation");
        save_as |= same_text(key, folio_shortcut_command_hint(FOLIO_COMMAND_SAVE_AS, language));
        mode |=
            same_text(key, folio_shortcut_action_hint(FOLIO_SHORTCUT_ACTION_TOGGLE_MODE, language));
        menu |=
            same_text(key, folio_shortcut_action_hint(FOLIO_SHORTCUT_ACTION_OPERATIONS, language));
        ex |= same_text(key, ":trashnote / :trash");
        note |= key[0] == '\0';
    }
    require(save_as && mode && menu && ex && note,
            "structured help retains actual bindings, Ex and standalone conditions");
    char small[1] = {'x'};
    require(key_guide_key(key_guide_at(0), language, small, sizeof small) ==
                    UI_TEXT_FORMAT_TOO_LONG &&
                small[0] == '\0',
            "truncated keys are rejected");
    require(key_guide_name(key_guide_at(0), language, small, sizeof small) ==
                    UI_TEXT_FORMAT_TOO_LONG &&
                small[0] == '\0',
            "truncated reader names are rejected");
}

static void verify_menu_captions(void);

/* #1409 / ADR 0126: 閲覧の本文の移動の鍵。1 打・数・2 打・取り消し・移動でない鍵。 */
static enum view_motion_kind typed(struct view_motion_keys *_Nonnull keys,
                                   const char *_Nonnull text, unsigned *_Nonnull count)
{
    enum view_motion_kind kind = VIEW_MOTION_NONE;
    for (size_t index = 0; text[index] != '\0'; ++index)
        kind = view_motion_feed(keys, (unsigned char)text[index], count);
    return kind;
}

static void verify_view_motion_singles(void)
{
    static const struct
    {
        const char *text;
        enum view_motion_kind kind;
    } cases[] = {{"h", VIEW_MOTION_LEFT},
                 {"j", VIEW_MOTION_DOWN},
                 {"k", VIEW_MOTION_UP},
                 {"l", VIEW_MOTION_RIGHT},
                 {"w", VIEW_MOTION_WORD_NEXT},
                 {"b", VIEW_MOTION_WORD_PREVIOUS},
                 {"0", VIEW_MOTION_LINE_START},
                 {"^", VIEW_MOTION_LINE_START},
                 {"$", VIEW_MOTION_LINE_END},
                 {"G", VIEW_MOTION_DOCUMENT_END},
                 {"gg", VIEW_MOTION_DOCUMENT_START},
                 {"d", VIEW_MOTION_HALF_PAGE_DOWN},
                 {"\x04", VIEW_MOTION_HALF_PAGE_DOWN},
                 {"u", VIEW_MOTION_HALF_PAGE_UP},
                 {"\x15", VIEW_MOTION_HALF_PAGE_UP},
                 {"H", VIEW_MOTION_SCREEN_TOP},
                 {"M", VIEW_MOTION_SCREEN_MIDDLE},
                 {"L", VIEW_MOTION_SCREEN_BOTTOM},
                 {"zt", VIEW_MOTION_CARET_TO_TOP},
                 {"zz", VIEW_MOTION_CARET_TO_MIDDLE},
                 {"zb", VIEW_MOTION_CARET_TO_BOTTOM},
                 {"{", VIEW_MOTION_PARAGRAPH_PREVIOUS},
                 {"}", VIEW_MOTION_PARAGRAPH_NEXT}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; ++index)
    {
        struct view_motion_keys keys = {0};
        unsigned count = 0;
        require(typed(&keys, cases[index].text, &count) == cases[index].kind && count == 1 &&
                    keys.count == 0 && keys.prefix == VIEW_MOTION_PREFIX_NONE,
                "each motion key decides its motion once and leaves nothing pending");
    }
}

static void verify_view_motion_sequences(void)
{
    struct view_motion_keys keys = {0};
    unsigned count = 0;
    require(typed(&keys, "1", &count) == VIEW_MOTION_CONSUMED &&
                typed(&keys, "0", &count) == VIEW_MOTION_CONSUMED && keys.count == 10 &&
                typed(&keys, "j", &count) == VIEW_MOTION_DOWN && count == 10 && keys.count == 0,
            "a number comes first; 0 after a digit is a digit, not the line start");
    require(typed(&keys, "99999", &count) == VIEW_MOTION_CONSUMED &&
                keys.count == view_motion_count_limit &&
                typed(&keys, "k", &count) == VIEW_MOTION_UP && count == view_motion_count_limit,
            "the number stops at its limit");
    require(typed(&keys, "g", &count) == VIEW_MOTION_CONSUMED &&
                keys.prefix == VIEW_MOTION_PREFIX_G &&
                typed(&keys, "j", &count) == VIEW_MOTION_CONSUMED &&
                keys.prefix == VIEW_MOTION_PREFIX_NONE,
            "a wrong second key is swallowed with the first");
    require(typed(&keys, "zi", &count) == VIEW_MOTION_CONSUMED &&
                typed(&keys, "i", &count) == VIEW_MOTION_NONE,
            "zi does not reach the edit key; a plain i does");
    require(typed(&keys, "3", &count) == VIEW_MOTION_CONSUMED &&
                typed(&keys, ":", &count) == VIEW_MOTION_NONE && keys.count == 0 &&
                typed(&keys, "j", &count) == VIEW_MOTION_DOWN && count == 1,
            "a number before a key that is no motion is dropped");
    require(typed(&keys, "n", &count) == VIEW_MOTION_NONE &&
                typed(&keys, "/", &count) == VIEW_MOTION_NONE &&
                typed(&keys, "\x1b", &count) == VIEW_MOTION_NONE,
            "the search keys and Esc are not motions");
    require(typed(&keys, "5gg", &count) == VIEW_MOTION_LINE_NUMBER && count == 5 &&
                typed(&keys, "12G", &count) == VIEW_MOTION_LINE_NUMBER && count == 12 &&
                typed(&keys, "G", &count) == VIEW_MOTION_DOCUMENT_END &&
                typed(&keys, "gg", &count) == VIEW_MOTION_DOCUMENT_START && keys.count == 0 &&
                typed(&keys, "3zt", &count) == VIEW_MOTION_CARET_TO_TOP && count == 3 &&
                keys.count == 0,
            "the number is reported with every motion; the pane ignores it where it means nothing");
    require(typed(&keys, "5", &count) == VIEW_MOTION_CONSUMED, "a pending number");
    view_motion_reset(&keys);
    require(keys.count == 0 && typed(&keys, "l", &count) == VIEW_MOTION_RIGHT && count == 1,
            "reset forgets the number");
}

/* #1410 / ADR 0127: 行番号で移動する先。 */
static bool parsed_line(const char *_Nonnull text, size_t *_Nonnull line)
{
    return line_place_parse(text, strlen(text), line);
}

static void verify_line_place_parse(void)
{
    size_t line = 77;
    require(parsed_line(":12", &line) && line == 12 && parsed_line("12", &line) && line == 12 &&
                parsed_line(" : 7 ", &line) && line == 7,
            "a number alone is a line, with or without the colon and spaces");
    require(parsed_line(":0", &line) && line == 1 && parsed_line(":$", &line) &&
                line == line_place_last && parsed_line(":99999999999999999999", &line) &&
                line == line_place_limit,
            "0 is the first line, $ the last, and a huge number stops at the limit");
    line = 77;
    require(!parsed_line(":", &line) && !parsed_line("", &line) && !parsed_line(":12a", &line) &&
                !parsed_line(":s/a/b/", &line) && !parsed_line(":$$", &line) &&
                !parsed_line(":1 2", &line) && !parsed_line(":-1", &line) && line == 77,
            "anything else is not a line and leaves the output alone");
}

static void verify_line_place_span(void)
{
    static const char source[] = "one\r\n\ntwo\nlast\n";
    size_t length = sizeof source - 1;
    struct note_byte_span span = {9, 9};
    require(line_place_span(source, length, 1, &span) == 1 && span.start == 0 && span.end == 3,
            "the first line stops before its CR");
    require(line_place_span(source, length, 2, &span) == 2 && span.start == 5 && span.end == 5,
            "an empty line is an empty span");
    require(line_place_span(source, length, 3, &span) == 3 && span.start == 6 && span.end == 9,
            "the third line");
    require(line_place_span(source, length, 4, &span) == 4 && span.start == 10 && span.end == 14 &&
                line_place_span(source, length, 5, &span) == 4 &&
                line_place_span(source, length, line_place_last, &span) == 4 && span.start == 10,
            "past the end is the last line; the final newline starts no line");
    require(line_place_span("", 0, 3, &span) == 1 && span.start == 0 && span.end == 0 &&
                line_place_span("x", 1, 1, &span) == 1 && span.end == 1,
            "an empty source has one empty line");
}

/* #1411 / ADR 0128: 札の字の割り当て。 */
static void verify_jump_labels_short(void)
{
    char text[jump_label_longest + 1] = {0};
    size_t index = 99;
    require(jump_label_width(0) == 0 && jump_label_width(1) == 1 && jump_label_width(26) == 1 &&
                jump_label_width(27) == 2,
            "one letter up to 26 places, two beyond");
    jump_label_text(5, 0, text);
    require(strcmp(text, "a") == 0, "the first label is on the home row");
    jump_label_text(26, 25, text);
    require(strcmp(text, "m") == 0, "the 26th label is the last letter");
    require(jump_label_find(5, "d", 1, &index) == JUMP_LABEL_EXACT && index == 2,
            "a typed letter finds its place");
    index = 99;
    require(jump_label_find(5, "h", 1, &index) == JUMP_LABEL_NONE &&
                jump_label_find(5, "1", 1, &index) == JUMP_LABEL_NONE &&
                jump_label_find(5, "", 0, &index) == JUMP_LABEL_NONE &&
                jump_label_find(5, "aa", 2, &index) == JUMP_LABEL_NONE &&
                jump_label_find(0, "a", 1, &index) == JUMP_LABEL_NONE && index == 99,
            "a letter past the count, a non-letter, nothing and too much find nothing");
}

static void verify_jump_labels_long(void)
{
    char text[jump_label_longest + 1] = {0};
    size_t index = 99;
    jump_label_text(30, 0, text);
    require(strcmp(text, "aa") == 0, "with more than 26 places every label has two letters");
    jump_label_text(30, 27, text);
    require(strcmp(text, "ss") == 0, "the 28th label");
    require(jump_label_find(30, "a", 1, &index) == JUMP_LABEL_PARTIAL &&
                jump_label_find(30, "s", 1, &index) == JUMP_LABEL_PARTIAL && index == 99,
            "the first letter of a two-letter label is not a place yet");
    require(jump_label_find(30, "ss", 2, &index) == JUMP_LABEL_EXACT && index == 27 &&
                jump_label_find(30, "sf", 2, &index) == JUMP_LABEL_EXACT && index == 29,
            "two letters find the place");
    index = 99;
    require(jump_label_find(30, "sg", 2, &index) == JUMP_LABEL_NONE &&
                jump_label_find(30, "d", 1, &index) == JUMP_LABEL_NONE &&
                jump_label_find(30, "a1", 2, &index) == JUMP_LABEL_NONE && index == 99,
            "labels past the count do not exist");
    require(jump_label_find(jump_label_capacity + 50, "mm", 2, &index) == JUMP_LABEL_EXACT &&
                index == jump_label_capacity - 1,
            "places past the capacity have no label; the last label is mm");
}

void run_command_tests(void)
{
    verify_jump_labels_short();
    verify_jump_labels_long();
    verify_line_place_parse();
    verify_line_place_span();
    verify_view_motion_singles();
    verify_view_motion_sequences();
    verify_menu_catalog();
    verify_layout_commands();
    verify_aliases();
    verify_rejections();
    verify_catalog();
    verify_catalog_matches();
    verify_options();
    verify_substitute();
    verify_listed();
    verify_new_category();
    verify_trash_note();
    verify_delete_category();
    verify_rename_category();
    verify_ascii_fold();
    verify_case_insensitive_palette();
}

static void verify_layout_menu(void)
{
    const enum folio_command commands[] = {FOLIO_COMMAND_LAYOUT_DRAWER, FOLIO_COMMAND_LAYOUT_BOTH,
                                           FOLIO_COMMAND_LAYOUT_NOTE};
    for (size_t index = 0; index < sizeof commands / sizeof commands[0]; ++index)
    {
        const struct folio_menu_action *action = folio_menu_action_at(FOLIO_MENU_LAYOUT, index);
        require(folio_menu_action_kind(action) == FOLIO_MENU_ACTION_COMMAND &&
                    folio_menu_action_command(action) == commands[index] &&
                    folio_menu_action_group(action) == FOLIO_MENU_GROUP_FIRST,
                "layout menu preserves three canonical commands in layout order");
        for (size_t language = 0; language < folio_language_count; ++language)
        {
            char actual[1024];
            char expected[1024];
            enum folio_language locale = (enum folio_language)language;
            require(folio_menu_action_caption(action, locale, actual, sizeof actual) ==
                            UI_TEXT_FORMAT_READY &&
                        folio_command_caption(commands[index], locale, expected, sizeof expected) ==
                            UI_TEXT_FORMAT_READY &&
                        same_text(actual, expected),
                    "layout menu captions use command metadata");
            require(folio_menu_action_hint(action, locale, actual, sizeof actual) ==
                            UI_TEXT_FORMAT_READY &&
                        same_text(actual, folio_shortcut_command_hint(commands[index], locale)),
                    "layout menu retains its existing real shortcut in each language");
        }
    }
}

/* #883: the note body's menu: its operations in order, captions and the keys the body answers. */
static void verify_text_menu(void)
{
    const enum folio_text_edit edits[] = {FOLIO_TEXT_EDIT_UNDO, FOLIO_TEXT_EDIT_CUT,
                                          FOLIO_TEXT_EDIT_COPY, FOLIO_TEXT_EDIT_PASTE,
                                          FOLIO_TEXT_EDIT_SELECT_ALL};
    const char *const keys[] = {"Ctrl+Z", "Ctrl+X", "Ctrl+C", "Ctrl+V", "Ctrl+A"};
    const char *const english[] = {"Undo", "Cut", "Copy", "Paste", "Select all"};
    for (size_t at = 0; at < 5; ++at)
    {
        const struct folio_menu_action *action = folio_menu_action_at(FOLIO_MENU_TEXT_EDIT, at);
        char text[256];
        require(folio_menu_action_kind(action) == FOLIO_MENU_ACTION_TEXT &&
                    folio_menu_action_text_edit(action) == edits[at],
                "editing offers the body's operations in order");
        require(folio_menu_action_caption(action, FOLIO_LANGUAGE_EN, text, sizeof text) ==
                        UI_TEXT_FORMAT_READY &&
                    same_text(text, english[at]),
                "each operation has its own caption");
        for (size_t language = 0; language < folio_language_count; ++language)
            require(folio_menu_action_hint(action, (enum folio_language)language, text,
                                           sizeof text) == UI_TEXT_FORMAT_READY &&
                        same_text(text, keys[at]),
                    "the hint is the key the body already answers to");
    }
    const struct folio_menu_action *copy = folio_menu_action_at(FOLIO_MENU_TEXT_VIEW, 0);
    const struct folio_menu_action *markdown = folio_menu_action_at(FOLIO_MENU_TEXT_VIEW, 1);
    const struct folio_menu_action *here = folio_menu_action_at(FOLIO_MENU_TEXT_VIEW, 2);
    const struct folio_menu_action *all = folio_menu_action_at(FOLIO_MENU_TEXT_VIEW, 3);
    require(folio_menu_action_text_edit(copy) == FOLIO_TEXT_EDIT_COPY &&
                folio_menu_action_text_edit(markdown) == FOLIO_TEXT_EDIT_COPY_MARKDOWN &&
                folio_menu_action_text_edit(here) == FOLIO_TEXT_EDIT_EDIT_HERE &&
                folio_menu_action_text_edit(all) == FOLIO_TEXT_EDIT_SELECT_ALL &&
                folio_menu_action_group(copy) == folio_menu_action_group(markdown) &&
                folio_menu_action_group(markdown) != folio_menu_action_group(here) &&
                folio_menu_action_group(here) != folio_menu_action_group(all),
            "viewing offers Copy, Copy as Markdown | Edit here | Select all (#1012)");
    require(folio_menu_action_text_edit(folio_menu_action_at(FOLIO_MENU_NOTE, 0)) ==
                FOLIO_TEXT_EDIT_NONE,
            "other menus carry no text operation");
    /* #900: on a link the link's own actions come first; they have no key of their own. */
    const enum folio_text_edit linked[] = {FOLIO_TEXT_EDIT_OPEN_LINK, FOLIO_TEXT_EDIT_COPY_LINK,
                                           FOLIO_TEXT_EDIT_COPY,      FOLIO_TEXT_EDIT_COPY_MARKDOWN,
                                           FOLIO_TEXT_EDIT_EDIT_HERE, FOLIO_TEXT_EDIT_SELECT_ALL};
    const char *const names[] = {"Open link",        "Copy link", "Copy",
                                 "Copy as Markdown", "Edit here", "Select all"};
    const bool keyed[] = {false, false, true, false, false, true};
    for (size_t at = 0; at < 6; ++at)
    {
        const struct folio_menu_action *action = folio_menu_action_at(FOLIO_MENU_TEXT_LINK, at);
        char text[256];
        require(folio_menu_action_text_edit(action) == linked[at] &&
                    folio_menu_action_caption(action, FOLIO_LANGUAGE_EN, text, sizeof text) ==
                        UI_TEXT_FORMAT_READY &&
                    same_text(text, names[at]),
                "the link menu's actions in order");
        require(folio_menu_action_hint(action, FOLIO_LANGUAGE_EN, text, sizeof text) ==
                        UI_TEXT_FORMAT_READY &&
                    keyed[at] == (strstr(text, "Ctrl+") != nullptr),
                "the link actions show the menu's access key, the others their real key");
    }
}

/* 「操作」のメニューの並び。 */
static const enum folio_command operation_commands[] = {FOLIO_COMMAND_SAVE_AS,
                                                        FOLIO_COMMAND_RENAME,
                                                        FOLIO_COMMAND_VIEW,
                                                        FOLIO_COMMAND_REPLACE,
                                                        FOLIO_COMMAND_HISTORY,
                                                        FOLIO_COMMAND_EDIT_TAGS,
                                                        FOLIO_COMMAND_FILTER_TAGS,
                                                        FOLIO_COMMAND_MANAGE_TAGS,
                                                        FOLIO_COMMAND_DISCOVER_NOTES,
                                                        FOLIO_COMMAND_TOGGLE_FAVORITE,
                                                        FOLIO_COMMAND_TOGGLE_BOOKMARK,
                                                        FOLIO_COMMAND_BOOKMARKS,
                                                        FOLIO_COMMAND_TOGGLE_TASK,
                                                        FOLIO_COMMAND_HOLD_TASK,
                                                        FOLIO_COMMAND_TOGGLE_TASK_LIST,
                                                        FOLIO_COMMAND_AGENDA,
                                                        FOLIO_COMMAND_TIDY_TASKS,
                                                        FOLIO_COMMAND_UNDO_TIDY,
                                                        FOLIO_COMMAND_TASK_GUIDE,
                                                        FOLIO_COMMAND_GO_BACK,
                                                        FOLIO_COMMAND_GO_FORWARD,
                                                        FOLIO_COMMAND_TOGGLE_FAVORITES_ONLY,
                                                        FOLIO_COMMAND_TOGGLE_FAVORITES_FIRST,
                                                        FOLIO_COMMAND_TOGGLE_MINIMAP,
                                                        FOLIO_COMMAND_TOGGLE_OUTLINE,
                                                        FOLIO_COMMAND_TOGGLE_NOTE_HEADER,
                                                        FOLIO_COMMAND_TOGGLE_FULLSCREEN,
                                                        FOLIO_COMMAND_WINDOW_ADJUSTMENT,
                                                        FOLIO_COMMAND_IMPORT,
                                                        FOLIO_COMMAND_EXPORT_NOTE,
                                                        FOLIO_COMMAND_EXPORT_CATEGORY,
                                                        FOLIO_COMMAND_EXPORT_ALL,
                                                        FOLIO_COMMAND_DISCARD_EDITS,
                                                        FOLIO_COMMAND_TRASH_NOTE};

static void verify_menu_catalog(void)
{
    const size_t counts[] = {
        [FOLIO_MENU_OPERATIONS] = 34, [FOLIO_MENU_LAYOUT] = 3,        [FOLIO_MENU_CATEGORY] = 8,
        [FOLIO_MENU_NOTE] = 5,        [FOLIO_MENU_NOTE_ARCHIVED] = 6, [FOLIO_MENU_EMPTY] = 1,
        [FOLIO_MENU_TEXT_EDIT] = 5,   [FOLIO_MENU_TEXT_VIEW] = 4,     [FOLIO_MENU_TEXT_LINK] = 6,
        [FOLIO_MENU_TEXT_TASK] = 7};
    require(folio_command_count() == 58, "stable command IDs and count");
    for (size_t context = 0; context < sizeof counts / sizeof counts[0]; ++context)
    {
        require(folio_menu_action_count((enum folio_menu_context)context) == counts[context],
                "menu membership");
        for (size_t at = 0; at < counts[context]; ++at)
        {
            const struct folio_menu_action *action =
                folio_menu_action_at((enum folio_menu_context)context, at);
            if (context == FOLIO_MENU_OPERATIONS)
                require(folio_menu_action_command(action) == operation_commands[at],
                        "note and transfer commands in intended order");
            for (size_t other = at + 1; other < counts[context]; ++other)
                require(folio_menu_action_access_key(action) !=
                            folio_menu_action_access_key(
                                folio_menu_action_at((enum folio_menu_context)context, other)),
                        "unique access keys in each menu");
        }
    }
    require(folio_menu_action_group(folio_menu_action_at(FOLIO_MENU_CATEGORY, 3)) ==
                FOLIO_MENU_GROUP_THIRD,
            "category creation is a third group");
    require(!folio_command_needs_input(FOLIO_COMMAND_DISCARD_EDITS) &&
                !folio_command_needs_input(FOLIO_COMMAND_TRASH_NOTE),
            "no misleading ellipsis for unconfirmed operations");
    require(folio_command_destructive(FOLIO_COMMAND_TRASH_NOTE),
            "trash is destructive independently of additional input");
    verify_layout_menu();
    verify_text_menu();
    verify_menu_shortcuts();
    verify_menu_captions();
}

static void verify_note_shortcut(enum folio_shortcut_action action, enum folio_shortcut_key key)
{
    size_t found = 0;
    for (size_t at = 0; at < folio_shortcut_count(); ++at)
    {
        const struct folio_shortcut *binding = folio_shortcut_at(at);
        if (folio_shortcut_action(binding) == action)
        {
            ++found;
            require(folio_shortcut_key(binding) == key &&
                        folio_shortcut_modifiers(binding) == FOLIO_SHORTCUT_MOD_CONTROL &&
                        folio_shortcut_route(binding) == FOLIO_SHORTCUT_HACCEL,
                    "note action uses a Ctrl key through the accelerator before text input");
        }
    }
    require(found == 1, "note action has exactly one real shortcut");
}

/* #1504 / ADR 0136: F11 and Alt+Enter both run the one command, from the table read anywhere. */
static void verify_fullscreen_shortcuts(void)
{
    size_t found = 0;
    for (size_t at = 0; at < folio_shortcut_count(); ++at)
    {
        const struct folio_shortcut *binding = folio_shortcut_at(at);
        if (folio_shortcut_command(binding) != FOLIO_COMMAND_TOGGLE_FULLSCREEN)
            continue;
        found += 1;
        bool f11 = folio_shortcut_key(binding) == FOLIO_SHORTCUT_KEY_F11 &&
                   folio_shortcut_modifiers(binding) == FOLIO_SHORTCUT_MOD_NONE;
        bool enter = folio_shortcut_key(binding) == FOLIO_SHORTCUT_KEY_ENTER &&
                     folio_shortcut_modifiers(binding) == FOLIO_SHORTCUT_MOD_ALT;
        require((f11 || enter) && folio_shortcut_route(binding) == FOLIO_SHORTCUT_HACCEL &&
                    folio_shortcut_action(binding) == FOLIO_SHORTCUT_ACTION_COMMAND,
                "the full screen keys are F11 and Alt+Enter in the table read from anywhere");
    }
    require(found == 2, "two keys for the one full screen command");
    require(
        same_text(folio_shortcut_command_hint(FOLIO_COMMAND_TOGGLE_FULLSCREEN, FOLIO_LANGUAGE_EN),
                  "F11"),
        "the menu and the key guide show F11");
    expect_command(":fullscreen", FOLIO_COMMAND_TOGGLE_FULLSCREEN, "the Ex name of full screen");
    require(folio_command_scope(FOLIO_COMMAND_TOGGLE_FULLSCREEN) == FOLIO_COMMAND_SCOPE_APP &&
                !folio_command_needs_input(FOLIO_COMMAND_TOGGLE_FULLSCREEN) &&
                !folio_command_destructive(FOLIO_COMMAND_TOGGLE_FULLSCREEN),
            "full screen needs no note and asks nothing");
}

/* #1517 / ADR0137: the task commands act on the open note's caret line, by their Ex names. The
 * toggle key is the note body's own (Ctrl+Enter), so no table key reaches it from elsewhere. */
static void verify_task_commands(void)
{
    expect_command(":task", FOLIO_COMMAND_TOGGLE_TASK, "the Ex name of the task toggle");
    expect_command(":taskhold", FOLIO_COMMAND_HOLD_TASK, "the Ex name of holding a task");
    expect_command(":tasklist", FOLIO_COMMAND_TOGGLE_TASK_LIST, "the Ex name of the task list");
    const enum folio_command tasks[] = {FOLIO_COMMAND_TOGGLE_TASK, FOLIO_COMMAND_HOLD_TASK,
                                        FOLIO_COMMAND_TOGGLE_TASK_LIST};
    for (size_t at = 0; at < sizeof tasks / sizeof tasks[0]; ++at)
    {
        require(folio_command_scope(tasks[at]) == FOLIO_COMMAND_SCOPE_NOTE &&
                    folio_command_listed(tasks[at]) && !folio_command_needs_input(tasks[at]) &&
                    !folio_command_destructive(tasks[at]),
                "task commands act on the open note and ask nothing");
        for (size_t binding = 0; binding < folio_shortcut_count(); ++binding)
            require(folio_shortcut_command(folio_shortcut_at(binding)) != tasks[at] ||
                        folio_shortcut_action(folio_shortcut_at(binding)) !=
                            FOLIO_SHORTCUT_ACTION_COMMAND,
                    "no window-wide key runs a task command");
    }
    const struct folio_menu_action *in_progress = folio_menu_action_at(FOLIO_MENU_TEXT_TASK, 0);
    const struct folio_menu_action *hold = folio_menu_action_at(FOLIO_MENU_TEXT_TASK, 1);
    const struct folio_menu_action *done = folio_menu_action_at(FOLIO_MENU_TEXT_TASK, 2);
    require(folio_menu_action_text_edit(in_progress) == FOLIO_TEXT_EDIT_TASK_IN_PROGRESS &&
                folio_menu_action_text_edit(hold) == FOLIO_TEXT_EDIT_TASK_ON_HOLD &&
                folio_menu_action_text_edit(done) == FOLIO_TEXT_EDIT_TASK_DONE,
            "the mark's menu offers its three states first");
}

/* #1622 / ADR0137 decision 16: the guide of the writing opens from anywhere by `:taskguide`, the
 * operations menu (after the task commands) and the help's list; it has no key of its own. */
static void verify_task_guide_command(void)
{
    expect_command(":taskguide", FOLIO_COMMAND_TASK_GUIDE, "the Ex name of the guide");
    require(folio_command_scope(FOLIO_COMMAND_TASK_GUIDE) == FOLIO_COMMAND_SCOPE_APP &&
                folio_command_listed(FOLIO_COMMAND_TASK_GUIDE) &&
                !folio_command_needs_input(FOLIO_COMMAND_TASK_GUIDE) &&
                !folio_command_destructive(FOLIO_COMMAND_TASK_GUIDE),
            "the guide needs no note and asks nothing");
    size_t at = 0;
    while (at < folio_menu_action_count(FOLIO_MENU_OPERATIONS) &&
           folio_menu_action_command(folio_menu_action_at(FOLIO_MENU_OPERATIONS, at)) !=
               FOLIO_COMMAND_TASK_GUIDE)
        ++at;
    require(at > 0 && at < folio_menu_action_count(FOLIO_MENU_OPERATIONS) &&
                folio_menu_action_command(folio_menu_action_at(FOLIO_MENU_OPERATIONS, at - 1)) ==
                    FOLIO_COMMAND_UNDO_TIDY,
            "the operations menu has the guide after the task commands");
    for (size_t key = 0; key < folio_shortcut_count(); ++key)
        require(folio_shortcut_command(folio_shortcut_at(key)) != FOLIO_COMMAND_TASK_GUIDE,
                "no key is bound to the guide");
}

/* #1518 / ADR0137 decision 4: the agenda opens from anywhere by Ctrl+T and `:agenda`. */
static void verify_agenda_command(void)
{
    expect_command(":agenda", FOLIO_COMMAND_AGENDA, "the Ex name of the agenda");
    require(folio_command_scope(FOLIO_COMMAND_AGENDA) == FOLIO_COMMAND_SCOPE_APP &&
                folio_command_listed(FOLIO_COMMAND_AGENDA) &&
                !folio_command_needs_input(FOLIO_COMMAND_AGENDA) &&
                !folio_command_destructive(FOLIO_COMMAND_AGENDA),
            "the agenda needs no note and asks nothing");
    size_t found = 0;
    for (size_t at = 0; at < folio_shortcut_count(); ++at)
    {
        const struct folio_shortcut *binding = folio_shortcut_at(at);
        bool control_t = folio_shortcut_key(binding) == FOLIO_SHORTCUT_KEY_T &&
                         folio_shortcut_modifiers(binding) == FOLIO_SHORTCUT_MOD_CONTROL;
        if (!control_t)
            continue;
        found += 1;
        require(folio_shortcut_command(binding) == FOLIO_COMMAND_AGENDA &&
                    folio_shortcut_route(binding) == FOLIO_SHORTCUT_HACCEL,
                "Ctrl+T opens the agenda from anywhere");
    }
    require(found == 1, "Ctrl+T has one meaning");
    require(
        same_text(folio_shortcut_command_hint(FOLIO_COMMAND_AGENDA, FOLIO_LANGUAGE_JA), "Ctrl+T"),
        "the menu and the key guide show Ctrl+T");
}

/* #1544 / ADR0137 decision 11: putting the done tasks away and undoing it, by name, in the palette
 * and in the operations menu after the other task commands and the agenda. */
static void verify_tidy_commands(void)
{
    expect_command(":tidy", FOLIO_COMMAND_TIDY_TASKS, "the Ex name of putting done tasks away");
    expect_command(":tidyundo", FOLIO_COMMAND_UNDO_TIDY, "the Ex name of undoing it");
    const enum folio_command both[] = {FOLIO_COMMAND_TIDY_TASKS, FOLIO_COMMAND_UNDO_TIDY};
    const char *const names[] = {"完了を片付ける", "片付けを元に戻す"};
    const char keys[] = {'5', '6'};
    size_t first = 0;
    while (first < folio_menu_action_count(FOLIO_MENU_OPERATIONS) &&
           folio_menu_action_command(folio_menu_action_at(FOLIO_MENU_OPERATIONS, first)) !=
               FOLIO_COMMAND_TIDY_TASKS)
        ++first;
    require(first + 1 < folio_menu_action_count(FOLIO_MENU_OPERATIONS) && first > 0 &&
                folio_menu_action_command(folio_menu_action_at(FOLIO_MENU_OPERATIONS, first - 1)) ==
                    FOLIO_COMMAND_AGENDA,
            "the operations menu has them after the agenda");
    for (size_t at = 0; at < 2; ++at)
    {
        const struct folio_menu_action *item =
            folio_menu_action_at(FOLIO_MENU_OPERATIONS, first + at);
        char caption[64];
        require(folio_command_scope(both[at]) == FOLIO_COMMAND_SCOPE_NOTE &&
                    folio_command_listed(both[at]) && !folio_command_needs_input(both[at]) &&
                    !folio_command_destructive(both[at]) &&
                    same_text(folio_command_label(both[at], FOLIO_LANGUAGE_JA), names[at]),
                "each acts on the note, is listed in the palette and asks for no text");
        require(folio_menu_action_command(item) == both[at] &&
                    folio_menu_action_access_key(item) == keys[at] &&
                    folio_menu_action_caption(item, FOLIO_LANGUAGE_JA, caption, sizeof caption) ==
                        UI_TEXT_FORMAT_READY &&
                    same_text(caption, names[at]),
                "the menu's items, by 5 and 6");
    }
}

/* #1543 / ADR0137 decision 9: the note's menu, and the same with the archive under the move. */
static void verify_archive_command(void)
{
    expect_command(":archive", FOLIO_COMMAND_OPEN_ARCHIVE, "the Ex name of opening the archive");
    require(folio_command_scope(FOLIO_COMMAND_OPEN_ARCHIVE) == FOLIO_COMMAND_SCOPE_NOTE &&
                folio_command_listed(FOLIO_COMMAND_OPEN_ARCHIVE) &&
                !folio_command_needs_input(FOLIO_COMMAND_OPEN_ARCHIVE) &&
                !folio_command_destructive(FOLIO_COMMAND_OPEN_ARCHIVE),
            "it acts on a note and asks nothing");
    const struct folio_menu_action *open = folio_menu_action_at(FOLIO_MENU_NOTE_ARCHIVED, 3);
    char caption[64];
    require(folio_menu_action_command(open) == FOLIO_COMMAND_OPEN_ARCHIVE &&
                folio_menu_action_access_key(open) == 'A' &&
                folio_menu_action_group(open) == FOLIO_MENU_GROUP_FIRST &&
                folio_menu_action_caption(open, FOLIO_LANGUAGE_JA, caption, sizeof caption) ==
                    UI_TEXT_FORMAT_READY &&
                same_text(caption, "アーカイブを開く"),
            "the archive is under the move, by A");
    for (size_t at = 0; at < folio_menu_action_count(FOLIO_MENU_NOTE); ++at)
    {
        const struct folio_menu_action *plain = folio_menu_action_at(FOLIO_MENU_NOTE, at);
        const struct folio_menu_action *same =
            folio_menu_action_at(FOLIO_MENU_NOTE_ARCHIVED, at < 3 ? at : at + 1);
        require(folio_menu_action_command(plain) == folio_menu_action_command(same) &&
                    folio_menu_action_group(plain) == folio_menu_action_group(same) &&
                    folio_menu_action_access_key(plain) == folio_menu_action_access_key(same),
                "the rest of the two menus is one");
    }
}

static void verify_menu_shortcuts(void)
{
    verify_archive_command();
    verify_tidy_commands();
    verify_task_commands();
    verify_agenda_command();
    verify_task_guide_command();
    verify_note_shortcut(FOLIO_SHORTCUT_ACTION_TOGGLE_MODE, FOLIO_SHORTCUT_KEY_E);
    verify_note_shortcut(FOLIO_SHORTCUT_ACTION_OPERATIONS, FOLIO_SHORTCUT_KEY_M);
    verify_fullscreen_shortcuts();
    expect_command(":winadjust", FOLIO_COMMAND_WINDOW_ADJUSTMENT, "adjust the window");
    require(folio_command_scope(FOLIO_COMMAND_WINDOW_ADJUSTMENT) == FOLIO_COMMAND_SCOPE_APP &&
                !folio_command_needs_input(FOLIO_COMMAND_WINDOW_ADJUSTMENT) &&
                !folio_command_destructive(FOLIO_COMMAND_WINDOW_ADJUSTMENT) &&
                same_text(
                    folio_shortcut_command_hint(FOLIO_COMMAND_WINDOW_ADJUSTMENT, FOLIO_LANGUAGE_EN),
                    "Ctrl+W"),
            "adjustment is a window command with a single shortcut");
    for (size_t at = 0; at < folio_shortcut_count(); ++at)
    {
        const struct folio_shortcut *binding = folio_shortcut_at(at);
        for (size_t next = at + 1; next < folio_shortcut_count(); ++next)
        {
            const struct folio_shortcut *other = folio_shortcut_at(next);
            require(folio_shortcut_route(binding) != folio_shortcut_route(other) ||
                        folio_shortcut_key(binding) != folio_shortcut_key(other) ||
                        folio_shortcut_modifiers(binding) != folio_shortcut_modifiers(other),
                    "no duplicate binding in a route");
        }
    }
}

static void verify_menu_captions(void)
{
    require(same_text(folio_shortcut_command_hint(FOLIO_COMMAND_SAVE, FOLIO_LANGUAGE_JA), "Ctrl+S"),
            "save shortcut unchanged");
    require(same_text(folio_shortcut_command_hint(FOLIO_COMMAND_RENAME, FOLIO_LANGUAGE_EN), "F2"),
            "rename shortcut unchanged");
    require(
        same_text(folio_shortcut_command_hint(FOLIO_COMMAND_SETTINGS, FOLIO_LANGUAGE_JA), "Ctrl+,"),
        "#1392: settings opens with Ctrl+comma");
    require(same_text(folio_shortcut_command_hint(FOLIO_COMMAND_VIEW, FOLIO_LANGUAGE_JA), ""),
            "one-way view does not misrepresent the mode toggle as a direct shortcut");
    for (size_t language = 0; language < folio_language_count; ++language)
    {
        verify_key_guide_language((enum folio_language)language);
        char text[1024];
        require(folio_menu_action_hint(folio_menu_action_at(FOLIO_MENU_OPERATIONS, 4),
                                       (enum folio_language)language, text,
                                       sizeof text) == UI_TEXT_FORMAT_READY &&
                    same_text(text, ":history"),
                "Ex hint has a colon without changing its alias");
        require(folio_command_caption(FOLIO_COMMAND_SAVE_AS, (enum folio_language)language, text,
                                      sizeof text) == UI_TEXT_FORMAT_READY &&
                    strstr(text, "…") != nullptr,
                "input caption in each language");
        require(folio_command_caption(FOLIO_COMMAND_TRASH_NOTE, (enum folio_language)language, text,
                                      sizeof text) == UI_TEXT_FORMAT_READY &&
                    strstr(text, "…") == nullptr,
                "immediate caption in each language");
        require(same_text(folio_shortcut_action_hint(FOLIO_SHORTCUT_ACTION_TOGGLE_MODE,
                                                     (enum folio_language)language),
                          "Ctrl+E") &&
                    same_text(folio_shortcut_action_hint(FOLIO_SHORTCUT_ACTION_OPERATIONS,
                                                         (enum folio_language)language),
                              "Ctrl+M"),
                "note action hints and execution share the same binding");
    }
}
