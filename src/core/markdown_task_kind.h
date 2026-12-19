#ifndef NENEFOLIO_MARKDOWN_TASK_KIND_H
#define NENEFOLIO_MARKDOWN_TASK_KIND_H
enum markdown_task_kind
{
    MARKDOWN_TASK_KIND_NONE,
    MARKDOWN_TASK_KIND_OPEN,
    MARKDOWN_TASK_KIND_DONE,
    /* #1517 / ADR0137: `[-]`, read only in a note marked as a task list (a Folio rule). */
    MARKDOWN_TASK_KIND_HOLD
};
#endif
