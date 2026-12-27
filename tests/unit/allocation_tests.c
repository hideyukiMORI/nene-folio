/* 中核のすべての確保を 1 回ずつ失敗させ、OUT_OF_MEMORY を返して片付けることを確かめる。
 * 注入が効くのは eng/coverage.py の測定ビルドだけ（allocation_probe.h）。 */
#include "allocation_probe.h"
#include "appearance_port.h"
#include "category_ledger.h"
#include "category_name.h"
#include "drawer_layout.h"
#include "folio_language.h"
#include "folio_settings.h"
#include "folio_state.h"
#include "index_filter.h"
#include "index_filter_build.h"
#include "json_reader.h"
#include "json_writer.h"
#include "line_index.h"
#include "markdown_rtf.h"
#include "name_list.h"
#include "note_corpus.h"
#include "note_ledger.h"
#include "note_name.h"
#include "note_replace.h"
#include "note_text.h"
#include "persistence_port.h"
#include "regex_matches.h"
#include "regex_port.h"
#include "rename_journal.h"
#include "rename_plan.h"
#include "replace_edit.h"
#include "replace_template.h"
#include "rtf_palette.h"
#include "text_buffer.h"
#include "ui_font.h"
#include "unit_tests.h"
#include "utf16_text.h"
#include "utf8_text.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const categories_text =
    "{\"version\": 1, \"categories\": ["
    "{\"name\": \"alpha\", \"color\": \"#112233\", \"expanded\": true},"
    "{\"name\": \"beta\", \"color\": \"#445566\", \"expanded\": false}]}";
static const char *const notes_text = "{\"version\": 1, \"notes\": [\"one\", \"two\", \"three\"]}";

/* 各シナリオは、完了したら true、記憶不足を正しく報告して片付けたら false を返す。
 * それ以外の結果は require で止める。 */

static bool text_scenario(void)
{
    struct utf16_text *wide = nullptr;
    enum utf16_text_outcome widened = utf16_text_create("\xE6\x97\xA5\xE6\x9C\xAC", 6, &wide);
    if (widened == UTF16_TEXT_OUT_OF_MEMORY)
    {
        return false;
    }
    require(widened == UTF16_TEXT_CONVERTED, "utf16 under probe");
    struct utf8_text *narrow = nullptr;
    enum utf8_text_outcome narrowed =
        utf8_text_create(utf16_text_units(wide), utf16_text_length(wide), &narrow);
    utf16_text_destroy(wide);
    if (narrowed == UTF8_TEXT_OUT_OF_MEMORY)
    {
        return false;
    }
    require(narrowed == UTF8_TEXT_CONVERTED, "utf8 under probe");
    utf8_text_destroy(narrow);
    return true;
}

static bool reader_scenario(void)
{
    char text[400];
    memset(text, 'x', sizeof text);
    text[0] = '[';
    text[1] = '"';
    text[300] = '"';
    text[301] = ']';
    text[302] = '\0';
    struct json_reader *reader = nullptr;
    if (json_reader_create(text, strlen(text), &reader) == JSON_READER_OUT_OF_MEMORY)
    {
        require(reader == nullptr, "reader OOM preserves empty output");
        return false;
    }
    struct json_reader *held = reader;
    enum json_reader_outcome created = json_reader_create(text, strlen(text), &reader);
    require(created != JSON_READER_OUT_OF_MEMORY || reader == held,
            "reader OOM preserves nonnull output");
    if (created == JSON_READER_OUT_OF_MEMORY)
    {
        json_reader_destroy(held);
        return false;
    }
    require(created == JSON_READER_CREATED && reader != held, "reader retry owns a new object");
    json_reader_destroy(held);
    for (;;)
    {
        enum json_token token = json_reader_next(reader);
        if (token == JSON_TOKEN_OUT_OF_MEMORY)
        {
            json_reader_destroy(reader);
            return false;
        }
        require(token != JSON_TOKEN_MALFORMED, "reader under probe");
        if (token == JSON_TOKEN_END)
        {
            json_reader_destroy(reader);
            return true;
        }
    }
}

static bool writer_scenario(void)
{
    struct json_writer *writer = nullptr;
    if (json_writer_create(&writer) == JSON_WRITER_OUT_OF_MEMORY)
    {
        require(writer == nullptr, "writer OOM preserves empty output");
        return false;
    }
    struct json_writer *held = writer;
    enum json_writer_outcome created = json_writer_create(&writer);
    require(created != JSON_WRITER_OUT_OF_MEMORY || writer == held,
            "writer OOM preserves nonnull output");
    if (created == JSON_WRITER_OUT_OF_MEMORY)
    {
        json_writer_destroy(held);
        return false;
    }
    require(created == JSON_WRITER_ACCEPTED && writer != held, "writer retry owns a new object");
    json_writer_destroy(held);
    json_writer_array_begin(writer);
    for (size_t index = 0; index < 64; ++index)
    {
        json_writer_string(writer, "0123456789");
    }
    json_writer_array_end(writer);
    enum json_writer_outcome outcome = json_writer_finish(writer);
    json_writer_destroy(writer);
    if (outcome == JSON_WRITER_OUT_OF_MEMORY)
    {
        return false;
    }
    require(outcome == JSON_WRITER_ACCEPTED, "writer under probe");
    return true;
}

static bool names_scenario(void)
{
    struct name_list *list = nullptr;
    if (name_list_create(&list) == NAME_LIST_OUT_OF_MEMORY)
    {
        return false;
    }
    for (size_t index = 0; index < 6; ++index)
    {
        char name[2] = {(char)('a' + index), '\0'};
        enum name_list_outcome outcome = name_list_append(list, name, 1);
        if (outcome == NAME_LIST_OUT_OF_MEMORY)
        {
            name_list_destroy(list);
            return false;
        }
        require(outcome == NAME_LIST_ACCEPTED, "names under probe");
    }
    name_list_destroy(list);
    return true;
}

static bool scanned_names(const char *const *_Nonnull items, size_t count,
                          struct name_list *_Nullable *_Nonnull out)
{
    if (name_list_create(out) == NAME_LIST_OUT_OF_MEMORY)
    {
        return false;
    }
    for (size_t index = 0; index < count; ++index)
    {
        if (name_list_append(*out, items[index], strlen(items[index])) == NAME_LIST_OUT_OF_MEMORY)
        {
            name_list_destroy(*out);
            *out = nullptr;
            return false;
        }
    }
    return true;
}

static bool categories_scenario(void)
{
    struct category_ledger *ledger = nullptr;
    enum category_ledger_outcome parsed =
        category_ledger_parse(categories_text, strlen(categories_text), &ledger);
    if (parsed == CATEGORY_LEDGER_OUT_OF_MEMORY)
    {
        return false;
    }
    require(parsed == CATEGORY_LEDGER_ACCEPTED, "categories under probe");
    struct json_writer *writer = nullptr;
    bool completed = json_writer_create(&writer) == JSON_WRITER_ACCEPTED;
    if (completed)
    {
        category_ledger_write(ledger, writer);
        completed = json_writer_finish(writer) == JSON_WRITER_ACCEPTED;
        json_writer_destroy(writer);
    }
    const char *const items[] = {"beta", "gamma", "delta"};
    struct name_list *scanned = nullptr;
    struct category_ledger *merged = nullptr;
    completed = completed && scanned_names(items, 3, &scanned) &&
                category_ledger_reconcile(ledger, scanned, &merged) == CATEGORY_LEDGER_ACCEPTED;
    struct category_ledger *moved = nullptr;
    completed =
        completed && category_ledger_moved(ledger, 1, 0, &moved) == CATEGORY_LEDGER_ACCEPTED;
    struct rgb_color chosen = {.red = 0x10, .green = 0x20, .blue = 0x30};
    struct category_ledger *recolored = nullptr;
    completed = completed && category_ledger_recolored(ledger, 0, chosen, &recolored) ==
                                 CATEGORY_LEDGER_ACCEPTED;
    category_ledger_destroy(recolored);
    category_ledger_destroy(moved);
    category_ledger_destroy(merged);
    name_list_destroy(scanned);
    category_ledger_destroy(ledger);
    return completed;
}

/* カテゴリ名を作り、2 つの台帳の途中へ挿す（ADR 0039 決定 10）。 */
static bool category_insert_scenario(void)
{
    struct category_name *name = nullptr;
    enum category_name_outcome named = category_name_create("議事.md", strlen("議事.md"), &name);
    if (named == CATEGORY_NAME_OUT_OF_MEMORY)
    {
        return false;
    }
    require(named == CATEGORY_NAME_ACCEPTED, "category name under probe");
    struct category_ledger *ledger = nullptr;
    bool completed = category_ledger_parse(categories_text, strlen(categories_text), &ledger) ==
                     CATEGORY_LEDGER_ACCEPTED;
    struct category_ledger *grown = nullptr;
    enum category_ledger_outcome inserted = completed
                                                ? category_ledger_inserted(ledger, 1, name, &grown)
                                                : CATEGORY_LEDGER_OUT_OF_MEMORY;
    require(inserted == CATEGORY_LEDGER_ACCEPTED || inserted == CATEGORY_LEDGER_OUT_OF_MEMORY,
            "category insert under probe");
    completed = inserted == CATEGORY_LEDGER_ACCEPTED;
    category_ledger_destroy(grown);
    category_ledger_destroy(ledger);
    category_name_destroy(name);
    return completed;
}

static bool notes_scenario(void)
{
    struct note_ledger *ledger = nullptr;
    enum note_ledger_outcome parsed = note_ledger_parse(notes_text, strlen(notes_text), &ledger);
    if (parsed == NOTE_LEDGER_OUT_OF_MEMORY)
    {
        return false;
    }
    require(parsed == NOTE_LEDGER_ACCEPTED, "notes under probe");
    struct json_writer *writer = nullptr;
    bool completed = json_writer_create(&writer) == JSON_WRITER_ACCEPTED;
    if (completed)
    {
        note_ledger_write(ledger, writer);
        completed = json_writer_finish(writer) == JSON_WRITER_ACCEPTED;
        json_writer_destroy(writer);
    }
    const char *const items[] = {"three", "four", "one"};
    struct name_list *scanned = nullptr;
    struct note_ledger *merged = nullptr;
    completed = completed && scanned_names(items, 3, &scanned) &&
                note_ledger_reconcile(ledger, scanned, &merged) == NOTE_LEDGER_ACCEPTED;
    struct note_ledger *moved = nullptr;
    completed = completed && note_ledger_moved(ledger, 0, 2, &moved) == NOTE_LEDGER_ACCEPTED;
    note_ledger_destroy(moved);
    note_ledger_destroy(merged);
    name_list_destroy(scanned);
    note_ledger_destroy(ledger);
    return completed;
}

