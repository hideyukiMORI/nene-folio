#ifndef NENEFOLIO_TASK_CALENDAR_ROW_KIND_H
#define NENEFOLIO_TASK_CALENDAR_ROW_KIND_H
/* #1520 / ADR0137 decision 15: what one row of the calendar's list is. */
enum task_calendar_row_kind : unsigned char
{
    TASK_CALENDAR_ROW_DAYS,    /* a heading: one day, or a due range's first and last day */
    TASK_CALENDAR_ROW_UNDATED, /* the heading of the tasks without a date */
    TASK_CALENDAR_ROW_TASK,    /* a task in progress or on hold: task_agenda_at(index) */
    TASK_CALENDAR_ROW_DONE     /* a done task, shown faintly: task_agenda_done_at(index) */
};
#endif
