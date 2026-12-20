/* #1543 / ADR0137 decision 9: one archive note of archive_names. The names (without the extension)
 * are borrowed from the archive_names they come from. Every member is independently valid (C-003's
 * exception, like task_count_entry). */
#ifndef NENEFOLIO_ARCHIVE_NAME_H
#define NENEFOLIO_ARCHIVE_NAME_H
struct archive_name
{
    const char *_Nonnull category;
    const char *_Nonnull note;
};
#endif
