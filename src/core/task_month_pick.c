/* #1617 / ADR0137 decisions 15 and 16: the rules of picking a day or a range in the small month. */
#include "task_month_pick.h"
#include "diagram_calendar.h"

constexpr int32_t days_per_week = 7;

static bool is_day(int32_t day)
{
    return day >= diagram_calendar_first_day && day <= diagram_calendar_last_day;
}

enum task_month_outcome task_month_pick_begin(int32_t day, int week_start, bool ranging,
                                              struct task_month_pick *_Nonnull out)
{
    if (!is_day(day))
        return TASK_MONTH_NO_SUCH_MONTH;
    struct diagram_date date = diagram_calendar_date(day);
    struct task_month_pick pick = {.day = day, .ranging = ranging};
    enum task_month_outcome outcome = task_month_of(date.year, date.month, week_start, &pick.month);
    if (outcome == TASK_MONTH_READY)
        *out = pick;
    return outcome;
}

bool task_month_pick_to(struct task_month_pick *_Nonnull pick, int32_t day)
{
    if (!is_day(day))
        return false;
    struct task_month month = pick->month;
    struct diagram_date date = diagram_calendar_date(day);
    if ((day < month.first_day || day > month.last_day) &&
        task_month_of(date.year, date.month, month.week_start, &month) != TASK_MONTH_READY)
        return false;
    pick->day = day;
    pick->month = month;
    return true;
}

/* The same day of the month in a neighbouring month, or that month's last day. */
static int32_t day_in(const struct task_month *_Nonnull month, int32_t offset)
{
    int32_t day = month->first_day + offset;
    return day > month->last_day ? month->last_day : day;
}

static int32_t stepped(const struct task_month_pick *_Nonnull pick, enum task_month_step step)
{
    struct task_month other = pick->month;
    int32_t offset = pick->day - pick->month.first_day;
    switch (step)
    {
    case TASK_MONTH_STEP_PREVIOUS_DAY:
        return pick->day - 1;
    case TASK_MONTH_STEP_NEXT_DAY:
        return pick->day + 1;
    case TASK_MONTH_STEP_PREVIOUS_WEEK:
        return pick->day - days_per_week;
    case TASK_MONTH_STEP_NEXT_WEEK:
        return pick->day + days_per_week;
    case TASK_MONTH_STEP_PREVIOUS_MONTH:
        return task_month_previous(&pick->month, &other) == TASK_MONTH_READY
                   ? day_in(&other, offset)
                   : pick->day;
    case TASK_MONTH_STEP_NEXT_MONTH:
        return task_month_next(&pick->month, &other) == TASK_MONTH_READY ? day_in(&other, offset)
                                                                         : pick->day;
    }
    return pick->day;
}

bool task_month_pick_move(struct task_month_pick *_Nonnull pick, enum task_month_step step)
{
    int32_t wanted = stepped(pick, step);
    return wanted != pick->day && task_month_pick_to(pick, wanted);
}

void task_month_pick_mark(struct task_month_pick *_Nonnull pick)
{
    bool start = !pick->anchored;
    pick->ranging = start;
    pick->anchored = start;
    pick->anchor = start ? pick->day : 0;
}

enum task_month_answer task_month_pick_accept(struct task_month_pick *_Nonnull pick,
                                              int32_t *_Nonnull first, int32_t *_Nonnull last)
{
    if (pick->ranging && !pick->anchored)
    {
        pick->anchored = true;
        pick->anchor = pick->day;
        return TASK_MONTH_ANSWER_STARTED;
    }
    int32_t other = pick->anchored ? pick->anchor : pick->day;
    *first = other < pick->day ? other : pick->day;
    *last = other < pick->day ? pick->day : other;
    return TASK_MONTH_ANSWER_CHOSEN;
}

struct task_month_cell task_month_pick_cell(const struct task_month_pick *_Nonnull pick, int cell,
                                            int32_t today)
{
    struct task_month_cell shown = {.number = 0};
    if (cell < 0 || cell >= task_month_cells)
        return shown;
    int32_t day = pick->month.first_cell + cell;
    if (!is_day(day))
        return shown;
    int32_t low = pick->anchor < pick->day ? pick->anchor : pick->day;
    int32_t high = pick->anchor < pick->day ? pick->day : pick->anchor;
    shown.day = day;
    shown.number = diagram_calendar_date(day).day;
    shown.outside = day < pick->month.first_day || day > pick->month.last_day;
    shown.today = day == today;
    shown.selected = day == pick->day;
    shown.ranged = pick->anchored && day >= low && day <= high;
    shown.anchor = pick->anchored && day == pick->anchor;
    return shown;
}
