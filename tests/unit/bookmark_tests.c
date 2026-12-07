/* #1417 / ADR 0132: ブックマークの一覧（中核）。 */
#include "bookmark_list.h"
#include "bookmark_place.h"
#include "json_writer.h"
#include "unit_tests.h"

#include <stdlib.h>
#include <string.h>

static struct bookmark_list *_Nonnull parsed(const char *_Nonnull text)
{
    struct bookmark_list *_Nullable list = nullptr;
    require(bookmark_list_parse(text, strlen(text), &list) == BOOKMARK_LIST_ACCEPTED &&
                list != nullptr,
            "bookmark document is accepted");
    return list;
}

static void expect_rejected(const char *_Nonnull text, enum bookmark_list_outcome expected,
                            const char *_Nonnull reason)
{
    struct bookmark_list *_Nullable list = nullptr;
    require(bookmark_list_parse(text, strlen(text), &list) == expected && list == nullptr, reason);
}

static void expect_entry(const struct bookmark_list *_Nonnull list, size_t index,
                         const struct bookmark_entry *_Nonnull expected)
{
    struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
    require(bookmark_list_at(list, index, &entry) &&
                strcmp(entry.category, expected->category) == 0 &&
                strcmp(entry.note, expected->note) == 0 && entry.line == expected->line &&
                strcmp(entry.text, expected->text) == 0,
            expected->text);
}

/* 一覧を書き出して、読み直したもの。 */
static struct bookmark_list *_Nonnull rewritten(const struct bookmark_list *_Nonnull list)
{
    struct json_writer *_Nullable writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "writer for bookmarks");
    bookmark_list_write(list, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "bookmark document is complete");
    struct bookmark_list *_Nullable again = nullptr;
    require(bookmark_list_parse(json_writer_text(writer), json_writer_length(writer), &again) ==
                    BOOKMARK_LIST_ACCEPTED &&
                again != nullptr,
            "the written document reads back");
    json_writer_destroy(writer);
    return again;
}

/* 書き出して読み直した一覧が、expected の文書と同じ中身か。 */
static void expect_written(const struct bookmark_list *_Nonnull list, const char *_Nonnull expected)
{
    struct bookmark_list *_Nonnull again = rewritten(list);
    struct bookmark_list *_Nonnull wanted = parsed(expected);
    require(bookmark_list_count(again) == bookmark_list_count(wanted), expected);
    for (size_t index = 0; index < bookmark_list_count(wanted); ++index)
    {
        struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
        require(bookmark_list_at(wanted, index, &entry), "expected entry");
        expect_entry(again, index, &entry);
    }
    bookmark_list_destroy(wanted);
    bookmark_list_destroy(again);
}

static const char *const two_bookmarks =
    "{\"version\": 1, \"bookmarks\": ["
    "{\"category\": \"仕事\", \"note\": \"議事録\", \"line\": 12, \"text\": \"## 決定事項\"},"
    "{\"category\": \"個人\", \"note\": \"買い物\", \"line\": 3, \"text\": \"\"}]}";

static void verify_parse(void)
{
    struct bookmark_list *list = parsed(two_bookmarks);
    struct bookmark_entry beyond = {.category = "", .note = "", .line = 0, .text = ""};
    require(bookmark_list_count(list) == 2 && !bookmark_list_at(list, 2, &beyond) &&
                beyond.line == 0,
            "two bookmarks and a closed end");
    expect_entry(list, 0, &(struct bookmark_entry){"仕事", "議事録", 12, "## 決定事項"});
    expect_entry(list, 1, &(struct bookmark_entry){"個人", "買い物", 3, ""});
    expect_written(list, two_bookmarks);
    bookmark_list_destroy(list);
    list = parsed("{\"version\": 1, \"bookmarks\": []}");
    require(bookmark_list_count(list) == 0, "an empty list is a document");
    bookmark_list_destroy(list);
    bookmark_list_destroy(nullptr);
}