static bool favorites_scenario(void)
{
    const char *text = "{\"version\":2,\"notes\":[\"a\",\"b\",\"c\",\"d\",\"e\"],"
                       "\"favorites\":[\"b\",\"e\"]}";
    struct note_ledger *ledger = nullptr;
    enum note_ledger_outcome parsed = note_ledger_parse(text, strlen(text), &ledger);
    if (parsed == NOTE_LEDGER_OUT_OF_MEMORY)
    {
        require(ledger == nullptr, "favorite parse OOM preserves empty output");
        return false;
    }
    require(parsed == NOTE_LEDGER_ACCEPTED && note_ledger_favorite_count(ledger) == 2,
            "favorite parse has typed success under injection");
    struct note_ledger *toggled = ledger;
    enum note_ledger_outcome outcome = note_ledger_toggled(ledger, 0, &toggled);
    if (outcome == NOTE_LEDGER_OUT_OF_MEMORY)
    {
        require(toggled == ledger && !note_ledger_favorite(ledger, 0),
                "favorite toggle OOM preserves a nonnull output and original ledger");
        note_ledger_destroy(ledger);
        return false;
    }
    require(outcome == NOTE_LEDGER_ACCEPTED && note_ledger_favorite(toggled, 0),
            "favorite toggle succeeds after all its allocation points");
    struct note_ledger *renamed = nullptr;
    bool completed = note_ledger_renamed(toggled, 0, "renamed", &renamed) == NOTE_LEDGER_ACCEPTED;
    struct note_ledger *inserted = nullptr;
    completed = completed && note_ledger_inserted(renamed, 5, (struct note_entry){"f", true},
                                                  &inserted) == NOTE_LEDGER_ACCEPTED;
    const char *const names[] = {"renamed", "e", "f", "new"};
    struct name_list *scanned = nullptr;
    struct note_ledger *merged = nullptr;
    completed = completed && scanned_names(names, 4, &scanned) &&
                note_ledger_reconcile(inserted, scanned, &merged) == NOTE_LEDGER_ACCEPTED;
    if (completed)
        require(note_ledger_favorite_count(merged) == 3 && !note_ledger_favorite(merged, 3) &&
                    note_ledger_ordered(merged, NOTE_ORDER_FAVORITES_FIRST, 0) == 0,
                "favorite edits and reconciliation retain metadata under injection");
    note_ledger_destroy(merged);
    name_list_destroy(scanned);
    note_ledger_destroy(inserted);
    note_ledger_destroy(renamed);
    note_ledger_destroy(toggled);
    note_ledger_destroy(ledger);
    return completed;
}

static bool markdown_scenario(void)
{
    const char *source =
        "# T\n\n**b** `c` [l](u) \xE6\x97\xA5\xEF\xBF\xBD\v\n- i\n> q\n```\nx\n```\n";
    struct note_text *text = nullptr;
    enum note_text_outcome accepted = note_text_create(source, strlen(source), &text);
    if (accepted == NOTE_TEXT_OUT_OF_MEMORY)
    {
        return false;
    }
    require(accepted == NOTE_TEXT_ACCEPTED, "note under probe");
    struct markdown_rtf *rtf = nullptr;
    enum markdown_rtf_outcome converted = markdown_rtf_create(
        text, folio_theme_palette(FOLIO_THEME_DARK),
        (struct markdown_rtf_locale){ui_font_face(FOLIO_LANGUAGE_JA), FOLIO_LANGUAGE_JA}, &rtf);
    note_text_destroy(text);
    if (converted == MARKDOWN_RTF_OUT_OF_MEMORY)
    {
        return false;
    }
    require(converted == MARKDOWN_RTF_CONVERTED, "markdown under probe");
    markdown_rtf_destroy(rtf);
    return true;
}

static const struct drawer_metrics probe_metrics = {.top_padding = 1,
                                                    .row_height = 2,
                                                    .category_height = 3,
                                                    .category_gap = 1,
                                                    .category_indent = 3,
                                                    .note_indent = 4};

static bool layout_scenario(void)
{
    struct category_ledger *categories = nullptr;
    struct note_ledger *notes = nullptr;
    bool completed =
        category_ledger_parse(categories_text, strlen(categories_text), &categories) ==
            CATEGORY_LEDGER_ACCEPTED &&
        note_ledger_parse(notes_text, strlen(notes_text), &notes) == NOTE_LEDGER_ACCEPTED;
    if (completed)
    {
        const struct note_ledger *const per_category[] = {notes, notes};
        struct drawer_layout *layout = nullptr;
        struct drawer_source source = {
            .categories = categories, .notes = per_category, .filter = nullptr};
        completed = drawer_layout_create(&source, probe_metrics, &layout) == DRAWER_LAYOUT_CREATED;
        drawer_layout_destroy(layout);
    }
    note_ledger_destroy(notes);
    category_ledger_destroy(categories);
    return completed;
}

/* ノートの居場所を 1 つ作る。 */
static struct note_ref at(size_t category, size_t note)
{
    struct note_ref ref = {.category = category, .note = note};
    return ref;
}

/* 並び替えが作り直す台帳の確保を通す（FR-009）。書き戻しの経路は偽物なので確保しない。 */
static bool reorder_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome ordered = folio_state_move_note(state, at(0, 0), at(0, 2));
    require(ordered == FOLIO_STATE_READY || ordered == FOLIO_STATE_OUT_OF_MEMORY,
            "move note under probe");
    if (ordered != FOLIO_STATE_READY)
    {
        return false;
    }
    ordered = folio_state_move_category(state, 0, 1);
    require(ordered == FOLIO_STATE_READY || ordered == FOLIO_STATE_OUT_OF_MEMORY,
            "move category under probe");
    return ordered == FOLIO_STATE_READY;
}

/* 別カテゴリへの移動が作り直す 2 つの台帳（removed / inserted）の確保を通す（ADR 0008）。 */
static bool transfer_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome moved = folio_state_move_note(state, at(1, 0), at(0, 1));
    /* #1069 / ADR0117 (stage 4): both lists are read again before the move, and the source's
     * after it. A failure in that last reading is LEDGER_STALE: the note is moved and the
     * source index waits. */
    require(moved == FOLIO_STATE_READY || moved == FOLIO_STATE_OUT_OF_MEMORY ||
                moved == FOLIO_STATE_LEDGER_STALE,
            "transfer note under probe");
    return moved == FOLIO_STATE_READY;
}

/* 変換・畳み込み・書き戻し・表示値の作り直しの確保をすべて通す（FR-006）。 */
static bool edit_under_probe(struct folio_state *_Nonnull state)
{
    require(folio_state_begin_edit(state) == FOLIO_STATE_READY, "begin edit under probe");
    enum folio_note_change change = FOLIO_NOTE_SAME;
    enum folio_state_outcome compared =
        folio_state_note_changed(state, u"# T\r\nchanged", 12, &change);
    require(compared == FOLIO_STATE_READY || compared == FOLIO_STATE_OUT_OF_MEMORY,
            "compare edit under probe");
    if (compared != FOLIO_STATE_READY)
    {
        return false;
    }
    require(change == FOLIO_NOTE_CHANGED, "changed edit under probe");
    enum folio_state_outcome saved = folio_state_end_edit(state, u"# T\r\nchanged", 12);
    require(saved == FOLIO_STATE_READY || saved == FOLIO_STATE_OUT_OF_MEMORY,
            "end edit under probe");
    return saved == FOLIO_STATE_READY;
}

/* 配置とスクロールの意図が作る配置の確保を通す（ADR 0009 の決定 3）。 */
static bool layout_intent_under_probe(struct folio_state *_Nonnull state)
{
    struct drawer_layout *layout = nullptr;
    bool completed = folio_state_drawer_layout(state, probe_metrics, &layout) == FOLIO_STATE_READY;
    drawer_layout_destroy(layout);
    if (!completed)
    {
        return false;
    }
    enum folio_state_outcome scrolled = folio_state_scroll_drawer(state, probe_metrics, 5);
    require(scrolled == FOLIO_STATE_READY || scrolled == FOLIO_STATE_OUT_OF_MEMORY,
            "scroll under probe");
    return scrolled == FOLIO_STATE_READY;
}

/* トグルと色の変更が複製する台帳の確保を通す（FR-004 / ADR 0010 の決定 1）。 */
static bool ledger_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome toggled = folio_state_toggle_category(state, 0);
    require(toggled == FOLIO_STATE_READY || toggled == FOLIO_STATE_OUT_OF_MEMORY,
            "toggle under probe");
    if (toggled != FOLIO_STATE_READY)
    {
        return false;
    }
    struct rgb_color chosen = {.red = 0x10, .green = 0x20, .blue = 0x30};
    enum folio_state_outcome recolored = folio_state_recolor_category(state, 0, chosen);
    require(recolored == FOLIO_STATE_READY || recolored == FOLIO_STATE_OUT_OF_MEMORY,
            "recolor under probe");
    return recolored == FOLIO_STATE_READY;
}

/* 選択・歩み・開閉でのカーソルの移り先・見える位置へ寄せるの確保を通す
 * （FR-005 / FR-018・ADR 0013 の決定 5 / 6・ADR 0015 の決定 2 / 3）。 */
static bool selection_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome selected =
        folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT);
    require(selected == FOLIO_STATE_READY || selected == FOLIO_STATE_OUT_OF_MEMORY,
            "select under probe");
    if (selected != FOLIO_STATE_READY)
    {
        return false;
    }
    enum folio_state_outcome stepped =
        folio_state_select_adjacent(state, FOLIO_STEP_LAST, FOLIO_UNTITLED_PROTECT);
    require(stepped == FOLIO_STATE_READY || stepped == FOLIO_STATE_OUT_OF_MEMORY,
            "step under probe");
    if (stepped != FOLIO_STATE_READY)
    {
        return false;
    }
    enum folio_state_outcome expanded =
        folio_state_set_category_expanded(state, 0, true, FOLIO_UNTITLED_PROTECT);
    require(expanded == FOLIO_STATE_READY || expanded == FOLIO_STATE_OUT_OF_MEMORY,
            "expand under probe");
    if (expanded != FOLIO_STATE_READY)
    {
        return false;
    }
    enum folio_state_outcome revealed = folio_state_reveal_cursor(state, probe_metrics);
    require(revealed == FOLIO_STATE_READY || revealed == FOLIO_STATE_OUT_OF_MEMORY,
            "reveal under probe");
    return revealed == FOLIO_STATE_READY;
}

/* state を作り、意図を 1 回ずつ通す。adapter は state より長く生きる。 */
static bool new_note_under_probe(struct folio_state *_Nonnull state)
{
    struct note_name *name = nullptr;
    enum note_name_outcome named = note_name_create("draft.md", 8, &name);
    if (named == NOTE_NAME_OUT_OF_MEMORY)
    {
        return false;
    }
    require(named == NOTE_NAME_ACCEPTED, "name under probe");
    enum folio_state_outcome created = folio_state_new_note(state, 0, FOLIO_UNTITLED_PROTECT);
    require(created == FOLIO_STATE_READY || created == FOLIO_STATE_OUT_OF_MEMORY,
            "new under probe");
    if (created == FOLIO_STATE_READY)
    {
        struct note_destination destination = {.category = 0, .name = name};
        created = folio_state_store_new(state, &destination, u"draft\r\n", 7);
        /* #1069 / ADR0117 (stage 4): the index is read again after the note is written. A
         * failure there is LEDGER_STALE: the note is saved and its index waits. */
        require(created == FOLIO_STATE_READY || created == FOLIO_STATE_OUT_OF_MEMORY ||
                    created == FOLIO_STATE_LEDGER_STALE,
                "first save under probe");
    }
    note_name_destroy(name);
    return created == FOLIO_STATE_READY;
}

