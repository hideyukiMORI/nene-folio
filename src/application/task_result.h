#ifndef NENEFOLIO_TASK_RESULT_H
#define NENEFOLIO_TASK_RESULT_H
#include "task_state.h"
struct replace_edit;
/* #1517: what a task change made. edit is the one native replacement to apply, owned by the caller
 * (replace_edit_destroy); it is omitted when the line already had the state. state is the line's
 * state afterwards. A complete type like task_request. */
struct task_result
{
    struct replace_edit *_Nullable edit;
    enum task_state state;
};
#endif