static void verify_rejected(void)
{
    expect_rejected("", BOOKMARK_LIST_MALFORMED, "empty text");
    expect_rejected("[]", BOOKMARK_LIST_MALFORMED, "not an object");
    expect_rejected("{\"bookmarks\": []}", BOOKMARK_LIST_MALFORMED, "version comes first");
    expect_rejected("{\"version\": \"1\", \"bookmarks\": []}", BOOKMARK_LIST_MALFORMED,
                    "version is a number");
    expect_rejected("{\"version\": 2, \"bookmarks\": []}", BOOKMARK_LIST_UNSUPPORTED_VERSION,
                    "a newer version is not read as version 1");
    expect_rejected("{\"version\": 1}", BOOKMARK_LIST_MALFORMED, "bookmarks is required");
    expect_rejected("{\"version\": 1, \"bookmarks\": {}}", BOOKMARK_LIST_MALFORMED,
                    "bookmarks is an array");
    expect_rejected("{\"version\": 1, \"bookmarks\": [1]}", BOOKMARK_LIST_MALFORMED,
                    "a bookmark is an object");
    expect_rejected("{\"version\": 1, \"bookmarks\": [], \"more\": 1}", BOOKMARK_LIST_MALFORMED,
                    "no extra key");
    expect_rejected("{\"version\": 1, \"bookmarks\": []} 1", BOOKMARK_LIST_MALFORMED,
                    "nothing after the document");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"note\": \"n\", \"category\": \"c\", \"line\": 1, \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "the key order is fixed");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": 1, \"line\": 1, \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "note is a string");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": \"1\", \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "line is a number");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": 1}]}",
                    BOOKMARK_LIST_MALFORMED, "text is required");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": 1, \"text\": \"\", \"x\": 1}]}",
                    BOOKMARK_LIST_MALFORMED, "no extra key in a bookmark");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"\", \"note\": \"n\", \"line\": 1, \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "an empty category is not a bookmark");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": 0, \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "lines start at 1");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"a\\u0000b\", \"line\": 1, \"text\": \"\"}]}",
                    BOOKMARK_LIST_MALFORMED, "a name with NUL is not a name");
    expect_rejected("{\"version\": 1, \"bookmarks\": ["
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": 1, \"text\": \"\"},"
                    "{\"category\": \"c\", \"note\": \"n\", \"line\": 1, \"text\": \"x\"}]}",
                    BOOKMARK_LIST_MALFORMED, "the same place twice is malformed");
}

/* 名前と字の長さの上限。上限ちょうどは通り、1 つ超えると断る。 */
static void verify_limits(void)
{
    char name[bookmark_list_name_limit + 2];
    char text[bookmark_list_text_limit + 2];
    memset(name, 'n', sizeof name);
    memset(text, 't', sizeof text);
    name[bookmark_list_name_limit] = '\0';
    text[bookmark_list_text_limit] = '\0';
    struct bookmark_list *empty = nullptr;
    struct bookmark_list *list = nullptr;
    require(bookmark_list_empty(&empty) == BOOKMARK_LIST_ACCEPTED, "empty list");
    struct bookmark_entry entry = {.category = name, .note = name, .line = 1, .text = text};
    require(bookmark_list_added(empty, &entry, &list) == BOOKMARK_LIST_ACCEPTED,
            "names and text at their limits are kept");
    struct bookmark_list *copy = rewritten(list);
    expect_entry(copy, 0, &entry);
    bookmark_list_destroy(copy);
    bookmark_list_destroy(list);
    list = nullptr;
    name[bookmark_list_name_limit] = 'n';
    name[bookmark_list_name_limit + 1] = '\0';
    require(bookmark_list_added(empty, &entry, &list) == BOOKMARK_LIST_INVALID && list == nullptr,
            "a name one byte over the limit is refused");
    name[bookmark_list_name_limit] = '\0';
    text[bookmark_list_text_limit] = 't';
    text[bookmark_list_text_limit + 1] = '\0';
    require(bookmark_list_added(empty, &entry, &list) == BOOKMARK_LIST_INVALID,
            "text one byte over the limit is refused");
    text[bookmark_list_text_limit] = '\0';
    entry.line = 0;
    require(bookmark_list_added(empty, &entry, &list) == BOOKMARK_LIST_INVALID, "line 0");
    entry.line = 1;
    entry.note = "";
    require(bookmark_list_added(empty, &entry, &list) == BOOKMARK_LIST_INVALID, "empty note");
    bookmark_list_destroy(empty);
}

