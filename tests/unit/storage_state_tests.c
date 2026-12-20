#include "allocation_probe.h"
#include "category_name.h"
#include "json_writer.h"
#include "note_name.h"
#include "open_request.h"
#include "startup_settings.h"
#include "storage_path.h"
#include "storage_port.h"
#include "storage_state.h"
#include "task_counts.h"
#include "unit_tests.h"
#include "window_placement.h"
#include <stdio.h>
#include <string.h>

struct storage_adapter
{
    const struct storage_path *_Nullable saved;
    enum storage_outcome read_result;
    enum storage_outcome check_result;
    enum storage_outcome store_result;
    size_t checks;
    size_t stores;
    enum storage_check checked_kind;
    bool stored_default;
    /* #891: the window file the fake holds, and what was last written to it. */
    struct window_placement window;
    enum storage_outcome window_result;
    size_t window_stores;
    /* #1442: the last-note file the fake holds (empty: no file), and how it answers a write. */
    char last_category[32];
    char last_note[32];
    enum storage_outcome last_result;
    size_t last_clears;
    /* #1530: the task counts file the fake holds (empty: no file), and how it answers a write. */
    char counts_text[512];
    size_t counts_length;
    enum storage_outcome counts_result;
    size_t counts_stores;
};

static enum storage_outcome read_settings(struct storage_adapter *_Nonnull fake,
                                          struct startup_settings *_Nullable *_Nonnull out)
{
    if (fake->read_result != STORAGE_READY)
        return fake->read_result;
    return startup_settings_create(fake->saved, out) == STARTUP_SETTINGS_READY
               ? STORAGE_READY
               : STORAGE_OUT_OF_MEMORY;
}

static enum storage_outcome check_directory(struct storage_adapter *_Nonnull fake,
                                            const struct storage_path *_Nonnull path,
                                            enum storage_check kind)
{
    (void)path;
    fake->checks += 1;
    fake->checked_kind = kind;
    return fake->check_result;
}

static enum storage_outcome store_settings(struct storage_adapter *_Nonnull fake,
                                           const struct startup_settings *_Nullable expected,
                                           const struct startup_settings *_Nonnull replacement)
{
    (void)expected;
    fake->stores += 1;
    fake->stored_default = startup_settings_directory(replacement) == nullptr;
    return fake->store_result;
}

static void read_window(struct storage_adapter *_Nonnull fake,
                        struct window_placement *_Nonnull out)
{
    *out = fake->window;
}

static enum storage_outcome store_window(struct storage_adapter *_Nonnull fake,
                                         const struct window_placement *_Nonnull window)
{
    fake->window_stores += 1;
    if (fake->window_result == STORAGE_READY)
        fake->window = *window;
    return fake->window_result;
}

static void read_last_note(struct storage_adapter *_Nonnull fake,
                           struct open_request *_Nullable *_Nonnull out)
{
    char link[128];
    if (fake->last_note[0] == '\0')
        return;
    int length = snprintf(link, sizeof link, "nenefolio://open?category=%s&note=%s",
                          fake->last_category, fake->last_note);
    struct open_request *read = nullptr;
    if (length > 0 && open_request_create(link, (size_t)length, &read) == OPEN_REQUEST_ACCEPTED)
        *out = read;
}

static enum storage_outcome store_last_note(struct storage_adapter *_Nonnull fake,
                                            const char *_Nonnull category,
                                            const char *_Nonnull note)
{
    if (fake->last_result == STORAGE_READY)
    {
        snprintf(fake->last_category, sizeof fake->last_category, "%s", category);
        snprintf(fake->last_note, sizeof fake->last_note, "%s", note);
    }
    return fake->last_result;
}

static enum storage_outcome clear_last_note(struct storage_adapter *_Nonnull fake)
{
    fake->last_clears += 1;
    if (fake->last_result == STORAGE_READY)
        fake->last_note[0] = '\0';
    return fake->last_result;
}

