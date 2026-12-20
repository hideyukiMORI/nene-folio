/* #1530 / ADR0137 decision 8: what reading or making the kept task counts gave (C-005 / ARC-010).
 * Every failure of a file read means "no counts": the file is a copy that can be made again. */
#ifndef NENEFOLIO_TASK_COUNTS_OUTCOME_H
#define NENEFOLIO_TASK_COUNTS_OUTCOME_H
enum task_counts_outcome : unsigned char
{
    TASK_COUNTS_READY,
    TASK_COUNTS_MALFORMED,     /* not JSON, or not the version 1 form: a name empty or too long,
                                  a count of 0 or above a note's task limit, a note twice in
                                  one list */
    TASK_COUNTS_NEWER_VERSION, /* a version above 1 (a later Folio wrote it) */
    TASK_COUNTS_OTHER_DATA,    /* kept for the notes of another folder (#1543) */
    TASK_COUNTS_TOO_LARGE,     /* more bytes than task_counts_file_limit, or more notes than
                                  task_counts_limit (archives: archive_names_limit) */
    TASK_COUNTS_OUT_OF_MEMORY
};
#endif