static void verify_add_remove(void)
{
    struct bookmark_list *list = parsed(two_bookmarks);
    struct bookmark_list *next = nullptr;
    struct bookmark_entry third = {"仕事", "議事録", 40, "次回"};
    size_t index = 9;
    require(!bookmark_list_find(list, &third, &index) && index == 9, "not yet bookmarked");
    require(bookmark_list_added(list, &third, &next) == BOOKMARK_LIST_ACCEPTED &&
                bookmark_list_count(next) == 3 && bookmark_list_count(list) == 2,
            "adding makes a new list and leaves the old one");
    expect_entry(next, 2, &third);
    require(bookmark_list_find(next, &third, &index) && index == 2, "the added place is found");
    struct bookmark_list *same = nullptr;
    third.text = "字が違っても同じ場所";
    require(bookmark_list_added(next, &third, &same) == BOOKMARK_LIST_DUPLICATE && same == nullptr,
            "one bookmark per place");
    struct bookmark_list *fewer = nullptr;
    require(bookmark_list_removed(next, 0, &fewer) == BOOKMARK_LIST_ACCEPTED &&
                bookmark_list_count(fewer) == 2,
            "removing makes a new list");
    expect_entry(fewer, 0, &(struct bookmark_entry){"個人", "買い物", 3, ""});
    bookmark_list_destroy(fewer);
    bookmark_list_destroy(next);
    bookmark_list_destroy(list);
}

static void verify_full(void)
{
    struct bookmark_list *list = nullptr;
    require(bookmark_list_empty(&list) == BOOKMARK_LIST_ACCEPTED, "empty list");
    for (size_t line = 1; line <= bookmark_list_limit; ++line)
    {
        struct bookmark_list *next = nullptr;
        struct bookmark_entry entry = {"c", "n", line, ""};
        require(bookmark_list_added(list, &entry, &next) == BOOKMARK_LIST_ACCEPTED, "fill");
        bookmark_list_destroy(list);
        list = next;
    }
    struct bookmark_list *over = nullptr;
    struct bookmark_entry entry = {"c", "n", bookmark_list_limit + 1, ""};
    require(bookmark_list_added(list, &entry, &over) == BOOKMARK_LIST_FULL && over == nullptr &&
                bookmark_list_count(list) == bookmark_list_limit,
            "the list holds its limit and no more");
    bookmark_list_destroy(list);
}

/* 名前変更・移動・カテゴリ名の変更・ごみ箱に付いて行く。 */
static void verify_follow(void)
{
    struct bookmark_list *list =
        parsed("{\"version\": 1, \"bookmarks\": ["
               "{\"category\": \"A\", \"note\": \"one\", \"line\": 1, \"text\": \"a\"},"
               "{\"category\": \"A\", \"note\": \"two\", \"line\": 1, \"text\": \"b\"},"
               "{\"category\": \"B\", \"note\": \"one\", \"line\": 5, \"text\": \"c\"},"
               "{\"category\": \"A\", \"note\": \"one\", \"line\": 9, \"text\": \"d\"}]}");
    struct bookmark_list *next = nullptr;
    struct bookmark_entry from = {"A", "one", 0, ""};
    struct bookmark_entry renamed = {"A", "uno", 0, ""};
    require(bookmark_list_retargeted(list, &from, &renamed, &next) == BOOKMARK_LIST_ACCEPTED,
            "rename a note");
    expect_entry(next, 0, &(struct bookmark_entry){"A", "uno", 1, "a"});
    expect_entry(next, 1, &(struct bookmark_entry){"A", "two", 1, "b"});
    expect_entry(next, 2, &(struct bookmark_entry){"B", "one", 5, "c"});
    expect_entry(next, 3, &(struct bookmark_entry){"A", "uno", 9, "d"});
    bookmark_list_destroy(next);
    next = nullptr;
    /* 移した先に同じ行の印があれば、後のものを落とす。 */
    struct bookmark_entry onto = {"A", "two", 0, ""};
    require(bookmark_list_retargeted(list, &from, &onto, &next) == BOOKMARK_LIST_ACCEPTED &&
                bookmark_list_count(next) == 3,
            "retargeting onto an existing place keeps one bookmark there");
    expect_entry(next, 0, &(struct bookmark_entry){"A", "two", 1, "a"});
    expect_entry(next, 2, &(struct bookmark_entry){"A", "two", 9, "d"});
    bookmark_list_destroy(next);
    next = nullptr;
    struct bookmark_entry bad = {"A", "", 0, ""};
    require(bookmark_list_retargeted(list, &from, &bad, &next) == BOOKMARK_LIST_INVALID &&
                next == nullptr,
            "an invalid new name is refused");
    require(bookmark_list_recategorized(list, "A", "B", &next) == BOOKMARK_LIST_ACCEPTED &&
                bookmark_list_count(next) == 4,
            "rename a category");
    expect_entry(next, 0, &(struct bookmark_entry){"B", "one", 1, "a"});
    expect_entry(next, 2, &(struct bookmark_entry){"B", "one", 5, "c"});
    bookmark_list_destroy(next);
    next = nullptr;
    require(bookmark_list_without(list, &from, &next) == BOOKMARK_LIST_ACCEPTED &&
                bookmark_list_count(next) == 2,
            "a trashed note takes its bookmarks with it");
    expect_entry(next, 0, &(struct bookmark_entry){"A", "two", 1, "b"});
    expect_entry(next, 1, &(struct bookmark_entry){"B", "one", 5, "c"});
    bookmark_list_destroy(next);
    bookmark_list_destroy(list);
}

