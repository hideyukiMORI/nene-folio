#ifndef NENEFOLIO_TASK_CALENDAR_H
#define NENEFOLIO_TASK_CALENDAR_H
#include "task_agenda.h"
#include "task_calendar_marks.h"
#include "task_calendar_outcome.h"
#include "task_calendar_row.h"
#include "task_calendar_summary.h"
#include <stddef.h>
#include <stdint.h>
/* #1520 / ADR0137 decision 15: the calendar's view of a collected agenda. Pure: it reads the agenda
 * (which holds today) and the day asked for, no clock and no file (ARC-007). Days are the day
 * numbers of diagram_calendar_day.
 *
 * The list beside the month: every dated task whose last day is `day` or later, under a heading
 * for its day (or its due range's days), then the tasks without a date under their own heading. A
 * task dated before `day` is not listed (the reader picks an earlier day). Done tasks with a day
 * are listed too (hide's choice: shown faintly), after the others of their heading. Order: by the
 * first day, then the last day (so a day's tasks come before a range starting on it); under one
 * heading a task with a time before an all-day one, earlier times first, done ones last, then the
 * notes' and the lines' order. The undated tasks keep the agenda's order. Immutable once made; it
 * is only meaningful with the agenda it was made from, which must outlive it. */
struct task_calendar;

/* Failure preserves out. */
[[nodiscard]] enum task_calendar_outcome
task_calendar_create(const struct task_agenda *_Nonnull agenda, int32_t day,
                     struct task_calendar *_Nullable *_Nonnull out);
/* The day the list was made for. */
[[nodiscard]] int32_t task_calendar_day(const struct task_calendar *_Nonnull calendar);
[[nodiscard]] size_t task_calendar_count(const struct task_calendar *_Nonnull calendar);
/* index is below the count. */
[[nodiscard]] struct task_calendar_row
task_calendar_at(const struct task_calendar *_Nonnull calendar, size_t index);
void task_calendar_destroy(struct task_calendar *_Nullable calendar);

/* What the small month shows under `day`. A task with one day (with or without a time) is a dot on
 * that day: red when it is in progress and before the agenda's today, hollow on hold, faint when
 * done (a done due range: on its last day). A due range of a task that is not done is the band
 * over its days; when it is overdue it is also a red dot on its last day. Undated tasks are on no
 * day. */
[[nodiscard]] struct task_calendar_marks
task_calendar_marks_of(const struct task_agenda *_Nonnull agenda, int32_t day);
/* The counts of the days first..last (a month) and of the undated tasks. */
[[nodiscard]] struct task_calendar_summary
task_calendar_summary_of(const struct task_agenda *_Nonnull agenda, int32_t first, int32_t last);
#endif
