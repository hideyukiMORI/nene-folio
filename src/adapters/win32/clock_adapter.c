#include "clock_adapter.h"
#include <windows.h>

struct clock_adapter
{
    bool local; /* 今日をローカル時刻で数える。いまはこれだけ（決まった値の印） */
};

static struct clock_adapter local_clock = {.local = true};

static struct diagram_date local_today(struct clock_adapter *_Nonnull adapter)
{
    (void)adapter;
    SYSTEMTIME now;
    GetLocalTime(&now);
    return (struct diagram_date){.year = now.wYear, .month = now.wMonth, .day = now.wDay};
}

struct clock_port clock_adapter_port(void)
{
    return (struct clock_port){.adapter = &local_clock, .today = local_today};
}
