#include "task_notice.h"

enum ui_text task_notice_changed(enum task_state state)
{
    switch (state)
    {
    case TASK_STATE_IN_PROGRESS:
        return UI_TEXT_TASK_NOW_IN_PROGRESS;
    case TASK_STATE_ON_HOLD:
        return UI_TEXT_TASK_NOW_ON_HOLD;
    case TASK_STATE_DONE:
        return UI_TEXT_TASK_NOW_DONE;
    }
    return UI_TEXT_EMPTY;
}

enum ui_text task_notice_list(enum note_tasks_mark before)
{
    switch (before)
    {
    case NOTE_TASKS_MARK_OFF:
        return UI_TEXT_TASK_LIST_ON;
    case NOTE_TASKS_MARK_ON:
        return UI_TEXT_TASK_LIST_OFF;
    case NOTE_TASKS_MARK_UNREADABLE:
        break;
    }
    return UI_TEXT_EMPTY;
}
