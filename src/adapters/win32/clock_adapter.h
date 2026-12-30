/* 時計のポートの Win32 実装（#1517 / ADR0137 の決定 3）。アプリが時計を読む唯一の区画で、
 * 今日の日付を OS のローカル時刻（GetLocalTime）から、週の始まりを地域の設定（GetLocaleInfoEx）
 * から返す。状態を持たないので作る・壊すは無い。 */
#ifndef NENEFOLIO_CLOCK_ADAPTER_H
#define NENEFOLIO_CLOCK_ADAPTER_H

#include "clock_port.h"

/* プロセスが生きている間ずっと有効なポート。どのスレッドから呼んでもよい。 */
[[nodiscard]] struct clock_port clock_adapter_port(void);

#endif
