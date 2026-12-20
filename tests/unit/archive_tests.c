/* #1543 / ADR0137 decision 9: the `archive` mark, the names of the archive notes, and the kept file
 * that holds them with the task counts. Core only. */
#include "allocation_probe.h"
#include "archive_names.h"
#include "json_writer.h"
#include "note_metadata.h"
#include "note_text.h"
#include "task_agenda.h"
#include "task_counts.h"
#include "unit_tests.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct note_text *_Nonnull archive_note(const char *_Nonnull source)
{
    struct note_text *value = nullptr;
    require(note_text_create(source, strlen(source), &value) == NOTE_TEXT_ACCEPTED,
            "archive note fixture is valid");
    return value;
}

static bool archived(const char *_Nonnull source)
{
    struct note_text *body = archive_note(source);
    bool out = note_metadata_archived(note_text_metadata(body));
    note_text_destroy(body);
    return out;
}

static void verify_mark(void)
{
    static const char *const hidden[] = {
        "---\narchive: true\n---\nBody", "---\r\narchive: TRUE\r\n---\r\nBody",
        "---\ntitle: x\narchive: True # kept\ntags: [a]\n---\nBody",
        "---\ntasks: true\narchive: true\n---\n- [ ] a"};
    for (size_t at = 0; at < sizeof hidden / sizeof hidden[0]; ++at)
        require(archived(hidden[at]), "true in a header that can be read is an archive");
    static const char *const shown[] = {
        "# Body\narchive: true",           "---\ntitle: x\n---\nBody",
        "---\narchive: false\n---\nBody",  "---\narchive: \"true\"\n---\nBody",
        "---\narchive: yes\n---\nBody",    "---\narchive:\n---\nBody",
        "---\narchive: [true]\n---\nBody", "---\narchive:\n  - true\n---\nBody",
        "---\narchives: true\n---\nBody",  "---\ntasks: true\n---\nBody",
        "---\narchive: true\nBody",        "---\narchive: true\nnested:\n  key: 1\n---\nBody"};
    for (size_t at = 0; at < sizeof shown / sizeof shown[0]; ++at)
        require(!archived(shown[at]), "anything else leaves the note in the drawer");
}

/* Both marks: an archive, so its tasks are neither in the agenda nor counted. */
static void verify_agenda_without_archives(void)
{
    struct note_text *list = archive_note("---\ntasks: true\n---\n- [ ] kept\n");
    struct note_text *both = archive_note("---\ntasks: true\narchive: true\n---\n- [ ] put away\n");
    const struct task_agenda_source sources[] = {
        {.category = "Work", .note = "plan", .text = list},
        {.category = "Work", .note = "plan Archive", .text = both}};
    struct task_agenda *agenda = nullptr;
    require(task_agenda_create(sources, 2, 0, &agenda) == TASK_AGENDA_READY && agenda != nullptr,
            "the agenda of a list and its archive");
    size_t index = 0;
    require(task_agenda_count(agenda) == 1 && task_agenda_open(agenda) == 1 &&
                !task_agenda_find(agenda, "Work", "plan Archive", &index),
            "a note with both marks is an archive: it is not collected");
    task_agenda_destroy(agenda);
    note_text_destroy(both);
    note_text_destroy(list);
}

static struct archive_name named(const char *_Nonnull category, const char *_Nonnull note)
{
    return (struct archive_name){.category = category, .note = note};
}

static struct archive_names *_Nonnull three_names(void)
{
    struct archive_names *names = nullptr;
    require(archive_names_create(&names) == ARCHIVE_NAMES_READY && names != nullptr &&
                archive_names_count(names) == 0,
            "no names");
    require(archive_names_add(names, named("Work", "b Archive")) == ARCHIVE_NAMES_READY &&
                archive_names_add(names, named("Home", "c Archive")) == ARCHIVE_NAMES_READY &&
                archive_names_add(names, named("Work", "a Archive")) == ARCHIVE_NAMES_READY,
            "three names in any order");
    return names;
}

