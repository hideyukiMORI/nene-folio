#include "note_metadata.h"
#include "markdown_line.h"
#include "metadata_scalar.h"
#include "note_byte_span.h"
#include "note_source.h"
#include "note_tag.h"
#include "note_tags.h"
#include "note_text.h"
#include "persisted_size_limit.h"
#include "replace_edit.h"
#include "text_buffer.h"
#include "utf8_text.h"
#include <stdlib.h>
#include <string.h>

struct note_metadata
{
    const char *_Nonnull source;
    size_t length;
    struct note_tags *_Nonnull tags;
    enum note_metadata_status status;
    size_t body;
    size_t closing;
    enum
    {
        TAGS_ABSENT,
        TAGS_BLOCK,
        TAGS_FLOW
    } style;
    size_t tag_start;
    size_t tag_value;
    size_t tag_end;
    size_t tag_indent;
    struct
    {
        struct note_tag *_Nullable name;
        size_t start;
        size_t end;
        size_t token;
        size_t token_end;
    } *_Nullable items;
    size_t item_count;
    /* #1521 / ADR0137: the `tasks` key, and the span of its true/false token when it has one. */
    enum
    {
        TASKS_ABSENT,
        TASKS_ON,
        TASKS_OFF,
        TASKS_UNREADABLE
    } tasks;
    size_t tasks_value;
    size_t tasks_value_end;
    /* #1543 / ADR0137 decision 9: the `archive` key says true. */
    bool archived;
    /* Construction-only key spans and block state; no parse borrow escapes its owning note_text. */
    struct
    {
        size_t start;
        size_t length;
    } *_Nullable keys;
    size_t key_count;
    enum
    {
        BLOCK_NONE,
        BLOCK_SEQUENCE,
        BLOCK_SCALAR
    } block;
    size_t indent;
    bool collect_tags;
    bool collect_tasks;
    bool collect_archive;
    bool allocation_failed;
};

static bool space(char byte)
{
    return byte == ' ' || byte == '\t';
}

static size_t separation(struct markdown_line line, size_t at)
{
    while (at < line.length && space(line.bytes[at]))
        ++at;
    return at;
}

static bool ignored(struct markdown_line line)
{
    return line.content == line.length || line.bytes[line.content] == '#';
}

static bool delimiter(struct markdown_line line)
{
    return line.length == 3 && memcmp(line.bytes, "---", 3) == 0;
}

static bool mapping_candidate(struct markdown_line line)
{
    for (size_t at = line.content; at < line.length; ++at)
        if (line.bytes[at] == ':' && (at + 1 == line.length || space(line.bytes[at + 1])))
            return true;
    return false;
}

static bool quoted_mapping_candidate(struct markdown_line line)
{
    char first = line.bytes[line.content];
    if (first != '"' && first != '\'')
        return false;
    for (size_t at = line.content + 1; at < line.length; ++at)
        if (line.bytes[at] == ':')
            return true;
    return false;
}

static bool explicit_mapping(char first)
{
    return first == '%' || first == '{' || first == '!' || first == '&';
}

static bool ordinary_marker(struct markdown_line line)
{
    char first = line.bytes[line.content];
    return (first == '-' || first == '*' || first == '>') && line.content + 1 < line.length &&
           space(line.bytes[line.content + 1]);
}

static bool candidate(struct markdown_line line)
{
    if (line.content >= line.length || line.indent >= 4)
        return false;
    if (explicit_mapping(line.bytes[line.content]))
        return true;
    if (quoted_mapping_candidate(line))
        return true;
    if (ordinary_marker(line))
        return false;
    return mapping_candidate(line);
}

static size_t bounded_length(const struct note_metadata *_Nonnull metadata)
{
    return metadata->length <= note_metadata_max_bytes ? metadata->length
                                                       : note_metadata_max_bytes + 1;
}

static bool begins(struct note_metadata *_Nonnull metadata, size_t *_Nonnull cursor)
{
    size_t length = bounded_length(metadata);
    struct markdown_line line = markdown_line_read(metadata->source, length, 0);
    if (!delimiter(line) || line.next == line.length)
        return false;
    *cursor = line.next;
    size_t at = line.next;
    while (at < length)
    {
        line = markdown_line_read(metadata->source, length, at);
        if (line.next > note_metadata_max_bytes)
        {
            metadata->status = NOTE_METADATA_LIMIT;
            return false;
        }
        if (!ignored(line))
            return candidate(line);
        at = line.next;
    }
    return false;
}

static bool fail(struct note_metadata *_Nonnull metadata, enum note_metadata_status status)
{
    metadata->status = status;
    return false;
}

static bool no_memory(struct note_metadata *_Nonnull metadata)
{
    metadata->allocation_failed = true;
    return false;
}

static bool alpha(char byte)
{
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_';
}