static void read_task_counts(struct storage_adapter *_Nonnull fake, const char *_Nonnull data,
                             struct task_counts *_Nullable *_Nonnull out)
{
    struct task_counts *_Nullable read = nullptr;
    if (fake->counts_length != 0 &&
        task_counts_parse(fake->counts_text, fake->counts_length, data, &read) == TASK_COUNTS_READY)
        *out = read;
}

static enum storage_outcome store_task_counts(struct storage_adapter *_Nonnull fake,
                                              const char *_Nonnull data,
                                              const struct task_counts *_Nonnull counts)
{
    fake->counts_stores += 1;
    if (fake->counts_result != STORAGE_READY)
        return fake->counts_result;
    struct json_writer *_Nullable writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "counts writer");
    task_counts_write(counts, data, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED &&
                json_writer_length(writer) < sizeof fake->counts_text,
            "the counts fit the fake file");
    fake->counts_length = json_writer_length(writer);
    memcpy(fake->counts_text, json_writer_text(writer), fake->counts_length);
    json_writer_destroy(writer);
    return STORAGE_READY;
}

static struct storage_port make_port(struct storage_adapter *_Nonnull fake,
                                     const struct storage_path *_Nonnull path,
                                     enum storage_distribution distribution)
{
    return (struct storage_port){.adapter = fake,
                                 .default_directory = path,
                                 .distribution = distribution,
                                 .read = read_settings,
                                 .check = check_directory,
                                 .store = store_settings,
                                 .read_window = read_window,
                                 .store_window = store_window,
                                 .read_last_note = read_last_note,
                                 .store_last_note = store_last_note,
                                 .clear_last_note = clear_last_note,
                                 .read_task_counts = read_task_counts,
                                 .store_task_counts = store_task_counts};
}

static struct storage_path *_Nonnull path_for(const char *_Nonnull text)
{
    struct storage_path *path = nullptr;
    require(storage_path_create(text, strlen(text), &path) == STORAGE_PATH_READY, "test root");
    return path;
}

/* #1071: where this start would keep its data, without checking or making anything. */
static void verify_configured_directory(void)
{
    struct storage_path *root = path_for("D:/app/data");
    struct storage_path *saved = path_for("D:/notes");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT};
    struct storage_port port = make_port(&fake, root, STORAGE_PORTABLE);
    struct storage_path *place = nullptr;
    require(storage_state_configured_directory(&port, &place) == STORAGE_READY &&
                place != nullptr && storage_path_equal(place, root) && fake.checks == 0 &&
                fake.stores == 0,
            "without a startup setting the place is the default; nothing is checked or stored");
    storage_path_destroy(place);
    place = nullptr;
    fake.read_result = STORAGE_READY;
    fake.saved = saved;
    require(storage_state_configured_directory(&port, &place) == STORAGE_READY &&
                place != nullptr && storage_path_equal(place, saved) && fake.checks == 0,
            "a saved place is the one this start would use");
    storage_path_destroy(place);
    place = nullptr;
    fake.read_result = STORAGE_SETTINGS_MALFORMED;
    require(storage_state_configured_directory(&port, &place) == STORAGE_SETTINGS_MALFORMED &&
                place == nullptr,
            "settings that cannot be read give no place");
    storage_path_destroy(root);
    storage_path_destroy(saved);
}

