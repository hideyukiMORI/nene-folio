#include "task_counts.h"

#include "json_reader.h"
#include "json_writer.h"
#include "task_agenda.h"
#include "task_lines.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

constexpr uint32_t task_counts_version = 1;

/* The notes in the order they were made (the agenda's: the lists' order). Each entry's two names
 * are one block (one allocation). */
struct task_counts
{
    char *_Nullable *_Nullable blocks;
    struct task_count_entry *_Nullable entries;
    size_t count;
};

static enum task_counts_outcome empty(struct task_counts *_Nullable *_Nonnull out)
{
    struct task_counts *_Nullable counts = calloc(1, sizeof *counts);
    if (counts == nullptr)
        return TASK_COUNTS_OUT_OF_MEMORY;
    counts->blocks = calloc(task_counts_limit, sizeof *counts->blocks);
    counts->entries = calloc(task_counts_limit, sizeof *counts->entries);
    if (counts->blocks == nullptr || counts->entries == nullptr)
    {
        task_counts_destroy(counts);
        return TASK_COUNTS_OUT_OF_MEMORY;
    }
    *out = counts;
    return TASK_COUNTS_READY;
}

static bool valid_name(const char *_Nonnull name, size_t length)
{
    return length > 0 && length <= task_counts_name_limit && strlen(name) == length;
}

bool task_counts_find(const struct task_counts *_Nonnull counts, const char *_Nonnull category,
                      const char *_Nonnull note, size_t *_Nonnull out)
{
    for (size_t at = 0; at < counts->count; ++at)
    {
        if (strcmp(counts->entries[at].note, note) == 0 &&
            strcmp(counts->entries[at].category, category) == 0)
        {
            *out = counts->entries[at].open;
            return true;
        }
    }
    return false;
}

/* Copies one note to the end. MALFORMED for a name or count out of the form and a note kept
 * already, TOO_LARGE past the limit; counts is unchanged then. */
static enum task_counts_outcome append(struct task_counts *_Nonnull counts,
                                       const struct task_count_entry *_Nonnull entry)
{
    size_t category = strlen(entry->category);
    size_t note = strlen(entry->note);
    size_t kept = 0;
    if (!valid_name(entry->category, category) || !valid_name(entry->note, note) ||
        entry->open == 0 || entry->open > task_lines_max_count)
        return TASK_COUNTS_MALFORMED;
    if (task_counts_find(counts, entry->category, entry->note, &kept))
        return TASK_COUNTS_MALFORMED;
    if (counts->count == task_counts_limit)
        return TASK_COUNTS_TOO_LARGE;
    char *_Nullable block = malloc(category + 1 + note + 1);
    if (block == nullptr)
        return TASK_COUNTS_OUT_OF_MEMORY;
    memcpy(block, entry->category, category + 1);
    memcpy(block + category + 1, entry->note, note + 1);
    counts->blocks[counts->count] = block;
    counts->entries[counts->count++] = (struct task_count_entry){
        .category = block, .note = block + category + 1, .open = entry->open};
    return TASK_COUNTS_READY;
}

static enum task_counts_outcome complete(struct task_counts *_Nullable counts,
                                         enum task_counts_outcome outcome,
                                         struct task_counts *_Nullable *_Nonnull out)
{
    if (outcome != TASK_COUNTS_READY)
    {
        task_counts_destroy(counts);
        return outcome;
    }
    *out = counts;
    return TASK_COUNTS_READY;
}

/* A name the form cannot hold: such counts are not kept at all. */
static enum task_counts_outcome append_made(struct task_counts *_Nonnull counts,
                                            const struct task_count_entry *_Nonnull entry)
{
    enum task_counts_outcome outcome = append(counts, entry);
    return outcome == TASK_COUNTS_MALFORMED ? TASK_COUNTS_TOO_LARGE : outcome;
}