static size_t key_length(struct markdown_line line)
{
    if (line.content != 0 || line.length == 0 || !alpha(line.bytes[0]))
        return 0;
    size_t at = 1;
    while (at < line.length &&
           (alpha(line.bytes[at]) || (line.bytes[at] >= '0' && line.bytes[at] <= '9') ||
            line.bytes[at] == '-'))
        ++at;
    return at;
}

static bool store_key(struct note_metadata *_Nonnull metadata, size_t start, size_t length)
{
    if (metadata->key_count == note_metadata_max_keys)
        return fail(metadata, NOTE_METADATA_LIMIT);
    for (size_t index = 0; index < metadata->key_count; ++index)
        if (metadata->keys[index].length == length &&
            memcmp(metadata->source + metadata->keys[index].start, metadata->source + start,
                   length) == 0)
            return fail(metadata, NOTE_METADATA_MALFORMED);
    metadata->keys[metadata->key_count].start = start;
    metadata->keys[metadata->key_count++].length = length;
    return true;
}

static bool scalar_result(struct note_metadata *_Nonnull metadata,
                          enum metadata_scalar_outcome outcome)
{
    switch (outcome)
    {
    case METADATA_SCALAR_READY:
        return true;
    case METADATA_SCALAR_MALFORMED:
        return fail(metadata, NOTE_METADATA_MALFORMED);
    case METADATA_SCALAR_UNSUPPORTED:
        return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    case METADATA_SCALAR_OUT_OF_MEMORY:
        return no_memory(metadata);
    }
    return false;
}

static bool remember_tag(struct note_metadata *_Nonnull metadata,
                         const struct metadata_scalar *_Nonnull scalar, size_t token,
                         size_t line_start)
{
    if (metadata->item_count == note_tags_max_count)
        return fail(metadata, NOTE_METADATA_LIMIT);
    if (!metadata_scalar_is_string(scalar))
        return fail(metadata, NOTE_METADATA_INVALID_TAG);
    size_t index = metadata->item_count;
    enum note_tag_outcome outcome =
        note_tag_create(metadata_scalar_bytes(scalar), metadata_scalar_length(scalar),
                        &metadata->items[index].name);
    if (outcome == NOTE_TAG_OUT_OF_MEMORY)
        return no_memory(metadata);
    if (outcome != NOTE_TAG_READY)
        return fail(metadata, NOTE_METADATA_INVALID_TAG);
    metadata->items[index].start = line_start;
    metadata->items[index].token = token;
    metadata->items[index].token_end = token + metadata_scalar_consumed(scalar);
    ++metadata->item_count;
    return true;
}

constexpr size_t boolean_spellings = 3;

static bool spelled(const struct metadata_scalar *_Nonnull scalar,
                    const char *_Nonnull const *_Nonnull words)
{
    for (size_t index = 0; index < boolean_spellings; ++index)
        if (metadata_scalar_length(scalar) == strlen(words[index]) &&
            memcmp(metadata_scalar_bytes(scalar), words[index], strlen(words[index])) == 0)
            return true;
    return false;
}

/* The YAML 1.2 core schema booleans; a quoted "true" is a string, not the mark. */
static bool says_true(const struct metadata_scalar *_Nonnull scalar)
{
    static const char *const yes[boolean_spellings] = {"true", "True", "TRUE"};
    return !metadata_scalar_is_string(scalar) && spelled(scalar, yes);
}

static void remember_tasks(struct note_metadata *_Nonnull metadata,
                           const struct metadata_scalar *_Nonnull scalar, size_t token)
{
    static const char *const no[boolean_spellings] = {"false", "False", "FALSE"};
    if (metadata_scalar_is_string(scalar))
        return;
    if (says_true(scalar))
        metadata->tasks = TASKS_ON;
    else if (spelled(scalar, no))
        metadata->tasks = TASKS_OFF;
    else
        return;
    metadata->tasks_value = token;
    metadata->tasks_value_end = token + metadata_scalar_consumed(scalar);
}

static bool scalar(struct note_metadata *_Nonnull metadata, struct markdown_line line,
                   size_t *_Nonnull at, bool flow)
{
    struct metadata_scalar *_Nullable value = nullptr;
    enum metadata_scalar_outcome outcome =
        metadata_scalar_create(line.bytes + *at, line.length - *at,
                               flow ? METADATA_SCALAR_FLOW : METADATA_SCALAR_BLOCK, &value);
    if (!scalar_result(metadata, outcome))
        return false;
    size_t line_start = (size_t)(line.bytes - metadata->source);
    /* Only the one-line value of the key itself; items of a sequence are not the mark. */
    if (metadata->collect_tasks && !flow && metadata->block == BLOCK_NONE)
        remember_tasks(metadata, value, line_start + *at);
    if (metadata->collect_archive && !flow && metadata->block == BLOCK_NONE)
        metadata->archived = says_true(value);
    bool accepted =
        !metadata->collect_tags || remember_tag(metadata, value, line_start + *at, line_start);
    if (accepted && metadata->collect_tags)
        metadata->items[metadata->item_count - 1].end = line.next;
    *at += metadata_scalar_consumed(value);
    metadata_scalar_destroy(value);
    return accepted;
}