static bool save_as_under_probe(struct folio_state *_Nonnull state)
{
    struct note_name *name = nullptr;
    if (note_name_create("view-copy", 9, &name) != NOTE_NAME_ACCEPTED)
    {
        return false;
    }
    struct note_destination destination = {.category = 0, .name = name};
    bool completed = folio_state_end_edit(state, u"draft\r\n", 7) == FOLIO_STATE_READY &&
                     folio_state_store_new(state, &destination, u"", 0) == FOLIO_STATE_READY;
    note_name_destroy(name);
    return completed;
}

/* 設定の変更は複製・書き出し・読み直しの確保を通る（ADR 0025 の決定 5）。 */
static bool set_number_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome changed = folio_state_set_number(state, true);
    require(changed == FOLIO_STATE_READY || changed == FOLIO_STATE_OUT_OF_MEMORY,
            "set number under probe");
    return changed == FOLIO_STATE_READY;
}

/* テーマの 2 つの意図（ADR 0031 の決定 3）。どちらも設定の複製と
 * 閲覧文書の作り直しで確保する。read_theme は確保しないので refresh は文書だけ。 */
static bool preview_theme_under_probe(struct folio_state *_Nonnull state)
{
    const char *pane = folio_state_pane_rtf(state);
    uint64_t revision = folio_state_palette_revision(state);
    enum folio_theme theme = folio_state_theme(state);
    enum folio_theme_choice saved = folio_state_theme_choice(state);
    enum folio_state_outcome result = folio_state_preview_theme(state, FOLIO_THEME_CHOICE_NORD);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "theme preview under allocation probe");
    if (result == FOLIO_STATE_OUT_OF_MEMORY)
    {
        require(folio_state_pane_rtf(state) == pane &&
                    folio_state_palette_revision(state) == revision &&
                    folio_state_theme(state) == theme && folio_state_theme_choice(state) == saved,
                "every preview allocation failure preserves complete state");
        return false;
    }
    result = folio_state_preview_theme(state, saved);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "preview cancel under allocation probe");
    return result == FOLIO_STATE_READY;
}

static bool set_theme_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_theme_choice before = folio_state_theme_choice(state);
    const char *_Nonnull document = folio_state_pane_rtf(state);
    enum folio_state_outcome changed = folio_state_set_theme(state, FOLIO_THEME_CHOICE_LIGHT);
    require(changed == FOLIO_STATE_READY || changed == FOLIO_STATE_OUT_OF_MEMORY,
            "set theme under probe");
    if (changed != FOLIO_STATE_READY)
    {
        /* 確保に失敗したときは選択も閲覧文書も前のまま（ADR 0031 の決定 3）。 */
        require(folio_state_theme_choice(state) == before &&
                    folio_state_pane_rtf(state) == document,
                "a failed set_theme leaves the choice and the view document alone");
        return false;
    }
    enum folio_state_outcome refreshed = folio_state_refresh_theme(state);
    require(refreshed == FOLIO_STATE_READY || refreshed == FOLIO_STATE_OUT_OF_MEMORY,
            "refresh theme under probe");
    return refreshed == FOLIO_STATE_READY;
}

/* 言語の意図（ADR 0032 の決定 5）。設定の複製と、新しい face の閲覧文書で確保する。 */
static bool set_language_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_language before = folio_state_language(state);
    const char *_Nonnull document = folio_state_pane_rtf(state);
    enum folio_state_outcome changed = folio_state_set_language(state, FOLIO_LANGUAGE_ZH_HANS);
    require(changed == FOLIO_STATE_READY || changed == FOLIO_STATE_OUT_OF_MEMORY,
            "set language under probe");
    if (changed != FOLIO_STATE_READY)
    {
        /* 確保に失敗したときは言語も閲覧文書も前のまま（決定 5）。 */
        require(folio_state_language(state) == before && folio_state_pane_rtf(state) == document,
                "a failed set_language leaves the language and the view document alone");
        return false;
    }
    return true;
}

/* ノート内検索の語は UTF-16 を UTF-8 へ写して所有する（ADR 0023 の決定 3）。 */
static bool search_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome kept = folio_state_set_search_term(state, u"日報", 2);
    require(kept == FOLIO_STATE_READY || kept == FOLIO_STATE_OUT_OF_MEMORY,
            "search term allocation failure remains typed");
    return kept == FOLIO_STATE_READY;
}

/* 絞り込みは語・本文の写し・一致集合・判定へ渡す列の確保をまとめて通す（ADR 0024 の決定 1 / 2）。
 * 絞り込んだまま保存して、写しの差し替えと一致集合の作り直しも通す（決定 4）。 */
static bool filter_under_probe(struct folio_state *_Nonnull state)
{
    enum folio_state_outcome filtered = test_index_filter_complete(state, u"one", 3);
    require(filtered == FOLIO_STATE_READY || filtered == FOLIO_STATE_OUT_OF_MEMORY,
            "index filter under probe");
    if (filtered != FOLIO_STATE_READY)
    {
        return false;
    }
    require(folio_state_begin_edit(state) == FOLIO_STATE_READY, "edit while filtering");
    enum folio_state_outcome saved = folio_state_store_note(state, u"one more", 8);
    require(saved == FOLIO_STATE_READY || saved == FOLIO_STATE_OUT_OF_MEMORY,
            "save while filtering under probe");
    if (saved != FOLIO_STATE_READY)
    {
        return false;
    }
    return test_index_filter_complete(state, u"", 0) == FOLIO_STATE_READY;
}

/* 置換は本文の写し・一致の列・置換文字列・組み立ての出力の確保をまとめて通す
 * （ADR 0028 の決定 10）。偽のポートは走査だけを答え、ICU は現れない。 */
/* 一致の列の入れ物は初期 64 件なので、それを超える本文にして `reserve_matches()` の
 * realloc（2 周目のための伸長）も注入の対象にする（レビュー D1）。 */
constexpr size_t replace_probe_units = 200;
static char16_t replace_probe_body[replace_probe_units + 1];

static bool replace_under_probe(struct folio_state *_Nonnull state)
{
    require(folio_state_begin_edit(state) == FOLIO_STATE_READY, "edit before replacing");
    for (size_t index = 0; index < replace_probe_units; ++index)
    {
        replace_probe_body[index] = u'a';
    }
    struct replace_request request = {.text = replace_probe_body,
                                      .length = replace_probe_units,
                                      .pattern = u"a",
                                      .pattern_length = 1,
                                      .replacement = u"[&]",
                                      .replacement_length = 3};
    enum folio_state_outcome previewed = folio_state_preview_replace(state, &request);
    require(previewed == FOLIO_STATE_READY || previewed == FOLIO_STATE_OUT_OF_MEMORY,
            "replace preview under probe");
    if (previewed != FOLIO_STATE_READY)
    {
        return false;
    }
    require(folio_state_replace_count(state) == replace_probe_units,
            "every unit matched, so the slots had to grow");
    struct replace_apply apply = {.text = replace_probe_body,
                                  .length = replace_probe_units,
                                  .anchor = {.start = 0, .end = 0},
                                  .scope = REPLACE_ALL};
    struct replace_edit *edit = nullptr;
    enum folio_state_outcome applied = folio_state_apply_replace(state, &apply, &edit);
    replace_edit_destroy(edit);
    require(applied == FOLIO_STATE_READY || applied == FOLIO_STATE_OUT_OF_MEMORY,
            "replace apply under probe");
    if (applied != FOLIO_STATE_READY)
    {
        return false;
    }
    /* 下見が一致の配列を引き取ったので、次の下見は空の入れ物を確保し直す（ADR 0028 の補正 25）。
     * その確保と伸長も注入の対象にする。 */
    previewed = folio_state_preview_replace(state, &request);
    require(previewed == FOLIO_STATE_READY || previewed == FOLIO_STATE_OUT_OF_MEMORY,
            "the next replace preview under probe");
    return previewed == FOLIO_STATE_READY;
}

/* 改名は名前・意図・台帳の確保をまとめて通す（ADR 0022）。偽のポートは完了を返す。 */
static bool rename_under_probe(struct folio_state *_Nonnull state)
{
    struct note_name *name = nullptr;
    if (note_name_create("改名した名前.md", strlen("改名した名前.md"), &name) != NOTE_NAME_ACCEPTED)
    {
        return false;
    }
    enum folio_state_outcome renamed = folio_state_rename_note(state, name, u"", 0);
    require(renamed == FOLIO_STATE_READY || renamed == FOLIO_STATE_OUT_OF_MEMORY,
            "rename under probe");
    note_name_destroy(name);
    return renamed == FOLIO_STATE_READY;
}

/* state を作り、意図を 1 回ずつ通す。adapter は state より長く生きる。 */
static bool state_scenario_with(struct persistence_adapter *_Nonnull adapter)
{
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    enum folio_state_outcome outcome =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (outcome == FOLIO_STATE_OUT_OF_MEMORY)
    {
        return false;
    }
    require(outcome == FOLIO_STATE_READY, "state under probe");
    bool completed = layout_intent_under_probe(state) && ledger_under_probe(state) &&
                     selection_under_probe(state) && filter_under_probe(state) &&
                     reorder_under_probe(state) && edit_under_probe(state) &&
                     transfer_under_probe(state) && new_note_under_probe(state) &&
                     save_as_under_probe(state) && replace_under_probe(state) &&
                     rename_under_probe(state) && search_under_probe(state) &&
                     set_number_under_probe(state) && preview_theme_under_probe(state) &&
                     set_theme_under_probe(state) && set_language_under_probe(state);
    folio_state_destroy(state);
    return completed;
}

/* #250: 編集用の平文 RTF。どの確保が落ちても OUT_OF_MEMORY で、out は触らない。 */
static bool plain_rtf_scenario(void)
{
    const char *source = "# T\r\na\\b{c}\rd\t\v\n\xE6\x97\xA5\n";
    struct note_text *text = nullptr;
    enum note_text_outcome accepted = note_text_create(source, strlen(source), &text);
    if (accepted == NOTE_TEXT_OUT_OF_MEMORY)
    {
        return false;
    }
    require(accepted == NOTE_TEXT_ACCEPTED, "plain note under probe");
    struct markdown_rtf *rtf = nullptr;
    enum markdown_rtf_outcome converted = markdown_rtf_plain(
        text, folio_theme_palette(FOLIO_THEME_DARK), ui_font_face(FOLIO_LANGUAGE_JA), &rtf);
    note_text_destroy(text);
    if (converted == MARKDOWN_RTF_OUT_OF_MEMORY)
    {
        require(rtf == nullptr, "a failed plain conversion leaves out untouched");
        return false;
    }
    require(converted == MARKDOWN_RTF_CONVERTED, "plain rtf under probe");
    markdown_rtf_destroy(rtf);
    return true;
}

