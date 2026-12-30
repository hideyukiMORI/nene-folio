/* #1517 / ADR0137 decision 3: the real-window tests never read the clock (ARC-007). Their clock
 * port says it is 2026-12-19, so a task made done writes `@done(2026-12-19)` on every machine, and
 * that the week starts on Sunday (#1617), so the small month has the same grid on every machine. */
#ifndef NENEFOLIO_TEST_CLOCK_H
#define NENEFOLIO_TEST_CLOCK_H
#include "clock_port.h"
[[nodiscard]] struct clock_port test_clock_port(void);
#endif