static bool tail(struct note_metadata *_Nonnull metadata, struct markdown_line line, size_t at)
{
    size_t end = separation(line, at);
    bool comment = end > at && end < line.length && line.bytes[end] == '#';
    return end == line.length || comment || fail(metadata, NOTE_METADATA_MALFORMED);
}

static bool flow_end(struct note_metadata *_Nonnull metadata, struct markdown_line line, size_t at)
{
    if (metadata->collect_tags)
        metadata->tag_end = (size_t)(line.bytes - metadata->source) + at + 1;
    return tail(metadata, line, at + 1);
}

static bool flow_item(struct note_metadata *_Nonnull metadata, struct markdown_line line,
                      size_t *_Nonnull at)
{
    if (!scalar(metadata, line, at, true))
        return false;
    *at = separation(line, *at);
    if (*at == line.length)
        return fail(metadata, NOTE_METADATA_MALFORMED);
    if (line.bytes[*at] == ']')
        return true;
    return line.bytes[(*at)++] == ',' || fail(metadata, NOTE_METADATA_MALFORMED);
}

static bool flow_sequence(struct note_metadata *_Nonnull metadata, struct markdown_line line,
                          size_t at)
{
    ++at;
    for (;;)
    {
        at = separation(line, at);
        if (at == line.length)
            return fail(metadata, NOTE_METADATA_MALFORMED);
        if (line.bytes[at] == ']')
            return flow_end(metadata, line, at);
        if (!flow_item(metadata, line, &at))
            return false;
    }
}

static bool block_scalar(struct note_metadata *_Nonnull metadata, struct markdown_line line,
                         size_t at)
{
    bool chomp = false;
    bool indentation = false;
    ++at;
    while (at < line.length && !space(line.bytes[at]))
    {
        char byte = line.bytes[at++];
        if ((byte == '+' || byte == '-') && !chomp)
            chomp = true;
        else if (byte >= '1' && byte <= '9' && !indentation)
        {
            metadata->indent = (size_t)(byte - '0');
            indentation = true;
        }
        else
            return fail(metadata, NOTE_METADATA_MALFORMED);
    }
    metadata->block = BLOCK_SCALAR;
    return tail(metadata, line, at);
}

static bool value(struct note_metadata *_Nonnull metadata, struct markdown_line line, size_t at)
{
    if (at == line.length || line.bytes[at] == '#')
    {
        metadata->block = BLOCK_SEQUENCE;
        return true;
    }
    if (line.bytes[at] == '[')
    {
        if (metadata->collect_tags)
            metadata->style = TAGS_FLOW;
        return flow_sequence(metadata, line, at);
    }
    if (metadata->collect_tags)
        return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    if (line.bytes[at] == '|' || line.bytes[at] == '>')
        return block_scalar(metadata, line, at);
    return scalar(metadata, line, &at, false) && tail(metadata, line, at);
}

static bool mapping(struct note_metadata *_Nonnull metadata, struct markdown_line line)
{
    size_t key = key_length(line);
    size_t at = separation(line, key);
    if (key == 0 || at == line.length || line.bytes[at] != ':')
        return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    ++at;
    if (at < line.length && !space(line.bytes[at]))
        return fail(metadata, NOTE_METADATA_MALFORMED);
    if (!store_key(metadata, (size_t)(line.bytes - metadata->source), key))
        return false;
    metadata->block = BLOCK_NONE;
    metadata->indent = 0;
    metadata->collect_tags = key == 4 && memcmp(line.bytes, "tags", 4) == 0;
    metadata->collect_tasks = key == 5 && memcmp(line.bytes, "tasks", 5) == 0;
    if (metadata->collect_tasks)
        metadata->tasks = TASKS_UNREADABLE;
    metadata->collect_archive = key == 7 && memcmp(line.bytes, "archive", 7) == 0;
    at = separation(line, at);
    if (metadata->collect_tags)
    {
        metadata->style = TAGS_BLOCK;
        metadata->tag_start = (size_t)(line.bytes - metadata->source);
        metadata->tag_value = metadata->tag_start + at;
        metadata->tag_end = line.next;
    }
    return value(metadata, line, at);
}

static bool sequence_line(struct note_metadata *_Nonnull metadata, struct markdown_line line)
{
    if (metadata->indent == 0)
        metadata->indent = line.content;
    if (line.content != metadata->indent || line.length - line.content < 2 ||
        line.bytes[line.content] != '-' || !space(line.bytes[line.content + 1]))
        return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    size_t at = separation(line, line.content + 1);
    if (!scalar(metadata, line, &at, false) || !tail(metadata, line, at))
        return false;
    if (metadata->collect_tags)
    {
        metadata->tag_indent = metadata->indent;
        metadata->tag_end = line.next;
    }
    return true;
}

