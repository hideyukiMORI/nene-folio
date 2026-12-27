#ifndef NENEFOLIO_TASK_TIDY_REQUEST_H
#define NENEFOLIO_TASK_TIDY_REQUEST_H
#include "diagram_date.h"
struct note_text;
struct task_tidy;
/* #1544: what task_tidy_move_create needs: the tasks, the names of the two notes of one category,
 * and the archive's body as it is now (absent: the archive is to be made). Borrowed for the call;
 * every member is independently valid. */
struct task_tidy_request
{
    const struct task_tidy *_Nonnull tidy;
    const char *_Nonnull category;
    const char *_Nonnull note;
    const char *_Nonnull archive;
    const struct note_text *_Nullable shelf;
    struct diagram_date today;
};
#endif
