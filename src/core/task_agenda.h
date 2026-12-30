#ifndef NENEFOLIO_TASK_AGENDA_H
#define NENEFOLIO_TASK_AGENDA_H
#include "task_agenda_done.h"
#include "task_agenda_entry.h"
#include "task_agenda_group.h"
#include "task_agenda_mark.h"
#include "task_agenda_note.h"
#include "task_agenda_outcome.h"
#include "task_agenda_source.h"
#include "task_date.h"
#include "task_state.h"
#include <stddef.h>
#include <stdint.h>
/* #1518 / ADR0137 decision 4: the tasks of every task list note, collected and in the agenda's
 * order. A derived value: it is made from the notes' saved bodies and never written to a file, so
 * the notes stay the only source of the tasks (ARC-004). Immutable once made; no clock is read
 * (today is given, ARC-007). */
struct task_agenda;

constexpr size_t task_agenda_group_count = (size_t)TASK_AGENDA_ON_HOLD + 1;

/* The group a task of this state and date is shown in, today being the day number `today`
 * (diagram_calendar_day). False for a done task, which the agenda leaves out; out is unchanged. A
 * due range is today's while today is in it, overdue once its last day has passed, and is placed by
 * its first day before it starts. On hold is on hold whatever its date. */
[[nodiscard]] bool task_agenda_group_of(enum task_state state, struct task_date date, int32_t today,
                                        enum task_agenda_group *_Nonnull out);
/* Whether entry `left` comes before `right` in the agenda. Groups in their order; in a dated group
 * by day (an overdue task by its last day, today's by today, the others by their first day); on one
 * day a task with a time before an all-day one, earlier times first; then the notes' order and the
 * lines' order. The undated and on hold groups go by the notes' and the lines' order only. */
[[nodiscard]] bool task_agenda_before(const struct task_agenda_entry *_Nonnull left,
                                      const struct task_agenda_entry *_Nonnull right,
                                      int32_t today);
/* Collects the tasks of every source whose front matter says `tasks: true` (task_lines_create),
 * leaving the done ones out. A source without a body, and a task list whose tasks cannot be read
 * (task_lines_create's LIMIT or UNREADABLE), is no task list note of the agenda and is counted by
 * task_agenda_unread. sources holds count notes (count may be 0). Failure preserves out. */
[[nodiscard]] enum task_agenda_outcome
task_agenda_create(const struct task_agenda_source *_Nonnull sources, size_t count, int32_t today,
                   struct task_agenda *_Nullable *_Nonnull out);
/* The day the agenda was collected for. */
[[nodiscard]] int32_t task_agenda_today(const struct task_agenda *_Nonnull agenda);
[[nodiscard]] size_t task_agenda_count(const struct task_agenda *_Nonnull agenda);
/* index is below count. */
[[nodiscard]] struct task_agenda_entry task_agenda_at(const struct task_agenda *_Nonnull agenda,
                                                      size_t index);
/* How many entries the group has. group is one of the enumeration's values. */
[[nodiscard]] size_t task_agenda_group_size(const struct task_agenda *_Nonnull agenda,
                                            enum task_agenda_group group);
/* The task list notes, in the sources' order. index is below the count. */
[[nodiscard]] size_t task_agenda_note_count(const struct task_agenda *_Nonnull agenda);
[[nodiscard]] struct task_agenda_note task_agenda_note_at(const struct task_agenda *_Nonnull agenda,
                                                          size_t index);
/* The task list note of these names (compared byte for byte), as task_agenda_note_at counts. False
 * when no task list note has them; out is unchanged. */
[[nodiscard]] bool task_agenda_find(const struct task_agenda *_Nonnull agenda,
                                    const char *_Nonnull category, const char *_Nonnull note,
                                    size_t *_Nonnull out);
/* The entry of the task `mark` names: in the note of its names, a task with its words, the one
 * whose line is nearest to its line (the first of two as near). False when the note has no such
 * task (it was done, changed or removed); out is unchanged. */
[[nodiscard]] bool task_agenda_locate(const struct task_agenda *_Nonnull agenda,
                                      const struct task_agenda_mark *_Nonnull mark,
                                      size_t *_Nonnull out);
/* #1520: the done tasks that have a day (task_agenda_done), in the notes' and the lines' order.
 * index is below the count. */
[[nodiscard]] size_t task_agenda_done_count(const struct task_agenda *_Nonnull agenda);
[[nodiscard]] struct task_agenda_done task_agenda_done_at(const struct task_agenda *_Nonnull agenda,
                                                          size_t index);
/* Every task list's tasks in progress, and on hold. */
[[nodiscard]] size_t task_agenda_open(const struct task_agenda *_Nonnull agenda);
[[nodiscard]] size_t task_agenda_held(const struct task_agenda *_Nonnull agenda);
/* The notes left out because their body, or their tasks, could not be read (#1518 review). */
[[nodiscard]] size_t task_agenda_unread(const struct task_agenda *_Nonnull agenda);
void task_agenda_destroy(struct task_agenda *_Nullable agenda);
#endif