static bool indented(struct note_metadata *_Nonnull metadata, struct markdown_line line)
{
    for (size_t at = 0; at < line.content; ++at)
        if (line.bytes[at] != ' ')
            return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    switch (metadata->block)
    {
    case BLOCK_NONE:
        return fail(metadata, NOTE_METADATA_UNSUPPORTED);
    case BLOCK_SEQUENCE:
        return sequence_line(metadata, line);
    case BLOCK_SCALAR:
        if (metadata->indent == 0)
            metadata->indent = line.content;
        return (line.content >= metadata->indent &&
                metadata_scalar_printable(line.bytes, line.length)) ||
               fail(metadata, NOTE_METADATA_MALFORMED);
    }
    return false;
}

static bool line_bounds(struct note_metadata *_Nonnull metadata, struct markdown_line line)
{
    if (line.next > note_metadata_max_bytes)
        return fail(metadata, NOTE_METADATA_LIMIT);
    return metadata_scalar_printable(line.bytes, line.length) ||
           fail(metadata, NOTE_METADATA_MALFORMED);
}

static bool scalar_header_content(struct note_metadata *_Nonnull metadata,
                                  struct markdown_line line)
{
    bool comment = line.bytes[line.content] == '#';
    if (comment && (line.content == 0 || line.content < metadata->indent))
    {
        metadata->block = BLOCK_NONE;
        return true;
    }
    return line.content == 0 ? mapping(metadata, line) : indented(metadata, line);
}

static bool header_content(struct note_metadata *_Nonnull metadata, struct markdown_line line)
{
    if (metadata->block == BLOCK_SCALAR && line.content != line.length)
        return scalar_header_content(metadata, line);
    if (ignored(line))
        return true;
    return line.content == 0 ? mapping(metadata, line) : indented(metadata, line);
}

static bool read_header(struct note_metadata *_Nonnull metadata, size_t cursor)
{
    size_t length = bounded_length(metadata);
    while (cursor < length)
    {
        struct markdown_line line = markdown_line_read(metadata->source, length, cursor);
        if (!line_bounds(metadata, line))
            return false;
        if (delimiter(line))
        {
            metadata->closing = cursor;
            metadata->body = line.next;
            return true;
        }
        cursor = line.next;
        if (!header_content(metadata, line))
            return false;
    }
    return fail(metadata,
                length > note_metadata_max_bytes ? NOTE_METADATA_LIMIT : NOTE_METADATA_MALFORMED);
}

static void keys_destroy(struct note_metadata *_Nonnull metadata)
{
    free(metadata->keys);
    metadata->keys = nullptr;
}

static bool prepare_header(struct note_metadata *_Nonnull metadata)
{
    metadata->keys = calloc(note_metadata_max_keys, sizeof *metadata->keys);
    metadata->items = calloc(note_tags_max_count, sizeof *metadata->items);
    return metadata->keys != nullptr && metadata->items != nullptr;
}

static bool finish_tags(struct note_metadata *_Nonnull metadata)
{
    const struct note_tag *_Nonnull names[note_tags_max_count];
    for (size_t index = 0; index < metadata->item_count; ++index)
        names[index] = metadata->items[index].name;
    struct note_tags *_Nullable tags = nullptr;
    if (note_tags_create(names, metadata->item_count, &tags) != NOTE_TAGS_READY)
        return false;
    note_tags_destroy(metadata->tags);
    metadata->tags = tags;
    return true;
}

enum note_metadata_outcome note_metadata_create(const char *_Nonnull source, size_t length,
                                                struct note_metadata *_Nullable *_Nonnull out)
{
    struct note_metadata *_Nullable metadata = calloc(1, sizeof *metadata);
    if (metadata == nullptr)
        return NOTE_METADATA_OUT_OF_MEMORY;
    struct note_tags *_Nullable tags = nullptr;
    if (note_tags_empty(&tags) != NOTE_TAGS_READY)
    {
        free(metadata);
        return NOTE_METADATA_OUT_OF_MEMORY;
    }
    metadata->tags = tags;
    metadata->source = source;
    metadata->length = length;
    size_t cursor = 0;
    if (begins(metadata, &cursor))
    {
        metadata->status = NOTE_METADATA_SUPPORTED;
        bool ready = prepare_header(metadata);
        if (ready && read_header(metadata, cursor))
            ready = finish_tags(metadata);
        if (!ready || metadata->allocation_failed)
        {
            note_metadata_destroy(metadata);
            return NOTE_METADATA_OUT_OF_MEMORY;
        }
        keys_destroy(metadata);
    }
    *out = metadata;
    return NOTE_METADATA_READY;
}

enum note_metadata_status note_metadata_status(const struct note_metadata *_Nonnull metadata)
{
    return metadata->status;
}

bool note_metadata_available(const struct note_metadata *_Nonnull metadata)
{
    switch (metadata->status)
    {
    case NOTE_METADATA_NONE:
    case NOTE_METADATA_SUPPORTED:
        return true;
    case NOTE_METADATA_UNSUPPORTED:
    case NOTE_METADATA_MALFORMED:
    case NOTE_METADATA_LIMIT:
    case NOTE_METADATA_INVALID_TAG:
        return false;
    }
    return false;
}