/* 1 回の要求。OUT_OF_MEMORY なら slot（指す先と中身）が前のままであることを見る。 */
static bool edit_rtf_request(struct folio_state *_Nonnull state)
{
    const char *before = folio_state_edit_rtf(state);
    size_t length = folio_state_edit_rtf_length(state);
    enum folio_state_outcome outcome = folio_state_pane_edit_rtf(state);
    if (outcome == FOLIO_STATE_OUT_OF_MEMORY)
    {
        require(folio_state_edit_rtf(state) == before &&
                    folio_state_edit_rtf_length(state) == length,
                "a failed edit rtf keeps the previous slot");
        return false;
    }
    require(outcome == FOLIO_STATE_READY && folio_state_edit_rtf_length(state) > 0,
            "edit rtf under probe");
    return true;
}

/* #250 / #245: application の入口。空の slot へ置き、次に置いてある slot を置き換える。 */
static bool edit_rtf_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    bool completed = false;
    enum folio_state_outcome outcome =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (outcome == FOLIO_STATE_READY)
    {
        outcome = folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT);
    }
    completed = outcome == FOLIO_STATE_READY && edit_rtf_request(state) && edit_rtf_request(state);
    require(outcome == FOLIO_STATE_READY || outcome == FOLIO_STATE_OUT_OF_MEMORY,
            "edit rtf allocation failure remains typed");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return completed;
}

/* 履歴の一覧は読んだ版の本文を確保して持つ（ADR 0038 の検証 2）。どの確保が落ちても
 * OUT_OF_MEMORY で一覧を持たない。 */
static bool history_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_history(adapter, 1, "first\nline");
    test_adapter_history(adapter, 3, "third");
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    bool completed = false;
    enum folio_state_outcome outcome =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (outcome == FOLIO_STATE_READY)
    {
        outcome = folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT);
    }
    if (outcome == FOLIO_STATE_READY)
    {
        outcome = folio_state_open_history(state);
        require(outcome == FOLIO_STATE_READY || folio_state_history_count(state) == 0,
                "a failed open keeps no version");
        completed = outcome == FOLIO_STATE_READY && folio_state_history_count(state) == 2;
    }
    if (completed)
    {
        /* 見比べの確保も 1 回ずつ失敗させる（#1413）。失敗したら見比べを持たない。 */
        outcome = folio_state_compare_history(state, 0);
        require(outcome == FOLIO_STATE_READY ||
                    folio_state_history_diff_state(state) == HISTORY_DIFF_NONE,
                "a failed comparison keeps nothing");
        completed = outcome == FOLIO_STATE_READY &&
                    folio_state_history_diff_state(state) == HISTORY_DIFF_LINES;
    }
    require(outcome == FOLIO_STATE_READY || outcome == FOLIO_STATE_OUT_OF_MEMORY,
            "history allocation failure remains typed");
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return completed;
}

static const char *const second_notes[] = {"four", nullptr};

static bool state_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    /* カテゴリは走査結果（A / B / C）に照合されるので、B だけ別の索引にする。 */
    test_adapter_second_notes(adapter, "B", "{\"version\": 1, \"notes\": [\"four\"]}",
                              second_notes);
    bool completed = state_scenario_with(adapter);
    test_adapter_destroy(adapter);
    return completed;
}

/* カテゴリの作成は新しい台帳・伸ばした配列・空の索引台帳をフォルダより先に確保する
 * （ADR 0039 の決定 3）。どれが落ちても OUT_OF_MEMORY で、数は変わらず port にも届かない。 */
static bool create_category_under_probe(struct folio_state *_Nonnull state,
                                        const struct persistence_adapter *_Nonnull adapter)
{
    struct category_name *name = nullptr;
    if (category_name_create("gamma", 5, &name) != CATEGORY_NAME_ACCEPTED)
    {
        return false;
    }
    size_t count = folio_state_category_count(state);
    enum folio_state_outcome created = folio_state_create_category(state, name);
    category_name_destroy(name);
    if (created == FOLIO_STATE_OUT_OF_MEMORY)
    {
        require(folio_state_category_count(state) == count &&
                    test_adapter_category_creates(adapter) == 0,
                "a failed reservation keeps the count and never reaches the port");
        return false;
    }
    require(created == FOLIO_STATE_READY && folio_state_category_count(state) == count + 1 &&
                test_adapter_category_creates(adapter) == 1,
            "create category under probe");
    return true;
}

static bool create_category_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    bool completed = false;
    enum folio_state_outcome outcome =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    require(outcome == FOLIO_STATE_READY || outcome == FOLIO_STATE_OUT_OF_MEMORY,
            "state for create category under probe");
    if (outcome == FOLIO_STATE_READY)
    {
        completed = create_category_under_probe(state, adapter);
    }
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return completed;
}

static bool journal_under_probe(const struct rename_plan *_Nonnull rename)
{
    struct json_writer *writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return false;
    }
    const char *identity = "0123456789abcdef0123456789abcdef0123456789abcdef";
    /* #1551: an intent that takes a second note along records that note's identities too. */
    const char *companion = rename_plan_accompanied(rename) ? identity : "";
    enum rename_journal_outcome outcome =
        rename_journal_write(rename,
                             &(struct rename_journal_ids){.file = identity,
                                                          .history = identity,
                                                          .companion_file = companion,
                                                          .companion_history = companion},
                             writer);
    struct rename_journal *journal = nullptr;
    if (outcome == RENAME_JOURNAL_ACCEPTED)
    {
        outcome =
            rename_journal_parse(json_writer_text(writer), json_writer_length(writer), &journal);
    }
    require(outcome == RENAME_JOURNAL_ACCEPTED || outcome == RENAME_JOURNAL_OUT_OF_MEMORY,
            "journal allocation failure remains typed");
    if (outcome == RENAME_JOURNAL_ACCEPTED)
    {
        struct rename_journal *out = journal;
        outcome = rename_journal_parse(json_writer_text(writer), json_writer_length(writer), &out);
        require(outcome == RENAME_JOURNAL_ACCEPTED || outcome == RENAME_JOURNAL_OUT_OF_MEMORY,
                "journal second decode keeps OOM typed");
        if (outcome == RENAME_JOURNAL_OUT_OF_MEMORY)
        {
            require(out == journal, "journal OOM preserves a nonnull output owner");
        }
        if (outcome == RENAME_JOURNAL_ACCEPTED)
        {
            rename_journal_destroy(out);
        }
    }
    rename_journal_destroy(journal);
    json_writer_destroy(writer);
    return outcome == RENAME_JOURNAL_ACCEPTED;
}

/* 行番号の表は構造体と CR の位置の列（伸長を含む）を確保する（ADR 0026 の決定 2）。 */
static bool line_index_scenario(void)
{
    static char16_t body[64];
    for (size_t at = 0; at + 1 < sizeof body / sizeof body[0]; ++at)
    {
        body[at] = at % 2 == 0 ? u'x' : u'\r';
    }
    body[sizeof body / sizeof body[0] - 1] = u'\0';
    struct line_index *index = nullptr;
    enum line_index_outcome built = line_index_create(body, 63, &index);
    require(built == LINE_INDEX_READY || built == LINE_INDEX_OUT_OF_MEMORY,
            "line index allocation failure remains typed");
    if (built != LINE_INDEX_READY)
    {
        return false;
    }
    require(line_index_count(index) == 32 && line_index_digits(index) == 3,
            "line index under probe");
    line_index_destroy(index);
    return true;
}

/* 設定は既定値・複製・書き出し・読み直しのすべてが確保を通る（ADR 0025 の検証）。 */
static bool settings_scenario(void)
{
    struct folio_settings *settings = nullptr;
    if (folio_settings_default(&settings) == FOLIO_SETTINGS_OUT_OF_MEMORY)
    {
        return false;
    }
    struct folio_settings *numbered = nullptr;
    enum folio_settings_outcome derived = folio_settings_with_number(settings, true, &numbered);
    folio_settings_destroy(settings);
    if (derived == FOLIO_SETTINGS_OUT_OF_MEMORY)
    {
        return false;
    }
    require(derived == FOLIO_SETTINGS_READY, "settings copy under probe");
    struct folio_settings *changed = nullptr;
    enum folio_settings_outcome themed =
        folio_settings_with_theme(numbered, FOLIO_THEME_CHOICE_DARK, &changed);
    folio_settings_destroy(numbered);
    if (themed == FOLIO_SETTINGS_OUT_OF_MEMORY)
    {
        return false;
    }
    require(themed == FOLIO_SETTINGS_READY, "settings theme copy under probe");
    struct folio_settings *spoken = nullptr;
    enum folio_settings_outcome languaged =
        folio_settings_with_language(changed, FOLIO_LANGUAGE_ZH_HANS, &spoken);
    folio_settings_destroy(changed);
    if (languaged == FOLIO_SETTINGS_OUT_OF_MEMORY)
    {
        return false;
    }
    require(languaged == FOLIO_SETTINGS_READY, "settings language copy under probe");
    changed = spoken;
    struct json_writer *writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        folio_settings_destroy(changed);
        return false;
    }
    folio_settings_write(changed, writer);
    folio_settings_destroy(changed);
    struct folio_settings *reread = nullptr;
    enum folio_settings_outcome parsed = FOLIO_SETTINGS_OUT_OF_MEMORY;
    if (json_writer_finish(writer) == JSON_WRITER_ACCEPTED)
    {
        parsed =
            folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread);
    }
    json_writer_destroy(writer);
    folio_settings_destroy(reread);
    require(parsed == FOLIO_SETTINGS_READY || parsed == FOLIO_SETTINGS_OUT_OF_MEMORY,
            "settings allocation failure remains typed");
    return parsed == FOLIO_SETTINGS_READY;
}

/* 置換文字列の解析と、組み立てた本文の入れ物（ADR 0028 の決定 10）。 */
static bool replace_scenario(void)
{
    struct replace_template *replacement = nullptr;
    if (replace_template_create(u"<&>", 3, &replacement) == REPLACE_TEMPLATE_OUT_OF_MEMORY)
    {
        return false;
    }
    require(replacement != nullptr, "template under probe");
    struct replace_template *held = replacement;
    enum replace_template_outcome parsed = replace_template_create(u"<&>", 3, &replacement);
    require(parsed != REPLACE_TEMPLATE_OUT_OF_MEMORY || replacement == held,
            "template OOM preserves nonnull output");
    if (parsed == REPLACE_TEMPLATE_OUT_OF_MEMORY)
    {
        replace_template_destroy(held);
        return false;
    }
    require(parsed == REPLACE_TEMPLATE_READY && replacement != held, "template retry owns output");
    replace_template_destroy(held);
    struct regex_match items[2] = {};
    items[0].whole.end = 1;
    items[1].whole.start = 2;
    items[1].whole.end = 3;
    struct regex_matches list = {.items = items, .capacity = 2, .count = 2};
    struct note_replace_plan plan = {.text = u"a-a",
                                     .length = 3,
                                     .matches = &list,
                                     .replacement = replacement,
                                     .scope = REPLACE_ALL,
                                     .anchor = {.start = 0, .end = 0}};
    struct replace_edit *edit = nullptr;
    enum replace_edit_outcome prepared =
        replace_edit_create((struct note_search_span){0, 0}, 0, &edit);
    if (prepared == REPLACE_EDIT_OUT_OF_MEMORY)
    {
        replace_template_destroy(replacement);
        return false;
    }
    require(prepared == REPLACE_EDIT_READY && edit != nullptr, "zero-capacity edit sentinel");
    struct replace_edit *sentinel = edit;
    enum note_replace_outcome built = note_replace_build(&plan, &edit);
    replace_template_destroy(replacement);
    require(built != NOTE_REPLACE_OUT_OF_MEMORY || edit == sentinel,
            "edit allocation OOM preserves nonnull output");
    if (built == NOTE_REPLACE_READY)
    {
        require(edit != sentinel, "built edit owns a separate result");
        replace_edit_destroy(edit);
    }
    replace_edit_destroy(sentinel);
    require(built == NOTE_REPLACE_READY || built == NOTE_REPLACE_OUT_OF_MEMORY,
            "replacement allocation failure remains typed");
    return built == NOTE_REPLACE_READY;
}

