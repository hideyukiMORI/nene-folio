#include "markdown_outline.h"
#include "folio_contrast.h"
#include "folio_language.h"
#include "markdown_blocks.h"
#include "markdown_media.h"
#include "markdown_source_map.h"
#include "note_text.h"
#include "text_buffer.h"
#include <stdlib.h>
#include <string.h>

struct markdown_outline
{
    const struct note_text *_Nonnull text;
    struct markdown_source_map *_Nullable map; /* absent only while it is being made */
};

/* The reading view's traversal, for its source map only. */
static enum markdown_rtf_outcome traverse(const struct note_text *_Nonnull text,
                                          struct markdown_source_map *_Nullable *_Nonnull out)
{
    struct text_buffer *_Nullable scratch = nullptr;
    struct markdown_media *_Nullable media = nullptr;
    struct markdown_source_map *_Nullable map = nullptr;
    enum markdown_rtf_outcome outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    if (text_buffer_create(&scratch) == TEXT_BUFFER_ACCEPTED &&
        markdown_media_create(note_text_bytes(text), &media) == IMAGE_READY &&
        markdown_source_map_create(&map) == MARKDOWN_RTF_CONVERTED)
        outcome = markdown_blocks_render(
            (struct markdown_render){scratch, media, 22, nullptr}, text,
            (struct markdown_blocks_options){
                .language = FOLIO_LANGUAGE_EN, .contrast = FOLIO_CONTRAST_STANDARD, .map = map});
    /* The drawn text is thrown away, but a failure to grow it is still a failure (#1517: every
     * allocation that fails is reported, as the collection's tests require). */
    if (outcome == MARKDOWN_RTF_CONVERTED && text_buffer_finish(scratch) != TEXT_BUFFER_ACCEPTED)
        outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    text_buffer_destroy(scratch);
    markdown_media_destroy(media);
    if (outcome != MARKDOWN_RTF_CONVERTED)
    {
        markdown_source_map_destroy(map);
        return outcome;
    }
    *out = map;
    return MARKDOWN_RTF_CONVERTED;
}

enum markdown_rtf_outcome markdown_outline_create(const struct note_text *_Nonnull text,
                                                  struct markdown_outline *_Nullable *_Nonnull out)
{
    struct markdown_outline *_Nullable outline = calloc(1, sizeof *outline);
    if (outline == nullptr)
        return MARKDOWN_RTF_OUT_OF_MEMORY;
    outline->text = text;
    enum markdown_rtf_outcome outcome = traverse(text, &outline->map);
    if (outcome != MARKDOWN_RTF_CONVERTED)
    {
        free(outline);
        return outcome;
    }
    *out = outline;
    return MARKDOWN_RTF_CONVERTED;
}

const struct markdown_source_map *_Nonnull markdown_outline_map(
    const struct markdown_outline *_Nonnull outline)
{
    return outline->map;
}

static bool footnote_list(enum markdown_source_kind kind)
{
    switch (kind)
    {
    case MARKDOWN_SOURCE_SEPARATOR:
    case MARKDOWN_SOURCE_FOOTNOTE:
        return true;
    case MARKDOWN_SOURCE_PARAGRAPH:
    case MARKDOWN_SOURCE_HEADING:
    case MARKDOWN_SOURCE_CODE_HEADER:
    case MARKDOWN_SOURCE_CODE_LINE:
    case MARKDOWN_SOURCE_CODE_END:
    case MARKDOWN_SOURCE_DIAGRAM:
    case MARKDOWN_SOURCE_RULE:
    case MARKDOWN_SOURCE_TABLE_ROW:
    case MARKDOWN_SOURCE_LITERAL_ROW:
    case MARKDOWN_SOURCE_DEFINITION:
        return false;
    }
    return false;
}

/* The next compared block of the part from entry *at, *at moved past it; false at the end. `cut` is
 * the first span left out that does not end before it. */
static bool next_block(struct markdown_outline_part part, size_t *_Nonnull at, size_t *_Nonnull cut,
                       struct markdown_source_entry *_Nonnull out)
{
    const struct markdown_source_map *_Nonnull map = markdown_outline_map(part.outline);
    while (*at < markdown_source_map_count(map))
    {
        struct markdown_source_entry entry = markdown_source_map_at(map, (*at)++);
        if (footnote_list(entry.kind))
            continue;
        while (*cut < part.count && part.left_out[*cut].end <= entry.begin)
            ++*cut;
        if (*cut < part.count && part.left_out[*cut].start <= entry.begin)
            continue;
        *out = entry;
        return true;
    }
    return false;
}

bool markdown_outline_same(struct markdown_outline_part one, struct markdown_outline_part other)
{
    const char *_Nonnull left = note_text_bytes(one.outline->text);
    const char *_Nonnull right = note_text_bytes(other.outline->text);
    size_t at[2] = {0, 0};
    size_t cut[2] = {0, 0};
    struct markdown_source_entry a = {.item = markdown_source_none};
    struct markdown_source_entry b = {.item = markdown_source_none};
    while (next_block(one, &at[0], &cut[0], &a))
    {
        if (!next_block(other, &at[1], &cut[1], &b) || a.kind != b.kind ||
            (a.item == markdown_source_none) != (b.item == markdown_source_none) ||
            a.end - a.begin != b.end - b.begin ||
            memcmp(left + a.begin, right + b.begin, a.end - a.begin) != 0)
            return false;
    }
    return !next_block(other, &at[1], &cut[1], &b);
}

void markdown_outline_destroy(struct markdown_outline *_Nullable outline)
{
    if (outline == nullptr)
        return;
    markdown_source_map_destroy(outline->map);
    free(outline);
}