const struct note_tags *_Nonnull note_metadata_tags(const struct note_metadata *_Nonnull metadata)
{
    return metadata->tags;
}

size_t note_metadata_body(const struct note_metadata *_Nonnull metadata)
{
    return metadata->status == NOTE_METADATA_SUPPORTED ? metadata->body : 0;
}

static const char *_Nonnull line_break(const struct note_metadata *_Nonnull metadata)
{
    for (size_t at = 0; at < metadata->length; ++at)
    {
        if (metadata->source[at] == '\n')
            return "\n";
        if (metadata->source[at] == '\r')
            return at + 1 < metadata->length && metadata->source[at + 1] == '\n' ? "\r\n" : "\r";
    }
    return "\n";
}

static void quoted_tag(struct text_buffer *_Nonnull buffer, const struct note_tag *_Nonnull tag)
{
    const char *_Nonnull bytes = note_tag_bytes(tag);
    text_buffer_append_text(buffer, "\"");
    for (size_t at = 0; at < note_tag_length(tag); ++at)
    {
        if (bytes[at] == '"' || bytes[at] == '\\')
            text_buffer_append_text(buffer, "\\");
        text_buffer_append(buffer, bytes + at, 1);
    }
    text_buffer_append_text(buffer, "\"");
}

static void block_added(const struct note_metadata *_Nonnull metadata,
                        const struct note_tags *_Nonnull desired,
                        struct text_buffer *_Nonnull buffer)
{
    const char *_Nonnull newline = line_break(metadata);
    size_t indent = metadata->tag_indent == 0 ? 2 : metadata->tag_indent;
    for (size_t index = 0; index < note_tags_count(desired); ++index)
    {
        const struct note_tag *_Nonnull tag = note_tags_at(desired, index);
        if (note_tags_contains(metadata->tags, tag))
            continue;
        for (size_t column = 0; column < indent; ++column)
            text_buffer_append_text(buffer, " ");
        text_buffer_append_text(buffer, "- ");
        quoted_tag(buffer, tag);
        text_buffer_append_text(buffer, newline);
    }
}

static void block_changed(const struct note_metadata *_Nonnull metadata,
                          const struct note_tags *_Nonnull desired,
                          struct text_buffer *_Nonnull buffer)
{
    size_t at = metadata->tag_start;
    for (size_t index = 0; index < metadata->item_count; ++index)
    {
        size_t start = metadata->items[index].start;
        text_buffer_append(buffer, metadata->source + at, start - at);
        at = metadata->items[index].end;
        if (note_tags_contains(desired, metadata->items[index].name))
            text_buffer_append(buffer, metadata->source + start, at - start);
    }
    text_buffer_append(buffer, metadata->source + at, metadata->tag_end - at);
    block_added(metadata, desired, buffer);
}

static void flow_changed(const struct note_metadata *_Nonnull metadata,
                         const struct note_tags *_Nonnull desired,
                         struct text_buffer *_Nonnull buffer)
{
    bool first = true;
    text_buffer_append_text(buffer, "[");
    for (size_t index = 0; index < metadata->item_count; ++index)
    {
        if (!note_tags_contains(desired, metadata->items[index].name))
            continue;
        text_buffer_append_text(buffer, first ? "" : ", ");
        size_t start = metadata->items[index].token;
        text_buffer_append(buffer, metadata->source + start,
                           metadata->items[index].token_end - start);
        first = false;
    }
    for (size_t index = 0; index < note_tags_count(desired); ++index)
    {
        const struct note_tag *_Nonnull tag = note_tags_at(desired, index);
        if (note_tags_contains(metadata->tags, tag))
            continue;
        text_buffer_append_text(buffer, first ? "" : ", ");
        quoted_tag(buffer, tag);
        first = false;
    }
    text_buffer_append_text(buffer, "]");
}

static void inserted(const struct note_metadata *_Nonnull metadata,
                     const struct note_tags *_Nonnull desired, struct text_buffer *_Nonnull buffer)
{
    const char *_Nonnull newline = line_break(metadata);
    if (metadata->status == NOTE_METADATA_NONE)
    {
        text_buffer_append_text(buffer, "---");
        text_buffer_append_text(buffer, newline);
    }
    text_buffer_append_text(buffer, "tags:");
    text_buffer_append_text(buffer, newline);
    block_added(metadata, desired, buffer);
    if (metadata->status == NOTE_METADATA_NONE)
    {
        text_buffer_append_text(buffer, "---");
        text_buffer_append_text(buffer, newline);
    }
}

static bool reads(const struct note_metadata *_Nonnull metadata, size_t at,
                  const char *_Nonnull text)
{
    size_t length = strlen(text);
    return at <= metadata->length && metadata->length - at >= length &&
           memcmp(metadata->source + at, text, length) == 0;
}

