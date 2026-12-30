#ifndef NENEFOLIO_MONTH_TEXT_H
#define NENEFOLIO_MONTH_TEXT_H
#include "ui_text.h"
/* #1617 / ADR0137 decisions 15 and 16: the name of a month (1 January .. 12 December) in ui_text,
 * for the small month's title. A number outside 1..12 is taken modulo 12. */
[[nodiscard]] enum ui_text month_text_id(int month);
#endif