static bool category_renamed_under_probe(const struct category_ledger *_Nonnull ledger,
                                         const struct category_name *_Nonnull name)
{
    struct category_ledger *out = nullptr;
    /* sentinel は入力とは独立の所有物。失敗で失わず成功後にも自分で破棄する。 */
    if (category_ledger_empty(&out) != CATEGORY_LEDGER_ACCEPTED)
    {
        return false;
    }
    struct category_ledger *sentinel = out;
    enum category_ledger_outcome outcome = category_ledger_renamed(ledger, 1, name, &out);
    require(outcome == CATEGORY_LEDGER_ACCEPTED || outcome == CATEGORY_LEDGER_OUT_OF_MEMORY,
            "category rename allocation failure remains typed");
    if (outcome == CATEGORY_LEDGER_OUT_OF_MEMORY)
    {
        require(out == sentinel, "category ledger OOM preserves nonnull output");
    }
    if (outcome == CATEGORY_LEDGER_ACCEPTED)
    {
        category_ledger_destroy(out);
    }
    category_ledger_destroy(sentinel);
    return outcome == CATEGORY_LEDGER_ACCEPTED;
}

static bool category_plan_under_probe(const struct category_ledger *_Nonnull ledger,
                                      const struct category_name *_Nonnull name,
                                      struct rename_plan *_Nonnull sentinel)
{
    struct rename_plan *out = sentinel;
    enum rename_plan_outcome outcome = rename_plan_create_category(ledger, 1, name, &out);
    require(outcome == RENAME_PLAN_ACCEPTED || outcome == RENAME_PLAN_OUT_OF_MEMORY,
            "category plan failure is typed");
    require(outcome != RENAME_PLAN_OUT_OF_MEMORY || out == sentinel,
            "category plan OOM preserves nonnull output");
    bool completed = outcome == RENAME_PLAN_ACCEPTED && rename_plan_equals(sentinel, out) &&
                     journal_under_probe(out);
    if (outcome == RENAME_PLAN_ACCEPTED)
    {
        rename_plan_destroy(out);
    }
    return completed;
}

static bool category_rename_scenario(void)
{
    struct category_ledger *ledger = nullptr;
    struct category_name *name = nullptr;
    bool prepared =
        category_ledger_parse(categories_text, strlen(categories_text), &ledger) ==
            CATEGORY_LEDGER_ACCEPTED &&
        category_name_create("日本語.md", strlen("日本語.md"), &name) == CATEGORY_NAME_ACCEPTED;
    struct rename_plan *rename = nullptr;
    bool completed = false;
    if (prepared && category_renamed_under_probe(ledger, name))
    {
        enum rename_plan_outcome outcome = rename_plan_create_category(ledger, 1, name, &rename);
        require(outcome == RENAME_PLAN_ACCEPTED || outcome == RENAME_PLAN_OUT_OF_MEMORY,
                "category plan OOM remains typed");
        require(outcome != RENAME_PLAN_OUT_OF_MEMORY || rename == nullptr,
                "category plan OOM preserves out");
        completed =
            outcome == RENAME_PLAN_ACCEPTED && category_plan_under_probe(ledger, name, rename);
    }
    rename_plan_destroy(rename);
    category_name_destroy(name);
    category_ledger_destroy(ledger);
    return completed;
}

static bool v1_journal_scenario(void)
{
    const char *text = "{\"version\":1,\"rename\":{\"category\":\"A\",\"from\":\"old\",\"to\":"
                       "\"new\",\"ledger\":{\"version\":1,\"notes\":[\"new\"]}},\"fileId\":"
                       "\"0123456789abcdef0123456789abcdef0123456789abcdef\",\"historyId\":\"\"}";
    struct rename_journal *journal = nullptr;
    enum rename_journal_outcome outcome = rename_journal_parse(text, strlen(text), &journal);
    require(outcome == RENAME_JOURNAL_ACCEPTED || outcome == RENAME_JOURNAL_OUT_OF_MEMORY,
            "v1 decode OOM remains typed");
    require(outcome != RENAME_JOURNAL_OUT_OF_MEMORY || journal == nullptr, "v1 OOM preserves out");
    rename_journal_destroy(journal);
    return outcome == RENAME_JOURNAL_ACCEPTED;
}

static bool rename_scenario(void)
{
    struct note_ledger *ledger = nullptr;
    struct note_name *name = nullptr;
    bool prepared =
        note_ledger_parse(notes_text, strlen(notes_text), &ledger) == NOTE_LEDGER_ACCEPTED &&
        note_name_create("日本語 保存名.md", strlen("日本語 保存名.md"), &name) ==
            NOTE_NAME_ACCEPTED;
    struct rename_plan *rename = nullptr;
    bool completed = false;
    if (prepared)
    {
        struct note_rename_target target = {.index = 1, .name = name};
        enum rename_plan_outcome outcome =
            rename_plan_create_note("カテゴリ", ledger, &target, &rename);
        require(outcome == RENAME_PLAN_ACCEPTED || outcome == RENAME_PLAN_OUT_OF_MEMORY,
                "rename allocation failure remains typed");
        completed = outcome == RENAME_PLAN_ACCEPTED && journal_under_probe(rename);
    }
    rename_plan_destroy(rename);
    note_name_destroy(name);
    note_ledger_destroy(ledger);
    return completed;
}

/* #1551 / ADR0137 decision 13: the intent that renames a second note (the archive) with the
 * first, and its version 3 record. */
static bool accompanied_rename_scenario(void)
{
    struct note_ledger *ledger = nullptr;
    struct note_name *name = nullptr;
    struct note_name *archive = nullptr;
    bool prepared =
        note_ledger_parse(notes_text, strlen(notes_text), &ledger) == NOTE_LEDGER_ACCEPTED &&
        note_name_create("uno", 3, &name) == NOTE_NAME_ACCEPTED &&
        note_name_create("uno Archive", 11, &archive) == NOTE_NAME_ACCEPTED;
    struct rename_plan *rename = nullptr;
    bool completed = false;
    if (prepared)
    {
        struct note_rename_target companion = {.index = 2, .name = archive, .companion = nullptr};
        struct note_rename_target target = {.index = 0, .name = name, .companion = &companion};
        enum rename_plan_outcome outcome = rename_plan_create_note("A", ledger, &target, &rename);
        require(outcome == RENAME_PLAN_ACCEPTED || outcome == RENAME_PLAN_OUT_OF_MEMORY,
                "accompanied rename allocation failure remains typed");
        require(outcome != RENAME_PLAN_OUT_OF_MEMORY || rename == nullptr,
                "accompanied rename OOM preserves out");
        completed = outcome == RENAME_PLAN_ACCEPTED && journal_under_probe(rename);
    }
    rename_plan_destroy(rename);
    note_name_destroy(archive);
    note_name_destroy(name);
    note_ledger_destroy(ledger);
    return completed;
}

static bool trash_under_probe(struct folio_state *_Nonnull state,
                              const struct persistence_adapter *_Nonnull adapter)
{
    const char *body = folio_state_pane_text(state);
    const char *pane = folio_state_pane_rtf(state);
    size_t notes = folio_state_note_count(state);
    size_t matches = folio_state_index_filter_count(state);
    struct note_ref target = {.category = 0, .note = 0};
    enum folio_state_outcome removed = folio_state_trash_note(state, target, u"", 0);
    /* #1069 / ADR0117 (stage 4): after the note went to the bin, its index is read again before
     * it is written. A failure there is LEDGER_STALE: the deletion is adopted all the same and
     * the index waits. */
    require(removed == FOLIO_STATE_READY || removed == FOLIO_STATE_OUT_OF_MEMORY ||
                removed == FOLIO_STATE_LEDGER_STALE,
            "trash allocation failure remains typed");
    if (removed == FOLIO_STATE_OUT_OF_MEMORY)
    {
        struct note_ref selected = {.category = 9, .note = 9};
        require(test_adapter_trashes(adapter) == 0 && folio_state_pane_text(state) == body &&
                    folio_state_pane_rtf(state) == pane && folio_state_note_count(state) == notes &&
                    folio_state_index_filter_count(state) == matches &&
                    folio_state_selection(state, &selected) && selected.category == 0 &&
                    selected.note == 0,
                "preparation failure preserves everything and never invokes trash");
        return false;
    }
    require(test_adapter_trashes(adapter) == 1 && folio_state_note_count(state) == notes - 1 &&
                folio_state_document_kind(state) == FOLIO_DOCUMENT_NONE,
            "the prepared deletion is adopted whether or not its index could be read again");
    return removed == FOLIO_STATE_READY;
}

static bool trash_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port regex = test_regex_port();
    struct folio_state *state = nullptr;
    bool prepared =
        folio_state_create(test_ports(&port, &looks, &regex), &state) == FOLIO_STATE_READY &&
        folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY &&
        test_index_filter_complete(state, u"Hello", 5) == FOLIO_STATE_READY;
    bool completed = prepared && trash_under_probe(state, adapter);
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return completed;
}

static bool remove_category_under_probe(struct folio_state *_Nonnull state,
                                        const struct persistence_adapter *_Nonnull adapter)
{
    const char *body = folio_state_pane_text(state);
    size_t categories = folio_state_category_count(state);
    enum folio_state_outcome removed = folio_state_delete_category(state, 1);
    require(removed == FOLIO_STATE_READY || removed == FOLIO_STATE_OUT_OF_MEMORY,
            "category removal allocation failure remains typed");
    if (removed == FOLIO_STATE_OUT_OF_MEMORY)
    {
        require(test_adapter_category_removes(adapter) == 0 &&
                    folio_state_category_count(state) == categories &&
                    folio_state_pane_text(state) == body,
                "failed preparation retains borrowed ledgers and never invokes removal");
        return false;
    }
    require(test_adapter_category_removes(adapter) == 1 &&
                folio_state_category_count(state) == categories - 1 &&
                folio_state_pane_text(state) == body,
            "prepared category removal adopts without later allocation");
    return true;
}

