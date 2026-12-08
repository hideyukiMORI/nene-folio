#include "bookmark_view.h"

#include "ascii_fold.h"

#include <stdlib.h>
#include <string.h>

struct bookmark_view
{
    struct bookmark_view_row rows[2 * bookmark_list_limit];
    size_t count;
    size_t entries;
};

static bool matches(const struct bookmark_entry *_Nonnull entry, const char *_Nonnull query)
{
    size_t length = strlen(query);
    return ascii_fold_contains(entry->text, query, length) ||
           ascii_fold_contains(entry->note, query, length) ||
           ascii_fold_contains(entry->category, query, length);
}

static bool same_note(const struct bookmark_entry *_Nonnull left,
                      const struct bookmark_entry *_Nonnull right)
{
    return strcmp(left->category, right->category) == 0 && strcmp(left->note, right->note) == 0;
}

/* index の件を、first から始まる組の中へ、行番号の順で入れる。 */
static void place(struct bookmark_view *_Nonnull view, const struct bookmark_list *_Nonnull list,
                  size_t first, size_t index)
{
    struct bookmark_entry added = {.category = "", .note = "", .line = 0, .text = ""};
    (void)bookmark_list_at(list, index, &added);
    size_t at = view->count;
    while (at > first)
    {
        struct bookmark_entry before = {.category = "", .note = "", .line = 0, .text = ""};
        (void)bookmark_list_at(list, view->rows[at - 1].index, &before);
        if (before.line <= added.line)
            break;
        view->rows[at] = view->rows[at - 1];
        --at;
    }
    view->rows[at] = (struct bookmark_view_row){.heading = false, .index = index};
    ++view->count;
    ++view->entries;
}

/* lead の件のノートの組（見出しの行と、合う件の全部）を足す。taken は、もう組に入れた件。 */
static void group(struct bookmark_view *_Nonnull view, const struct bookmark_list *_Nonnull list,
                  size_t lead, bool taken[_Nonnull static bookmark_list_limit])
{
    struct bookmark_entry head = {.category = "", .note = "", .line = 0, .text = ""};
    (void)bookmark_list_at(list, lead, &head);
    view->rows[view->count++] = (struct bookmark_view_row){.heading = true, .index = lead};
    size_t first = view->count;
    for (size_t index = lead; index < bookmark_list_count(list); ++index)
    {
        struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
        if (taken[index] || !bookmark_list_at(list, index, &entry) || !same_note(&head, &entry))
            continue;
        taken[index] = true;
        place(view, list, first, index);
    }
}

enum bookmark_list_outcome bookmark_view_create(const struct bookmark_list *_Nonnull list,
                                                const char *_Nonnull query,
                                                struct bookmark_view *_Nullable *_Nonnull out)
{
    struct bookmark_view *_Nullable view = calloc(1, sizeof *view);
    if (view == nullptr)
        return BOOKMARK_LIST_OUT_OF_MEMORY;
    bool taken[bookmark_list_limit] = {false};
    for (size_t index = 0; index < bookmark_list_count(list); ++index)
    {
        struct bookmark_entry entry = {.category = "", .note = "", .line = 0, .text = ""};
        if (!bookmark_list_at(list, index, &entry) || !matches(&entry, query))
            taken[index] = true; /* 絞り込みに合わない件は、どの組にも入れない */
    }
    for (size_t index = 0; index < bookmark_list_count(list); ++index)
    {
        if (!taken[index])
            group(view, list, index, taken);
    }
    *out = view;
    return BOOKMARK_LIST_ACCEPTED;
}

size_t bookmark_view_count(const struct bookmark_view *_Nonnull view)
{
    return view->count;
}

size_t bookmark_view_entries(const struct bookmark_view *_Nonnull view)
{
    return view->entries;
}

bool bookmark_view_at(const struct bookmark_view *_Nonnull view, size_t row,
                      struct bookmark_view_row *_Nonnull out)
{
    if (row >= view->count)
        return false;
    *out = view->rows[row];
    return true;
}

bool bookmark_view_row_of(const struct bookmark_view *_Nonnull view, size_t index,
                          size_t *_Nonnull row)
{
    for (size_t at = 0; at < view->count; ++at)
    {
        if (!view->rows[at].heading && view->rows[at].index == index)
        {
            *row = at;
            return true;
        }
    }
    return false;
}

void bookmark_view_destroy(struct bookmark_view *_Nullable view)
{
    free(view);
}
