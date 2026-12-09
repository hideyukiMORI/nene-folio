/* #1413 / ADR 0131: 履歴の版と保存してある本文の見比べ（状態の側）。保存してある本文は、共有の
 * 偽物の既定の "# Hello\n\nbody"。 */
#include "appearance_port.h"
#include "folio_state.h"
#include "persistence_port.h"
#include "regex_port.h"
#include "unit_tests.h"

#include <stdlib.h>
#include <string.h>

static const char *const categories_text =
    "{\"version\": 1, \"categories\": ["
    "{\"name\": \"alpha\", \"color\": \"#112233\", \"expanded\": true}]}";
static const char *const notes_text = "{\"version\": 1, \"notes\": [\"one\"]}";

static struct persistence_port port;
static struct appearance_port looks;
static struct regex_port finder;

static struct folio_state *_Nonnull compare_state(struct persistence_adapter *_Nonnull adapter)
{
    port = test_adapter_port(adapter);
    looks = test_appearance_port();
    finder = test_regex_port();
    struct folio_state *state = nullptr;
    require(folio_state_create(test_ports(&port, &looks, &finder), &state) == FOLIO_STATE_READY &&
                folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY,
            "state with the first note selected");
    return state;
}

static void expect_diff_line(const struct folio_state *_Nonnull state, size_t at,
                             enum line_diff_kind kind, const char *_Nonnull text)
{
    struct history_diff_line line = {};
    require(folio_state_history_diff_line(state, at, &line), "the compared line is readable");
    require(line.kind == kind && line.length == strlen(text) &&
                memcmp(line.text, text, line.length) == 0,
            text);
}

static void expect_no_diff(const struct folio_state *_Nonnull state)
{
    struct history_diff_line line = {};
    require(folio_state_history_diff_state(state) == HISTORY_DIFF_NONE &&
                folio_state_history_diff_count(state) == 0 &&
                folio_state_history_diff_changes(state) == 0 &&
                folio_state_history_digest_count(state) == 0 &&
                folio_state_history_full_count(state) == 0 &&
                !folio_state_history_full_line(state, 0, &line) &&
                folio_state_history_diff_kind_count(state, LINE_DIFF_SAME) == 0 &&
                !folio_state_history_digest_line(state, 0, &line) &&
                !folio_state_history_diff_line(state, 0, &line),
            "no comparison is held");
}

