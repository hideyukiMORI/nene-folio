#include "rename_journal.h"
#include "json_reader.h"
#include "json_writer.h"
#include "rename_plan.h"
#include <stdlib.h>
#include <string.h>

struct rename_journal
{
    struct rename_plan *_Nullable rename;
    char file_id[rename_journal_id_length + 1];
    char history_id[rename_journal_id_length + 1];
    char companion_file_id[rename_journal_id_length + 1];
    char companion_history_id[rename_journal_id_length + 1];
};

constexpr uint32_t journal_version = 2;
/* #1551: 付いて行くノートを持つ意図だけが使う版。 */
constexpr uint32_t accompanied_version = 3;

static const char *_Nonnull kind_text(enum rename_kind kind)
{
    switch (kind)
    {
    case RENAME_KIND_NOTE:
        return "note";
    case RENAME_KIND_CATEGORY:
        return "category";
    }
    return "";
}

static bool valid_id(const char *_Nonnull text, size_t length)
{
    if (length != rename_journal_id_length)
    {
        return false;
    }
    for (size_t index = 0; index < length; ++index)
    {
        char digit = text[index];
        if (!((digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f')))
        {
            return false;
        }
    }
    return true;
}

static enum rename_journal_outcome from_writer(enum json_writer_outcome outcome)
{
    switch (outcome)
    {
    case JSON_WRITER_ACCEPTED:
        return RENAME_JOURNAL_ACCEPTED;
    case JSON_WRITER_MALFORMED:
        return RENAME_JOURNAL_INVALID;
    case JSON_WRITER_OUT_OF_MEMORY:
        return RENAME_JOURNAL_OUT_OF_MEMORY;
    }
    return RENAME_JOURNAL_INVALID;
}

/* 本体の識別子は必ずあり、履歴の識別子は空でもよい。 */
static bool valid_pair(const char *_Nonnull file_id, const char *_Nonnull history_id)
{
    return valid_id(file_id, strlen(file_id)) &&
           (history_id[0] == '\0' || valid_id(history_id, strlen(history_id)));
}

static bool valid_ids(const struct rename_plan *_Nonnull rename,
                      const struct rename_journal_ids *_Nonnull ids)
{
    if (!valid_pair(ids->file, ids->history))
    {
        return false;
    }
    if (rename_plan_accompanied(rename))
    {
        return valid_pair(ids->companion_file, ids->companion_history);
    }
    return ids->companion_file[0] == '\0' && ids->companion_history[0] == '\0';
}

enum rename_journal_outcome rename_journal_write(const struct rename_plan *_Nonnull rename,
                                                 const struct rename_journal_ids *_Nonnull ids,
                                                 struct json_writer *_Nonnull writer)
{
    if (!valid_ids(rename, ids))
    {
        return RENAME_JOURNAL_INVALID;
    }
    bool accompanied = rename_plan_accompanied(rename);
    json_writer_object_begin(writer);
    json_writer_key(writer, "version");
    json_writer_unsigned(writer, accompanied ? accompanied_version : journal_version);
    json_writer_key(writer, "kind");
    json_writer_string(writer, kind_text(rename_plan_kind(rename)));
    json_writer_key(writer, "rename");
    rename_plan_write(rename, writer);
    json_writer_key(writer, "fileId");
    json_writer_string(writer, ids->file);
    json_writer_key(writer, "historyId");
    json_writer_string(writer, ids->history);
    if (accompanied)
    {
        json_writer_key(writer, "companionFileId");
        json_writer_string(writer, ids->companion_file);
        json_writer_key(writer, "companionHistoryId");
        json_writer_string(writer, ids->companion_history);
    }
    json_writer_object_end(writer);
    return from_writer(json_writer_finish(writer));
}

static bool key(struct json_reader *_Nonnull reader, const char *_Nonnull expected)
{
    return json_reader_next(reader) == JSON_TOKEN_KEY &&
           json_reader_text_length(reader) == strlen(expected) &&
           strcmp(json_reader_text(reader), expected) == 0;
}

static enum rename_journal_outcome unexpected(struct json_reader *_Nonnull reader)
{
    return json_reader_next(reader) == JSON_TOKEN_OUT_OF_MEMORY ? RENAME_JOURNAL_OUT_OF_MEMORY
                                                                : RENAME_JOURNAL_INVALID;
}

static enum rename_journal_outcome read_id(struct json_reader *_Nonnull reader,
                                           const char *_Nonnull field, bool optional,
                                           char *_Nonnull out)
{
    if (!key(reader, field) || json_reader_next(reader) != JSON_TOKEN_STRING)
    {
        return unexpected(reader);
    }
    const char *_Nonnull text = json_reader_text(reader);
    size_t length = json_reader_text_length(reader);
    if (!(optional && length == 0) && !valid_id(text, length))
    {
        return RENAME_JOURNAL_INVALID;
    }
    memcpy(out, text, length + 1);
    return RENAME_JOURNAL_ACCEPTED;
}

static enum rename_journal_outcome read_kind(struct json_reader *_Nonnull reader,
                                             enum rename_kind *_Nonnull out)
{
    if (!key(reader, "kind") || json_reader_next(reader) != JSON_TOKEN_STRING)
    {
        return unexpected(reader);
    }
    const char *_Nonnull text = json_reader_text(reader);
    size_t length = json_reader_text_length(reader);
    if (length == 4 && strcmp(text, "note") == 0)
    {
        *out = RENAME_KIND_NOTE;
        return RENAME_JOURNAL_ACCEPTED;
    }
    if (length == 8 && strcmp(text, "category") == 0)
    {
        *out = RENAME_KIND_CATEGORY;
        return RENAME_JOURNAL_ACCEPTED;
    }
    return RENAME_JOURNAL_INVALID;
}

static enum rename_journal_outcome read_header(struct json_reader *_Nonnull reader,
                                               enum rename_kind *_Nonnull out,
                                               uint32_t *_Nonnull found)
{
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_BEGIN || !key(reader, "version") ||
        json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
    {
        return unexpected(reader);
    }
    uint32_t version = json_reader_unsigned(reader);
    if (version != 1 && version != journal_version && version != accompanied_version)
    {
        return RENAME_JOURNAL_UNSUPPORTED_VERSION;
    }
    *found = version;
    *out = RENAME_KIND_NOTE;
    if (version != 1)
    {
        enum rename_journal_outcome outcome = read_kind(reader, out);
        if (outcome != RENAME_JOURNAL_ACCEPTED)
        {
            return outcome;
        }
    }
    if (!key(reader, "rename"))
    {
        return unexpected(reader);
    }
    return RENAME_JOURNAL_ACCEPTED;
}

static enum rename_journal_outcome read_ids(struct json_reader *_Nonnull reader,
                                            struct rename_journal *_Nonnull journal,
                                            bool accompanied)
{
    enum rename_journal_outcome outcome = read_id(reader, "fileId", false, journal->file_id);
    if (outcome == RENAME_JOURNAL_ACCEPTED)
    {
        outcome = read_id(reader, "historyId", true, journal->history_id);
    }
    if (outcome != RENAME_JOURNAL_ACCEPTED || !accompanied)
    {
        return outcome;
    }
    outcome = read_id(reader, "companionFileId", false, journal->companion_file_id);
    return outcome == RENAME_JOURNAL_ACCEPTED
               ? read_id(reader, "companionHistoryId", true, journal->companion_history_id)
               : outcome;
}

static enum rename_journal_outcome read_document(struct json_reader *_Nonnull reader,
                                                 struct rename_journal *_Nonnull journal)
{
    enum rename_kind kind = RENAME_KIND_NOTE;
    uint32_t version = 0;
    enum rename_journal_outcome header = read_header(reader, &kind, &version);
    if (header != RENAME_JOURNAL_ACCEPTED)
    {
        return header;
    }
    enum rename_plan_outcome parsed = rename_plan_read(reader, kind, &journal->rename);
    if (parsed != RENAME_PLAN_ACCEPTED)
    {
        return parsed == RENAME_PLAN_OUT_OF_MEMORY ? RENAME_JOURNAL_OUT_OF_MEMORY
                                                   : RENAME_JOURNAL_INVALID;
    }
    /* 版3は付いて行くノートを持つ意図だけ、版1・2は持たない意図だけ（#1551）。 */
    bool accompanied = rename_plan_accompanied(journal->rename);
    if (accompanied != (version == accompanied_version))
    {
        return RENAME_JOURNAL_INVALID;
    }
    enum rename_journal_outcome outcome = read_ids(reader, journal, accompanied);
    if (outcome != RENAME_JOURNAL_ACCEPTED)
    {
        return outcome;
    }
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_END ||
        json_reader_next(reader) != JSON_TOKEN_END)
    {
        return unexpected(reader);
    }
    return RENAME_JOURNAL_ACCEPTED;
}

enum rename_journal_outcome rename_journal_parse(const char *_Nonnull text, size_t length,
                                                 struct rename_journal *_Nullable *_Nonnull out)
{
    struct rename_journal *_Nullable journal = calloc(1, sizeof *journal);
    if (journal == nullptr)
    {
        return RENAME_JOURNAL_OUT_OF_MEMORY;
    }
    struct json_reader *_Nullable reader = nullptr;
    if (json_reader_create(text, length, &reader) != JSON_READER_CREATED)
    {
        rename_journal_destroy(journal);
        return RENAME_JOURNAL_OUT_OF_MEMORY;
    }
    enum rename_journal_outcome outcome = read_document(reader, journal);
    json_reader_destroy(reader);
    if (outcome != RENAME_JOURNAL_ACCEPTED)
    {
        rename_journal_destroy(journal);
        return outcome;
    }
    *out = journal;
    return RENAME_JOURNAL_ACCEPTED;
}

const struct rename_plan *_Nonnull rename_journal_rename(
    const struct rename_journal *_Nonnull journal)
{
    return journal->rename;
}

const char *_Nonnull rename_journal_file_id(const struct rename_journal *_Nonnull journal)
{
    return journal->file_id;
}

const char *_Nonnull rename_journal_history_id(const struct rename_journal *_Nonnull journal)
{
    return journal->history_id;
}

struct rename_journal_ids rename_journal_identities(const struct rename_journal *_Nonnull journal)
{
    return (struct rename_journal_ids){.file = journal->file_id,
                                       .history = journal->history_id,
                                       .companion_file = journal->companion_file_id,
                                       .companion_history = journal->companion_history_id};
}

struct rename_plan *_Nonnull rename_journal_take_rename(struct rename_journal *_Nonnull journal)
{
    struct rename_plan *_Nonnull rename = journal->rename;
    journal->rename = nullptr;
    return rename;
}

void rename_journal_destroy(struct rename_journal *_Nullable journal)
{
    if (journal == nullptr)
    {
        return;
    }
    rename_plan_destroy(journal->rename);
    free(journal);
}