static void verify_names(void)
{
    struct archive_names *names = three_names();
    require(strcmp(archive_names_at(names, 0).category, "Home") == 0 &&
                strcmp(archive_names_at(names, 1).note, "a Archive") == 0 &&
                strcmp(archive_names_at(names, 2).note, "b Archive") == 0,
            "the names are kept in the order of their bytes");
    require(archive_names_contains(names, named("Work", "b Archive")) &&
                archive_names_contains(names, named("Home", "c Archive")) &&
                !archive_names_contains(names, named("Home", "a Archive")) &&
                !archive_names_contains(names, named("Work", "a archive")) &&
                !archive_names_contains(names, named("Zoo", "z")),
            "a name is found by both its parts, byte for byte");
    require(archive_names_add(names, named("Work", "a Archive")) == ARCHIVE_NAMES_KEPT &&
                archive_names_count(names) == 3,
            "a name is there once");
    struct archive_names *copy = nullptr;
    require(archive_names_copy(names, &copy) == ARCHIVE_NAMES_READY && copy != nullptr &&
                archive_names_equal(names, copy),
            "a copy is the same");
    archive_names_remove(copy, named("Work", "none"));
    require(archive_names_equal(names, copy), "removing a name that is not there changes nothing");
    archive_names_remove(copy, named("Home", "c Archive"));
    require(archive_names_count(copy) == 2 && !archive_names_equal(names, copy) &&
                !archive_names_contains(copy, named("Home", "c Archive")) &&
                archive_names_contains(copy, named("Work", "a Archive")) &&
                archive_names_contains(copy, named("Work", "b Archive")),
            "a removed name is gone, the others stay");
    require(archive_names_add(copy, named("Work", "c Archive")) == ARCHIVE_NAMES_READY &&
                !archive_names_equal(names, copy),
            "as many names, but others");
    archive_names_destroy(copy);
    archive_names_destroy(names);
    names = nullptr;
    require(archive_names_copy(nullptr, &names) == ARCHIVE_NAMES_READY && names != nullptr &&
                archive_names_count(names) == 0,
            "a copy of none is no names");
    archive_names_destroy(names);
}

static void verify_name_limits(void)
{
    struct archive_names *names = nullptr;
    require(archive_names_create(&names) == ARCHIVE_NAMES_READY, "names");
    char longest[archive_names_name_limit + 2];
    memset(longest, 'n', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    require(archive_names_add(names, named("c", longest)) == ARCHIVE_NAMES_INVALID_NAME &&
                archive_names_add(names, named(longest, "n")) == ARCHIVE_NAMES_INVALID_NAME &&
                archive_names_add(names, named("", "n")) == ARCHIVE_NAMES_INVALID_NAME &&
                archive_names_add(names, named("c", "")) == ARCHIVE_NAMES_INVALID_NAME &&
                archive_names_count(names) == 0,
            "a name too long or empty is refused");
    longest[archive_names_name_limit] = '\0';
    require(archive_names_add(names, named("c", longest)) == ARCHIVE_NAMES_READY,
            "a name at the limit");
    char note[16];
    for (size_t at = 1; at < archive_names_limit; ++at)
    {
        (void)snprintf(note, sizeof note, "%04zu", at);
        require(archive_names_add(names, named("c", note)) == ARCHIVE_NAMES_READY,
                "up to the limit");
    }
    require(archive_names_add(names, named("c", "one more")) == ARCHIVE_NAMES_FULL &&
                archive_names_count(names) == archive_names_limit &&
                !archive_names_contains(names, named("c", "one more")) &&
                archive_names_contains(names, named("c", "0001")) &&
                archive_names_add(names, named("c", "0001")) == ARCHIVE_NAMES_KEPT,
            "one more is refused; the names there stay");
    archive_names_remove(names, named("c", "0001"));
    require(archive_names_add(names, named("c", "one more")) == ARCHIVE_NAMES_READY,
            "a removed name leaves its place");
    archive_names_destroy(names);
}

static enum task_counts_outcome file_outcome(const char *_Nonnull text)
{
    struct task_counts *counts = nullptr;
    enum task_counts_outcome outcome = task_counts_parse(text, strlen(text), "D", &counts);
    require((outcome == TASK_COUNTS_READY) == (counts != nullptr), "failure preserves out");
    task_counts_destroy(counts);
    return outcome;
}

static struct task_counts *_Nonnull written_again(const struct task_counts *_Nonnull counts)
{
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "writer");
    task_counts_write(counts, "D", writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "the file is written");
    struct task_counts *read = nullptr;
    require(task_counts_parse(json_writer_text(writer), json_writer_length(writer), "D", &read) ==
                    TASK_COUNTS_READY &&
                read != nullptr,
            "and read");
    json_writer_destroy(writer);
    return read;
}

