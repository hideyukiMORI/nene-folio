/* #1609 / ADR0137 decision 16: a picked day as the word of decision 2. The digits are written here
 * rather than by a formatted print: every width is fixed and no locale is involved (C-014). */
#include "task_date_text.h"
#include "diagram_calendar.h"

constexpr size_t date_width = 10; /* YYYY-MM-DD */

static bool a_day(int32_t day)
{
    return day >= diagram_calendar_first_day && day <= diagram_calendar_last_day;
}

/* `count` digits of a value that has no more than that many, zero-padded. */
static void digits(int value, size_t count, char *_Nonnull out)
{
    for (size_t index = count; index > 0; --index)
    {
        out[index - 1] = (char)('0' + value % 10);
        value /= 10;
    }
}

/* YYYY-MM-DD of an existing day, not terminated. */
static void date_text(int32_t day, char *_Nonnull out)
{
    struct diagram_date date = diagram_calendar_date(day);
    digits(date.year, 4, out);
    out[4] = '-';
    digits(date.month, 2, out + 5);
    out[7] = '-';
    digits(date.day, 2, out + 8);
}

enum task_date_text_outcome task_date_text_day(int32_t day, char *_Nonnull out, size_t capacity)
{
    if (!a_day(day))
        return TASK_DATE_TEXT_NOT_A_DAY;
    if (capacity < task_date_text_day_capacity)
        return TASK_DATE_TEXT_TOO_LONG;
    out[0] = '@';
    date_text(day, out + 1);
    out[1 + date_width] = '\0';
    return TASK_DATE_TEXT_WRITTEN;
}

enum task_date_text_outcome task_date_text_range(int32_t first, int32_t last, char *_Nonnull out,
                                                 size_t capacity)
{
    if (!a_day(first) || !a_day(last))
        return TASK_DATE_TEXT_NOT_A_DAY;
    if (last < first)
        return TASK_DATE_TEXT_BAD_RANGE;
    if (first == last)
        return task_date_text_day(first, out, capacity);
    if (capacity < task_date_text_range_capacity)
        return TASK_DATE_TEXT_TOO_LONG;
    out[0] = '@';
    date_text(first, out + 1);
    out[1 + date_width] = '.';
    out[2 + date_width] = '.';
    date_text(last, out + 3 + date_width);
    out[3 + 2 * date_width] = '\0';
    return TASK_DATE_TEXT_WRITTEN;
}
