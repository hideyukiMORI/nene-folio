/* 今日のローカルの日付と、週の始まりの曜日を返すポート（#1517 / ADR0137 の決定 3、週の始まりは
 * #1617 / 決定 15・16）。時計を読むのは adapters/win32 の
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
    /* 週の最初の曜日。月曜 = 0 〜 日曜 = 6（diagram_calendar_weekday と同じ番号）。Windows の
     * 設定を読むのは adapters/win32 だけ（ARC-007）。試験は決まった曜日を返す偽物を結ぶ。 */
    int (*_Nonnull week_start)(struct clock_adapter *_Nonnull adapter);
};
#endif