/* 版と保存してある本文（"# Hello\n\nbody"）の見比べ（#1413 / ADR 0131）。 */
static void verify_history_compare(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_history(adapter, 1, "# Hello\n\nold body\nmore");
    test_adapter_history(adapter, 2, "# Hello\n\nbody");
    test_adapter_history_unreadable(adapter, 3);
    struct folio_state *state = compare_state(adapter);
    expect_no_diff(state);
    require(folio_state_compare_history(state, 0) == FOLIO_STATE_HISTORY_UNREADABLE,
            "nothing to compare before the list is open");
    require(folio_state_open_history(state) == FOLIO_STATE_READY, "open three versions");
    require(folio_state_compare_history(state, 0) == FOLIO_STATE_READY &&
                folio_state_history_diff_state(state) == HISTORY_DIFF_LINES &&
                folio_state_history_diff_count(state) == 5 &&
                folio_state_history_diff_changes(state) == 3,
            "version 1 differs from the stored body in three lines");
    expect_diff_line(state, 0, LINE_DIFF_SAME, "# Hello");
    expect_diff_line(state, 1, LINE_DIFF_SAME, "");
    expect_diff_line(state, 2, LINE_DIFF_ONLY_OLD, "old body");
    expect_diff_line(state, 3, LINE_DIFF_ONLY_OLD, "more");
    expect_diff_line(state, 4, LINE_DIFF_ONLY_NEW, "body");
    struct history_diff_line digest = {};
    require(folio_state_history_diff_kind_count(state, LINE_DIFF_ONLY_OLD) == 2 &&
                folio_state_history_diff_kind_count(state, LINE_DIFF_ONLY_NEW) == 1 &&
                folio_state_history_digest_count(state) == 5 &&
                folio_state_history_digest_line(state, 2, &digest) &&
                digest.kind == LINE_DIFF_ONLY_OLD && digest.line == 3 && digest.length == 8 &&
                !folio_state_history_digest_line(state, 5, &digest),
            "the digest keeps the changed lines with their line numbers");
    struct history_diff_line full = {};
    require(folio_state_history_full_count(state) == 4 &&
                folio_state_history_full_line(state, 0, &full) && full.kind == LINE_DIFF_SAME &&
                folio_state_history_full_line(state, 3, &full) && full.kind == LINE_DIFF_ONLY_OLD &&
                full.line == 4 && full.length == 4 && memcmp(full.text, "more", 4) == 0 &&
                !folio_state_history_full_line(state, 4, &full),
            "the full view is the version's own lines, with its own lines marked");
    require(folio_state_compare_history(state, 1) == FOLIO_STATE_READY &&
                folio_state_history_diff_count(state) == 3 &&
                folio_state_history_diff_changes(state) == 0,
            "version 2 equals the stored body");
    require(folio_state_compare_history(state, 2) == FOLIO_STATE_HISTORY_UNREADABLE,
            "an unreadable version is not compared");
    expect_no_diff(state);
    require(folio_state_compare_history(state, 9) == FOLIO_STATE_HISTORY_UNREADABLE,
            "a row out of range is not compared");
    require(folio_state_compare_history(state, 0) == FOLIO_STATE_READY, "compare again");
    folio_state_close_history(state);
    expect_no_diff(state);
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

/* 違いが大きすぎる版は行ごとに並べず、全文だけを読める（#1413）。 */
static void verify_history_too_different(void)
{
    constexpr size_t lines = 400000;
    char *huge = calloc(lines * 2 + 1, 1);
    require(huge != nullptr, "large version fixture");
    for (size_t line = 0; line < lines; ++line)
        memcpy(huge + line * 2, "x\n", 2);
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_history(adapter, 1, huge);
    struct folio_state *state = compare_state(adapter);
    require(folio_state_open_history(state) == FOLIO_STATE_READY, "open the large version");
    struct history_diff_line line = {};
    require(folio_state_compare_history(state, 0) == FOLIO_STATE_READY &&
                folio_state_history_diff_state(state) == HISTORY_DIFF_TOO_DIFFERENT &&
                folio_state_history_diff_count(state) == 0 &&
                folio_state_history_digest_count(state) == 0,
            "a version too different from the stored body gets no line-by-line rows");
    require(folio_state_history_full_count(state) == lines &&
                folio_state_history_full_line(state, lines - 1, &line) &&
                line.kind == LINE_DIFF_SAME && line.line == lines && line.length == 1 &&
                !folio_state_history_full_line(state, lines, &line),
            "its full text is still readable line by line");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    free(huge);
}

/* 要約の中の省いた並びは、字を持たず、省いた行の数だけを持つ（text と length を一緒に読んでも
 * 本文の外を読まない）。 */
static void verify_history_gap(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_history(adapter, 1, "1\n2\n3\n4\n5\n# Hello\n\nbody\nchanged");
    struct folio_state *state = compare_state(adapter);
    require(folio_state_open_history(state) == FOLIO_STATE_READY &&
                folio_state_compare_history(state, 0) == FOLIO_STATE_READY,
            "compare a version with lines before and after the stored body");
    /* 違う行に挟まれた同じ 3 行は、どれも前後 2 行に入るので省かれない。 */
    require(folio_state_history_diff_kind_count(state, LINE_DIFF_GAP) == 0,
            "three shared lines between two changes are all kept");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_history(adapter, 1, "new first\n# Hello\n\nbody");
    state = compare_state(adapter);
    require(folio_state_open_history(state) == FOLIO_STATE_READY &&
                folio_state_compare_history(state, 0) == FOLIO_STATE_READY &&
                folio_state_history_digest_count(state) == 4,
            "one added first line keeps two lines after it and one gap");
    struct history_diff_line gap = {};
    require(folio_state_history_digest_line(state, 3, &gap) && gap.kind == LINE_DIFF_GAP &&
                gap.length == 0 && gap.text[0] == '\0' && gap.line == 1,
            "a gap carries no text, only the number of skipped lines");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

void run_history_compare_tests(void)
{
    verify_history_gap();
    verify_history_compare();
    verify_history_too_different();
}