static bool remove_category_scenario(void)
{
    static const char *const no_notes[] = {nullptr};
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    test_adapter_second_notes(adapter, "B", "{\"version\":1,\"notes\":[]}", no_notes);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port regex = test_regex_port();
    struct folio_state *state = nullptr;
    bool prepared =
        folio_state_create(test_ports(&port, &looks, &regex), &state) == FOLIO_STATE_READY &&
        folio_state_select_note(state, 0, 0, FOLIO_UNTITLED_PROTECT) == FOLIO_STATE_READY;
    bool completed = prepared && remove_category_under_probe(state, adapter);
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
    return completed;
}

static bool removed_filter_scenario(void)
{
    const struct index_filter_entry entry = {
        .ref = {.category = 0, .note = 2}, .name = "needle", .body = "", .length = 0};
    struct index_filter_build *build = nullptr;
    struct index_filter *filter = nullptr;
    if (index_filter_build_create(
            &(const struct index_filter_query){
                .term = "needle", .length = 6, .tags = nullptr, .mode = TAG_MATCH_ALL},
            1, &build) != INDEX_FILTER_ACCEPTED)
    {
        return false;
    }
    if (test_index_filter_finish(&build, &entry, 1, &filter) != INDEX_FILTER_FINISH_ACCEPTED)
    {
        index_filter_build_destroy(build);
        return false;
    }
    struct index_filter *removed = filter;
    struct note_ref target = {.category = 0, .note = 0};
    enum index_filter_outcome outcome = index_filter_removed(filter, target, &removed);
    require(index_filter_count(filter) == 1 && index_filter_note(filter, entry.ref),
            "removal never mutates its input, including allocation failure");
    if (outcome == INDEX_FILTER_OUT_OF_MEMORY)
    {
        require(removed == filter, "failed removal leaves a nonnull output untouched");
        index_filter_destroy(filter);
        return false;
    }
    require(outcome == INDEX_FILTER_ACCEPTED && removed != filter,
            "removed filter owns a separate immutable set");
    index_filter_destroy(removed);
    index_filter_destroy(filter);
    return true;
}

/* 1 回目・2 回目・… の確保を順に失敗させ、シナリオが完了するまで続ける。 */
static void exhaust(bool (*_Nonnull scenario)(void), const char *_Nonnull description)
{
    for (size_t nth = 1; nth < 4096; ++nth)
    {
        allocation_probe_fail_at(nth);
        bool completed = scenario();
        allocation_probe_fail_at(0);
        if (completed)
        {
            return;
        }
    }
    require(false, description);
}

/* 注入が効いているか。正典のビルドでは中核が本物の CRT を呼ぶので効かない。 */
static bool probe_active(void)
{
    allocation_probe_fail_at(1);
    struct name_list *list = nullptr;
    enum name_list_outcome outcome = name_list_create(&list);
    allocation_probe_fail_at(0);
    name_list_destroy(list);
    return outcome == NAME_LIST_OUT_OF_MEMORY;
}

static bool verify_filter_factory_allocation(size_t nth)
{
    const struct index_filter_entry entry = {
        .ref = {.category = 3, .note = 7}, .name = "_", .body = "aaaaaa", .length = 6};
    struct index_filter_build *build = nullptr;
    struct index_filter *held = nullptr;
    require(index_filter_build_create(
                &(const struct index_filter_query){
                    .term = "aaaaaa", .length = 6, .tags = nullptr, .mode = TAG_MATCH_ALL},
                1, &build) == INDEX_FILTER_ACCEPTED &&
                test_index_filter_finish(&build, &entry, 1, &held) == INDEX_FILTER_FINISH_ACCEPTED,
            "hold a nonempty filter before injected factory allocation failure");
    struct index_filter *out = held;
    allocation_probe_fail_at(nth);
    enum index_filter_outcome outcome = index_filter_build_create(
        &(const struct index_filter_query){
            .term = "aaaaab", .length = 6, .tags = nullptr, .mode = TAG_MATCH_ALL},
        1, &build);
    enum index_filter_finish_outcome finished = INDEX_FILTER_FINISH_NOT_READY;
    if (outcome == INDEX_FILTER_ACCEPTED)
        finished = test_index_filter_finish(&build, &entry, 1, &out);
    allocation_probe_fail_at(0);
    bool completed = outcome == INDEX_FILTER_ACCEPTED && finished == INDEX_FILTER_FINISH_ACCEPTED;
    if (outcome == INDEX_FILTER_OUT_OF_MEMORY)
    {
        require(out == held && build == nullptr, "create OOM preserves the empty build output");
        require(index_filter_build_create(
                    &(const struct index_filter_query){
                        .term = "aaaaab", .length = 6, .tags = nullptr, .mode = TAG_MATCH_ALL},
                    1, &build) == INDEX_FILTER_ACCEPTED &&
                    test_index_filter_finish(&build, &entry, 1, &out) ==
                        INDEX_FILTER_FINISH_ACCEPTED,
                "constructor OOM can retry the same input");
    }
    if (finished == INDEX_FILTER_FINISH_OUT_OF_MEMORY)
    {
        require(out == held && index_filter_build_readiness(build) == INDEX_FILTER_READY,
                "wrapper OOM preserves the SEALED build and nonnull output");
        require(index_filter_finish(&build, &out) == INDEX_FILTER_FINISH_ACCEPTED,
                "the same SEALED build can retry finish without rematching");
    }
    require(out != held && index_filter_count(out) == 0 && index_filter_count(held) == 1 &&
                index_filter_note(held, entry.ref),
            "success or retry builds an empty set without changing the previous match set");
    index_filter_destroy(out);
    index_filter_destroy(held);
    return completed;
}

static struct index_filter_build *_Nonnull sealed_filter_build(void)
{
    const struct index_filter_entry entry = {
        .ref = {.category = 3, .note = 7}, .name = "_", .body = "a", .length = 1};
    struct index_filter_build *build = nullptr;
    size_t work = 65536;
    require(index_filter_build_create(
                &(const struct index_filter_query){
                    .term = "a", .length = 1, .tags = nullptr, .mode = TAG_MATCH_ALL},
                1, &build) == INDEX_FILTER_ACCEPTED &&
                index_filter_build_step(build, &entry, &work) == INDEX_FILTER_STEP_ALL_DONE,
            "actual SEALED constructor/removed output sentinel");
    return build;
}

static void verify_build_owner_oom(void)
{
    struct index_filter_build *held = sealed_filter_build();
    for (size_t nth = 1; nth <= 3; ++nth)
    {
        struct index_filter_build *out = held;
        allocation_probe_fail_at(nth);
        enum index_filter_outcome created = index_filter_build_create(
            &(const struct index_filter_query){
                .term = "z", .length = 1, .tags = nullptr, .mode = TAG_MATCH_ALL},
            1, &out);
        allocation_probe_fail_at(0);
        require(created == INDEX_FILTER_OUT_OF_MEMORY && out == held &&
                    index_filter_build_count(held) == 1 &&
                    index_filter_build_ref(held, 0).note == 7,
                "every build allocation preserves an actual SEALED output sentinel");
        require(index_filter_build_create(
                    &(const struct index_filter_query){
                        .term = "z", .length = 1, .tags = nullptr, .mode = TAG_MATCH_ALL},
                    1, &out) == INDEX_FILTER_ACCEPTED &&
                    out != held,
                "same constructor inputs retry after every partial allocation cleanup");
        index_filter_build_destroy(out);
        out = held;
        allocation_probe_fail_at(nth);
        enum index_filter_outcome removed =
            index_filter_build_removed(held, (struct note_ref){.category = 3, .note = 1}, &out);
        allocation_probe_fail_at(0);
        require(removed == INDEX_FILTER_OUT_OF_MEMORY && out == held &&
                    index_filter_build_ref(held, 0).note == 7,
                "every removed-build allocation preserves input and actual output sentinel");
        require(index_filter_build_removed(held, (struct note_ref){.category = 3, .note = 1},
                                           &out) == INDEX_FILTER_ACCEPTED &&
                    index_filter_build_ref(out, 0).note == 6,
                "removed SEALED owner can retry its canonical number mapping");
        index_filter_build_destroy(out);
    }
    index_filter_build_destroy(held);
}

static void verify_finish_released_term_oom(void)
{
    char *term = malloc(4);
    if (term == nullptr)
        test_failure("owned term for finish retry");
    memcpy(term, "aaab", 4);
    struct index_filter_build *build = nullptr;
    const struct index_filter_entry entry = {
        .ref = {.category = 3, .note = 7}, .name = "_", .body = "aaab", .length = 4};
    require(index_filter_build_create(
                &(const struct index_filter_query){
                    .term = term, .length = 4, .tags = nullptr, .mode = TAG_MATCH_ALL},
                1, &build) == INDEX_FILTER_ACCEPTED,
            "borrowed term");
    size_t work = 65536;
    require(index_filter_build_step(build, &entry, &work) == INDEX_FILTER_STEP_ALL_DONE,
            "seal before ending the term lifetime");
    free(term);
    struct index_filter_build *removed = nullptr;
    require(index_filter_build_removed(build, (struct note_ref){.category = 3, .note = 1},
                                       &removed) == INDEX_FILTER_ACCEPTED &&
                index_filter_build_ref(removed, 0).note == 6,
            "removed uses the general SEALED set after term and prefix have been released");
    index_filter_build_destroy(removed);
    struct index_filter_build *sentinel = sealed_filter_build();
    struct index_filter *held = nullptr;
    require(index_filter_finish(&sentinel, &held) == INDEX_FILTER_FINISH_ACCEPTED,
            "finish sentinel");
    struct index_filter *out = held;
    struct index_filter_build *before = build;
    allocation_probe_fail_at(1);
    enum index_filter_finish_outcome finished = index_filter_finish(&build, &out);
    allocation_probe_fail_at(0);
    require(finished == INDEX_FILTER_FINISH_OUT_OF_MEMORY && out == held && build == before &&
                index_filter_build_count(build) == 1 && index_filter_build_ref(build, 0).note == 7,
            "finish OOM preserves SEALED owner after its term has been freed");
    require(index_filter_finish(&build, &out) == INDEX_FILTER_FINISH_ACCEPTED && build == nullptr &&
                out != held && index_filter_count(out) == 1 && index_filter_count(held) == 1,
            "same owner retries finish without a live term or a second matching pass");
    index_filter_destroy(out);
    index_filter_destroy(held);
}

