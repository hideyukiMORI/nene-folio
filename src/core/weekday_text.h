#ifndef NENEFOLIO_WEEKDAY_TEXT_H
#define NENEFOLIO_WEEKDAY_TEXT_H
#include "ui_text.h"
/* The word of a weekday of diagram_calendar_weekday (0 Monday .. 6 Sunday) in ui_text: the one
 * table the agenda's dates (#1518) and the candidates at the caret (#1611) both read. A number
 * outside 0..6 is taken modulo 7. */
[[nodiscard]] enum ui_text weekday_text_id(int weekday);
#endif
