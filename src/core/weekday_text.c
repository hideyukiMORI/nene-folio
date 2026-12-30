#include "weekday_text.h"

static const enum ui_text weekdays[7] = {UI_TEXT_WEEKDAY_MONDAY,    UI_TEXT_WEEKDAY_TUESDAY,
                                         UI_TEXT_WEEKDAY_WEDNESDAY, UI_TEXT_WEEKDAY_THURSDAY,
                                         UI_TEXT_WEEKDAY_FRIDAY,    UI_TEXT_WEEKDAY_SATURDAY,
                                         UI_TEXT_WEEKDAY_SUNDAY};

enum ui_text weekday_text_id(int weekday)
{
    return weekdays[(weekday % 7 + 7) % 7];
}