/* The lines from `tags:` to the closer are the key alone and then its items, nothing between. */
static bool only_tag_lines(const struct note_metadata *_Nonnull metadata)
{
    const char *_Nonnull newline = line_break(metadata);
    size_t at = metadata->tag_start + strlen("tags:");
    if (!reads(metadata, metadata->tag_start, "tags:") || !reads(metadata, at, newline))
        return false;
    at += strlen(newline);
    for (size_t index = 0; index < metadata->item_count; ++index)
    {
        if (metadata->items[index].start != at)
            return false;
        at = metadata->items[index].end;
    }
    return at == metadata->tag_end && at == metadata->closing;
}

/* #1573 / ADR0092: no tag is to stay, and the header is nothing but what Folio writes for tags
 * (the opener, `tags:`, the items, the closer). Then the whole header goes: taking the last tag
 * off gives the note back as it was before the first was put on. A comment, another key, or a
 * body that would itself read as a header keeps the header (with the bare `tags:`). */
static bool header_dropped(const struct note_metadata *_Nonnull metadata,
                           const struct note_tags *_Nonnull desired)
{
    const char *_Nonnull newline = line_break(metadata);
    if (metadata->status != NOTE_METADATA_SUPPORTED || metadata->style != TAGS_BLOCK ||
        note_tags_count(desired) != 0)
        return false;
    if (!reads(metadata, 0, "---") || !reads(metadata, strlen("---"), newline) ||
        metadata->tag_start != strlen("---") + strlen(newline))
        return false;
    return only_tag_lines(metadata) && !reads(metadata, metadata->body, "---");
}

static struct note_byte_span edit_range(const struct note_metadata *_Nonnull metadata,
                                        const struct note_tags *_Nonnull desired)
{
    if (metadata->status == NOTE_METADATA_NONE)
        return (struct note_byte_span){0, 0};
    if (header_dropped(metadata, desired))
        return (struct note_byte_span){0, metadata->body};
    switch (metadata->style)
    {
    case TAGS_ABSENT:
        return (struct note_byte_span){metadata->closing, metadata->closing};
    case TAGS_BLOCK:
        return (struct note_byte_span){metadata->tag_start, metadata->tag_end};
    case TAGS_FLOW:
        return (struct note_byte_span){metadata->tag_value, metadata->tag_end};
    }
    return (struct note_byte_span){0, 0};
}

/* The whole changed note, not yet checked against what was asked. */
static enum note_tag_edit_outcome patched(const struct note_metadata *_Nonnull metadata,
                                          struct note_byte_span range,
                                          const struct text_buffer *_Nonnull patch,
                                          struct note_text *_Nullable *_Nonnull out)
{
    size_t kept = metadata->length - (range.end - range.start);
    size_t added = text_buffer_length(patch);
    if (kept > persisted_size_limit || added > persisted_size_limit - kept)
        return NOTE_TAG_EDIT_LIMIT;
    struct text_buffer *_Nullable candidate_text = nullptr;
    if (text_buffer_create(&candidate_text) != TEXT_BUFFER_ACCEPTED)
        return NOTE_TAG_EDIT_OUT_OF_MEMORY;
    text_buffer_append(candidate_text, metadata->source, range.start);
    text_buffer_append(candidate_text, text_buffer_bytes(patch), added);
    text_buffer_append(candidate_text, metadata->source + range.end, metadata->length - range.end);
    enum note_tag_edit_outcome outcome = NOTE_TAG_EDIT_OUT_OF_MEMORY;
    if (text_buffer_finish(candidate_text) == TEXT_BUFFER_ACCEPTED &&
        note_text_create(text_buffer_bytes(candidate_text), text_buffer_length(candidate_text),
                         out) == NOTE_TEXT_ACCEPTED)
        outcome = NOTE_TAG_EDIT_READY;
    text_buffer_destroy(candidate_text);
    return outcome;
}

static enum note_tag_edit_outcome rewrite(const struct note_metadata *_Nonnull metadata,
                                          const struct text_buffer *_Nonnull patch,
                                          const struct note_tags *_Nonnull desired,
                                          struct note_text *_Nullable *_Nonnull out)
{
    struct note_text *_Nullable body = nullptr;
    enum note_tag_edit_outcome outcome =
        patched(metadata, edit_range(metadata, desired), patch, &body);
    if (outcome != NOTE_TAG_EDIT_READY)
        return outcome;
    /* Every changed candidate starts with the metadata opener, not a body FEFF; unless the whole
     * header went (#1573), which leaves a note without one. */
    const struct note_metadata *_Nonnull parsed = note_text_metadata(body);
    enum note_metadata_status left =
        header_dropped(metadata, desired) ? NOTE_METADATA_NONE : NOTE_METADATA_SUPPORTED;
    if (parsed->status != left || !note_tags_equal(parsed->tags, desired))
    {
        note_text_destroy(body);
        return NOTE_TAG_EDIT_LIMIT;
    }
    *out = body;
    return outcome;
}

