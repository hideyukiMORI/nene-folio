/* #819: saved-catalog scale and the owned UI projection, outside the editor desktop. */
#include "note_tag.h"
#include "note_tags.h"
#include "tag_candidates.h"
#include "tag_candidates_source.h"
#include "tag_catalog.h"
#include "utf8_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool measured;

static void require(bool condition, const char *_Nonnull message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static struct note_tags *_Nonnull source_tags(size_t index)
{
    char name[32];
    require(snprintf(name, sizeof name, "tag-%06zu", index) > 0, "scale name fits");
    struct note_tag *shared = nullptr, *unique = nullptr;
    require(note_tag_create("shared", 6, &shared) == NOTE_TAG_READY &&
                note_tag_create(name, strlen(name), &unique) == NOTE_TAG_READY,
            "validated scale names");
    const struct note_tag *names[] = {shared, unique};
    struct note_tags *tags = nullptr;
    require(note_tags_create(names, 2, &tags) == NOTE_TAGS_READY, "scale source set");
    note_tag_destroy(shared);
    note_tag_destroy(unique);
    return tags;
}

static void phase(const char *_Nonnull name, size_t count, size_t run)
{
    printf("{\"phase\":\"%s\",\"notes\":%zu,\"sample\":%zu}\n", name, count, run);
    require(fflush(stdout) == 0, "publish measurement phase");
    if (measured)
        require(getchar() == '\n', "measurement driver acknowledges the phase");
}

static void project(struct tag_catalog *_Nonnull catalog, size_t count)
{
    struct utf8_text *query = nullptr;
    struct tag_candidates *candidates = nullptr;
    require(utf8_text_create(u"", 0, &query) == UTF8_TEXT_CONVERTED &&
                tag_candidates_create(&candidates) == CANDIDATE_CREATED,
            "projection owners");
    struct tag_candidates_source source = {.catalog = catalog, .query = query, .revision = 1};
    require(tag_candidates_prepare(candidates, &source) == CANDIDATE_CREATED &&
                tag_candidates_count(candidates) == count + 1 &&
                tag_candidates_usage(candidates, 0) == count,
            "all unique names and saved note counts survive projection");
    tag_catalog_destroy(catalog);
    require(strcmp(note_tag_bytes(tag_candidates_tag(candidates, 0)), "shared") == 0,
            "projection retains owned names after catalog release");
    tag_candidates_invalidate(candidates);
    require(!tag_candidates_current(candidates, 1) && tag_candidates_count(candidates) == 0,
            "invalidated projection releases all visible names");
    tag_candidates_destroy(candidates);
    utf8_text_destroy(query);
}

static void sample(const struct note_tags *_Nullable const *_Nonnull notes, size_t count,
                   size_t run)
{
    struct tag_catalog *catalog = nullptr;
    phase("ready", count, run);
    require(tag_catalog_create(notes, count + 1, &catalog) == TAG_CATALOG_READY,
            "completed catalog construction");
    phase("built", count, run);
    require(tag_catalog_count(catalog) == count + 1 && tag_catalog_unavailable(catalog) == 1 &&
                tag_catalog_usage(catalog, 0) == count,
            "scale names, counts and unavailable are exact");
    project(catalog, count);
    phase("released", count, run);
}

static void measure(size_t count)
{
    struct note_tags **owned = calloc(count, sizeof *owned);
    const struct note_tags **notes = calloc(count + 1, sizeof *notes);
    require(owned != nullptr && notes != nullptr, "scale reference arrays");
    for (size_t at = 0; at < count; ++at)
    {
        owned[at] = source_tags(at);
        notes[at] = owned[at];
    }
    for (size_t run = 0; run < 7; ++run)
        sample(notes, count, run);
    for (size_t at = 0; at < count; ++at)
        note_tags_destroy(owned[at]);
    free(owned);
    free(notes);
}

static struct note_tags *_Nonnull named_tags(const char *_Nonnull const *_Nonnull names,
                                             size_t count)
{
    struct note_tag *made[3] = {nullptr, nullptr, nullptr};
    require(count <= 3, "small named set");
    for (size_t at = 0; at < count; ++at)
        require(note_tag_create(names[at], strlen(names[at]), &made[at]) == NOTE_TAG_READY,
                "valid named tag");
    struct note_tags *tags = nullptr;
    require(note_tags_create((const struct note_tag *const *)made, count, &tags) == NOTE_TAGS_READY,
            "named set");
    for (size_t at = 0; at < count; ++at)
        note_tag_destroy(made[at]);
    return tags;
}

static void require_order(const struct tag_candidates *_Nonnull candidates,
                          const char *_Nonnull const *_Nonnull names, size_t count)
{
    require(tag_candidates_count(candidates) == count, "candidate count");
    for (size_t at = 0; at < count; ++at)
        require(strcmp(note_tag_bytes(tag_candidates_tag(candidates, at)), names[at]) == 0,
                "candidate order");
}

/* #1465: after the pinned ones, the most used tag comes first; equal counts keep the name order;
 * a selected name the catalog does not hold counts 0 and comes last. */
static void ordered_by_usage(void)
{
    const char *one[] = {"cat"}, *two[] = {"cat", "ant", "bee"}, *three[] = {"dog", "bee", "cat"};
    const char *chosen[] = {"aaa", "dog"};
    struct note_tags *first = named_tags(one, 1), *second = named_tags(two, 3);
    struct note_tags *third = named_tags(three, 3), *selected = named_tags(chosen, 2);
    const struct note_tags *notes[] = {first, second, third};
    struct tag_catalog *catalog = nullptr;
    struct utf8_text *empty = nullptr, *query = nullptr;
    struct tag_candidates *candidates = nullptr;
    require(tag_catalog_create(notes, 3, &catalog) == TAG_CATALOG_READY &&
                utf8_text_create(u"", 0, &empty) == UTF8_TEXT_CONVERTED &&
                utf8_text_create(u"e", 1, &query) == UTF8_TEXT_CONVERTED &&
                tag_candidates_create(&candidates) == CANDIDATE_CREATED,
            "usage owners");
    struct tag_candidates_source source = {
        .catalog = catalog, .selected = selected, .query = empty, .revision = 1};
    require(tag_candidates_prepare(candidates, &source) == CANDIDATE_CREATED, "usage prepare");
    const char *all[] = {"cat", "bee", "ant", "dog", "aaa"};
    require_order(candidates, all, 5);
    require(tag_candidates_usage(candidates, 0) == 3 && tag_candidates_usage(candidates, 1) == 2 &&
                tag_candidates_usage(candidates, 2) == 1 &&
                tag_candidates_usage(candidates, 3) == 1 &&
                tag_candidates_usage(candidates, 4) == 0,
            "the counts move with their names");
    source.query = query;
    require(tag_candidates_prepare(candidates, &source) == CANDIDATE_CREATED, "usage query");
    const char *some[] = {"aaa", "dog", "bee"};
    require_order(candidates, some, 3);
    require(tag_candidates_pinned(candidates) == 2,
            "the pinned ones keep their own order, ahead of the most used");
    tag_candidates_destroy(candidates);
    utf8_text_destroy(empty);
    utf8_text_destroy(query);
    note_tags_destroy(selected);
    tag_catalog_destroy(catalog);
    note_tags_destroy(first);
    note_tags_destroy(second);
    note_tags_destroy(third);
}

/* #1352: a selected tag outside the query stays first, with its saved count. */
static void pinned_selected(void)
{
    const char *one[] = {"blue"}, *two[] = {"blue", "red"}, *chosen[] = {"blue", "red", "zzz"};
    struct note_tags *first = named_tags(one, 1), *second = named_tags(two, 2);
    const struct note_tags *notes[] = {first, second};
    struct tag_catalog *catalog = nullptr;
    require(tag_catalog_create(notes, 2, &catalog) == TAG_CATALOG_READY, "small catalog");
    struct note_tags *selected = named_tags(chosen, 3);
    struct utf8_text *query = nullptr, *empty = nullptr;
    struct tag_candidates *candidates = nullptr;
    require(utf8_text_create(u"BL", 2, &query) == UTF8_TEXT_CONVERTED &&
                utf8_text_create(u"", 0, &empty) == UTF8_TEXT_CONVERTED &&
                tag_candidates_create(&candidates) == CANDIDATE_CREATED,
            "pinned owners");
    struct tag_candidates_source source = {
        .catalog = catalog, .selected = selected, .query = query, .revision = 1};
    require(tag_candidates_prepare(candidates, &source) == CANDIDATE_CREATED, "pinned prepare");
    const char *pinned[] = {"red", "zzz", "blue"};
    require_order(candidates, pinned, 3);
    require(tag_candidates_pinned(candidates) == 2 && tag_candidates_usage(candidates, 0) == 1 &&
                tag_candidates_usage(candidates, 1) == 0 &&
                tag_candidates_usage(candidates, 2) == 2,
            "selected outside the query come first with their saved counts");
    source.query = empty;
    require(tag_candidates_prepare(candidates, &source) == CANDIDATE_CREATED, "unpinned prepare");
    const char *all[] = {"blue", "red", "zzz"};
    require_order(candidates, all, 3);
    require(tag_candidates_pinned(candidates) == 0, "nothing is pinned without a query");
    tag_candidates_destroy(candidates);
    utf8_text_destroy(query);
    utf8_text_destroy(empty);
    note_tags_destroy(selected);
    tag_catalog_destroy(catalog);
    note_tags_destroy(first);
    note_tags_destroy(second);
}

int main(int argc, char *_Nonnull argv[])
{
    measured = argc == 2 && strcmp(argv[1], "--measure") == 0;
    require(argc == 1 || measured, "optional --measure protocol");
    pinned_selected();
    ordered_by_usage();
    const size_t counts[] = {100, 1000, 10000};
    for (size_t at = 0; at < sizeof counts / sizeof counts[0]; ++at)
        measure(counts[at]);
    return EXIT_SUCCESS;
}
