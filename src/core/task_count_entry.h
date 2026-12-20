/* #1530 / ADR0137 decision 8: one task list note of the kept counts and its tasks in progress. The
 * names (without the extension) are borrowed from the task_counts they come from. Every member is
 * independently valid (C-003's exception, like bookmark_entry). */
#ifndef NENEFOLIO_TASK_COUNT_ENTRY_H
#define NENEFOLIO_TASK_COUNT_ENTRY_H
#include <stddef.h>
struct task_count_entry
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    size_t open;
};
#endif
