/* OS 非依存の中核（core / application）の単体テスト。ASan / UBSan / nullability
 * 付きで走る（C-016）。 */
#ifndef NENEFOLIO_UNIT_TESTS_H
#define NENEFOLIO_UNIT_TESTS_H

#include "folio_state_outcome.h"
#include "index_filter_finish_outcome.h"

#include <stddef.h>
#include <uchar.h>

/* 条件が偽なら説明を stderr に出して終了コード 1 で止める。 */
void require(bool condition, const char *_Nonnull description);
[[noreturn]] void test_failure(const char *_Nonnull description);
/* 2 つの終端付き文字列が同じか。 */
[[nodiscard]] bool same_text(const char *_Nonnull actual, const char *_Nonnull expected);

void run_storage_tests(void);
void run_web_link_tests(void);
void run_open_request_tests(void);
void run_bounded_text_tests(void);
void run_open_place_tests(void);
void run_storage_state_tests(void);
void run_window_placement_tests(void);
void run_text_tests(void);
void run_tag_tests(void);
void run_task_tests(void);
void run_task_agenda_tests(void);
void run_task_calendar_tests(void);
/* #1609: the candidates at the caret, the date words and the small month's grid. */
void run_task_assist_tests(void);
void run_archive_tests(void);
void run_archive_state_tests(void);
void run_task_tidy_tests(void);
/* #1517: the application's task list and task changes (state_tests). */
void run_task_state_tests(void);
void run_tag_management_tests(void);
void run_discovery_tests(void);
void run_body_discovery_tests(void);
void run_discovery_state_tests(void);
void run_body_discovery_state_tests(void);
void run_tag_management_state_tests(void);
void run_tag_allocation_tests(void);
void run_tag_filter_state_tests(void);
void run_tag_filter_allocation_tests(void);
void run_editor_eligibility_text_tests(void);
void run_editor_eligibility_state_tests(void);
void run_size_overflow_tests(void);
void run_index_filter_size_tests(void);
void run_index_filter_size_allocation_tests(void);
void run_index_filter_tests(void);
struct index_filter_build;
struct index_filter_entry;
struct index_filter;
[[nodiscard]] enum index_filter_finish_outcome
test_index_filter_finish(struct index_filter_build *_Nullable *_Nonnull build,
                         const struct index_filter_entry *_Nonnull entries, size_t count,
                         struct index_filter *_Nullable *_Nonnull out);
void run_replace_factory_size_tests(void);
void run_replace_factory_allocation_tests(void);
void run_replace_preview_size_tests(void);
void run_size_overflow_state_tests(void);
void run_bom_ledger_tests(void);
void run_bom_settings_tests(void);
void run_bom_rename_tests(void);
void run_bom_filter_tests(void);
void run_bom_state_tests(void);
void run_bom_allocation_tests(void);
void run_note_size_text_tests(void);
void run_note_size_state_tests(void);
void run_note_nul_text_tests(void);
void run_note_nul_state_tests(void);
void run_json_tests(void);
void run_ledger_tests(void);
void run_layout_tests(void);
void run_filter_layout_tests(void);
void run_favorite_state_tests(void);
void run_favorite_allocation_tests(void);
void run_favorite_state_allocation_tests(void);
void run_state_tests(void);
void run_save_state_tests(void);
[[nodiscard]] size_t run_save_preparation_allocation_tests(void);
void run_status_tests(void);
void run_drawer_scroll_delta_tests(void);
void run_name_unchanged_state_tests(void);
void run_pane_load_state_tests(void);
void run_unsaved_departure_tests(void);
void run_untitled_expansion_query_tests(void);
void run_first_save_target_tests(void);
void run_layout_mode_state_tests(void);
void run_index_cache_retry_state_tests(void);
void run_index_cache_retry_allocation_tests(void);
void run_allocation_tests(void);
void run_nullable_allocation_tests(void);
void run_replace_preview_allocation_tests(void);
void run_markdown_tests(void);
void run_code_syntax_tests(void);
void run_diagram_tests(void);
[[nodiscard]] bool run_markdown_inline_storage_tests(void);
[[nodiscard]] bool run_markdown_inline_phrase_tests(void);
[[nodiscard]] size_t run_markdown_inline_storage_allocation_tests(void);
void run_markdown_task_tests(void);
void run_markdown_link_tests(void);
void run_markdown_table_indent_tests(void);
void run_markdown_table_setext_tests(void);
void run_markdown_table_bare_tests(void);
void run_markdown_table_start_tests(void);
[[nodiscard]] size_t run_markdown_table_allocation_tests(void);
void run_markdown_source_state_tests(void);
void run_command_tests(void);
void run_note_name_tests(void);
void run_category_name_tests(void);
void run_rename_tests(void);
void run_rename_state_tests(void);
void run_category_rename_state_tests(void);
void run_category_rename_allocation_tests(void);
void run_rename_allocation_tests(void);
void run_search_tests(void);
void run_name_list_tests(void);
[[nodiscard]] size_t run_name_list_allocation_tests(void);
struct folio_state;
/* 完成後の既存契約を調べる試験だけが使う。準備状態の試験は生のAPIを直接呼ぶ。 */
[[nodiscard]] enum folio_state_outcome
test_index_filter_complete(struct folio_state *_Nonnull state, const char16_t *_Nonnull units,
                           size_t count);
