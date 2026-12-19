#include "visit_trail.h"

#include <stdlib.h>
#include <string.h>

/* 件は、同じ番号の 4 つの並びで持つ（名前は中に写す）。予定の面の件は名前が空で行が 0。 */
struct visit_trail
{
    char categories[visit_trail_limit][visit_trail_name_limit + 1];
    char notes[visit_trail_limit][visit_trail_name_limit + 1];
    size_t lines[visit_trail_limit];
    enum visit_place_kind kinds[visit_trail_limit];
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

static bool same_note(const struct visit_trail *_Nonnull trail, size_t at,
                      const struct visit_place *_Nonnull place)
{
    return trail->kinds[at] == VISIT_PLACE_NOTE &&
           strcmp(trail->categories[at], place->category) == 0 &&
           strcmp(trail->notes[at], place->note) == 0;
}

static bool same_slot(const struct visit_trail *_Nonnull trail, size_t left, size_t right)
{
    return trail->kinds[left] == trail->kinds[right] && trail->lines[left] == trail->lines[right] &&
           strcmp(trail->categories[left], trail->categories[right]) == 0 &&
           strcmp(trail->notes[left], trail->notes[right]) == 0;
}

/* from 番目の件を to 番目へ写す。 */
static void move_slot(struct visit_trail *_Nonnull trail, size_t to, size_t from)
{
    memcpy(trail->categories[to], trail->categories[from], sizeof trail->categories[to]);
    memcpy(trail->notes[to], trail->notes[from], sizeof trail->notes[to]);
    trail->lines[to] = trail->lines[from];
    trail->kinds[to] = trail->kinds[from];
}

static bool valid_place(const struct visit_place *_Nonnull place)
{
    switch (place->kind)
    {
    case VISIT_PLACE_NOTE:
        return valid_name(place->category) && valid_name(place->note) && place->line != 0;
    case VISIT_PLACE_AGENDA:
        return true;
    }
    return false;
}

/* いま居る所が place と同じか（予定の面どうしなら名前と行を見ない）。 */
static bool at_place(const struct visit_trail *_Nonnull trail,
                     const struct visit_place *_Nonnull place)
{
    size_t at = trail->position;
    if (trail->kinds[at] != place->kind)
        return false;
    return place->kind == VISIT_PLACE_AGENDA ||
           (trail->lines[at] == place->line && same_note(trail, at, place));
}

enum visit_trail_outcome visit_trail_visit(struct visit_trail *_Nonnull trail,
                                           const struct visit_place *_Nonnull place)
{
    if (!valid_place(place))
        return VISIT_TRAIL_INVALID;
    if (trail->count > 0)
    {
        if (at_place(trail, place))
            return VISIT_TRAIL_ACCEPTED;
        trail->count = trail->position + 1;
    }
    if (trail->count == visit_trail_limit)
    {
        for (size_t at = 1; at < visit_trail_limit; ++at)
            move_slot(trail, at - 1, at);
        trail->count -= 1;
    }
    size_t at = trail->count;
    bool note = place->kind == VISIT_PLACE_NOTE;
    const char *_Nonnull category = note ? place->category : "";
    const char *_Nonnull name = note ? place->note : "";
    memcpy(trail->categories[at], category, strlen(category) + 1);
    memcpy(trail->notes[at], name, strlen(name) + 1);
    trail->lines[at] = note ? place->line : 0;
    trail->kinds[at] = place->kind;
    trail->position = trail->count++;
    return VISIT_TRAIL_ACCEPTED;
}

void visit_trail_mark(struct visit_trail *_Nonnull trail, size_t line)
{
    if (trail->count > 0 && line > 0 && trail->kinds[trail->position] == VISIT_PLACE_NOTE)
        trail->lines[trail->position] = line;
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
    *out = (struct visit_place){.category = trail->categories[index],
                                .note = trail->notes[index],
                                .line = trail->lines[index],
                                .kind = trail->kinds[index]};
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
        bool merged = kept > 0 && same_slot(trail, kept - 1, at);
        if (keep[at] && !merged)
            move_slot(trail, kept++, at);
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
    bool keep[visit_trail_limit] = {false};
    bool fits = valid_name(to->category) && valid_name(to->note);
    for (size_t at = 0; at < trail->count; ++at)
    {
        bool hit = same_note(trail, at, from);
        keep[at] = !hit || fits;
        if (hit && fits)
        {
            memcpy(trail->categories[at], to->category, strlen(to->category) + 1);
            memcpy(trail->notes[at], to->note, strlen(to->note) + 1);
        }
    }
    compact(trail, keep);
}

void visit_trail_recategorize(struct visit_trail *_Nonnull trail, const char *_Nonnull from,
                              const char *_Nonnull to)
{
    bool keep[visit_trail_limit] = {false};
    bool fits = valid_name(to);
    for (size_t at = 0; at < trail->count; ++at)
    {
        bool hit = trail->kinds[at] == VISIT_PLACE_NOTE && strcmp(trail->categories[at], from) == 0;
        keep[at] = !hit || fits;
        if (hit && fits)
            memcpy(trail->categories[at], to, strlen(to) + 1);
    }
    compact(trail, keep);
}

void visit_trail_forget(struct visit_trail *_Nonnull trail, const struct visit_place *_Nonnull note)
{
    bool keep[visit_trail_limit] = {false};
    for (size_t at = 0; at < trail->count; ++at)
        keep[at] = !same_note(trail, at, note);
    compact(trail, keep);
}

void visit_trail_destroy(struct visit_trail *_Nullable trail)
{
    free(trail);
}
