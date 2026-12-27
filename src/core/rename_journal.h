/* 改名意図とOSが取得した識別子の版付き復旧記録。OSは呼ばない（ADR0022）。 */
#ifndef NENEFOLIO_RENAME_JOURNAL_H
#define NENEFOLIO_RENAME_JOURNAL_H
#include "rename_journal_ids.h"
#include "rename_journal_outcome.h"
#include <stddef.h>
struct rename_journal;
struct rename_plan;
struct json_writer;
/* volume64（16桁）+file128（32桁）の小文字hex。履歴だけ空を許し、元履歴なしを表す。 */
constexpr size_t rename_journal_id_length = 48;
[[nodiscard]] enum rename_journal_outcome
rename_journal_parse(const char *_Nonnull text, size_t length,
                     struct rename_journal *_Nullable *_Nonnull out);
/* 新しい空の writer へ種別付きの記録を出力。版1は読取時にNOTEへ正規化する。
 * 版は意図で決まる: 付いて行くノートの無い意図は版2（これまでと同じバイト列）、ある意図は版3で、
 * companionFileId / companionHistoryId が続く（#1551 / ADR0137 の決定 13）。
 * plan と識別子は呼出し中だけ借りる。parse 失敗時は out 不変。 */
[[nodiscard]] enum rename_journal_outcome
rename_journal_write(const struct rename_plan *_Nonnull rename,
                     const struct rename_journal_ids *_Nonnull ids,
                     struct json_writer *_Nonnull writer);
[[nodiscard]] const struct rename_plan *_Nonnull rename_journal_rename(
    const struct rename_journal *_Nonnull journal);
[[nodiscard]] const char *_Nonnull rename_journal_file_id(
    const struct rename_journal *_Nonnull journal);
[[nodiscard]] const char *_Nonnull rename_journal_history_id(
    const struct rename_journal *_Nonnull journal);
/* 記録の 4 つの識別子。journal が生きている間だけ有効。付いて行くノートの無い記録では、
 * companion の 2 つは空。 */
[[nodiscard]] struct rename_journal_ids
rename_journal_identities(const struct rename_journal *_Nonnull journal);
/* The record's intent, handed over once: the journal has none afterwards and only destroy may be
 * called on it (#1551: a rename finished at start is told to the application). */
[[nodiscard]] struct rename_plan *_Nonnull rename_journal_take_rename(
    struct rename_journal *_Nonnull journal);
void rename_journal_destroy(struct rename_journal *_Nullable journal);
#endif
