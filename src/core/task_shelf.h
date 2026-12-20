#ifndef NENEFOLIO_TASK_SHELF_H
#define NENEFOLIO_TASK_SHELF_H
#include "diagram_date.h"
#include "line_ending.h"
#include "task_tidy_outcome.h"
/* #1544 / ADR0137 decision 6: the body of an archive note, with the done tasks under a heading of
 * the month they were done, `## 2026-12`. Pure functions; what is already in the archive is only
 * ever added to. */
struct note_text;
struct task_tidy;
/* An archive with nothing in it: the header that marks it. Failure preserves out. */
[[nodiscard]] enum task_tidy_outcome task_shelf_empty(enum line_ending ending,
                                                      struct note_text *_Nullable *_Nonnull out);
/* The archive with the tasks of tidy added. Each goes to the end of the section of its month
 * (today's without a `@done(…)`), in the source's order and moved to the left edge with its shape
 * kept. A month that has no section gets one before the first older month, or at the end. Only a
 * top-level `## YYYY-MM` is a month's heading; a section runs to the next top-level heading of the
 * first two levels. The archive's newlines are used. UNFIT when the archive's own blocks or the
 * moved ones would read differently there. Failure preserves out. */
[[nodiscard]] enum task_tidy_outcome task_shelf_add(const struct note_text *_Nonnull archive,
                                                    const struct task_tidy *_Nonnull tidy,
                                                    struct diagram_date today,
                                                    struct note_text *_Nullable *_Nonnull out);
#endif