static enum note_tag_edit_outcome native_edit(const struct note_metadata *_Nonnull metadata,
                                              struct note_byte_span range,
                                              const struct text_buffer *_Nonnull patch,
                                              struct replace_edit *_Nullable *_Nonnull out)
{
    struct note_search_span span = {
        note_source_units(metadata->source, range.start, NOTE_SOURCE_PARAGRAPH),
        note_source_units(metadata->source, range.end, NOTE_SOURCE_PARAGRAPH)};
    const char *_Nonnull bytes = text_buffer_bytes(patch);
    size_t length = text_buffer_length(patch);
    struct replace_edit *_Nullable edit = nullptr;
    if (replace_edit_create(span, note_source_units(bytes, length, NOTE_SOURCE_PARAGRAPH), &edit) !=
        REPLACE_EDIT_READY)
        return NOTE_TAG_EDIT_OUT_OF_MEMORY;
    replace_edit_append_source(edit, bytes, length);
    *out = edit;
    return NOTE_TAG_EDIT_READY;
}

static enum note_tag_edit_outcome prepare_patch(const struct note_metadata *_Nonnull metadata,
                                                const struct note_tags *_Nonnull desired,
                                                struct text_buffer *_Nullable *_Nonnull out)
{
    if (metadata->status != NOTE_METADATA_NONE && metadata->status != NOTE_METADATA_SUPPORTED)
        return NOTE_TAG_EDIT_UNAVAILABLE;
    if (note_tags_equal(metadata->tags, desired))
        return NOTE_TAG_EDIT_UNCHANGED;
    struct text_buffer *_Nullable patch = nullptr;
    if (text_buffer_create(&patch) != TEXT_BUFFER_ACCEPTED)
        return NOTE_TAG_EDIT_OUT_OF_MEMORY;
    switch (metadata->style)
    {
    case TAGS_ABSENT:
        inserted(metadata, desired, patch);
        break;
    case TAGS_BLOCK:
        if (!header_dropped(metadata, desired)) /* #1573: else nothing is put in its place */
            block_changed(metadata, desired, patch);
        break;
    case TAGS_FLOW:
        flow_changed(metadata, desired, patch);
        break;
    }
    if (text_buffer_finish(patch) != TEXT_BUFFER_ACCEPTED)
    {
        text_buffer_destroy(patch);
        return NOTE_TAG_EDIT_OUT_OF_MEMORY;
    }
    *out = patch;
    return NOTE_TAG_EDIT_READY;
}

enum note_tag_edit_outcome note_metadata_edit(const struct note_metadata *_Nonnull metadata,
                                              const struct note_tags *_Nonnull desired,
                                              struct replace_edit *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable patch = nullptr;
    enum note_tag_edit_outcome outcome = prepare_patch(metadata, desired, &patch);
    if (outcome != NOTE_TAG_EDIT_READY)
        return outcome;
    struct note_text *_Nullable body = nullptr;
    outcome = rewrite(metadata, patch, desired, &body);
    if (outcome == NOTE_TAG_EDIT_READY)
        outcome = native_edit(metadata, edit_range(metadata, desired), patch, out);
    note_text_destroy(body);
    text_buffer_destroy(patch);
    return outcome;
}

enum note_tag_edit_outcome note_metadata_rewrite(const struct note_metadata *_Nonnull metadata,
                                                 const struct note_tags *_Nonnull desired,
                                                 struct note_text *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable patch = nullptr;
    enum note_tag_edit_outcome outcome = prepare_patch(metadata, desired, &patch);
    if (outcome != NOTE_TAG_EDIT_READY)
        return outcome;
    outcome = rewrite(metadata, patch, desired, out);
    text_buffer_destroy(patch);
    return outcome;
}

enum note_tasks_mark note_metadata_tasks(const struct note_metadata *_Nonnull metadata)
{
    if (!note_metadata_available(metadata))
        return NOTE_TASKS_MARK_UNREADABLE;
    switch (metadata->tasks)
    {
    case TASKS_ABSENT:
    case TASKS_OFF:
        return NOTE_TASKS_MARK_OFF;
    case TASKS_ON:
        return NOTE_TASKS_MARK_ON;
    case TASKS_UNREADABLE:
        return NOTE_TASKS_MARK_UNREADABLE;
    }
    return NOTE_TASKS_MARK_UNREADABLE;
}

bool note_metadata_archived(const struct note_metadata *_Nonnull metadata)
{
    return metadata->archived && note_metadata_available(metadata);
}

