#include "month_text.h"

static const enum ui_text months[12] = {
    UI_TEXT_MONTH_JANUARY, UI_TEXT_MONTH_FEBRUARY, UI_TEXT_MONTH_MARCH,
    UI_TEXT_MONTH_APRIL,   UI_TEXT_MONTH_MAY,      UI_TEXT_MONTH_JUNE,
    UI_TEXT_MONTH_JULY,    UI_TEXT_MONTH_AUGUST,   UI_TEXT_MONTH_SEPTEMBER,
    UI_TEXT_MONTH_OCTOBER, UI_TEXT_MONTH_NOVEMBER, UI_TEXT_MONTH_DECEMBER};

enum ui_text month_text_id(int month)
{
    return months[((month - 1) % 12 + 12) % 12];
}
