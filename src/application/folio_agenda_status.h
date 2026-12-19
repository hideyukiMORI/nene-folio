#ifndef NENEFOLIO_FOLIO_AGENDA_STATUS_H
#define NENEFOLIO_FOLIO_AGENDA_STATUS_H
/* #1518 / ADR0137 decision 4 (amended): where the agenda is. It is collected from the search's
 * copy of the bodies (ADR 0024 / 0068), when the agenda is first opened or when a search has read
 * every note, and is never collected at startup. */
enum folio_agenda_status : unsigned char
{
    FOLIO_AGENDA_UNREQUESTED, /* neither opened nor read for a search: no counts anywhere */
    FOLIO_AGENDA_COLLECTING,  /* wanted, and the notes are still being read between inputs */
    FOLIO_AGENDA_READY,       /* collected; it may be refreshing, showing the last collection */
    FOLIO_AGENDA_FAILED       /* could not be read or collected; opening it again retries */
};
#endif