/* The archives are kept with the counts, and without any count. */
static void verify_file(void)
{
    struct archive_names *names = three_names();
    struct task_counts *none = nullptr;
    require(task_counts_with_archives(nullptr, names, &none) == TASK_COUNTS_READY &&
                none != nullptr && task_counts_count(none) == 0 &&
                archive_names_equal(task_counts_archives(none), names),
            "no counts still hold the archives");
    struct task_counts *read = written_again(none);
    require(task_counts_equal(none, read) && archive_names_equal(task_counts_archives(read), names),
            "they are written and read back without any count");
    task_counts_destroy(read);
    struct task_counts *made = nullptr;
    require(task_counts_with_note(
                none, &(struct task_count_entry){.category = "Work", .note = "a", .open = 2},
                &made) == TASK_COUNTS_READY &&
                archive_names_equal(task_counts_archives(made), names),
            "a changed count leaves the archives as they are");
    read = written_again(made);
    size_t open = 0;
    require(task_counts_equal(made, read) && task_counts_find(read, "Work", "a", &open) &&
                open == 2 && archive_names_equal(task_counts_archives(read), names),
            "both are written and read back");
    task_counts_destroy(read);
    read = nullptr;
    require(task_counts_with_archives(made, nullptr, &read) == TASK_COUNTS_READY &&
                task_counts_count(read) == 1 &&
                archive_names_count(task_counts_archives(read)) == 0 &&
                !task_counts_equal(made, read),
            "counts differ by their archives alone");
    task_counts_destroy(read);
    task_counts_destroy(made);
    task_counts_destroy(none);
    archive_names_destroy(names);
}

#define ARCHIVES(list) "{\"version\":1,\"data\":\"D\",\"notes\":[],\"archives\":[" list "]}"

static void verify_file_refused(void)
{
    require(file_outcome(ARCHIVES("{\"category\":\"a\",\"note\":\"b\"}")) == TASK_COUNTS_READY,
            "one archive");
    require(file_outcome("{\"version\":1,\"data\":\"D\",\"notes\":[]}") == TASK_COUNTS_MALFORMED &&
                file_outcome("{\"version\":1,\"data\":\"D\",\"archives\":[],\"notes\":[]}") ==
                    TASK_COUNTS_MALFORMED,
            "the list is always there, after the notes");
    require(file_outcome(ARCHIVES("{\"category\":\"a\"}")) == TASK_COUNTS_MALFORMED &&
                file_outcome(ARCHIVES("{\"category\":\"a\",\"note\":\"b\",\"open\":1}")) ==
                    TASK_COUNTS_MALFORMED &&
                file_outcome(ARCHIVES("{\"note\":\"b\",\"category\":\"a\"}")) ==
                    TASK_COUNTS_MALFORMED &&
                file_outcome(ARCHIVES("\"b\"")) == TASK_COUNTS_MALFORMED,
            "an archive is its two names, in this order");
    require(file_outcome(ARCHIVES("{\"category\":\"a\",\"note\":\"\"}")) == TASK_COUNTS_MALFORMED &&
                file_outcome(ARCHIVES("{\"category\":\"a\",\"note\":\"b\\u0000\"}")) ==
                    TASK_COUNTS_MALFORMED,
            "an empty name, a name holding NUL");
    require(file_outcome(ARCHIVES("{\"category\":\"a\",\"note\":\"b\"},"
                                  "{\"category\":\"a\",\"note\":\"b\"}")) == TASK_COUNTS_MALFORMED,
            "an archive twice");
    size_t capacity = 96 + (archive_names_limit + 1) * 40;
    char *text = malloc(capacity);
    require(text != nullptr, "the long fixture");
    size_t length = (size_t)snprintf(text, capacity,
                                     "{\"version\":1,\"data\":\"D\",\"notes\":[],\"archives\":[");
    for (size_t at = 0; at <= archive_names_limit; ++at)
        length +=
            (size_t)snprintf(text + length, capacity - length,
                             "%s{\"category\":\"c\",\"note\":\"n%zu\"}", at == 0 ? "" : ",", at);
    (void)snprintf(text + length, capacity - length, "]}");
    require(file_outcome(text) == TASK_COUNTS_TOO_LARGE, "more archives than the limit");
    free(text);
}