void run_index_preparation_tests(void);
void run_index_bounded_warm_tests(void);
void run_index_preparation_allocation_tests(void);
void run_filter_tests(void);
void run_filter_lookup_state_tests(void);
void run_corpus_allocation_tests(void);
void run_filter_allocation_tests(void);
void run_settings_tests(void);
void run_minimap_state_tests(void);
void run_minimap_allocation_tests(void);
void run_theme_tests(void);
void run_theme_state_tests(void);
void run_system_contrast_tests(void);
void run_line_index_tests(void);
void run_caret_tests(void);
void run_line_diff_tests(void);
void run_history_compare_tests(void);
void run_bookmark_tests(void);
void run_bookmark_state_tests(void);
void run_visit_trail_tests(void);
void run_fullscreen_header_tests(void);
void run_window_adjustment_tests(void);
void run_replace_tests(void);
void run_replace_template_tests(void);
void run_replace_state_tests(void);
void run_ui_text_tests(void);
void run_font_bundle_tests(void);

/* state_tests のポート実装（偽のアダプタ）。台帳の文書を返し、書き戻しは受け入れる。
 * folio_state はポートの adapter を借りるので、state より長く生かしてから test_adapter_destroy
 * する。 */
struct persistence_adapter;
struct persistence_port;
[[nodiscard]] struct persistence_adapter *_Nonnull test_adapter_create(
    const char *_Nonnull categories_text, const char *_Nonnull notes_text);
[[nodiscard]] struct persistence_port
test_adapter_port(struct persistence_adapter *_Nonnull adapter);
/* 名前の付いたカテゴリだけ別の索引と md を持たせる（別カテゴリへの移動を通すため）。
 * scanned は nullptr で終わる名前の並びで、adapter より長く生きること。 */
void test_adapter_second_notes(struct persistence_adapter *_Nonnull adapter,
                               const char *_Nonnull category, const char *_Nonnull notes_text,
                               const char *_Nonnull const *_Nonnull scanned);
/* data/.history の version 版の本文を与える（ADR 0038）。nullptr なら無い版。body は adapter より
 * 長く生きること。 */
void test_adapter_history(struct persistence_adapter *_Nonnull adapter, size_t version,
                          const char *_Nullable body);
/* data/bookmarks.json の偽物の中身（nullptr なら無い）と、書けるかどうか。書かれた字面も読める。 */
void test_adapter_bookmarks(struct persistence_adapter *_Nonnull adapter,
                            const char *_Nullable text, bool writable);
[[nodiscard]] const char *_Nonnull test_adapter_bookmarks_written(
    const struct persistence_adapter *_Nonnull adapter);
/* version の版を「読めない」にする（一覧には残り、中身は無い）。 */
void test_adapter_history_unreadable(struct persistence_adapter *_Nonnull adapter, size_t version);
/* create_category が呼ばれた回数（ADR 0039 の決定 10。確保の失敗が port に届かない証拠）。 */
[[nodiscard]] size_t
test_adapter_category_creates(const struct persistence_adapter *_Nonnull adapter);
/* 本文公開と保存前履歴の合計呼出数。境界拒否が保存へ進まないことを観測する。 */
[[nodiscard]] size_t
test_adapter_body_publications(const struct persistence_adapter *_Nonnull adapter);
/* trash_note が呼ばれた回数（ADR 0040。確保失敗が副作用の前で止まる証拠）。 */
[[nodiscard]] size_t test_adapter_trashes(const struct persistence_adapter *_Nonnull adapter);
[[nodiscard]] size_t
test_adapter_category_removes(const struct persistence_adapter *_Nonnull adapter);
void test_adapter_destroy(struct persistence_adapter *_Nullable adapter);
/* 常にダークを答える外観ポート。 */
struct appearance_port;
[[nodiscard]] struct appearance_port test_appearance_port(void);
/* replace_state_tests の偽の正規表現ポート（ADR 0028 の決定 2）。パターンを素の語として探し、
 * 台本が決めた結果をそのまま返す。ICU は単体テストには現れない。 */
struct regex_port;
[[nodiscard]] struct regex_port test_regex_port(void);
/* 3 つのポートを 1 つの束にする（ADR 0029 の決定 3）。folio_state_create は束を借りるだけで
 * 返ったあとは参照しないので、テストの中だけで生きる 1 つの入れ物を使い回す。
 * 戻り値は次に呼ぶまで有効。 */
struct folio_ports;
[[nodiscard]] const struct folio_ports *_Nonnull test_ports(
    const struct persistence_port *_Nonnull persistence,
    const struct appearance_port *_Nonnull appearance, const struct regex_port *_Nonnull regex);

void run_accessibility_state_tests(void);
void run_motion_state_tests(void);

void run_menu_availability_tests(void);
struct transfer_port;
[[nodiscard]] const struct transfer_port *_Nonnull test_transfer_port(void);
void run_transfer_tests(void);
void run_tag_transfer_tests(void);
struct clipboard_port;
/* 書き込みを数えて覚えるだけの偽のクリップボード（code_copy_tests が持つ）。 */
[[nodiscard]] const struct clipboard_port *_Nonnull test_clipboard_port(void);
struct clock_port;
/* #1517: a clock that always says 2026-12-19 (state_tests holds it). */
[[nodiscard]] const struct clock_port *_Nonnull test_clock_port(void);
void run_code_copy_tests(void);
void run_source_map_tests(void);
struct image_port;
[[nodiscard]] const struct image_port *_Nonnull test_image_port(void);
void run_image_tests(void);
#endif