static void expect_place_text(const char *_Nonnull body, size_t line,
                              const char *_Nonnull expected)
{
    char text[bookmark_list_text_limit + 1];
    memset(text, 'x', sizeof text);
    bookmark_place_text(body, strlen(body), line, text);
    require(strcmp(text, expected) == 0, expected);
}

static void verify_place_text(void)
{
    const char *body = "# 見出し

  	字下げ の行  
last";
    expect_place_text(body, 1, "# 見出し");
    expect_place_text(body, 2, "");
    expect_place_text(body, 3, "字下げ の行");
    expect_place_text(body, 4, "last");
    expect_place_text(body, 5, "");
    expect_place_text(body, 0, "");
    expect_place_text("", 1, "");
    expect_place_text("a
", 2, "");
    /* 長い行は上限で切り、文字の途中では切らない（「あ」は 3 バイト。200 = 66 字と 2 バイト）。 */
    char longer[3 * 80 + 1] = {0};
    for (size_t at = 0; at < 80; ++at)
        memcpy(longer + at * 3, "あ", 3);
    char text[bookmark_list_text_limit + 1];
    bookmark_place_text(longer, strlen(longer), 1, text);
    require(strlen(text) == 66 * 3, "a long line is cut at a character boundary");
}

static void verify_place_resolve(void)
{
    const char *body = "a
b
c
b
e
b
";
    size_t length = strlen(body);
    require(bookmark_place_resolve(body, length, 2, "b") == 2, "the line still holds its text");
    require(bookmark_place_resolve(body, length, 3, "b") == 2,
            "an equally near line before wins");
    require(bookmark_place_resolve(body, length, 5, "b") == 4,
            "the nearest line with the same text");
    require(bookmark_place_resolve(body, length, 6, "c") == 3, "a line that moved up is found");
    require(bookmark_place_resolve(body, length, 1, "e") == 5, "a line that moved down is found");
    require(bookmark_place_resolve(body, length, 3, "zzz") == 3,
            "text that is gone keeps the remembered line");
    require(bookmark_place_resolve(body, length, 3, "") == 3,
            "an empty line is not searched for");
    require(bookmark_place_resolve(body, length, 40, "zzz") == 6,
            "a line past the end goes to the last line");
    require(bookmark_place_resolve("", 0, 7, "x") == 1, "an empty body has one line");
    require(bookmark_place_resolve("  b  
", 7, 9, "b") == 1,
            "the comparison ignores surrounding blanks");
}

void run_bookmark_tests(void)
{
    verify_place_text();
    verify_place_resolve();
    verify_parse();
    verify_rejected();
    verify_limits();
    verify_add_remove();
    verify_full();
    verify_follow();
}