static void verify_initial(void)
{
    struct storage_path *root = path_for("D:/app/data");
    struct storage_path *saved = path_for("D:/notes");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT};
    struct storage_port port = make_port(&fake, root, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "legacy portable starts");
    require(storage_state_phase(state) == STORAGE_ACTIVE && fake.checks == 0 && fake.stores == 0 &&
                storage_path_equal(root, storage_state_directory(state)),
            "legacy portable keeps root without requiring new write permission");
    storage_state_destroy(state);
    state = nullptr;
    port.distribution = STORAGE_INSTALLED;
    require(storage_state_create(&port, &state) == STORAGE_READY &&
                storage_state_phase(state) == STORAGE_FIRST_USE && fake.stores == 0,
            "installed first use waits without persisting anything");
    storage_state_destroy(state);
    state = nullptr;
    fake.read_result = STORAGE_READY;
    fake.saved = saved;
    require(storage_state_create(&port, &state) == STORAGE_READY &&
                storage_state_phase(state) == STORAGE_ACTIVE && fake.checks == 1 &&
                fake.checked_kind == STORAGE_CHECK_EXISTING &&
                storage_path_equal(saved, storage_state_directory(state)),
            "explicit saved root must be checked before use");
    storage_state_destroy(state);
    state = nullptr;
    fake.check_result = STORAGE_DIRECTORY_MISSING;
    require(storage_state_create(&port, &state) == STORAGE_READY &&
                storage_state_phase(state) == STORAGE_RECOVERY &&
                storage_state_notice(state) == STORAGE_DIRECTORY_MISSING &&
                storage_path_equal(saved, storage_state_directory(state)),
            "missing root enters recovery with original path, never fallback");
    storage_state_destroy(state);
    state = nullptr;
    fake.check_result = STORAGE_OUT_OF_MEMORY;
    require(storage_state_create(&port, &state) == STORAGE_OUT_OF_MEMORY && state == nullptr,
            "failed initial check does not expose partial state");
    fake.read_result = STORAGE_SETTINGS_UNSUPPORTED;
    require(storage_state_create(&port, &state) == STORAGE_SETTINGS_UNSUPPORTED && state == nullptr,
            "unsupported startup settings stop before any defaults");
    storage_path_destroy(saved);
    storage_path_destroy(root);
}

static void verify_runtime(void)
{
    struct storage_path *root = path_for("D:/app/data");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT};
    struct storage_port port = make_port(&fake, root, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "runtime state");
    require(storage_state_choose(state, "relative", 8) == STORAGE_INVALID_PATH && fake.stores == 0,
            "invalid user text has no I/O");
    fake.check_result = STORAGE_DIRECTORY_IN_USE;
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_DIRECTORY_IN_USE &&
                fake.stores == 0 && !storage_state_pending(state),
            "locked target leaves state alone");
    fake.check_result = STORAGE_READY;
    fake.store_result = STORAGE_SETTINGS_STORE_FAILED;
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_SETTINGS_STORE_FAILED &&
                !storage_state_pending(state),
            "failed config save preserves next root");
    fake.store_result = STORAGE_SETTINGS_CHANGED;
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_SETTINGS_CHANGED &&
                !storage_state_pending(state),
            "conflicting config is not adopted");
    fake.store_result = STORAGE_READY;
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_READY &&
                storage_state_pending(state) && !fake.stored_default &&
                storage_path_equal(root, storage_state_directory(state)) &&
                same_text(storage_path_text(storage_state_next_directory(state)), "D:\\notes"),
            "successful change only changes next root");
    size_t stores = fake.stores;
    size_t checks = fake.checks;
    require(storage_state_choose(state, "D:/notes/", 9) == STORAGE_READY && fake.stores == stores &&
                fake.checks == checks,
            "same normalized choice is read-only");
    require(storage_state_choose(state, "D:/app/data", 11) == STORAGE_READY &&
                !storage_state_pending(state) && fake.stored_default && fake.checks == checks,
            "return to currently held root needs no competing lock and stores relocatable default");
    require(storage_path_equal(root, storage_state_default_directory(state)),
            "default never changes");
    storage_state_destroy(state);
    storage_path_destroy(root);
}

