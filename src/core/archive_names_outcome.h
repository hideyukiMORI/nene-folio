/* #1543 / ADR0137 decision 9: what adding a name to the archive names gave (C-005 / ARC-010). */
#ifndef NENEFOLIO_ARCHIVE_NAMES_OUTCOME_H
#define NENEFOLIO_ARCHIVE_NAMES_OUTCOME_H
enum archive_names_outcome : unsigned char
{
    ARCHIVE_NAMES_READY,
    ARCHIVE_NAMES_KEPT,         /* the note is there already; nothing changed */
    ARCHIVE_NAMES_INVALID_NAME, /* a name empty or longer than archive_names_name_limit */
    ARCHIVE_NAMES_FULL,         /* archive_names_limit notes are there already */
    ARCHIVE_NAMES_OUT_OF_MEMORY
};
#endif
