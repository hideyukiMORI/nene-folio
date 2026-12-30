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

/* 週の最初の曜日（#1617）。Windows の地域の設定の値は月曜 = 0 〜 日曜 = 6 で、ポートの番号と
 * 同じ。読めなければ日曜（日本語と英語（米国）の既定）。 */
static int local_week_start(struct clock_adapter *_Nonnull adapter)
{
    (void)adapter;
    DWORD first = 0;
    int read =
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                        (LPWSTR)&first, (int)(sizeof first / sizeof(WCHAR)));
    return read > 0 && first <= 6 ? (int)first : 6;
}

struct clock_port clock_adapter_port(void)
{
    return (struct clock_port){
        .adapter = &local_clock, .today = local_today, .week_start = local_week_start};
}