static void verify_first_choice(void)
{
    struct storage_path *root = path_for("D:/documents/NeNeFolio");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT,
                                   .store_result = STORAGE_SETTINGS_STORE_FAILED};
    struct storage_port port = make_port(&fake, root, STORAGE_INSTALLED);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "first use state");
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_SETTINGS_STORE_FAILED &&
                storage_state_phase(state) == STORAGE_FIRST_USE &&
                storage_path_equal(root, storage_state_directory(state)),
            "failed first confirmation preserves initial phase and root");
    fake.store_result = STORAGE_READY;
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_READY &&
                storage_state_phase(state) == STORAGE_ACTIVE &&
                fake.checked_kind == STORAGE_CHECK_CHOICE && !storage_state_pending(state) &&
                same_text(storage_path_text(storage_state_directory(state)), "D:\\notes"),
            "first confirmation adopts checked root for this launch");
    storage_state_destroy(state);
    storage_path_destroy(root);
}

static void verify_choose_allocation(enum storage_distribution distribution)
{
    struct storage_path *root = path_for("D:/app/data");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT};
    struct storage_port port = make_port(&fake, root, distribution);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "choice allocation baseline");
    allocation_probe_fail_at(0);
    require(storage_state_choose(state, "D:/notes", 8) == STORAGE_READY, "baseline choice");
    size_t calls = allocation_probe_calls();
    storage_state_destroy(state);
    for (size_t nth = 1; nth <= calls; ++nth)
    {
        allocation_probe_fail_at(0);
        state = nullptr;
        fake.stores = 0;
        require(storage_state_create(&port, &state) == STORAGE_READY, "fresh choice state");
        const struct storage_path *before = storage_state_next_directory(state);
        enum storage_phase phase = storage_state_phase(state);
        allocation_probe_fail_at(nth);
        enum storage_outcome result = storage_state_choose(state, "D:/notes", 8);
        allocation_probe_fail_at(0);
        require(result == STORAGE_OUT_OF_MEMORY && fake.stores == 0 &&
                    storage_state_next_directory(state) == before &&
                    storage_state_phase(state) == phase,
                "every choice allocation failure precedes persistence and preserves state");
        storage_state_destroy(state);
    }
    storage_path_destroy(root);
}

static void verify_create_allocation(void)
{
    struct storage_path *root = path_for("D:/app/data");
    struct storage_adapter fake = {.read_result = STORAGE_READY, .saved = root};
    struct storage_port port = make_port(&fake, root, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    allocation_probe_fail_at(0);
    require(storage_state_create(&port, &state) == STORAGE_READY, "create allocation baseline");
    size_t calls = allocation_probe_calls();
    storage_state_destroy(state);
    for (size_t nth = 1; nth <= calls; ++nth)
    {
        state = nullptr;
        allocation_probe_fail_at(nth);
        enum storage_outcome result = storage_state_create(&port, &state);
        allocation_probe_fail_at(0);
        require(result == STORAGE_OUT_OF_MEMORY && state == nullptr,
                "every state allocation failure leaves no partially constructed owner");
    }
    storage_path_destroy(root);
}

/* #891 / ADR0108: the state holds this machine's window place: what the file had, the user's
 * choice written at once, and the place recorded at close only while the choice is on. */
/* #1442 / ADR0133: the note open at closing is written through the port and read back as an
 * open request; closing with none removes the record; a failed write is reported as it is. */
static void verify_last_note(void)
{
    struct storage_path *path = nullptr;
    require(storage_path_create("C:/notes", 8, &path) == STORAGE_PATH_READY, "path");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT,
                                   .check_result = STORAGE_READY,
                                   .store_result = STORAGE_READY,
                                   .window = window_placement_default(),
                                   .last_result = STORAGE_READY};
    struct storage_port port = make_port(&fake, path, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "state");
    struct open_request *last = nullptr;
    storage_state_read_last_note(state, &last);
    require(last == nullptr, "nothing was recorded: nothing to reopen");
    require(storage_state_record_last_note(state, "work", "minutes") == STORAGE_READY,
            "the note open at closing is written");
    storage_state_read_last_note(state, &last);
    require(last != nullptr &&
                strcmp(category_name_text(open_request_category(last)), "work") == 0 &&
                strcmp(note_name_stem(open_request_note(last)), "minutes") == 0,
            "and read back as an open request");
    open_request_destroy(last);
    last = nullptr;
    fake.last_result = STORAGE_SETTINGS_STORE_FAILED;
    require(storage_state_record_last_note(state, "work", "other") ==
                    STORAGE_SETTINGS_STORE_FAILED &&
                storage_state_forget_last_note(state) == STORAGE_SETTINGS_STORE_FAILED &&
                strcmp(fake.last_note, "minutes") == 0,
            "a failed write is reported and leaves the record");
    fake.last_result = STORAGE_READY;
    require(storage_state_forget_last_note(state) == STORAGE_READY && fake.last_clears == 2,
            "closing with no note open removes the record");
    storage_state_read_last_note(state, &last);
    require(last == nullptr, "and the next start has nothing to reopen");
    storage_state_destroy(state);
    storage_path_destroy(path);
}

