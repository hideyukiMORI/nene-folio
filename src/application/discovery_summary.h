#ifndef NENEFOLIO_DISCOVERY_SUMMARY_H
#define NENEFOLIO_DISCOVERY_SUMMARY_H
#include "discovery_mode.h"
#include "discovery_phase.h"
#include "discovery_preview.h"
#include "folio_state_outcome.h"
#include <stddef.h>
#include <stdint.h>
struct discovery_summary
{
    enum discovery_phase phase;
    enum discovery_mode mode;
    enum discovery_preview preview;
    enum folio_state_outcome notice;
    size_t total; /* Matching notes that are no archives. */
    size_t shown; /* Of total, how many are listed. */
    /* #1545 / ADR0137 decision 12: every row of the list: shown, then one row that says the
     * archives match too when archived is not zero, then the archives listed while that row is
     * open. selected counts in these rows. */
    size_t rows;
    size_t archived; /* Matching archives; a term is needed for any. */
    /* Of archived, how many are listed while the row is open (the list is cut as shown is). */
    size_t archives_shown;
    bool archives_listed;
    size_t selected;
    size_t unreadable;
    size_t unsupported;
    size_t source_total;
    size_t source_checked;
    uint64_t revision;
    uint64_t results_revision; /* Candidate identities, independent of selected preview. */
};
#endif
