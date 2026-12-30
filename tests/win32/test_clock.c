#include "test_clock.h"

struct clock_adapter
{
    struct diagram_date today;
};

static struct clock_adapter fixed_clock = {.today = {2026, 12, 19}};

static struct diagram_date fixed_today(struct clock_adapter *_Nonnull adapter)
{
    return adapter->today;
}

/* #1617: the week starts on Sunday on every machine. */
static int fixed_week_start(struct clock_adapter *_Nonnull adapter)
{
    (void)adapter;
    return 6;
}

struct clock_port test_clock_port(void)
{
    return (struct clock_port){
        .adapter = &fixed_clock, .today = fixed_today, .week_start = fixed_week_start};
}