enum task_counts_outcome task_counts_from_agenda(const struct task_agenda *_Nonnull agenda,
                                                 struct task_counts *_Nullable *_Nonnull out)
{
    struct task_counts *_Nullable counts = nullptr;
    enum task_counts_outcome outcome = empty(&counts);
    for (size_t at = 0; outcome == TASK_COUNTS_READY && at < task_agenda_note_count(agenda); ++at)
    {
        struct task_agenda_note note = task_agenda_note_at(agenda, at);
        if (note.open == 0)
            continue;
        outcome = append_made(counts, &(struct task_count_entry){.category = note.category,
                                                                 .note = note.note,
                                                                 .open = note.open});
    }
    return complete(counts, outcome, out);
}

enum task_counts_outcome task_counts_create_empty(struct task_counts *_Nullable *_Nonnull out)
{
    return empty(out);
}

/* One kept note into made: changed in its place when it has the same names (left out at 0). */
static enum task_counts_outcome copy_changed(struct task_counts *_Nonnull made,
                                             const struct task_count_entry *_Nonnull kept,
                                             const struct task_count_entry *_Nonnull changed,
                                             bool *_Nonnull placed)
{
    bool same =
        strcmp(kept->note, changed->note) == 0 && strcmp(kept->category, changed->category) == 0;
    *placed = *placed || same;
    if (same && changed->open == 0)
        return TASK_COUNTS_READY;
    return append_made(made, same ? changed : kept);
}

enum task_counts_outcome task_counts_with_note(const struct task_counts *_Nonnull counts,
                                               const struct task_count_entry *_Nonnull changed,
                                               struct task_counts *_Nullable *_Nonnull out)
{
    struct task_counts *_Nullable made = nullptr;
    enum task_counts_outcome outcome = empty(&made);
    bool placed = false;
    for (size_t at = 0; outcome == TASK_COUNTS_READY && at < counts->count; ++at)
        outcome = copy_changed(made, &counts->entries[at], changed, &placed);
    if (outcome == TASK_COUNTS_READY && !placed && changed->open != 0)
        outcome = append_made(made, changed);
    return complete(made, outcome, out);
}

static bool expect_key(struct json_reader *_Nonnull reader, const char *_Nonnull key)
{
    return json_reader_next(reader) == JSON_TOKEN_KEY && strcmp(json_reader_text(reader), key) == 0;
}

/* "key": "string" into out (task_counts_name_limit + 1 bytes). */
static bool read_name(struct json_reader *_Nonnull reader, const char *_Nonnull key,
                      char *_Nonnull out)
{
    if (!expect_key(reader, key) || json_reader_next(reader) != JSON_TOKEN_STRING)
        return false;
    size_t length = json_reader_text_length(reader);
    if (!valid_name(json_reader_text(reader), length))
        return false;
    memcpy(out, json_reader_text(reader), length + 1);
    return true;
}

/* One note's object, after its OBJECT_BEGIN. */
static enum task_counts_outcome read_note(struct json_reader *_Nonnull reader,
                                          struct task_counts *_Nonnull counts)
{
    char category[task_counts_name_limit + 1];
    char note[task_counts_name_limit + 1];
    if (!read_name(reader, "category", category) || !read_name(reader, "note", note) ||
        !expect_key(reader, "open") || json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
        return TASK_COUNTS_MALFORMED;
    size_t open = json_reader_unsigned(reader);
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_END)
        return TASK_COUNTS_MALFORMED;
    return append(counts,
                  &(struct task_count_entry){.category = category, .note = note, .open = open});
}

static enum task_counts_outcome read_element(struct json_reader *_Nonnull reader,
                                             struct task_counts *_Nonnull counts,
                                             bool *_Nonnull done)
{
    enum json_token token = json_reader_next(reader);
    *done = token == JSON_TOKEN_ARRAY_END;
    if (*done)
        return TASK_COUNTS_READY;
    if (token == JSON_TOKEN_OUT_OF_MEMORY)
        return TASK_COUNTS_OUT_OF_MEMORY;
    return token == JSON_TOKEN_OBJECT_BEGIN ? read_note(reader, counts) : TASK_COUNTS_MALFORMED;
}