static enum note_tasks_edit_outcome tasks_outcome(enum note_tag_edit_outcome outcome)
{
    switch (outcome)
    {
    case NOTE_TAG_EDIT_READY:
        return NOTE_TASKS_EDIT_READY;
    case NOTE_TAG_EDIT_UNCHANGED:
        return NOTE_TASKS_EDIT_UNCHANGED;
    case NOTE_TAG_EDIT_UNAVAILABLE:
        return NOTE_TASKS_EDIT_UNAVAILABLE;
    case NOTE_TAG_EDIT_LIMIT:
        return NOTE_TASKS_EDIT_LIMIT;
    case NOTE_TAG_EDIT_OUT_OF_MEMORY:
        return NOTE_TASKS_EDIT_OUT_OF_MEMORY;
    }
    return NOTE_TASKS_EDIT_OUT_OF_MEMORY;
}

/* Where the mark goes, and what is written there: the token itself, or a new line. */
static struct note_byte_span tasks_patch(const struct note_metadata *_Nonnull metadata,
                                         enum note_tasks_mark desired,
                                         struct text_buffer *_Nonnull patch)
{
    const char *_Nonnull word = desired == NOTE_TASKS_MARK_ON ? "true" : "false";
    if (metadata->tasks != TASKS_ABSENT)
    {
        text_buffer_append_text(patch, word);
        return (struct note_byte_span){metadata->tasks_value, metadata->tasks_value_end};
    }
    const char *_Nonnull newline = line_break(metadata);
    bool header = metadata->status == NOTE_METADATA_SUPPORTED;
    if (!header)
    {
        text_buffer_append_text(patch, "---");
        text_buffer_append_text(patch, newline);
    }
    text_buffer_append_text(patch, "tasks: ");
    text_buffer_append_text(patch, word);
    text_buffer_append_text(patch, newline);
    if (!header)
    {
        text_buffer_append_text(patch, "---");
        text_buffer_append_text(patch, newline);
    }
    return header ? (struct note_byte_span){metadata->closing, metadata->closing}
                  : (struct note_byte_span){0, 0};
}

/* Checked like a tag change: the whole changed note is read again by the same parser and must
 * say what was asked, or nothing is replaced. */
static enum note_tasks_edit_outcome tasks_edit(const struct note_metadata *_Nonnull metadata,
                                               enum note_tasks_mark desired,
                                               struct replace_edit *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable patch = nullptr;
    if (text_buffer_create(&patch) != TEXT_BUFFER_ACCEPTED)
        return NOTE_TASKS_EDIT_OUT_OF_MEMORY;
    struct note_byte_span range = tasks_patch(metadata, desired, patch);
    struct note_text *_Nullable body = nullptr;
    enum note_tag_edit_outcome outcome = NOTE_TAG_EDIT_OUT_OF_MEMORY;
    if (text_buffer_finish(patch) == TEXT_BUFFER_ACCEPTED)
        outcome = patched(metadata, range, patch, &body);
    if (outcome == NOTE_TAG_EDIT_READY && note_metadata_tasks(note_text_metadata(body)) != desired)
        outcome = NOTE_TAG_EDIT_LIMIT;
    if (outcome == NOTE_TAG_EDIT_READY)
        outcome = native_edit(metadata, range, patch, out);
    note_text_destroy(body);
    text_buffer_destroy(patch);
    return tasks_outcome(outcome);
}

static enum note_tasks_edit_outcome tasks_refusal(const struct note_metadata *_Nonnull metadata,
                                                  enum note_tasks_mark desired)
{
    enum note_tasks_mark mark = note_metadata_tasks(metadata);
    if (!note_metadata_available(metadata))
        return NOTE_TASKS_EDIT_UNAVAILABLE;
    if (mark == NOTE_TASKS_MARK_UNREADABLE)
        return NOTE_TASKS_EDIT_UNREADABLE;
    return mark == desired ? NOTE_TASKS_EDIT_UNCHANGED : NOTE_TASKS_EDIT_READY;
}

enum note_tasks_edit_outcome note_metadata_mark_tasks(const struct note_metadata *_Nonnull metadata,
                                                      struct replace_edit *_Nullable *_Nonnull out)
{
    enum note_tasks_edit_outcome refusal = tasks_refusal(metadata, NOTE_TASKS_MARK_ON);
    return refusal == NOTE_TASKS_EDIT_READY ? tasks_edit(metadata, NOTE_TASKS_MARK_ON, out)
                                            : refusal;
}

enum note_tasks_edit_outcome
note_metadata_unmark_tasks(const struct note_metadata *_Nonnull metadata,
                           struct replace_edit *_Nullable *_Nonnull out)
{
    enum note_tasks_edit_outcome refusal = tasks_refusal(metadata, NOTE_TASKS_MARK_OFF);
    return refusal == NOTE_TASKS_EDIT_READY ? tasks_edit(metadata, NOTE_TASKS_MARK_OFF, out)
                                            : refusal;
}

void note_metadata_destroy(struct note_metadata *_Nullable metadata)
{
    if (metadata == nullptr)
        return;
    for (size_t index = 0; index < metadata->item_count; ++index)
        note_tag_destroy(metadata->items[index].name);
    free(metadata->items);
    keys_destroy(metadata);
    note_tags_destroy(metadata->tags);
    free(metadata);
}