/* The nth allocation of each operation fails. True once every one of them is done. */
static bool survives(size_t nth)
{
    struct archive_names *names = three_names();
    struct archive_names *copy = nullptr;
    struct task_counts *counts = nullptr;
    struct task_counts *read = nullptr;
    static const char text[] = ARCHIVES("{\"category\":\"a\",\"note\":\"b\"}");
    allocation_probe_fail_at(nth);
    enum archive_names_outcome added = archive_names_add(names, named("Work", "d"));
    allocation_probe_fail_at(0);
    require((added == ARCHIVE_NAMES_READY) == archive_names_contains(names, named("Work", "d")),
            "a name that was not added is not there");
    allocation_probe_fail_at(nth);
    enum archive_names_outcome copied = archive_names_copy(names, &copy);
    allocation_probe_fail_at(0);
    allocation_probe_fail_at(nth);
    enum task_counts_outcome made = task_counts_with_archives(nullptr, names, &counts);
    allocation_probe_fail_at(0);
    allocation_probe_fail_at(nth);
    enum task_counts_outcome parsed = task_counts_parse(text, sizeof text - 1, "D", &read);
    allocation_probe_fail_at(0);
    require((added == ARCHIVE_NAMES_READY || added == ARCHIVE_NAMES_OUT_OF_MEMORY) &&
                (copied == ARCHIVE_NAMES_READY || copied == ARCHIVE_NAMES_OUT_OF_MEMORY) &&
                (made == TASK_COUNTS_READY || made == TASK_COUNTS_OUT_OF_MEMORY) &&
                (parsed == TASK_COUNTS_READY || parsed == TASK_COUNTS_OUT_OF_MEMORY),
            "a typed allocation failure");
    require((copied == ARCHIVE_NAMES_READY) == (copy != nullptr) &&
                (made == TASK_COUNTS_READY) == (counts != nullptr) &&
                (parsed == TASK_COUNTS_READY) == (read != nullptr),
            "preserves out");
    task_counts_destroy(read);
    task_counts_destroy(counts);
    archive_names_destroy(copy);
    archive_names_destroy(names);
    return added == ARCHIVE_NAMES_READY && copied == ARCHIVE_NAMES_READY &&
           made == TASK_COUNTS_READY && parsed == TASK_COUNTS_READY;
}

static void verify_allocation(void)
{
    if (survives(1))
        return; /* only the measuring build fails an allocation */
    size_t nth = 2;
    while (nth < 64 && !survives(nth))
        ++nth;
    require(nth < 64, "the archives' allocations fail one at a time, then they are made");
}

void run_archive_tests(void)
{
    verify_mark();
    verify_agenda_without_archives();
    verify_names();
    verify_name_limits();
    verify_file();
    verify_file_refused();
    verify_allocation();
}