static void verify_prefix_owner_oom(void)
{
    struct index_filter_build *held = sealed_filter_build();
    const struct index_filter_entry entry = {
        .ref = {.category = 3, .note = 7}, .name = "_", .body = "aaaaaaab", .length = 8};
    for (size_t nth = 1; nth <= 4; ++nth)
    {
        struct index_filter_build *out = held;
        allocation_probe_fail_at(nth);
        enum index_filter_outcome created = index_filter_build_create(
            &(const struct index_filter_query){
                .term = "aaab", .length = 4, .tags = nullptr, .mode = TAG_MATCH_ALL},
            1, &out);
        size_t calls = allocation_probe_calls(), bytes = allocation_probe_malloc_size();
        allocation_probe_fail_at(0);
        require(created == INDEX_FILTER_OUT_OF_MEMORY && out == held &&
                    index_filter_build_count(held) == 1 &&
                    index_filter_build_ref(held, 0).note == 7,
                "four-resource constructor failure preserves an actual nonempty owner sentinel");
        if (nth == 4)
            require(calls == 4 && bytes == 4 * sizeof(size_t),
                    "the fourth refused resource is the prefix allocation itself");
        require(index_filter_build_create(
                    &(const struct index_filter_query){
                        .term = "aaab", .length = 4, .tags = nullptr, .mode = TAG_MATCH_ALL},
                    1, &out) == INDEX_FILTER_ACCEPTED &&
                    out != held,
                "all general constructor failures retry the same input");
        size_t work = 9;
        require(index_filter_build_step(out, &entry, &work) == INDEX_FILTER_STEP_MORE &&
                    work == 0 && index_filter_build_readiness(out) == INDEX_FILTER_NOT_READY,
                "destroy a partial SCAN owner with its live prefix and unowned input spans");
        index_filter_build_destroy(out);
    }
    printf("prefix owner OOM: 4 failure points, prefix point=4; partial SCAN destroy=4\n");
    index_filter_build_destroy(held);
}

static void verify_without_prefix_allocation(void)
{
    struct index_filter_build *held = sealed_filter_build(), *out = nullptr;
    allocation_probe_fail_at(4);
    enum index_filter_outcome created = index_filter_build_create(
        &(const struct index_filter_query){
            .term = "aaab", .length = 4, .tags = nullptr, .mode = TAG_MATCH_ALL},
        0, &out);
    size_t calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    require(created == INDEX_FILTER_ACCEPTED && calls == 3 &&
                index_filter_build_readiness(out) == INDEX_FILTER_READY &&
                index_filter_build_count(out) == 0,
            "general zero-entry constructor has three resources and no prefix");
    index_filter_build_destroy(out);
    out = nullptr;
    allocation_probe_fail_at(4);
    created = index_filter_build_create(
        &(const struct index_filter_query){
            .term = "z", .length = 1, .tags = nullptr, .mode = TAG_MATCH_ALL},
        1, &out);
    calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    require(created == INDEX_FILTER_ACCEPTED && calls == 3,
            "single-byte construction never requests a prefix resource");
    index_filter_build_destroy(out);
    out = nullptr;
    allocation_probe_fail_at(4);
    created = index_filter_build_removed(held, (struct note_ref){.category = 3, .note = 1}, &out);
    calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    require(created == INDEX_FILTER_ACCEPTED && calls == 3 &&
                index_filter_build_readiness(out) == INDEX_FILTER_READY &&
                index_filter_build_ref(out, 0).note == 6 &&
                index_filter_build_ref(held, 0).note == 7,
            "removed owns only three resources and preserves the source SEALED numbering");
    index_filter_build_destroy(out);
    index_filter_build_destroy(held);
    printf("prefix-free constructors: count0=3 single=3 removed=3 allocations\n");
}

void run_filter_allocation_tests(void)
{
    if (!probe_active())
    {
        return;
    }
    verify_build_owner_oom();
    verify_prefix_owner_oom();
    verify_without_prefix_allocation();
    verify_finish_released_term_oom();
    for (size_t nth = 1; nth < 16; ++nth)
    {
        if (verify_filter_factory_allocation(nth))
        {
            printf("filter factory allocation: %zu failed points, then complete\n", nth - 1);
            exhaust(removed_filter_scenario, "removed filter scenario never completed");
            return;
        }
    }
    require(false, "every filter factory allocation point was exhausted");
}

static struct note_corpus *_Nonnull corpus_fixture(const struct note_text *_Nonnull text)
{
    struct note_corpus *corpus = nullptr;
    require(note_corpus_create(&corpus) == NOTE_CORPUS_ACCEPTED, "allocation corpus");
    require(note_corpus_put(corpus, "C", "last", text) == NOTE_CORPUS_ACCEPTED &&
                note_corpus_put(corpus, "B", "two", text) == NOTE_CORPUS_ACCEPTED &&
                note_corpus_put(corpus, "A", "one", text) == NOTE_CORPUS_ACCEPTED &&
                note_corpus_put(corpus, "B", "one", text) == NOTE_CORPUS_ACCEPTED,
            "four destinations fill the initial capacity in interleaved order");
    return corpus;
}

static enum note_corpus_outcome mutate_corpus(struct note_corpus *_Nonnull corpus,
                                              const struct note_text *_Nonnull text,
                                              size_t scenario)
{
    if (scenario == 0)
    {
        return note_corpus_put(corpus, "A", "middle", text);
    }
    if (scenario == 1)
    {
        return note_corpus_put(corpus, "B", "one", text);
    }
    if (scenario == 2)
    {
        return note_corpus_rename(corpus, "B", "one", "aaa");
    }
    if (scenario == 3)
    {
        return note_corpus_rename(corpus, "B", "one", "two");
    }
    return note_corpus_relocate(corpus, "B", "one", "A");
}

static void verify_failed_corpus(const struct note_corpus *_Nonnull corpus, size_t scenario,
                                 const struct note_text *_Nonnull held)
{
    require(note_corpus_body(corpus, "B", "one") == held &&
                same_text(note_text_bytes(held), "kept") &&
                same_text(note_text_bytes(note_corpus_body(corpus, "C", "last")), "kept"),
            "failed growth, replacement or rekey retains the old source and unrelated body");
    const struct note_text *rename_target = note_corpus_body(corpus, "B", "two");
    const struct note_text *move_target = note_corpus_body(corpus, "A", "one");
    require((scenario == 3 ? rename_target == nullptr : rename_target != nullptr) &&
                (scenario == 4 ? move_target == nullptr : move_target != nullptr),
            "a stale rekey target is discarded before name allocation, as before");
    require(note_corpus_body(corpus, "A", "middle") == nullptr &&
                note_corpus_body(corpus, "B", "aaa") == nullptr,
            "failed additions and renamed destinations stay absent");
}

static void verify_completed_corpus(const struct note_corpus *_Nonnull corpus, size_t scenario,
                                    const struct note_text *_Nullable held)
{
    static const char *const categories[] = {"A", "B", "B", "B", "A"};
    static const char *const notes[] = {"middle", "one", "aaa", "two", "one"};
    const struct note_text *body = note_corpus_body(corpus, categories[scenario], notes[scenario]);
    require(body != nullptr && same_text(note_text_bytes(body), scenario < 2 ? "changed" : "kept"),
            "the completed operation and an OOM retry publish the intended body");
    if (scenario >= 2)
    {
        require(body == held && note_corpus_body(corpus, "B", "one") == nullptr,
                "rekey retry preserves body identity and removes the source name");
    }
    require(same_text(note_text_bytes(note_corpus_body(corpus, "C", "last")), "kept"),
            "the untouched tail remains reachable after success or retry");
}

static void verify_corpus_allocation_case(size_t scenario, const struct note_text *_Nonnull kept,
                                          const struct note_text *_Nonnull changed)
{
    for (size_t nth = 1; nth < 16; ++nth)
    {
        struct note_corpus *corpus = corpus_fixture(kept);
        const struct note_text *held = note_corpus_body(corpus, "B", "one");
        allocation_probe_fail_at(nth);
        enum note_corpus_outcome outcome = mutate_corpus(corpus, changed, scenario);
        allocation_probe_fail_at(0);
        require(outcome == NOTE_CORPUS_ACCEPTED || outcome == NOTE_CORPUS_OUT_OF_MEMORY,
                "a corpus mutation either succeeds or reports OOM");
        if (outcome == NOTE_CORPUS_OUT_OF_MEMORY)
        {
            verify_failed_corpus(corpus, scenario, held);
            require(mutate_corpus(corpus, changed, scenario) == NOTE_CORPUS_ACCEPTED,
                    "retry uses the retained sorted corpus after an allocation failure");
        }
        verify_completed_corpus(corpus, scenario, scenario < 2 ? nullptr : held);
        note_corpus_destroy(corpus);
        if (outcome == NOTE_CORPUS_ACCEPTED)
        {
            printf("corpus allocation scenario %zu: %zu failed points, then complete\n", scenario,
                   nth - 1);
            return;
        }
    }
    require(false, "every corpus allocation point was exhausted");
}

void run_corpus_allocation_tests(void)
{
    if (!probe_active())
    {
        printf("corpus allocation probe inactive in the canonical build\n");
        return;
    }
    struct note_text *kept = nullptr;
    struct note_text *changed = nullptr;
    require(note_text_create("kept", 4, &kept) == NOTE_TEXT_ACCEPTED &&
                note_text_create("changed", 7, &changed) == NOTE_TEXT_ACCEPTED,
            "corpus allocation bodies");
    for (size_t scenario = 0; scenario < 5; ++scenario)
    {
        verify_corpus_allocation_case(scenario, kept, changed);
    }
    note_text_destroy(kept);
    note_text_destroy(changed);
}

static void verify_bom_allocation(enum note_text_outcome outcome,
                                  const struct note_text *_Nonnull sentinel,
                                  struct note_text *_Nonnull out)
{
    require(outcome == NOTE_TEXT_ACCEPTED || outcome == NOTE_TEXT_OUT_OF_MEMORY,
            "validated BOM operation only succeeds or reports OOM");
    if (outcome == NOTE_TEXT_OUT_OF_MEMORY)
    {
        require(out == sentinel, "BOM allocation failure leaves nonnull out unchanged");
    }
    if (outcome == NOTE_TEXT_ACCEPTED)
    {
        require(out != sentinel && note_text_file_length(out) == note_text_length(out) + 3,
                "BOM result owns protective prefix");
        note_text_destroy(out);
    }
}

void run_bom_allocation_tests(void)
{
    if (!probe_active())
    {
        return;
    }
    const char *raw = "\xEF\xBB\xBF\xEF\xBB\xBF"
                      "A";
    struct note_text *sentinel = nullptr;
    require(note_text_create(raw, strlen(raw), &sentinel) == NOTE_TEXT_ACCEPTED,
            "BOM OOM sentinel");
    for (size_t nth = 1; nth <= 8; ++nth)
    {
        struct note_text *out = sentinel;
        allocation_probe_fail_at(nth);
        enum note_text_outcome created = note_text_create(raw, strlen(raw), &out);
        allocation_probe_fail_at(0);
        verify_bom_allocation(created, sentinel, out);
        out = sentinel;
        allocation_probe_fail_at(nth);
        enum note_text_outcome copied = note_text_copy(sentinel, &out);
        allocation_probe_fail_at(0);
        verify_bom_allocation(copied, sentinel, out);
        out = sentinel;
        allocation_probe_fail_at(nth);
        enum note_text_outcome edited =
            note_text_from_editor(raw, strlen(raw), LINE_ENDING_LF, &out);
        allocation_probe_fail_at(0);
        verify_bom_allocation(edited, sentinel, out);
        require(same_text(note_text_bytes(sentinel), raw + 3), "OOM preserves source body");
    }
    note_text_destroy(sentinel);
}

