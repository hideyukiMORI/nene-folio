#include "archive_names.h"

#include <stdlib.h>
#include <string.h>

/* In the order of compare. Each entry's two names are one block (one allocation), which its
 * category's name starts. */
struct archive_names
{
    char *_Nullable blocks[archive_names_limit];
    struct archive_name entries[archive_names_limit];
    size_t count;
};

enum archive_names_outcome archive_names_create(struct archive_names *_Nullable *_Nonnull out)
{
    struct archive_names *_Nullable names = calloc(1, sizeof *names);
    if (names == nullptr)
        return ARCHIVE_NAMES_OUT_OF_MEMORY;
    *out = names;
    return ARCHIVE_NAMES_READY;
}

static int compare(struct archive_name left, struct archive_name right)
{
    int category = strcmp(left.category, right.category);
    return category != 0 ? category : strcmp(left.note, right.note);
}

/* The first entry not before wanted (the count when every entry is before it). */
static size_t place_of(const struct archive_names *_Nonnull names, struct archive_name wanted)
{
    size_t low = 0;
    size_t high = names->count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        if (compare(names->entries[middle], wanted) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static bool holds(const struct archive_names *_Nonnull names, size_t place,
                  struct archive_name wanted)
{
    return place < names->count && compare(names->entries[place], wanted) == 0;
}

static bool valid_name(const char *_Nonnull name)
{
    size_t length = strlen(name);
    return length > 0 && length <= archive_names_name_limit;
}

/* Puts the block holding both names (the category's of category_size bytes first) at place. */
static void insert(struct archive_names *_Nonnull names, size_t place, char *_Nonnull block,
                   size_t category_size)
{
    size_t after = names->count - place;
    memmove(&names->blocks[place + 1], &names->blocks[place], after * sizeof names->blocks[0]);
    memmove(&names->entries[place + 1], &names->entries[place], after * sizeof names->entries[0]);
    names->blocks[place] = block;
    names->entries[place] = (struct archive_name){.category = block, .note = block + category_size};
    names->count += 1;
}

enum archive_names_outcome archive_names_add(struct archive_names *_Nonnull names,
                                             struct archive_name added)
{
    if (!valid_name(added.category) || !valid_name(added.note))
        return ARCHIVE_NAMES_INVALID_NAME;
    size_t place = place_of(names, added);
    if (holds(names, place, added))
        return ARCHIVE_NAMES_KEPT;
    if (names->count == archive_names_limit)
        return ARCHIVE_NAMES_FULL;
    size_t category = strlen(added.category) + 1;
    size_t note = strlen(added.note) + 1;
    char *_Nullable block = malloc(category + note);
    if (block == nullptr)
        return ARCHIVE_NAMES_OUT_OF_MEMORY;
    memcpy(block, added.category, category);
    memcpy(block + category, added.note, note);
    insert(names, place, block, category);
    return ARCHIVE_NAMES_READY;
}

enum archive_names_outcome archive_names_copy(const struct archive_names *_Nullable source,
                                              struct archive_names *_Nullable *_Nonnull out)
{
    struct archive_names *_Nullable copied = nullptr;
    enum archive_names_outcome outcome = archive_names_create(&copied);
    size_t count = source == nullptr ? 0 : source->count;
    for (size_t at = 0; outcome == ARCHIVE_NAMES_READY && at < count; ++at)
        outcome = archive_names_add(copied, source->entries[at]);
    if (outcome != ARCHIVE_NAMES_READY)
    {
        archive_names_destroy(copied);
        return outcome;
    }
    *out = copied;
    return ARCHIVE_NAMES_READY;
}

void archive_names_remove(struct archive_names *_Nonnull names, struct archive_name removed)
{
    size_t place = place_of(names, removed);
    if (!holds(names, place, removed))
        return;
    free(names->blocks[place]);
    size_t after = names->count - place - 1;
    memmove(&names->blocks[place], &names->blocks[place + 1], after * sizeof names->blocks[0]);
    memmove(&names->entries[place], &names->entries[place + 1], after * sizeof names->entries[0]);
    names->count -= 1;
}

bool archive_names_contains(const struct archive_names *_Nonnull names, struct archive_name wanted)
{
    return holds(names, place_of(names, wanted), wanted);
}

size_t archive_names_count(const struct archive_names *_Nonnull names)
{
    return names->count;
}

struct archive_name archive_names_at(const struct archive_names *_Nonnull names, size_t index)
{
    return names->entries[index];
}

bool archive_names_equal(const struct archive_names *_Nonnull left,
                         const struct archive_names *_Nonnull right)
{
    if (left->count != right->count)
        return false;
    for (size_t at = 0; at < left->count; ++at)
        if (compare(left->entries[at], right->entries[at]) != 0)
            return false;
    return true;
}

void archive_names_destroy(struct archive_names *_Nullable names)
{
    if (names == nullptr)
        return;
    for (size_t at = 0; at < names->count; ++at)
        free(names->blocks[at]);
    free(names);
}
