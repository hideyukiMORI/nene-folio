#include "visit_trail.h"

#include <stdlib.h>
#include <string.h>

struct visit_slot
{
    char category[visit_trail_name_limit + 1];
    char note[visit_trail_name_limit + 1];
    size_t line;
};

struct visit_trail
{
    struct visit_slot slots[visit_trail_limit];
    size_t count;
    size_t position;
};

enum visit_trail_outcome visit_trail_create(struct visit_trail *_Nullable *_Nonnull out)
{
    struct visit_trail *_Nullable trail = calloc(1, sizeof *trail);
    if (trail == nullptr)
        return VISIT_TRAIL_OUT_OF_MEMORY;
    *out = trail;
    return VISIT_TRAIL_ACCEPTED;
}

static bool valid_name(const char *_Nonnull name)
{
    size_t length = strlen(name);
    return length > 0 && length <= visit_trail_name_limit;
}

static bool same_note(const struct visit_slot *_Nonnull slot,
                      const struct visit_place *_Nonnull place)
{
    return strcmp(slot->category, place->category) == 0 && strcmp(slot->note, place->note) == 0;
}

static bool same_slot(const struct visit_slot *_Nonnull left,
                      const struct visit_slot *_Nonnull right)
{
    return left->line == right->line && strcmp(left->category, right->category) == 0 &&
           strcmp(left->note, right->note) == 0;
}

static void fill(struct visit_slot *_Nonnull slot, const char *_Nonnull category,
                 const char *_Nonnull note)
{
    memcpy(slot->category, category, strlen(category) + 1);
    memcpy(slot->note, note, strlen(note) + 1);
}

enum visit_trail_outcome visit_trail_visit(struct visit_trail *_Nonnull trail,
                                           const struct visit_place *_Nonnull place)
{
    if (!valid_name(place->category) || !valid_name(place->note) || place->line == 0)
        return VISIT_TRAIL_INVALID;
    if (trail->count > 0)
    {
        const struct visit_slot *_Nonnull here = &trail->slots[trail->position];
        if (here->line == place->line && same_note(here, place))
            return VISIT_TRAIL_ACCEPTED;
        trail->count = trail->position + 1;
    }
    if (trail->count == visit_trail_limit)
    {
        memmove(&trail->slots[0], &trail->slots[1],
                (visit_trail_limit - 1) * sizeof trail->slots[0]);
        trail->count -= 1;
    }
    struct visit_slot *_Nonnull slot = &trail->slots[trail->count];
    fill(slot, place->category, place->note);
    slot->line = place->line;
    trail->position = trail->count++;
    return VISIT_TRAIL_ACCEPTED;
}

void visit_trail_mark(struct visit_trail *_Nonnull trail, size_t line)
{
    if (trail->count > 0 && line > 0)
        trail->slots[trail->position].line = line;
}

size_t visit_trail_count(const struct visit_trail *_Nonnull trail)
{
    return trail->count;
}

size_t visit_trail_position(const struct visit_trail *_Nonnull trail)
{
    return trail->position;
}

bool visit_trail_at(const struct visit_trail *_Nonnull trail, size_t index,
                    struct visit_place *_Nonnull out)
{
    if (index >= trail->count)
        return false;
    const struct visit_slot *_Nonnull slot = &trail->slots[index];
    *out = (struct visit_place){.category = slot->category, .note = slot->note, .line = slot->line};
    return true;
}

/* direction の側の隣の番号。無ければ false。 */
static bool neighbour(const struct visit_trail *_Nonnull trail, enum visit_direction direction,
                      size_t *_Nonnull index)
{
    switch (direction)
    {
    case VISIT_BACK:
        if (trail->position == 0)
            return false;
        *index = trail->position - 1;
        return true;
    case VISIT_FORWARD:
        break;
    }
    *index = trail->position + 1;
    return *index < trail->count;
}

bool visit_trail_peek(const struct visit_trail *_Nonnull trail, enum visit_direction direction,
                      struct visit_place *_Nonnull out)
{
    size_t index = 0;
    return neighbour(trail, direction, &index) && visit_trail_at(trail, index, out);
}

void visit_trail_step(struct visit_trail *_Nonnull trail, enum visit_direction direction)
{
    size_t index = 0;
    if (neighbour(trail, direction, &index))
        trail->position = index;
}

/* keep が false の件を捨て、隣り合って同じ所になった件を 1 つにまとめる。いま居る所は、残った件の
 * うち、元のいま居る所か、それより古い側でいちばん近い件（無ければ先頭）。 */
static void compact(struct visit_trail *_Nonnull trail, const bool *_Nonnull keep)
{
    size_t kept = 0;
    size_t position = 0;
    for (size_t at = 0; at < trail->count; ++at)
    {
        bool merged = kept > 0 && same_slot(&trail->slots[kept - 1], &trail->slots[at]);
        if (keep[at] && !merged)
            trail->slots[kept++] = trail->slots[at];
        if (at <= trail->position && kept > 0)
            position = kept - 1;
    }
    trail->count = kept;
    trail->position = position;
}

void visit_trail_retarget(struct visit_trail *_Nonnull trail,
                          const struct visit_place *_Nonnull from,
                          const struct visit_place *_Nonnull to)
{
    bool keep[visit_trail_limit];
    bool fits = valid_name(to->category) && valid_name(to->note);
    for (size_t at = 0; at < trail->count; ++at)
    {
        bool hit = same_note(&trail->slots[at], from);
        keep[at] = !hit || fits;
        if (hit && fits)
            fill(&trail->slots[at], to->category, to->note);
    }
    compact(trail, keep);
}

void visit_trail_recategorize(struct visit_trail *_Nonnull trail, const char *_Nonnull from,
                              const char *_Nonnull to)
{
    bool keep[visit_trail_limit];
    bool fits = valid_name(to);
    for (size_t at = 0; at < trail->count; ++at)
    {
        bool hit = strcmp(trail->slots[at].category, from) == 0;
        keep[at] = !hit || fits;
        if (hit && fits)
            memcpy(trail->slots[at].category, to, strlen(to) + 1);
    }
    compact(trail, keep);
}

void visit_trail_forget(struct visit_trail *_Nonnull trail, const struct visit_place *_Nonnull note)
{
    bool keep[visit_trail_limit];
    for (size_t at = 0; at < trail->count; ++at)
        keep[at] = !same_note(&trail->slots[at], note);
    compact(trail, keep);
}

void visit_trail_destroy(struct visit_trail *_Nullable trail)
{
    free(trail);
}
