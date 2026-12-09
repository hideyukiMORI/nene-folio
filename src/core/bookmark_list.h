/* data/bookmarks.json のブックマークの一覧（#1417 / ADR 0132）。並びは手で決めた順（足した順）。
 * 版 1 の形（キーの順序も固定。違えば MALFORMED であって空の一覧には落ちない・FR-015）:
 *   {"version": 1, "bookmarks": [{"category": "…", "note": "…", "line": 12, "text": "…"}, …]}
 * 一覧は作ったら変えない。変更は、変えた新しい一覧を作る関数で行い、失敗したら out に触れない
 * （保存に失敗しても、元の一覧がそのまま残る）。OS・時計に触れない。 */
#ifndef NENEFOLIO_BOOKMARK_LIST_H
#define NENEFOLIO_BOOKMARK_LIST_H

#include "bookmark_entry.h"
#include "bookmark_list_outcome.h"

struct bookmark_list;
struct json_writer;

constexpr size_t bookmark_list_limit = 256;
/* category・note の名前と、行の字の長さの上限（バイト。終端を含まない）。 */
constexpr size_t bookmark_list_name_limit = 255;
constexpr size_t bookmark_list_text_limit = 200;

[[nodiscard]] enum bookmark_list_outcome
bookmark_list_empty(struct bookmark_list *_Nullable *_Nonnull out);
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_parse(const char *_Nonnull text, size_t length,
                    struct bookmark_list *_Nullable *_Nonnull out);
/* writer へ版 1 の文書を 1 つ書く。完了の判定は json_writer_finish で行う。 */
void bookmark_list_write(const struct bookmark_list *_Nonnull list,
                         struct json_writer *_Nonnull writer);
[[nodiscard]] size_t bookmark_list_count(const struct bookmark_list *_Nonnull list);
/* index 番目。文字列は list が生きている間だけ有効。範囲の外は false で out に触れない。 */
[[nodiscard]] bool bookmark_list_at(const struct bookmark_list *_Nonnull list, size_t index,
                                    struct bookmark_entry *_Nonnull out);
/* 同じ category・note・line の件を探す（text は見ない）。 */
[[nodiscard]] bool bookmark_list_find(const struct bookmark_list *_Nonnull list,
                                      const struct bookmark_entry *_Nonnull entry,
                                      size_t *_Nonnull index);
/* 末尾に 1 件足した一覧。 */
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_added(const struct bookmark_list *_Nonnull list,
                    const struct bookmark_entry *_Nonnull entry,
                    struct bookmark_list *_Nullable *_Nonnull out);
/* index 番目の前に 1 件入れた一覧（index が count
 * 以上なら末尾）。外した件を元の場所へ戻すのに使う。 */
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_inserted(const struct bookmark_list *_Nonnull list, size_t index,
                       const struct bookmark_entry *_Nonnull entry,
                       struct bookmark_list *_Nullable *_Nonnull out);
/* index 番目を除いた一覧。index は count 未満であること。 */
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_removed(const struct bookmark_list *_Nonnull list, size_t index,
                      struct bookmark_list *_Nullable *_Nonnull out);
/* from のノート（category と note。line と text は見ない）を指す件を、to のノートへ向け直した一覧。
 * ノートの名前変更と、別のカテゴリへの移動で使う。 */
[[nodiscard]] enum bookmark_list_outcome bookmark_list_retargeted(
    const struct bookmark_list *_Nonnull list, const struct bookmark_entry *_Nonnull from,
    const struct bookmark_entry *_Nonnull to, struct bookmark_list *_Nullable *_Nonnull out);
/* from の名前のカテゴリを指す件を、to の名前へ向け直した一覧。 */
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_recategorized(const struct bookmark_list *_Nonnull list, const char *_Nonnull from,
                            const char *_Nonnull to, struct bookmark_list *_Nullable *_Nonnull out);
/* note のノート（category と note）を指す件を除いた一覧。ノートをごみ箱へ移したときに使う。 */
[[nodiscard]] enum bookmark_list_outcome
bookmark_list_without(const struct bookmark_list *_Nonnull list,
                      const struct bookmark_entry *_Nonnull note,
                      struct bookmark_list *_Nullable *_Nonnull out);
void bookmark_list_destroy(struct bookmark_list *_Nullable list);

#endif
