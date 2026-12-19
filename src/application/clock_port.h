/* 今日のローカルの日付を返すポート（#1517 / ADR0137 の決定 3）。時計を読むのは adapters/win32 の
 * clock_adapter だけで（ARC-007）、application はここから日付を受けて core へ渡す。core は時計を
 * 読まない。試験は決まった日付を返す偽物を結ぶ。日付は実在する暦の日（diagram_calendar で読める）。
 */
#ifndef NENEFOLIO_CLOCK_PORT_H
#define NENEFOLIO_CLOCK_PORT_H
#include "diagram_date.h"
struct clock_adapter;
struct clock_port
{
    struct clock_adapter *_Nonnull adapter;
    struct diagram_date (*_Nonnull today)(struct clock_adapter *_Nonnull adapter);
};
#endif
