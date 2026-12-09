/* #1417 / ADR 0132: ブックマークの付け外しと保存（状態の側）。保存してある本文は、共有の偽物の
 * 既定の "# Hello\n\nbody"。 */
#include "allocation_probe.h"
#include "appearance_port.h"
#include "bookmark_list.h"
#include "bookmark_view.h"
#include "category_name.h"
#include "category_rename_target.h"
#include "folio_state.h"
#include "note_name.h"
#include "persistence_port.h"
#include "regex_port.h"
#include "unit_tests.h"

#include <stdio.h>
#include <string.h>

/* 偽物の走査（A・B・C）と合うカテゴリ。A だけ別のノート（four / five）を持たせ、移動を通す。 */
static const char *const categories_text =
    "{\"version\": 1, \"categories\": ["
    "{\"name\": \"B\", \"color\": \"#111111\", \"expanded\": true},"
    "{\"name\": \"A\", \"color\": \"#222222\", \"expanded\": true}]}";
static const char *const other_scanned[] = {"four", "five", nullptr};
static const char *const notes_text = "{\"version\": 1, \"notes\": [\"one\", \"two\"]}";

static struct persistence_port port;
static struct appearance_port looks;
static struct regex_port finder;

static struct folio_state *_Nonnull bookmark_state(struct persistence_adapter *_Nonnull adapter)
{
    port = test_adapter_port(adapter);
    looks = test_appearance_port();
    finder = test_regex_port();
    struct folio_state *state = nullptr;
    require(folio_state_create(test_ports(&port, &looks, &finder), &state) == FOLIO_STATE_READY,
            "state for bookmarks");
    return state;
}

static void select_first(struct folio_state *_Nonnull state)
{
    require(folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY,
            "select alpha / one");
}

static void expect_bookmark(const struct folio_state *_Nonnull state, size_t index, size_t line,
                            const char *_Nonnull text)
{
    struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
    require(folio_state_bookmark_at(state, index, &entry), "the bookmark is readable");
    /* 名前は、偽物の走査と突き合わせた後の一覧のもの（台帳の字面そのままではない）。 */
    require(strcmp(entry.category, folio_state_category_name(state, 0)) == 0 &&
                strcmp(entry.note, folio_state_note_name(
                                       state, (struct note_ref){.category = 0, .note = 0})) == 0,
            "the bookmark names its note");
    require(entry.line == line, "the bookmark keeps its line");
    require(strcmp(entry.text, text) == 0, text);
}

/* #1426: いまのノートの印の行を、一覧の順のまま返す。入れ物が足りなければ入る分だけ。ノートを
 * 選んでいない・別のノートでは 0。 */