static enum task_counts_outcome read_document(struct json_reader *_Nonnull reader,
                                              struct task_counts *_Nonnull counts)
{
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_BEGIN || !expect_key(reader, "version") ||
        json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
        return TASK_COUNTS_MALFORMED;
    uint32_t version = json_reader_unsigned(reader);
    if (version > task_counts_version)
        return TASK_COUNTS_NEWER_VERSION;
    if (version != task_counts_version || !expect_key(reader, "notes") ||
        json_reader_next(reader) != JSON_TOKEN_ARRAY_BEGIN)
        return TASK_COUNTS_MALFORMED;
    enum task_counts_outcome outcome = TASK_COUNTS_READY;
    for (bool done = false; outcome == TASK_COUNTS_READY && !done;)
        outcome = read_element(reader, counts, &done);
    if (outcome != TASK_COUNTS_READY)
        return outcome;
    return json_reader_next(reader) == JSON_TOKEN_OBJECT_END &&
                   json_reader_next(reader) == JSON_TOKEN_END
               ? TASK_COUNTS_READY
               : TASK_COUNTS_MALFORMED;
}

enum task_counts_outcome task_counts_parse(const char *_Nonnull text, size_t length,
                                           struct task_counts *_Nullable *_Nonnull out)
{
    if (length > task_counts_file_limit)
        return TASK_COUNTS_TOO_LARGE;
    struct json_reader *_Nullable reader = nullptr;
    if (json_reader_create(text, length, &reader) != JSON_READER_CREATED || reader == nullptr)
        return TASK_COUNTS_OUT_OF_MEMORY;
    struct task_counts *_Nullable counts = nullptr;
    enum task_counts_outcome outcome = empty(&counts);
    if (outcome == TASK_COUNTS_READY)
        outcome = read_document(reader, counts);
    json_reader_destroy(reader);
    return complete(counts, outcome, out);
}

void task_counts_write(const struct task_counts *_Nonnull counts,
                       struct json_writer *_Nonnull writer)
{
    json_writer_object_begin(writer);
    json_writer_key(writer, "version");
    json_writer_unsigned(writer, task_counts_version);
    json_writer_key(writer, "notes");
    json_writer_array_begin(writer);
    for (size_t at = 0; at < counts->count; ++at)
    {
        json_writer_object_begin(writer);
        json_writer_key(writer, "category");
        json_writer_string(writer, counts->entries[at].category);
        json_writer_key(writer, "note");
        json_writer_string(writer, counts->entries[at].note);
        json_writer_key(writer, "open");
        json_writer_unsigned(writer, (uint32_t)counts->entries[at].open);
        json_writer_object_end(writer);
    }
    json_writer_array_end(writer);
    json_writer_object_end(writer);
}

size_t task_counts_count(const struct task_counts *_Nonnull counts)
{
    return counts->count;
}

struct task_count_entry task_counts_at(const struct task_counts *_Nonnull counts, size_t index)
{
    return counts->entries[index];
}

bool task_counts_equal(const struct task_counts *_Nonnull left,
                       const struct task_counts *_Nonnull right)
{
    if (left->count != right->count)
        return false;
    for (size_t at = 0; at < left->count; ++at)
    {
        const struct task_count_entry *_Nonnull one = &left->entries[at];
        const struct task_count_entry *_Nonnull other = &right->entries[at];
        if (one->open != other->open || strcmp(one->category, other->category) != 0 ||
            strcmp(one->note, other->note) != 0)
            return false;
    }
    return true;
}

void task_counts_destroy(struct task_counts *_Nullable counts)
{
    if (counts == nullptr)
        return;
    if (counts->blocks != nullptr)
        for (size_t at = 0; at < counts->count; ++at)
            free(counts->blocks[at]);
    free(counts->blocks);
    free(counts->entries);
    free(counts);
}
