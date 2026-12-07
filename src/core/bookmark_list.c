#include "bookmark_list.h"

#include "json_reader.h"
#include "json_writer.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

constexpr uint32_t bookmark_version = 1;

/* 1 件。3 つの文字列は block 1 つにまとめて持つ（確保は 1 回）。 */
struct bookmark_list
{
    char *_Nullable *_Nullable blocks;
    struct bookmark_entry *_Nullable entries;
    size_t count;
};

enum bookmark_list_outcome bookmark_list_empty(struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable list = calloc(1, sizeof *list);
    if (list == nullptr)
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    list->blocks = calloc(bookmark_list_limit, sizeof *list->blocks);
    list->entries = calloc(bookmark_list_limit, sizeof *list->entries);
    if (list->blocks == nullptr || list->entries == nullptr)
    {
        bookmark_list_destroy(list);
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    }
    *out = list;
    return BOOKMARK_LIST_ACCEPTED;
}

static bool valid_name(const char *_Nonnull name)
{
    size_t length = strlen(name);
    return length > 0 && length <= bookmark_list_name_limit;
}

static bool valid(const struct bookmark_entry *_Nonnull entry)
{
    return valid_name(entry->category) && valid_name(entry->note) && entry->line > 0 &&
           entry->line <= UINT32_MAX && strlen(entry->text) <= bookmark_list_text_limit;
}

static bool same_note(const struct bookmark_entry *_Nonnull left,
                      const struct bookmark_entry *_Nonnull right)
{
    return strcmp(left->category, right->category) == 0 && strcmp(left->note, right->note) == 0;
}

bool bookmark_list_find(const struct bookmark_list *_Nonnull list,
                        const struct bookmark_entry *_Nonnull entry, size_t *_Nonnull index)
{
    for (size_t at = 0; at < list->count; ++at)
    {
        if (list->entries[at].line == entry->line && same_note(&list->entries[at], entry))
        {
            *index = at;
            return true;
        }
    }
    return false;
}

/* 1 件を写して末尾に足す。足せなければ list は変わらない。 */
static enum bookmark_list_outcome append(struct bookmark_list *_Nonnull list,
                                         const struct bookmark_entry *_Nonnull entry)
{
    size_t found = 0;
    if (!valid(entry))
        return BOOKMARK_LIST_INVALID;
    if (bookmark_list_find(list, entry, &found))
        return BOOKMARK_LIST_DUPLICATE;
    if (list->count == bookmark_list_limit)
        return BOOKMARK_LIST_FULL;
    size_t category = strlen(entry->category) + 1;
    size_t note = strlen(entry->note) + 1;
    size_t text = strlen(entry->text) + 1;
    char *_Nullable block = malloc(category + note + text);
    if (block == nullptr)
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    memcpy(block, entry->category, category);
    memcpy(block + category, entry->note, note);
    memcpy(block + category + note, entry->text, text);
    list->blocks[list->count] = block;
    list->entries[list->count++] = (struct bookmark_entry){.category = block,
                                                           .note = block + category,
                                                           .line = entry->line,
                                                           .text = block + category + note};
    return BOOKMARK_LIST_ACCEPTED;
}

/* 作りかけの一覧を、成功なら out へ渡し、失敗なら捨てる。 */
static enum bookmark_list_outcome complete(struct bookmark_list *_Nullable list,
                                           enum bookmark_list_outcome outcome,
                                           struct bookmark_list *_Nullable *_Nonnull out)
{
    if (outcome != BOOKMARK_LIST_ACCEPTED)
    {
        bookmark_list_destroy(list);
        return outcome;
    }
    *out = list;
    return BOOKMARK_LIST_ACCEPTED;
}

static bool expect_key(struct json_reader *_Nonnull reader, const char *_Nonnull key)
{
    return json_reader_next(reader) == JSON_TOKEN_KEY && strcmp(json_reader_text(reader), key) == 0;
}

/* "key": "文字列" を読んで out へ写す。中に NUL のある文字列と、長すぎる文字列は形の誤り。 */
static bool read_string(struct json_reader *_Nonnull reader, const char *_Nonnull key,
                        char *_Nonnull out)
{
    if (!expect_key(reader, key) || json_reader_next(reader) != JSON_TOKEN_STRING)
        return false;
    size_t length = json_reader_text_length(reader);
    if (length > bookmark_list_name_limit || strlen(json_reader_text(reader)) != length)
        return false;
    memcpy(out, json_reader_text(reader), length + 1);
    return true;
}

