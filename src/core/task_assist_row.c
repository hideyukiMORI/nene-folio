/* #1611 / ADR0137 decision 16: the words of the candidates. Every word comes from ui_text; the
 * code is cut from the item's own text, so the list shows what goes in and nothing else. */
#include "task_assist_row.h"
#include "bounded_text.h"
#include "diagram_calendar.h"
#include "ui_text.h"
#include "ui_text_request.h"
#include "weekday_text.h"
#include <string.h>

static enum ui_text label_id(enum task_assist_choice choice)
{
    switch (choice)
    {
    case TASK_ASSIST_CHOICE_IN_PROGRESS:
        return UI_TEXT_ASSIST_IN_PROGRESS;
    case TASK_ASSIST_CHOICE_ON_HOLD:
        return UI_TEXT_ASSIST_ON_HOLD;
    case TASK_ASSIST_CHOICE_DONE:
        return UI_TEXT_ASSIST_DONE;
    case TASK_ASSIST_CHOICE_TODAY:
        return UI_TEXT_ASSIST_TODAY;
    case TASK_ASSIST_CHOICE_TOMORROW:
        return UI_TEXT_ASSIST_TOMORROW;
    case TASK_ASSIST_CHOICE_WEEKEND:
        return UI_TEXT_ASSIST_WEEKEND;
    case TASK_ASSIST_CHOICE_NEXT_MONDAY:
        return UI_TEXT_ASSIST_NEXT_MONDAY;
    case TASK_ASSIST_CHOICE_PICK:
        return UI_TEXT_ASSIST_PICK;
    case TASK_ASSIST_CHOICE_TIME:
        return UI_TEXT_ASSIST_TIME;
    case TASK_ASSIST_CHOICE_RANGE:
        return UI_TEXT_ASSIST_RANGE;
    }
    return UI_TEXT_EMPTY;
}

/* A state's text without the blank after the box. A day's text without its `@`; TIME's is the
 * `T` at its end alone. */
static void code_of(const struct task_assist_item *_Nonnull item, char *_Nonnull out,
                    size_t capacity)
{
    size_t length = strlen(item->text);
    out[0] = '\0';
    if (length == 0)
        return;
    if (item->choice == TASK_ASSIST_CHOICE_TIME)
        bounded_text_copy(out, capacity, item->text + length - 1);
    else if (item->text[0] == '@')
        bounded_text_copy(out, capacity, item->text + 1);
    else
    {
        bounded_text_copy(out, capacity, item->text);
        out[strlen(out) - 1] = '\0';
    }
}

enum ui_text_format_outcome task_assist_row_format(const struct task_assist_item *_Nonnull item,
                                                   enum folio_language language,
                                                   struct task_assist_row *_Nonnull out)
{
    struct task_assist_row row = {.choice = item->choice};
    struct ui_text_request request = {
        .id = label_id(item->choice),
        .language = language,
        .name = ui_text_line(weekday_text_id(diagram_calendar_weekday(item->day)), language)};
    enum ui_text_format_outcome outcome = ui_text_format(&request, row.label, sizeof row.label);
    if (outcome != UI_TEXT_FORMAT_READY)
        return outcome;
    code_of(item, row.code, sizeof row.code);
    *out = row;
    return UI_TEXT_FORMAT_READY;
}