/* #1530 / ADR0137 decision 8: the counts go through the port as they are, a file that cannot be
 * read as counts is no counts, and a failed write is reported as it is. */
static void verify_task_counts_file(void)
{
    struct storage_path *path = nullptr;
    require(storage_path_create("C:/notes", 8, &path) == STORAGE_PATH_READY, "path");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT,
                                   .check_result = STORAGE_READY,
                                   .store_result = STORAGE_READY,
                                   .window = window_placement_default(),
                                   .counts_result = STORAGE_READY};
    struct storage_port port = make_port(&fake, path, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "state");
    struct task_counts *kept = nullptr;
    storage_state_read_task_counts(state, &kept);
    require(kept == nullptr, "no file: no counts");
    static const char text[] =
        "{\"version\":1,\"data\":\"D\",\"notes\":[{\"category\":\"work\",\"note\":\"todo\","
        "\"open\":3}],\"archives\":[]}";
    require(task_counts_parse(text, sizeof text - 1, "D", &kept) == TASK_COUNTS_READY, "counts");
    require(storage_state_store_task_counts(state, kept) == STORAGE_READY &&
                fake.counts_stores == 1 && fake.counts_length > 0,
            "the counts are written through the port");
    task_counts_destroy(kept);
    kept = nullptr;
    size_t open = 0;
    size_t written = fake.counts_length;
    storage_state_read_task_counts(state, &kept);
    require(kept != nullptr && task_counts_find(kept, "work", "todo", &open) && open == 3,
            "and read back");
    task_counts_destroy(kept);
    kept = nullptr;
    fake.counts_result = STORAGE_SETTINGS_STORE_FAILED;
    struct task_counts *other = nullptr;
    require(task_counts_parse("{\"version\":1,\"data\":\"D\",\"notes\":[],\"archives\":[]}", 49,
                              "D", &other) == TASK_COUNTS_READY &&
                storage_state_store_task_counts(state, other) == STORAGE_SETTINGS_STORE_FAILED &&
                fake.counts_length == written,
            "a failed write is reported and leaves the file");
    task_counts_destroy(other);
    memcpy(fake.counts_text, "{\"version\":1", 12);
    fake.counts_length = 12;
    storage_state_read_task_counts(state, &kept);
    require(kept == nullptr, "a broken file is no counts");
    storage_state_destroy(state);
    storage_path_destroy(path);
}

/* Review of #1543: what was kept for another place of the notes is none of this one's: the names
 * could be of ordinary notes here. The next write replaces it. */
