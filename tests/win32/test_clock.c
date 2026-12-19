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

struct clock_port test_clock_port(void)
{
    return (struct clock_port){.adapter = &fixed_clock, .today = fixed_today};
}
