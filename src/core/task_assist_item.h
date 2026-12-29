#ifndef NENEFOLIO_TASK_ASSIST_ITEM_H
#define NENEFOLIO_TASK_ASSIST_ITEM_H
#include "task_assist_choice.h"
#include <stddef.h>
#include <stdint.h>
/* The longest text is `@YYYY-MM-DDT` and its terminator. */
constexpr size_t task_assist_text_capacity = 16;
/* #1609 / ADR0137 decision 16: one candidate of an offer. A plain value: every member is valid on
 * its own (C-003's exception). */
struct task_assist_item
{
    enum task_assist_choice choice;
    int32_t day; /* a day number of diagram_calendar_day; 0 for a state. PICK and RANGE: today */
    /* What replaces the offer's range, terminated; empty for PICK and RANGE. */
    char text[task_assist_text_capacity];
};
#endif