static void verify_task_counts_of_other_data(void)
{
    struct storage_path *paths[] = {path_for("C:/notes"), path_for("D:/other")};
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT,
                                   .check_result = STORAGE_READY,
                                   .store_result = STORAGE_READY,
                                   .window = window_placement_default(),
                                   .counts_result = STORAGE_READY};
    struct storage_state *states[2] = {nullptr, nullptr};
    for (size_t at = 0; at < 2; ++at)
    {
        struct storage_port port = make_port(&fake, paths[at], STORAGE_PORTABLE);
        require(storage_state_create(&port, &states[at]) == STORAGE_READY, "state");
    }
    struct task_counts *none = nullptr;
    require(task_counts_with_archives(nullptr, nullptr, &none) == TASK_COUNTS_READY &&
                storage_state_store_task_counts(states[0], none) == STORAGE_READY,
            "the first place's file");
    struct task_counts *read = nullptr;
    storage_state_read_task_counts(states[1], &read);
    require(read == nullptr, "is none of the other place");
    storage_state_read_task_counts(states[0], &read);
    require(read != nullptr, "and is the first's");
    task_counts_destroy(read);
    read = nullptr;
    require(storage_state_store_task_counts(states[1], none) == STORAGE_READY,
            "the other place writes its own");
    storage_state_read_task_counts(states[0], &read);
    require(read == nullptr, "in its place");
    storage_state_read_task_counts(states[1], &read);
    require(read != nullptr, "and reads it");
    task_counts_destroy(read);
    task_counts_destroy(none);
    for (size_t at = 0; at < 2; ++at)
    {
        storage_state_destroy(states[at]);
        storage_path_destroy(paths[at]);
    }
}

static void verify_window(void)
{
    struct storage_path *path = nullptr;
    require(storage_path_create("C:/notes", 8, &path) == STORAGE_PATH_READY, "path");
    struct storage_adapter fake = {.read_result = STORAGE_ABSENT,
                                   .check_result = STORAGE_READY,
                                   .store_result = STORAGE_READY,
                                   .window = window_placement_default(),
                                   .window_result = STORAGE_READY};
    fake.window.placed = true;
    fake.window.width = 900;
    struct storage_port port = make_port(&fake, path, STORAGE_PORTABLE);
    struct storage_state *state = nullptr;
    require(storage_state_create(&port, &state) == STORAGE_READY, "state");
    struct window_placement held = storage_state_window(state);
    require(held.restore && held.placed && held.width == 900, "the file's place is held");
    struct window_placement closed = {
        .x = -40, .y = 30, .width = 1000, .height = 700, .dpi = 120, .maximized = true};
    require(storage_state_record_window(state, &closed) == STORAGE_READY &&
                fake.window_stores == 1 && fake.window.restore && fake.window.placed &&
                fake.window.x == -40 && fake.window.maximized,
            "the place at close is written, as recorded and to be restored");
    fake.window_result = STORAGE_SETTINGS_STORE_FAILED;
    require(storage_state_set_window_restore(state, false) == STORAGE_SETTINGS_STORE_FAILED &&
                storage_state_window(state).restore,
            "a failed write leaves the choice as it was");
    fake.window_result = STORAGE_READY;
    require(storage_state_set_window_restore(state, false) == STORAGE_READY &&
                !storage_state_window(state).restore && !fake.window.restore &&
                fake.window.placed && fake.window.x == -40,
            "turning the choice off is written at once and keeps the recorded place");
    size_t stores = fake.window_stores;
    closed.x = 500;
    require(storage_state_record_window(state, &closed) == STORAGE_READY &&
                fake.window_stores == stores && fake.window.x == -40,
            "nothing is recorded while the choice is off");
    require(storage_state_set_window_restore(state, true) == STORAGE_READY &&
                storage_state_window(state).restore,
            "the choice turns back on");
    storage_state_destroy(state);
    storage_path_destroy(path);
}

void run_storage_state_tests(void)
{
    verify_configured_directory();
    run_window_placement_tests(); /* #891: the per-machine window file */
    verify_window();
    verify_last_note();
    verify_task_counts_file();
    verify_task_counts_of_other_data();
    verify_initial();
    verify_runtime();
    verify_first_choice();
    verify_choose_allocation(STORAGE_PORTABLE);
    verify_choose_allocation(STORAGE_INSTALLED);
    verify_create_allocation();
    for (size_t language = 0; language < folio_language_count; ++language)
        require(strlen(storage_state_failure_line(STORAGE_SETTINGS_CHANGED,
                                                  (enum folio_language)language)) > 0,
                "storage failure is localized");
}
