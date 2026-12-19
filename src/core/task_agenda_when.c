/* #1518: the agenda's dates in words. Every word and the order of the parts come from ui_text; only
 * the 24-hour time (two digits for the minutes) is written here. */
#include "task_agenda_when.h"
#include "bounded_text.h"
#include "diagram_calendar.h"
#include "ui_text.h"
#include "ui_text_request.h"

/* A day and a time fit in this; a whole range of two of each does too. */
constexpr size_t part_capacity = 96;

static const enum ui_text weekdays[7] = {UI_TEXT_WEEKDAY_MONDAY,    UI_TEXT_WEEKDAY_TUESDAY,
                                         UI_TEXT_WEEKDAY_WEDNESDAY, UI_TEXT_WEEKDAY_THURSDAY,
                                         UI_TEXT_WEEKDAY_FRIDAY,    UI_TEXT_WEEKDAY_SATURDAY,
                                         UI_TEXT_WEEKDAY_SUNDAY};

/* 12/18（金）, or 2027/1/5（火） when the day is not in today's year. */
static enum ui_text_format_outcome day_text(const struct task_agenda_when *_Nonnull when,
                                            int32_t day, char *_Nonnull out, size_t capacity)
{
    struct diagram_date date = diagram_calendar_date(day);
    bool this_year = diagram_calendar_date(when->today).year == date.year;
    struct ui_text_request request = {
        .id = this_year ? UI_TEXT_AGENDA_DAY : UI_TEXT_AGENDA_DAY_YEAR,
        .language = when->language,
        .k = (size_t)date.month,
        .n = (size_t)date.day,
        .offset = (size_t)date.year,
        .name = ui_text_line(weekdays[diagram_calendar_weekday(day)], when->language)};
    return ui_text_format(&request, out, capacity);
}

/* 14:00: the hour and the minutes, each in two digits. */
static void time_text(int minute, char out[_Nonnull static 6])
{
    int hours = minute / 60;
    int minutes = minute % 60;
    out[0] = (char)('0' + hours / 10);
    out[1] = (char)('0' + hours % 10);
    out[2] = ':';
    out[3] = (char)('0' + minutes / 10);
    out[4] = (char)('0' + minutes % 10);
    out[5] = '\0';
}

/* Two parts joined by one of the words (a range, or a day and its time). */
static struct ui_text_request joined(const struct task_agenda_when *_Nonnull when, enum ui_text id,
                                     const char *_Nonnull from, const char *_Nonnull to)
{
    return (struct ui_text_request){.id = id, .language = when->language, .from = from, .to = to};
}

/* The time of a timed task: 14:00 or 14:00–15:00. */
static enum ui_text_format_outcome clock_text(const struct task_agenda_when *_Nonnull when,
                                              char *_Nonnull out, size_t capacity)
{
    char first[6];
    char last[6];
    time_text(when->date.first_minute, first);
    time_text(when->date.last_minute, last);
    if (when->date.kind != TASK_DATE_TIME_RANGE)
    {
        if (bounded_text_copy(out, capacity, first) == sizeof first - 1)
            return UI_TEXT_FORMAT_READY;
        out[0] = '\0';
        return UI_TEXT_FORMAT_TOO_LONG;
    }
    struct ui_text_request request = joined(when, UI_TEXT_AGENDA_RANGE, first, last);
    return ui_text_format(&request, out, capacity);
}

static enum ui_text_format_outcome range_text(const struct task_agenda_when *_Nonnull when,
                                              char *_Nonnull out, size_t capacity)
{
    char first[part_capacity];
    char last[part_capacity];
    if (day_text(when, when->date.first_day, first, sizeof first) != UI_TEXT_FORMAT_READY ||
        day_text(when, when->date.last_day, last, sizeof last) != UI_TEXT_FORMAT_READY)
    {
        out[0] = '\0';
        return UI_TEXT_FORMAT_TOO_LONG;
    }
    struct ui_text_request request = joined(when, UI_TEXT_AGENDA_RANGE, first, last);
    return ui_text_format(&request, out, capacity);
}

/* A day with its time: 12/23（水） 14:00. */
static enum ui_text_format_outcome timed_text(const struct task_agenda_when *_Nonnull when,
                                              char *_Nonnull out, size_t capacity)
{
    char day[part_capacity];
    char hours[part_capacity];
    if (day_text(when, when->date.first_day, day, sizeof day) != UI_TEXT_FORMAT_READY ||
        clock_text(when, hours, sizeof hours) != UI_TEXT_FORMAT_READY)
    {
        out[0] = '\0';
        return UI_TEXT_FORMAT_TOO_LONG;
    }
    struct ui_text_request request = joined(when, UI_TEXT_AGENDA_DAY_TIME, day, hours);
    return ui_text_format(&request, out, capacity);
}

/* Today's group says the day in its heading: a task of today shows its time or 終日 only. */
static enum ui_text_format_outcome today_text(const struct task_agenda_when *_Nonnull when,
                                              char *_Nonnull out, size_t capacity)
{
    switch (when->date.kind)
    {
    case TASK_DATE_TIME:
    case TASK_DATE_TIME_RANGE:
        return clock_text(when, out, capacity);
    case TASK_DATE_DAY_RANGE:
        return range_text(when, out, capacity);
    case TASK_DATE_NONE:
    case TASK_DATE_DAY:
        break;
    }
    struct ui_text_request request = {.id = UI_TEXT_AGENDA_ALL_DAY, .language = when->language};
    return ui_text_format(&request, out, capacity);
}

enum ui_text_format_outcome task_agenda_when_format(const struct task_agenda_when *_Nonnull when,
                                                    char *_Nonnull out, size_t capacity)
{
    if (capacity == 0)
        return UI_TEXT_FORMAT_TOO_LONG;
    out[0] = '\0';
    if (when->date.kind == TASK_DATE_NONE)
        return UI_TEXT_FORMAT_READY;
    if (when->group == TASK_AGENDA_TODAY)
        return today_text(when, out, capacity);
    switch (when->date.kind)
    {
    case TASK_DATE_NONE:
    case TASK_DATE_DAY:
        break;
    case TASK_DATE_TIME:
    case TASK_DATE_TIME_RANGE:
        return timed_text(when, out, capacity);
    case TASK_DATE_DAY_RANGE:
        return range_text(when, out, capacity);
    }
    return day_text(when, when->date.first_day, out, capacity);
}