/* 1 件の object の中身（OBJECT_BEGIN の後）を読んで足す。 */
static enum bookmark_list_outcome read_entry(struct json_reader *_Nonnull reader,
                                             struct bookmark_list *_Nonnull list)
{
    char category[bookmark_list_name_limit + 1];
    char note[bookmark_list_name_limit + 1];
    char text[bookmark_list_name_limit + 1];
    if (!read_string(reader, "category", category) || !read_string(reader, "note", note) ||
        !expect_key(reader, "line") || json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
        return BOOKMARK_LIST_MALFORMED;
    size_t line = json_reader_unsigned(reader);
    if (!read_string(reader, "text", text) || json_reader_next(reader) != JSON_TOKEN_OBJECT_END)
        return BOOKMARK_LIST_MALFORMED;
    struct bookmark_entry entry = {.category = category, .note = note, .line = line, .text = text};
    enum bookmark_list_outcome outcome = append(list, &entry);
    /* ファイルの中の、形に合わない件・重なる件・多すぎる件は、どれも「読めない」。 */
    return outcome == BOOKMARK_LIST_ACCEPTED || outcome == BOOKMARK_LIST_OUT_OF_MEMORY
               ? outcome
               : BOOKMARK_LIST_MALFORMED;
}

/* 配列の次の要素を読んで足す。配列が終われば *done を立てる。 */
static enum bookmark_list_outcome read_element(struct json_reader *_Nonnull reader,
                                               struct bookmark_list *_Nonnull list,
                                               bool *_Nonnull done)
{
    enum json_token token = json_reader_next(reader);
    *done = token == JSON_TOKEN_ARRAY_END;
    if (*done)
        return BOOKMARK_LIST_ACCEPTED;
    if (token == JSON_TOKEN_OUT_OF_MEMORY)
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    return token == JSON_TOKEN_OBJECT_BEGIN ? read_entry(reader, list) : BOOKMARK_LIST_MALFORMED;
}

static enum bookmark_list_outcome read_entries(struct json_reader *_Nonnull reader,
                                               struct bookmark_list *_Nonnull list)
{
    if (!expect_key(reader, "bookmarks") || json_reader_next(reader) != JSON_TOKEN_ARRAY_BEGIN)
        return BOOKMARK_LIST_MALFORMED;
    enum bookmark_list_outcome outcome = BOOKMARK_LIST_ACCEPTED;
    for (bool done = false; outcome == BOOKMARK_LIST_ACCEPTED && !done;)
        outcome = read_element(reader, list, &done);
    return outcome;
}

static enum bookmark_list_outcome read_document(struct json_reader *_Nonnull reader,
                                                struct bookmark_list *_Nonnull list)
{
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_BEGIN || !expect_key(reader, "version") ||
        json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
        return BOOKMARK_LIST_MALFORMED;
    if (json_reader_unsigned(reader) != bookmark_version)
        return BOOKMARK_LIST_UNSUPPORTED_VERSION;
    enum bookmark_list_outcome outcome = read_entries(reader, list);
    if (outcome != BOOKMARK_LIST_ACCEPTED)
        return outcome;
    return json_reader_next(reader) == JSON_TOKEN_OBJECT_END &&
                   json_reader_next(reader) == JSON_TOKEN_END
               ? BOOKMARK_LIST_ACCEPTED
               : BOOKMARK_LIST_MALFORMED;
}

enum bookmark_list_outcome bookmark_list_parse(const char *_Nonnull text, size_t length,
                                               struct bookmark_list *_Nullable *_Nonnull out)
{
    struct json_reader *_Nullable reader = nullptr;
    if (json_reader_create(text, length, &reader) != JSON_READER_CREATED)
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    struct bookmark_list *_Nullable list = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&list);
    if (outcome == BOOKMARK_LIST_ACCEPTED)
        outcome = read_document(reader, list);
    json_reader_destroy(reader);
    return complete(list, outcome, out);
}

void bookmark_list_write(const struct bookmark_list *_Nonnull list,
                         struct json_writer *_Nonnull writer)
{
    json_writer_object_begin(writer);
    json_writer_key(writer, "version");
    json_writer_unsigned(writer, bookmark_version);
    json_writer_key(writer, "bookmarks");
    json_writer_array_begin(writer);
    for (size_t at = 0; at < list->count; ++at)
    {
        json_writer_object_begin(writer);
        json_writer_key(writer, "category");
        json_writer_string(writer, list->entries[at].category);
        json_writer_key(writer, "note");
        json_writer_string(writer, list->entries[at].note);
        json_writer_key(writer, "line");
        json_writer_unsigned(writer, (uint32_t)list->entries[at].line);
        json_writer_key(writer, "text");
        json_writer_string(writer, list->entries[at].text);
        json_writer_object_end(writer);
    }
    json_writer_array_end(writer);
    json_writer_object_end(writer);
}