static bool buffer_scenario(void)
{
    struct text_buffer *held = nullptr;
    if (text_buffer_create(&held) == TEXT_BUFFER_OUT_OF_MEMORY)
    {
        require(held == nullptr, "buffer OOM preserves empty output");
        return false;
    }
    struct text_buffer *out = held;
    enum text_buffer_outcome result = text_buffer_create(&out);
    require(result != TEXT_BUFFER_OUT_OF_MEMORY || out == held,
            "buffer OOM preserves nonnull output");
    if (result == TEXT_BUFFER_ACCEPTED)
    {
        require(out != held && text_buffer_length(out) == 0 && text_buffer_bytes(out)[0] == '\0',
                "accepted buffer owns a separately terminated empty result");
        text_buffer_destroy(out);
    }
    text_buffer_destroy(held);
    return result == TEXT_BUFFER_ACCEPTED;
}

void run_replace_factory_allocation_tests(void)
{
    require(probe_active(), "replacement allocation selector requires active failure injection");
    exhaust(replace_scenario, "replace scenario never completed");
    run_replace_preview_allocation_tests();
}

void run_nullable_allocation_tests(void)
{
    require(probe_active(), "nullable allocation selector requires active failure injection");
    exhaust(buffer_scenario, "buffer scenario never completed");
    exhaust(reader_scenario, "reader scenario never completed");
    exhaust(writer_scenario, "writer scenario never completed");
    exhaust(plain_rtf_scenario, "plain rtf scenario never completed");
    run_replace_factory_allocation_tests();
}

static bool minimap_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    enum folio_state_outcome result =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (result == FOLIO_STATE_READY)
    {
        const char *pane = folio_state_pane_rtf(state);
        result = folio_state_set_minimap(state, false);
        require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
                "minimap allocation failure is typed");
        require(folio_state_pane_rtf(state) == pane &&
                    folio_state_minimap(state) == (result == FOLIO_STATE_OUT_OF_MEMORY),
                "failed copy keeps preference and body, success commits hidden preference");
        folio_state_destroy(state);
    }
    test_adapter_destroy(adapter);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "startup allocation failure is typed");
    return result == FOLIO_STATE_READY;
}

/* #1264: the note header's copy fails the same typed way and leaves the preference shown. */
static bool note_header_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    enum folio_state_outcome result =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (result == FOLIO_STATE_READY)
    {
        const char *pane = folio_state_pane_rtf(state);
        result = folio_state_set_note_header(state, false);
        require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
                "note header allocation failure is typed");
        require(folio_state_pane_rtf(state) == pane &&
                    folio_state_note_header(state) == (result == FOLIO_STATE_OUT_OF_MEMORY),
                "failed copy keeps preference and body, success commits hidden preference");
        folio_state_destroy(state);
    }
    test_adapter_destroy(adapter);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "startup allocation failure is typed");
    return result == FOLIO_STATE_READY;
}

/* #1512: the headings column's copy fails the same typed way and leaves the column closed. */
static bool outline_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    enum folio_state_outcome result =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (result == FOLIO_STATE_READY)
    {
        const char *pane = folio_state_pane_rtf(state);
        result = folio_state_set_outline(state, true);
        require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
                "outline allocation failure is typed");
        require(folio_state_pane_rtf(state) == pane &&
                    folio_state_outline(state) == (result == FOLIO_STATE_READY),
                "failed copy keeps the column closed and the body, success opens it");
        folio_state_destroy(state);
    }
    test_adapter_destroy(adapter);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "startup allocation failure is typed");
    return result == FOLIO_STATE_READY;
}

/* #1414: the caret's copy fails the same typed way and leaves the saved choice. */
static bool caret_scenario(void)
{
    struct persistence_adapter *adapter = test_adapter_create(categories_text, notes_text);
    struct persistence_port port = test_adapter_port(adapter);
    struct appearance_port looks = test_appearance_port();
    struct regex_port finder = test_regex_port();
    struct folio_state *state = nullptr;
    enum folio_state_outcome result =
        folio_state_create(test_ports(&port, &looks, &finder), &state);
    if (result == FOLIO_STATE_READY)
    {
        struct caret_effects caret = {.motion = true, .duration = 200, .sparks = true};
        result = folio_state_set_caret(state, caret);
        require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
                "caret allocation failure is typed");
        require(folio_state_caret(state).motion == (result == FOLIO_STATE_READY),
                "failed copy keeps the plain caret, success commits the choice");
        folio_state_destroy(state);
    }
    test_adapter_destroy(adapter);
    require(result == FOLIO_STATE_READY || result == FOLIO_STATE_OUT_OF_MEMORY,
            "startup allocation failure is typed");
    return result == FOLIO_STATE_READY;
}

void run_minimap_allocation_tests(void)
{
    require(probe_active(), "minimap allocation selector requires active injection");
    exhaust(minimap_scenario, "minimap scenario never completed");
    exhaust(note_header_scenario, "note header scenario never completed");
    exhaust(caret_scenario, "caret scenario never completed");
    exhaust(outline_scenario, "outline scenario never completed");
    exhaust(settings_scenario, "settings scenario never completed");
}

static void retry_name(size_t index, char *_Nonnull text)
{
    text[0] = 'n';
    text[1] = (char)('0' + index / 10);
    text[2] = (char)('0' + index % 10);
    text[3] = '\0';
}

static struct name_list *_Nonnull name_retry_owner(size_t count,
                                                   const char *_Nonnull *_Nonnull borrowed)
{
    struct name_list *list = nullptr;
    require(name_list_create(&list) == NAME_LIST_ACCEPTED, "name retry owner");
    for (size_t index = 0; index < count; ++index)
    {
        char name[4];
        retry_name(count - index - 1, name);
        require(name_list_append(list, name, 3) == NAME_LIST_ACCEPTED, "reverse retry prefix");
        borrowed[index] = name_list_at(list, index);
    }
    return list;
}

static void check_name_retry_prefix(const struct name_list *_Nonnull list,
                                    const char *_Nonnull const *_Nonnull borrowed, size_t count)
{
    for (size_t index = 0; index < count; ++index)
    {
        char name[4];
        retry_name(count - index - 1, name);
        require(
            name_list_at(list, index) == borrowed[index] &&
                same_text(name_list_at(list, index), name) && name_list_contains(list, name),
            "name allocation failure keeps bytes, insertion order, borrowed pointers and index");
    }
}

static bool name_failure_at(size_t count, const char *_Nonnull added, size_t nth)
{
    allocation_probe_fail_at(0);
    const char *borrowed[16];
    struct name_list *list = name_retry_owner(count, borrowed);
    allocation_probe_fail_at(nth);
    enum name_list_outcome outcome = name_list_append(list, added, strlen(added));
    allocation_probe_fail_at(0);
    if (outcome == NAME_LIST_ACCEPTED)
    {
        require(name_list_count(list) == count + 1,
                "name failure sweep reaches a successful append");
        name_list_destroy(list);
        return false;
    }
    require(outcome == NAME_LIST_OUT_OF_MEMORY && name_list_count(list) == count &&
                !name_list_contains(list, added),
            "name allocation failure publishes neither the owner entry nor its lookup reference");
    check_name_retry_prefix(list, borrowed, count);
    allocation_probe_fail_at(1);
    outcome = name_list_append(list, added, strlen(added));
    allocation_probe_fail_at(0);
    require(outcome == NAME_LIST_OUT_OF_MEMORY && name_list_count(list) == count &&
                !name_list_contains(list, added),
            "same owner can refuse again after reserve or after copy failure");
    check_name_retry_prefix(list, borrowed, count);
    require(name_list_append(list, added, strlen(added)) == NAME_LIST_ACCEPTED &&
                name_list_count(list) == count + 1 && same_text(name_list_at(list, count), added) &&
                name_list_contains(list, added),
            "clearing failure retries the same owner and publishes one ordered name");
    check_name_retry_prefix(list, borrowed, count);
    require(name_list_append(list, added, strlen(added)) == NAME_LIST_DUPLICATE &&
                name_list_count(list) == count + 1,
            "retry does not create a duplicate owner or lookup entry");
    name_list_destroy(list);
    return true;
}

static size_t count_name_failures(size_t count, const char *_Nonnull added)
{
    for (size_t nth = 1; nth < 8; ++nth)
        if (!name_failure_at(count, added, nth))
            return nth - 1;
    test_failure("name retry allocation scenario never completed");
}

size_t run_name_list_allocation_tests(void)
{
    if (!probe_active())
        return 0;
    static const size_t counts[] = {0, 3, 4, 7, 8, 15, 16};
    static const char *const names[] = {"m", "n01a", "z"};
    size_t failures = 0;
    for (size_t at = 0; at < sizeof counts / sizeof counts[0]; ++at)
        for (size_t name = 0; name < sizeof names / sizeof names[0]; ++name)
            failures += count_name_failures(counts[at], names[name]);
    return failures;
}

void run_favorite_allocation_tests(void)
{
    require(probe_active(), "favorite allocation selector requires active injection");
    exhaust(favorites_scenario, "favorite allocation scenario never completed");
    run_favorite_state_allocation_tests();
}

void run_allocation_tests(void)
{
    if (!probe_active())
    {
        printf("allocation probe inactive: canonical build calls the real CRT\n");
        return;
    }
    exhaust(text_scenario, "text scenario never completed");
    run_tag_filter_allocation_tests();
    run_nullable_allocation_tests();
    exhaust(names_scenario, "names scenario never completed");
    require(run_name_list_allocation_tests() != 0,
            "name allocation retry boundaries are exercised");
    exhaust(categories_scenario, "categories scenario never completed");
    exhaust(category_insert_scenario, "category insert scenario never completed");
    exhaust(notes_scenario, "notes scenario never completed");
    run_favorite_allocation_tests();
    exhaust(markdown_scenario, "markdown scenario never completed");
    exhaust(layout_scenario, "layout scenario never completed");
    exhaust(state_scenario, "state scenario never completed");
    exhaust(line_index_scenario, "line index scenario never completed");
    run_minimap_allocation_tests();
    run_rename_allocation_tests();
    exhaust(history_scenario, "history scenario never completed");
    exhaust(edit_rtf_scenario, "edit rtf scenario never completed");
    exhaust(create_category_scenario, "create category scenario never completed");
    exhaust(trash_scenario, "trash scenario never completed");
    exhaust(remove_category_scenario, "remove category scenario never completed");
    run_filter_allocation_tests();
    run_corpus_allocation_tests();
}

void run_rename_allocation_tests(void)
{
    if (!probe_active())
    {
        printf("rename allocation probe inactive: canonical build calls the real CRT\n");
        return;
    }
    exhaust(rename_scenario, "rename scenario never completed");
    exhaust(accompanied_rename_scenario, "accompanied rename scenario never completed");
    exhaust(category_rename_scenario, "category rename scenario never completed");
    exhaust(v1_journal_scenario, "v1 journal scenario never completed");
}
