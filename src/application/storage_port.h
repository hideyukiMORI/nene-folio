#ifndef NENEFOLIO_STORAGE_PORT_H
#define NENEFOLIO_STORAGE_PORT_H
#include "storage_check.h"
#include "storage_distribution.h"
#include "storage_outcome.h"
struct storage_adapter;
struct storage_path;
struct startup_settings;
struct window_placement;
struct open_request;
struct task_counts;
/* OS由来の不変な配置とtyped I/O。adapterとdefaultはstateより長く生きる。 */
struct storage_port
{
    struct storage_adapter *_Nonnull adapter;
    enum storage_distribution distribution;
    const struct storage_path *_Nonnull default_directory;
    enum storage_outcome (*_Nonnull read)(struct storage_adapter *_Nonnull adapter,
                                          struct startup_settings *_Nullable *_Nonnull out);
    enum storage_outcome (*_Nonnull check)(struct storage_adapter *_Nonnull adapter,
                                           const struct storage_path *_Nonnull path,
                                           enum storage_check kind);
    /* expectedの不在は、読込時に起動設定fileが無かったこと。競合時は上書きしない。 */
    enum storage_outcome (*_Nonnull store)(struct storage_adapter *_Nonnull adapter,
                                           const struct startup_settings *_Nullable expected,
                                           const struct startup_settings *_Nonnull replacement);
    /* #891 / ADR0108: the per-machine window file beside the startup settings. A missing,
     * unreadable or malformed file reads as the default (carry over, nothing recorded); it never
     * stops a start. */
    void (*_Nonnull read_window)(struct storage_adapter *_Nonnull adapter,
                                 struct window_placement *_Nonnull out);
    enum storage_outcome (*_Nonnull store_window)(struct storage_adapter *_Nonnull adapter,
                                                  const struct window_placement *_Nonnull window);
    /* #1442 / ADR0133: the per-machine file that names the note open when the window closed.
     * A missing, unreadable or malformed file leaves `out` alone (nothing to reopen); it never
     * stops a start. The caller destroys what it gets. */
    void (*_Nonnull read_last_note)(struct storage_adapter *_Nonnull adapter,
                                    struct open_request *_Nullable *_Nonnull out);
    enum storage_outcome (*_Nonnull store_last_note)(struct storage_adapter *_Nonnull adapter,
                                                     const char *_Nonnull category,
                                                     const char *_Nonnull note);
    /* No note was open: the file goes away. A file that was not there is a success. */
    enum storage_outcome (*_Nonnull clear_last_note)(struct storage_adapter *_Nonnull adapter);
    /* #1530 / ADR0137 decision 8: the per-machine file of the task counts last collected, beside
     * the last-note file. A missing, unreadable, malformed, too large or newer file leaves `out`
     * alone (no counts); it never stops a start. The caller destroys what it gets. data is the
     * absolute path of the notes the names are of: a file kept for another place is no counts
     * (#1543). It is written and compared, never used as a path here. */
    void (*_Nonnull read_task_counts)(struct storage_adapter *_Nonnull adapter,
                                      const char *_Nonnull data,
                                      struct task_counts *_Nullable *_Nonnull out);
    enum storage_outcome (*_Nonnull store_task_counts)(struct storage_adapter *_Nonnull adapter,
                                                       const char *_Nonnull data,
                                                       const struct task_counts *_Nonnull counts);
};
#endif
