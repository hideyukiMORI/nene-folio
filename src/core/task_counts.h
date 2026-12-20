/* #1530 / ADR0137 decision 8: the tasks in progress of every task list note, as last collected,
 * kept so the drawer can show them from the start. Only counts: the tasks themselves are always
 * collected again from the notes' bodies (decision 4), so the notes stay their only source
 * (ARC-004). A note without tasks in progress is left out.
 * #1543 / decision 9: the names of the archive notes are kept with them (the same file, the same
 * moments). They are known apart from the counts: no counts, or counts too many to hold, never
 * lose them.
 * The version 1 form (the keys in this order; anything else is MALFORMED):
 *   {"version": 1, "data": "C:/…", "notes": [{"category": "…", "note": "…", "open": 3}, …],
 *    "archives": [{"category": "…", "note": "…"}, …]}
 * data is the absolute path of the folder the names are of: names mean nothing in another one.
 * It is only compared, never opened.
 * Immutable once made. No OS, no clock. */
#ifndef NENEFOLIO_TASK_COUNTS_H
#define NENEFOLIO_TASK_COUNTS_H
#include "task_count_entry.h"
#include "task_counts_outcome.h"
#include <stddef.h>
struct archive_names;
struct task_counts;
struct task_agenda;
struct json_writer;

constexpr size_t task_counts_limit = 1024;     /* notes */
constexpr size_t task_counts_name_limit = 255; /* bytes of a name, as name_list's */
constexpr size_t task_counts_file_limit =
    2 * 1024 * 1024; /* bytes: both lists full and the path fit */

/* The counts of a collected agenda: its task list notes with tasks in progress. TOO_LARGE when
 * there are more than task_counts_limit, or a name is longer than task_counts_name_limit (such
 * counts are not kept). No archives: the agenda does not know them. Failure preserves out. */
[[nodiscard]] enum task_counts_outcome
task_counts_from_agenda(const struct task_agenda *_Nonnull agenda,
                        struct task_counts *_Nullable *_Nonnull out);
/* The counts of `counts` (none when it is null: also what is kept in place of counts that cannot be
 * held, so the file stops showing old ones) with a copy of archives (none when it is null) in place
 * of their own. READY or OUT_OF_MEMORY; failure preserves out. */
[[nodiscard]] enum task_counts_outcome
task_counts_with_archives(const struct task_counts *_Nullable counts,
                          const struct archive_names *_Nullable archives,
                          struct task_counts *_Nullable *_Nonnull out);
/* counts with the note of changed's names given its tasks in progress: in its place when it is
 * kept, after the others when it is not, and left out when changed->open is 0. The archives stay as
 * they are. TOO_LARGE when that
 * is more notes than task_counts_limit, or a name is longer than task_counts_name_limit. Failure
 * preserves out. */
[[nodiscard]] enum task_counts_outcome
task_counts_with_note(const struct task_counts *_Nonnull counts,
                      const struct task_count_entry *_Nonnull changed,
                      struct task_counts *_Nullable *_Nonnull out);
/* Reads the version 1 form. OTHER_DATA when its "data" is not data byte for byte. Failure preserves
 * out. */
[[nodiscard]] enum task_counts_outcome
task_counts_parse(const char *_Nonnull text, size_t length, const char *_Nonnull data,
                  struct task_counts *_Nullable *_Nonnull out);
/* One version 1 document into writer; json_writer_finish says whether it is complete. */
void task_counts_write(const struct task_counts *_Nonnull counts, const char *_Nonnull data,
                       struct json_writer *_Nonnull writer);
[[nodiscard]] size_t task_counts_count(const struct task_counts *_Nonnull counts);
/* index is below the count. The names live as long as counts. */
[[nodiscard]] struct task_count_entry task_counts_at(const struct task_counts *_Nonnull counts,
                                                     size_t index);
/* The tasks in progress kept for the note of these names (compared byte for byte). False when it
 * is not kept; out is unchanged. */
[[nodiscard]] bool task_counts_find(const struct task_counts *_Nonnull counts,
                                    const char *_Nonnull category, const char *_Nonnull note,
                                    size_t *_Nonnull out);
[[nodiscard]] const struct archive_names *_Nonnull task_counts_archives(
    const struct task_counts *_Nonnull counts);
/* The same notes with the same counts, and the same archives. */
[[nodiscard]] bool task_counts_equal(const struct task_counts *_Nonnull left,
                                     const struct task_counts *_Nonnull right);
void task_counts_destroy(struct task_counts *_Nullable counts);
#endif
