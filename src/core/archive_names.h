/* #1543 / ADR0137 decision 9: the names of the notes known to be archives (`archive: true` in their
 * front matter), so the drawer can leave them out without reading a note. Only a copy of what the
 * notes' bodies say (ARC-004): a name that is missing shows its note, nothing else is lost.
 * A set ordered by the bytes of the category's name, then of the note's. It is changed while it is
 * made and borrowed as const from then on. No OS, no clock. */
#ifndef NENEFOLIO_ARCHIVE_NAMES_H
#define NENEFOLIO_ARCHIVE_NAMES_H
#include "archive_name.h"
#include "archive_names_outcome.h"
#include <stddef.h>
struct archive_names;

constexpr size_t archive_names_limit = 1024;     /* notes */
constexpr size_t archive_names_name_limit = 255; /* bytes of a name, as name_list's */

/* No names. Failure (READY or OUT_OF_MEMORY only) preserves out. */
[[nodiscard]] enum archive_names_outcome
archive_names_create(struct archive_names *_Nullable *_Nonnull out);
/* The same names as source (none when it is null). Failure (READY or OUT_OF_MEMORY only) preserves
 * out. */
[[nodiscard]] enum archive_names_outcome
archive_names_copy(const struct archive_names *_Nullable source,
                   struct archive_names *_Nullable *_Nonnull out);
/* Every outcome but READY leaves the names as they were. */
[[nodiscard]] enum archive_names_outcome archive_names_add(struct archive_names *_Nonnull names,
                                                           struct archive_name added);
/* A name that is not there changes nothing. */
void archive_names_remove(struct archive_names *_Nonnull names, struct archive_name removed);
/* Compared byte for byte, in O(log n) comparisons. */
[[nodiscard]] bool archive_names_contains(const struct archive_names *_Nonnull names,
                                          struct archive_name wanted);
[[nodiscard]] size_t archive_names_count(const struct archive_names *_Nonnull names);
/* index is below the count. The names live until the note is removed or names is destroyed. */
[[nodiscard]] struct archive_name archive_names_at(const struct archive_names *_Nonnull names,
                                                   size_t index);
[[nodiscard]] bool archive_names_equal(const struct archive_names *_Nonnull left,
                                       const struct archive_names *_Nonnull right);
void archive_names_destroy(struct archive_names *_Nullable names);
#endif