size_t bookmark_list_count(const struct bookmark_list *_Nonnull list)
{
    return list->count;
}

bool bookmark_list_at(const struct bookmark_list *_Nonnull list, size_t index,
                      struct bookmark_entry *_Nonnull out)
{
    if (index >= list->count)
        return false;
    *out = list->entries[index];
    return true;
}

enum bookmark_list_outcome bookmark_list_added(const struct bookmark_list *_Nonnull list,
                                               const struct bookmark_entry *_Nonnull entry,
                                               struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable grown = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_removed(list, list->count, &grown);
    if (outcome != BOOKMARK_LIST_ACCEPTED)
        return outcome;
    return complete(grown, append(grown, entry), out);
}

enum bookmark_list_outcome bookmark_list_inserted(const struct bookmark_list *_Nonnull list,
                                                  size_t index,
                                                  const struct bookmark_entry *_Nonnull entry,
                                                  struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable copy = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&copy);
    size_t place = index < list->count ? index : list->count;
    for (size_t at = 0; outcome == BOOKMARK_LIST_ACCEPTED && at <= list->count; ++at)
    {
        if (at == place)
            outcome = append(copy, entry);
        if (outcome == BOOKMARK_LIST_ACCEPTED && at < list->count)
            outcome = append(copy, &list->entries[at]);
    }
    return complete(copy, outcome, out);
}

enum bookmark_list_outcome bookmark_list_removed(const struct bookmark_list *_Nonnull list,
                                                 size_t index,
                                                 struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable copy = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&copy);
    for (size_t at = 0; outcome == BOOKMARK_LIST_ACCEPTED && at < list->count; ++at)
    {
        if (at != index)
            outcome = append(copy, &list->entries[at]);
    }
    return complete(copy, outcome, out);
}

/* 向け直した先で同じ行が重なる件は、後のものを落とす（1 つの場所に印は 1 つ）。 */
static enum bookmark_list_outcome append_once(struct bookmark_list *_Nonnull list,
                                              const struct bookmark_entry *_Nonnull entry)
{
    enum bookmark_list_outcome outcome = append(list, entry);
    return outcome == BOOKMARK_LIST_DUPLICATE ? BOOKMARK_LIST_ACCEPTED : outcome;
}

enum bookmark_list_outcome bookmark_list_retargeted(const struct bookmark_list *_Nonnull list,
                                                    const struct bookmark_entry *_Nonnull from,
                                                    const struct bookmark_entry *_Nonnull to,
                                                    struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable copy = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&copy);
    for (size_t at = 0; outcome == BOOKMARK_LIST_ACCEPTED && at < list->count; ++at)
    {
        struct bookmark_entry entry = list->entries[at];
        if (same_note(&entry, from))
        {
            entry.category = to->category;
            entry.note = to->note;
        }
        outcome = append_once(copy, &entry);
    }
    return complete(copy, outcome, out);
}

enum bookmark_list_outcome
bookmark_list_recategorized(const struct bookmark_list *_Nonnull list, const char *_Nonnull from,
                            const char *_Nonnull to, struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable copy = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&copy);
    for (size_t at = 0; outcome == BOOKMARK_LIST_ACCEPTED && at < list->count; ++at)
    {
        struct bookmark_entry entry = list->entries[at];
        if (strcmp(entry.category, from) == 0)
            entry.category = to;
        outcome = append_once(copy, &entry);
    }
    return complete(copy, outcome, out);
}

enum bookmark_list_outcome bookmark_list_without(const struct bookmark_list *_Nonnull list,
                                                 const struct bookmark_entry *_Nonnull note,
                                                 struct bookmark_list *_Nullable *_Nonnull out)
{
    struct bookmark_list *_Nullable copy = nullptr;
    enum bookmark_list_outcome outcome = bookmark_list_empty(&copy);
    for (size_t at = 0; outcome == BOOKMARK_LIST_ACCEPTED && at < list->count; ++at)
    {
        if (!same_note(&list->entries[at], note))
            outcome = append(copy, &list->entries[at]);
    }
    return complete(copy, outcome, out);
}

void bookmark_list_destroy(struct bookmark_list *_Nullable list)
{
    if (list == nullptr)
        return;
    for (size_t at = 0; list->blocks != nullptr && at < list->count; ++at)
        free(list->blocks[at]);
    free(list->blocks);
    free(list->entries);
    free(list);
}
