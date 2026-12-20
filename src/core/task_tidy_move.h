#ifndef NENEFOLIO_TASK_TIDY_MOVE_H
#define NENEFOLIO_TASK_TIDY_MOVE_H
#include "task_tidy_outcome.h"
#include "task_tidy_request.h"
/* #1544 / ADR0137 decision 6: one putting away of done tasks: both notes' names and their bodies
 * before and after, all made before anything is written. Kept afterwards, it is what undoing
 * writes back. Immutable once made. */
struct task_tidy_move;
/* Failure preserves out. */
[[nodiscard]] enum task_tidy_outcome
task_tidy_move_create(const struct task_tidy_request *_Nonnull request,
                      struct task_tidy_move *_Nullable *_Nonnull out);
[[nodiscard]] const char *_Nonnull task_tidy_move_category(
    const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const char *_Nonnull task_tidy_move_note(const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const char *_Nonnull task_tidy_move_archive(
    const struct task_tidy_move *_Nonnull move);
/* Whether the archive is to be made. Its body before is then only the header that marks it. */
[[nodiscard]] bool task_tidy_move_makes(const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const struct note_text *_Nonnull task_tidy_move_note_before(
    const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const struct note_text *_Nonnull task_tidy_move_note_after(
    const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const struct note_text *_Nonnull task_tidy_move_archive_before(
    const struct task_tidy_move *_Nonnull move);
[[nodiscard]] const struct note_text *_Nonnull task_tidy_move_archive_after(
    const struct task_tidy_move *_Nonnull move);
void task_tidy_move_destroy(struct task_tidy_move *_Nullable move);
#endif
