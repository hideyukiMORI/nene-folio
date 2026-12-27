/* 開いているノートがタスクの一覧かどうかと、その件数（#1554・ADR0137 の決定 10）。表示値。 */
#ifndef NENEFOLIO_NOTE_TASKS_VIEW_H
#define NENEFOLIO_NOTE_TASKS_VIEW_H

#include "task_tally.h"

struct note_tasks_view
{
    bool listed;  /* 最後に読んだ本文の front matter が `tasks: true` */
    bool counted; /* 件数を数えられた。偽なら tally は 0（行が多すぎる・読めない・確保の失敗） */
    struct task_tally tally;
};

#endif
