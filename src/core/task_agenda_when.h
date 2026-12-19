#ifndef NENEFOLIO_TASK_AGENDA_WHEN_H
#define NENEFOLIO_TASK_AGENDA_WHEN_H
#include "folio_language.h"
#include "task_agenda_group.h"
#include "task_date.h"
#include "ui_text_format_outcome.h"
#include <stddef.h>
#include <stdint.h>
/* #1518: how the agenda writes a task's date: 12/18（金）, 14:00–15:00, 終日,
 * 12/28（月）–12/30（水）. Today's group leaves the day out (its heading says it); a day of another
 * year has its year. Weekdays and the words come from ui_text in the three languages. No clock is
 * read: today is given (ARC-007). A complete type: every member is independently valid (C-003's
 * exception). */
struct task_agenda_when
{
    struct task_date date;
    enum task_agenda_group group;
    int32_t today; /* a day number of diagram_calendar_day */
    enum folio_language language;
};
/* Writes the date of the request, terminated. A date of kind NONE writes an empty string. On
 * TOO_LONG out holds an empty string. */
[[nodiscard]] enum ui_text_format_outcome
task_agenda_when_format(const struct task_agenda_when *_Nonnull when, char *_Nonnull out,
                        size_t capacity);
#endif