static void verify_lines(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct folio_state *state = bookmark_state(adapter);
    size_t lines[4] = {0, 0, 0, 0};
    bool now = false;
    require(folio_state_bookmark_lines(state, lines, 4) == 0, "no lines before a note is selected");
    select_first(state);
    require(folio_state_bookmark_lines(state, lines, 4) == 0, "no lines without bookmarks");
    require(folio_state_toggle_bookmark(state, 3, &now) == FOLIO_STATE_READY &&
                folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_READY,
            "two bookmarks in the open note");
    require(folio_state_bookmark_lines(state, lines, 4) == 2 && lines[0] == 3 && lines[1] == 1 &&
                lines[2] == 0,
            "the open note's bookmarked lines in list order");
    lines[0] = 0;
    require(folio_state_bookmark_lines(state, lines, 1) == 1 && lines[0] == 3 && lines[1] == 1,
            "no more lines than the caller holds");
    require(folio_state_select_note(state, 0, 1, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY,
            "select another note");
    require(folio_state_bookmark_lines(state, lines, 4) == 0, "another note has its own lines");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

static void verify_toggle(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct folio_state *state = bookmark_state(adapter);
    bool now = false;
    require(folio_state_bookmark_count(state) == 0 && !folio_state_bookmarked(state, 1),
            "no bookmarks without a file");
    require(folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_NOTHING_SELECTED && !now,
            "nothing is selected yet");
    select_first(state);
    require(folio_state_toggle_bookmark(state, 3, &now) == FOLIO_STATE_READY && now &&
                folio_state_bookmarked(state, 3) && !folio_state_bookmarked(state, 1) &&
                folio_state_bookmark_count(state) == 1,
            "line 3 is bookmarked");
    expect_bookmark(state, 0, 3, "body");
    require(strstr(test_adapter_bookmarks_written(adapter), folio_state_category_name(state, 0)) !=
                    nullptr &&
                strstr(test_adapter_bookmarks_written(adapter), "body") != nullptr,
            "the change is written to the bookmarks file");
    require(folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_READY && now, "line 1");
    expect_bookmark(state, 1, 1, "# Hello");
    require(folio_state_toggle_bookmark(state, 2, &now) == FOLIO_STATE_READY && now,
            "an empty line can be bookmarked");
    expect_bookmark(state, 2, 2, "");
    require(folio_state_toggle_bookmark(state, 3, &now) == FOLIO_STATE_READY && !now &&
                !folio_state_bookmarked(state, 3) && folio_state_bookmark_count(state) == 2,
            "the same intent removes it");
    struct bookmark_entry beyond = {.category = "", .note = "", .line = 7, .text = ""};
    require(!folio_state_bookmark_at(state, 2, &beyond) && beyond.line == 7, "closed end");
    /* 別のノートの同じ行は、別の場所。 */
    require(folio_state_select_note(state, 0, 1, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY &&
                !folio_state_bookmarked(state, 1),
            "another note has its own places");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

/* 書けなければ何も変えない。読めない形のファイルは上書きしない。 */
static void verify_refusals(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_bookmarks(adapter, nullptr, false);
    struct folio_state *state = bookmark_state(adapter);
    select_first(state);
    bool now = true;
    require(folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_STORE_FAILED && now &&
                folio_state_bookmark_count(state) == 0,
            "a failed write changes nothing");
    folio_state_destroy(state);
    test_adapter_bookmarks(adapter, "{\"version\": 2, \"bookmarks\": []}", true);
    state = bookmark_state(adapter);
    select_first(state);
    require(folio_state_bookmark_count(state) == 0 &&
                folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_BOOKMARKS_UNREADABLE &&
                folio_state_bookmarks_outcome(state) == FOLIO_STATE_BOOKMARKS_UNREADABLE &&
                test_adapter_bookmarks_written(adapter)[0] == '\0',
            "an unreadable file is never overwritten");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

/* ファイルにある一覧を読み、上限では断る。ファイルの中の名前は、先に作った状態の一覧から取る。 */
static void verify_loaded(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct folio_state *state = bookmark_state(adapter);
    char text[1024];
    int written =
        snprintf(text, sizeof text,
                 "{\"version\": 1, \"bookmarks\": ["
                 "{\"category\": \"%s\", \"note\": \"%s\", \"line\": 3, \"text\": \"body\"},"
                 "{\"category\": \"gone\", \"note\": \"none\", \"line\": 9, \"text\": \"x\"}]}",
                 folio_state_category_name(state, 0),
                 folio_state_note_name(state, (struct note_ref){.category = 0, .note = 0}));
    require(written > 0 && (size_t)written < sizeof text, "the bookmarks text fits");
    folio_state_destroy(state);
    test_adapter_bookmarks(adapter, text, true);
    state = bookmark_state(adapter);
    select_first(state);
    require(folio_state_bookmark_count(state) == 2 && folio_state_bookmarked(state, 3),
            "bookmarks are read at start, including ones whose note is gone");
    expect_bookmark(state, 0, 3, "body");
    bool now = false;
    for (size_t line = 10; folio_state_bookmark_count(state) < 256; ++line)
        require(folio_state_toggle_bookmark(state, line, &now) == FOLIO_STATE_READY && now,
                "fill to the limit");
    require(folio_state_toggle_bookmark(state, 1, &now) == FOLIO_STATE_BOOKMARKS_FULL &&
                folio_state_bookmark_count(state) == 256,
            "the limit is refused in one line");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

/* 1 行目と 3 行目に印を付けた状態と、そのノートのカテゴリ名・ノート名（写し）。 */
struct marked
{
    struct persistence_adapter *_Nonnull adapter;
    struct folio_state *_Nonnull state;
    char category[64];
    char note[64];
};

static struct marked marked_state(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_second_notes(adapter, "A", "{\"version\": 1, \"notes\": [\"four\", \"five\"]}",
                              other_scanned);
    struct marked made = {.adapter = adapter, .state = bookmark_state(adapter)};
    select_first(made.state);
    bool now = false;
    require(folio_state_toggle_bookmark(made.state, 1, &now) == FOLIO_STATE_READY &&
                folio_state_toggle_bookmark(made.state, 3, &now) == FOLIO_STATE_READY,
            "two bookmarks on the first note");
    (void)snprintf(made.category, sizeof made.category, "%s",
                   folio_state_category_name(made.state, 0));
    (void)snprintf(made.note, sizeof made.note, "%s",
                   folio_state_note_name(made.state, (struct note_ref){.category = 0, .note = 0}));
    return made;
}

static void expect_place(const struct folio_state *_Nonnull state, size_t index,
                         const char *_Nonnull category, const char *_Nonnull note)
{
    struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
    require(folio_state_bookmark_at(state, index, &entry), "the bookmark is readable");
    require(strcmp(entry.category, category) == 0, category);
    require(strcmp(entry.note, note) == 0, note);
}

static void drop(struct marked made)
{
    folio_state_destroy(made.state);
    test_adapter_destroy(made.adapter);
}

/* ノートの名前を変えると、件は新しい名前を指す。 */
static void verify_follow_note_rename(void)
{
    struct marked made = marked_state();
    struct note_name *name = nullptr;
    require(note_name_create("renamed", 7, &name) == NOTE_NAME_ACCEPTED, "a new name");
    require(folio_state_rename_note(made.state, name, u"", 0) == FOLIO_STATE_READY,
            "the note is renamed");
    note_name_destroy(name);
    require(folio_state_bookmark_count(made.state) == 2, "both bookmarks follow");
    expect_place(made.state, 0, made.category, "renamed");
    expect_place(made.state, 1, made.category, "renamed");
    require(strstr(test_adapter_bookmarks_written(made.adapter), "renamed") != nullptr,
            "the followed list is written");
    drop(made);
}

/* カテゴリの名前を変えると、件は新しいカテゴリ名を指す。 */
static void verify_follow_category_rename(void)
{
    struct marked made = marked_state();
    struct category_name *name = nullptr;
    require(category_name_create("Zeta", 4, &name) == CATEGORY_NAME_ACCEPTED, "a category name");
    struct category_rename_target target = {.category = 0, .name = name};
    require(folio_state_rename_category(made.state, &target, u"", 0) == FOLIO_STATE_READY,
            "the category is renamed");
    category_name_destroy(name);
    require(folio_state_bookmark_count(made.state) == 2, "both bookmarks follow");
    expect_place(made.state, 0, "Zeta", made.note);
    drop(made);
}

/* 別のカテゴリへ移すと移した先を指し、ごみ箱へ移すと外れる。別のノートの件は残る。 */
static void verify_follow_move_and_trash(void)
{
    struct marked made = marked_state();
    char other[64];
    (void)snprintf(other, sizeof other, "%s", folio_state_category_name(made.state, 1));
    struct note_ref first = {.category = 0, .note = 0};
    require(folio_state_move_note_to_category(made.state, first, 1) == FOLIO_STATE_READY,
            "the note moves to the next category");
    require(folio_state_bookmark_count(made.state) == 2, "both bookmarks follow the move");
    expect_place(made.state, 0, other, made.note);
    drop(made);
    made = marked_state();
    bool now = false;
    require(folio_state_select_note(made.state, 0, 1, FOLIO_UNTITLED_PROTECT) ==
                    FOLIO_STATE_READY &&
                folio_state_toggle_bookmark(made.state, 2, &now) == FOLIO_STATE_READY && now,
            "a bookmark on another note");
    require(folio_state_trash_note(made.state, first, u"", 0) == FOLIO_STATE_READY,
            "the first note goes to the bin");
    require(folio_state_bookmark_count(made.state) == 1, "its bookmarks are removed");
    struct bookmark_entry kept = {.category = "", .note = "", .line = 0, .text = ""};
    require(folio_state_bookmark_at(made.state, 0, &kept) && kept.line == 2 &&
                strcmp(kept.note, made.note) != 0,
            "the other note keeps its bookmark");
    drop(made);
}

/* 確保の失敗（測定ビルドでだけ注入が効く）。各筋書きは、最後まで行けたら true。 */
static bool list_scenario(void)
{
    static const char text[] =
        "{\"version\": 1, \"bookmarks\": ["
        "{\"category\": \"B\", \"note\": \"one\", \"line\": 1, \"text\": \"a\"},"
        "{\"category\": \"B\", \"note\": \"two\", \"line\": 2, \"text\": \"b\"}]}";
    struct bookmark_entry extra = {.category = "A", .note = "n", .line = 4, .text = "t"};
    struct bookmark_entry from = {.category = "B", .note = "one", .line = 0, .text = ""};
    struct bookmark_entry to = {.category = "C", .note = "uno", .line = 0, .text = ""};
    struct bookmark_list *made[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    struct bookmark_list *inserted = nullptr;
    struct bookmark_view *view = nullptr;
    bool completed =
        bookmark_list_parse(text, sizeof text - 1, &made[0]) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_inserted(made[0], 1, &extra, &inserted) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_view_create(made[0], "", &view) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_added(made[0], &extra, &made[1]) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_removed(made[1], 0, &made[2]) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_retargeted(made[0], &from, &to, &made[3]) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_recategorized(made[0], "B", "Z", &made[4]) == BOOKMARK_LIST_ACCEPTED &&
        bookmark_list_without(made[0], &from, &made[5]) == BOOKMARK_LIST_ACCEPTED;
    for (size_t at = 0; at < 6; ++at)
        bookmark_list_destroy(made[at]);
    bookmark_view_destroy(view);
    bookmark_list_destroy(inserted);
    return completed;
}

/* 状態の側: 読む・付ける・外す・ごみ箱への追随。どの確保が落ちても型のある結果で、壊れない。 */
static bool state_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_bookmarks(adapter,
                           "{\"version\": 1, \"bookmarks\": [{\"category\": \"gone\", "
                           "\"note\": \"none\", \"line\": 9, \"text\": \"x\"}]}",
                           true);
    port = test_adapter_port(adapter);
    looks = test_appearance_port();
    finder = test_regex_port();
    struct folio_state *state = nullptr;
    bool now = false;
    enum folio_state_outcome outcome =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_toggle_bookmark(state, 3, &now);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_toggle_bookmark(state, 3, &now);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_toggle_bookmark(state, 1, &now);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_preview_bookmark(state, 1);
    size_t restored = 0;
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_filter_bookmarks(state, "");
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_remove_bookmark(state, 0);
    if (outcome == FOLIO_STATE_READY)
        outcome = folio_state_restore_bookmark(state, &restored);
    if (outcome == FOLIO_STATE_READY)
        outcome =
            folio_state_trash_note(state, (struct note_ref){.category = 0, .note = 0}, u"", 0);
    require(outcome == FOLIO_STATE_READY || outcome == FOLIO_STATE_OUT_OF_MEMORY ||
                outcome == FOLIO_STATE_STORE_FAILED,
            "a failed allocation around bookmarks remains typed");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return outcome == FOLIO_STATE_READY;
}

static void exhaust(bool (*_Nonnull scenario)(void), const char *_Nonnull description)
{
    for (size_t nth = 1; nth < 4096; ++nth)
    {
        allocation_probe_fail_at(nth);
        bool completed = scenario();
        allocation_probe_fail_at(0);
        if (completed)
            return;
    }
    require(false, description);
}

/* 注入が効くのは測定ビルドだけ（正典のビルドでは中核が本物の CRT を呼ぶ）。 */
static void verify_allocations(void)
{
    allocation_probe_fail_at(1);
    struct bookmark_list *list = nullptr;
    bool active = bookmark_list_empty(&list) == BOOKMARK_LIST_OUT_OF_MEMORY;
    allocation_probe_fail_at(0);
    bookmark_list_destroy(list);
    if (!active)
        return;
    exhaust(list_scenario, "bookmark list scenario never completed");
    exhaust(state_scenario, "bookmark state scenario never completed");
}

/* #1425: 一覧の件が指す先・プレビュー・外す。保存してある本文は "# Hello\n\nbody"。 */
static void verify_list_surface(void)
{
    struct marked made = marked_state();
    struct folio_state *state = made.state;
    struct note_ref ref = {.category = 9, .note = 9};
    require(folio_state_bookmark_target(state, 0, &ref) == FOLIO_STATE_READY && ref.category == 0 &&
                ref.note == 0,
            "a bookmark resolves to its note");
    require(folio_state_bookmark_target(state, 7, &ref) == FOLIO_STATE_NO_SUCH_NOTE &&
                ref.category == 0,
            "an index past the end names no note");
    require(folio_state_bookmark_preview_count(state) == 0 &&
                folio_state_bookmark_preview_target(state) == 0,
            "no preview before one is asked for");
    require(folio_state_preview_bookmark(state, 1) == FOLIO_STATE_READY &&
                folio_state_bookmark_preview_count(state) == 3 &&
                folio_state_bookmark_preview_target(state) == 3,
            "the preview holds the note and the line of the bookmark");
    struct history_diff_line line = {.kind = LINE_DIFF_GAP, .text = "", .length = 0, .line = 0};
    require(folio_state_bookmark_preview_line(state, 2, &line) && line.kind == LINE_DIFF_SAME &&
                line.line == 3 && line.length == 4 && memcmp(line.text, "body", 4) == 0,
            "a preview line is the stored line");
    require(folio_state_bookmark_preview_line(state, 1, &line) && line.length == 0 &&
                !folio_state_bookmark_preview_line(state, 3, &line),
            "an empty line is a line, and the end is closed");
    require(folio_state_bookmark_line(state, 1) == 3 && folio_state_bookmark_line(state, 9) == 1,
            "the line in the open note");
    require(folio_state_remove_bookmark(state, 9) == FOLIO_STATE_NO_SUCH_NOTE &&
                folio_state_remove_bookmark(state, 0) == FOLIO_STATE_READY &&
                folio_state_bookmark_count(state) == 1 &&
                folio_state_bookmark_preview_count(state) == 0,
            "removing one drops it and the preview");
    require(folio_state_preview_bookmark(state, 0) == FOLIO_STATE_READY,
            "the remaining one is previewed");
    folio_state_close_bookmarks(state);
    require(folio_state_bookmark_preview_count(state) == 0, "closing drops the preview");
    drop(made);
}

/* 一覧の面の並び・絞り込み・「元に戻す」。印は 1 行目と 3 行目（同じノート）。 */
static void verify_list_view(void)
{
    struct marked made = marked_state();
    struct folio_state *state = made.state;
    struct bookmark_view_row row = {.heading = false, .index = 9};
    size_t at = 9;
    require(folio_state_bookmark_row_count(state) == 0 && folio_state_bookmark_shown(state) == 0 &&
                !folio_state_bookmark_row(state, 0, &row) &&
                !folio_state_bookmark_row_of(state, 0, &at) && !folio_state_bookmark_removed(state),
            "no rows before the surface asks for them");
    require(folio_state_remove_bookmark(state, 1) == FOLIO_STATE_READY &&
                !folio_state_bookmark_removed(state),
            "removing outside the surface keeps nothing to undo");
    bool now = false;
    require(folio_state_toggle_bookmark(state, 3, &now) == FOLIO_STATE_READY && now,
            "the bookmark is back for the rest");
    require(folio_state_filter_bookmarks(state, "") == FOLIO_STATE_READY &&
                folio_state_bookmark_row_count(state) == 3 &&
                folio_state_bookmark_shown(state) == 2,
            "one heading and two bookmarks");
    require(folio_state_bookmark_row(state, 0, &row) && row.heading && row.index == 0 &&
                folio_state_bookmark_row(state, 2, &row) && !row.heading && row.index == 1 &&
                folio_state_bookmark_row_of(state, 1, &at) && at == 2,
            "rows name the bookmarks");
    require(folio_state_filter_bookmarks(state, "BODY") == FOLIO_STATE_READY &&
                folio_state_bookmark_row_count(state) == 2 &&
                folio_state_bookmark_shown(state) == 1 &&
                folio_state_bookmark_row(state, 1, &row) && row.index == 1,
            "the filter narrows by the line text");
    drop(made);
}

/* 外した件は、面を開いているあいだ、元の場所へ戻せる。 */
static void verify_list_undo(void)
{
    struct marked made = marked_state();
    struct folio_state *state = made.state;
    require(folio_state_filter_bookmarks(state, "BODY") == FOLIO_STATE_READY &&
                folio_state_bookmark_row_count(state) == 2,
            "rows under a filter");
    size_t restored = 9;
    require(folio_state_restore_bookmark(state, &restored) == FOLIO_STATE_NO_SUCH_NOTE &&
                restored == 9,
            "nothing to undo yet");
    require(folio_state_remove_bookmark(state, 1) == FOLIO_STATE_READY &&
                folio_state_bookmark_count(state) == 1 && folio_state_bookmark_removed(state) &&
                folio_state_bookmark_row_count(state) == 0,
            "removing rebuilds the rows under the same filter and keeps the one to undo");
    require(folio_state_restore_bookmark(state, &restored) == FOLIO_STATE_READY && restored == 1 &&
                folio_state_bookmark_count(state) == 2 && !folio_state_bookmark_removed(state) &&
                folio_state_bookmark_row_count(state) == 2,
            "undo puts it back where it was");
    expect_bookmark(state, 1, 3, "body");
    require(folio_state_remove_bookmark(state, 0) == FOLIO_STATE_READY &&
                folio_state_restore_bookmark(state, &restored) == FOLIO_STATE_READY &&
                restored == 0,
            "the first one comes back first");
    expect_bookmark(state, 1, 3, "body");
    require(folio_state_remove_bookmark(state, 0) == FOLIO_STATE_READY, "remove once more");
    folio_state_leave_bookmarks(state);
    require(folio_state_bookmark_row_count(state) == 0 && !folio_state_bookmark_removed(state) &&
                folio_state_restore_bookmark(state, &restored) == FOLIO_STATE_NO_SUCH_NOTE,
            "leaving drops the rows, the filter and the one to undo");
    require(folio_state_filter_bookmarks(state, "") == FOLIO_STATE_READY &&
                folio_state_bookmark_row_count(state) == 2,
            "the filter does not outlive the surface");
    drop(made);
}

/* 書けないときは、外すのも戻すのも一覧を変えない。長すぎる絞り込みは先頭だけを使う。 */
static void verify_list_view_refusals(void)
{
    struct marked made = marked_state();
    struct folio_state *state = made.state;
    require(folio_state_filter_bookmarks(state, "") == FOLIO_STATE_READY, "rows");
    test_adapter_bookmarks(made.adapter, nullptr, false);
    require(folio_state_remove_bookmark(state, 0) == FOLIO_STATE_STORE_FAILED &&
                folio_state_bookmark_count(state) == 2 && !folio_state_bookmark_removed(state),
            "a failed write removes nothing and keeps nothing to undo");
    test_adapter_bookmarks(made.adapter, nullptr, true);
    require(folio_state_remove_bookmark(state, 0) == FOLIO_STATE_READY, "removed");
    test_adapter_bookmarks(made.adapter, nullptr, false);
    size_t restored = 9;
    require(folio_state_restore_bookmark(state, &restored) == FOLIO_STATE_STORE_FAILED &&
                folio_state_bookmark_count(state) == 1 && folio_state_bookmark_removed(state),
            "a failed write restores nothing and the undo stays");
    test_adapter_bookmarks(made.adapter, nullptr, true);
    char query[600];
    memset(query, 'q', sizeof query - 1);
    query[sizeof query - 1] = '\0';
    require(folio_state_filter_bookmarks(state, query) == FOLIO_STATE_READY &&
                folio_state_bookmark_row_count(state) == 0,
            "an overlong filter is cut, not refused");
    drop(made);
}

/* 指す先が無い印は、一覧には残り、プレビューを持たない。 */
static void verify_list_missing(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_bookmarks(adapter,
                           "{\"version\": 1, \"bookmarks\": ["
                           "{\"category\": \"gone\", \"note\": \"none\", \"line\": 9, "
                           "\"text\": \"x\"},"
                           "{\"category\": \"B\", \"note\": \"none\", \"line\": 2, "
                           "\"text\": \"y\"}]}",
                           false);
    struct folio_state *state = bookmark_state(adapter);
    struct note_ref ref = {.category = 5, .note = 5};
    require(folio_state_bookmark_target(state, 0, &ref) == FOLIO_STATE_NO_SUCH_CATEGORY &&
                folio_state_bookmark_target(state, 1, &ref) == FOLIO_STATE_NO_SUCH_NOTE &&
                ref.category == 5,
            "a bookmark whose note is gone names nothing");
    require(folio_state_preview_bookmark(state, 0) == FOLIO_STATE_NO_SUCH_CATEGORY &&
                folio_state_preview_bookmark(state, 1) == FOLIO_STATE_NO_SUCH_NOTE &&
                folio_state_bookmark_preview_count(state) == 0,
            "no preview for a bookmark whose note is gone");
    require(folio_state_remove_bookmark(state, 0) == FOLIO_STATE_STORE_FAILED &&
                folio_state_bookmark_count(state) == 2,
            "a failed write keeps the list");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

void run_bookmark_state_tests(void)
{
    verify_list_surface();
    verify_list_view();
    verify_list_undo();
    verify_list_view_refusals();
    verify_list_missing();
    verify_allocations();
    verify_follow_note_rename();
    verify_follow_category_rename();
    verify_follow_move_and_trash();
    verify_toggle();
    verify_lines();
    verify_refusals();
    verify_loaded();
}
