#ifndef NENEFOLIO_TASK_ASSIST_REQUEST_H
#define NENEFOLIO_TASK_ASSIST_REQUEST_H
#include <stddef.h>
#include <stdint.h>
/* #1609 / ADR0137 decision 16: what the candidates are decided from. No clock is read: today is
 * given (ARC-007). */
struct task_assist_request
{
    const char *_Nonnull line; /* one line of the note in UTF-8, without its newline */
    size_t length;             /* the line's bytes; it need not be terminated */
    size_t caret;              /* a byte offset into the line, 0..length */
    int32_t today;             /* a day number of diagram_calendar_day */
};
#endif
