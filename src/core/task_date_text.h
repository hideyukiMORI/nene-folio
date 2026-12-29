#ifndef NENEFOLIO_TASK_DATE_TEXT_H
#define NENEFOLIO_TASK_DATE_TEXT_H
#include "task_date_text_outcome.h"
#include <stddef.h>
#include <stdint.h>
/* #1609 / ADR0137 decision 16: the `@…` word that the candidates and the small month put into a
 * task line. Only the shapes of decision 2 are written, so task_line reads back exactly the day or
 * the range that was picked. Days are the day numbers of diagram_calendar_day; the year has four
 * digits, the month and the day two. */
constexpr size_t task_date_text_day_capacity = 12; /* @YYYY-MM-DD and its terminator */
constexpr size_t task_date_text_range_capacity =
    24; /* @YYYY-MM-DD..YYYY-MM-DD and its terminator */
/* Writes `@YYYY-MM-DD`, terminated. On any result but WRITTEN out is unchanged. */
[[nodiscard]] enum task_date_text_outcome task_date_text_day(int32_t day, char *_Nonnull out,
                                                             size_t capacity);
/* Writes `@YYYY-MM-DD..YYYY-MM-DD`, terminated; a range of one day writes the single day. On any
 * result but WRITTEN out is unchanged. */
[[nodiscard]] enum task_date_text_outcome task_date_text_range(int32_t first, int32_t last,
                                                               char *_Nonnull out, size_t capacity);
#endif
