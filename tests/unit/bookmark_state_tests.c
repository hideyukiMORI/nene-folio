/* #1417 / ADR 0132: ブックマークの付け外しと保存（状態の側）。保存してある本文は、共有の偽物の
 * 既定の "# Hello\n\nbody"。 */
#include "appearance_port.h"
#include "folio_state.h"
#include "persistence_port.h"
#include "regex_port.h"
#include "unit_tests.h"

#include <stdio.h>
#include <string.h>

static const char *const categories_text =
    "{\"version\": 1, \"categories\": ["
    "{\"name\": \"alpha\", \"color\": \"#112233\", \"expanded\": true}]}";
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

void run_bookmark_state_tests(void)
{
    verify_toggle();
    verify_refusals();
    verify_loaded();
}
