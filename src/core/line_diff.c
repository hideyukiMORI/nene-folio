#include "line_diff.h"

#include "line_diff_text.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

constexpr size_t sides = 2;
constexpr size_t old_side = 0;
constexpr size_t new_side = 1;

/* 結果（rows・count・changes）と、作る間だけ使う作業の場所。作業の場所は作り終えたら手放す。 */
struct line_diff
{
    struct line_diff_row *_Nullable rows;
    size_t count;
    size_t changes;
    const char *_Nonnull text[sides];
    size_t *_Nullable starts[sides];
    size_t *_Nullable lengths[sides];
    size_t lines[sides];
    size_t head;        /* 先頭の同じ行の数 */
    size_t span[sides]; /* 先頭と末尾の同じ行を外した残りの行数 */
    uint16_t *_Nullable table;
};

static size_t count_lines(const struct line_diff_text *_Nonnull text)
{
    size_t count = 0;
    for (size_t at = 0; at < text->length; ++at)
        count += text->bytes[at] == '\n' ? 1U : 0U;
    bool tail = text->length > 0 && text->bytes[text->length - 1] != '\n';
    return count + (tail ? 1U : 0U);
}

/* 1 行を控える。行末の CR は行に含めない。 */
static void note_line(struct line_diff *_Nonnull diff, size_t side, size_t start, size_t end)
{
    if (end > start && diff->text[side][end - 1] == '\r')
        end -= 1;
    size_t index = diff->lines[side]++;
    diff->starts[side][index] = start;
    diff->lengths[side][index] = end - start;
}

static bool split(struct line_diff *_Nonnull diff, size_t side,
                  const struct line_diff_text *_Nonnull text)
{
    size_t count = count_lines(text);
    diff->text[side] = text->bytes;
    diff->starts[side] = calloc(count + 1, sizeof *diff->starts[side]);
    diff->lengths[side] = calloc(count + 1, sizeof *diff->lengths[side]);
    if (diff->starts[side] == nullptr || diff->lengths[side] == nullptr)
        return false;
    size_t start = 0;
    for (size_t at = 0; at < text->length; ++at)
    {
        if (text->bytes[at] != '\n')
            continue;
        note_line(diff, side, start, at);
        start = at + 1;
    }
    if (start < text->length)
        note_line(diff, side, start, text->length);
    return true;
}

/* 古い側の older 行目と、新しい側の newer 行目が同じか。 */
static bool same(const struct line_diff *_Nonnull diff, size_t older, size_t newer)
{
    size_t length = diff->lengths[old_side][older];
    return length == diff->lengths[new_side][newer] &&
           memcmp(diff->text[old_side] + diff->starts[old_side][older],
                  diff->text[new_side] + diff->starts[new_side][newer], length) == 0;
}

/* 先頭と末尾の同じ行を外す。 */
static void trim(struct line_diff *_Nonnull diff)
{
    size_t shorter = diff->lines[old_side] < diff->lines[new_side] ? diff->lines[old_side]
                                                                   : diff->lines[new_side];
    size_t head = 0;
    while (head < shorter && same(diff, head, head))
        head += 1;
    size_t tail = 0;
    while (tail < shorter - head &&
           same(diff, diff->lines[old_side] - 1 - tail, diff->lines[new_side] - 1 - tail))
        tail += 1;
    diff->head = head;
    diff->span[old_side] = diff->lines[old_side] - head - tail;
    diff->span[new_side] = diff->lines[new_side] - head - tail;
}

static size_t cell(const struct line_diff *_Nonnull diff, size_t older, size_t newer)
{
    return older * (diff->span[new_side] + 1) + newer;
}

/* 残りの行の、後ろからの最長の共通の並びの長さを表に入れる。 */
static bool fill_table(struct line_diff *_Nonnull diff)
{
    size_t rows = diff->span[old_side] + 1;
    size_t columns = diff->span[new_side] + 1;
    diff->table = calloc(rows * columns, sizeof *diff->table);
    if (diff->table == nullptr)
        return false;
    for (size_t older = rows - 1; older-- > 0;)
    {
        for (size_t newer = columns - 1; newer-- > 0;)
        {
            uint16_t below = diff->table[cell(diff, older + 1, newer)];
            uint16_t beside = diff->table[cell(diff, older, newer + 1)];
            uint16_t best = below > beside ? below : beside;
            if (same(diff, diff->head + older, diff->head + newer))
                best = (uint16_t)(diff->table[cell(diff, older + 1, newer + 1)] + 1U);
            diff->table[cell(diff, older, newer)] = best;
        }
    }
    return true;
}

static void push(struct line_diff *_Nonnull diff, enum line_diff_kind kind, size_t line)
{
    size_t side = kind == LINE_DIFF_ONLY_NEW ? new_side : old_side;
    diff->rows[diff->count++] = (struct line_diff_row){
        .kind = kind, .offset = diff->starts[side][line], .length = diff->lengths[side][line]};
    diff->changes += kind == LINE_DIFF_SAME ? 0U : 1U;
}

/* 表をたどって、残りの行を「同じ・古い側だけ・新しい側だけ」に並べる。 */
static void walk_table(struct line_diff *_Nonnull diff)
{
    size_t older = 0;
    size_t newer = 0;
    while (older < diff->span[old_side] && newer < diff->span[new_side])
    {
        if (same(diff, diff->head + older, diff->head + newer))
        {
            push(diff, LINE_DIFF_SAME, diff->head + older);
            older += 1;
            newer += 1;
        }
        else if (diff->table[cell(diff, older + 1, newer)] >=
                 diff->table[cell(diff, older, newer + 1)])
            push(diff, LINE_DIFF_ONLY_OLD, diff->head + older++);
        else
            push(diff, LINE_DIFF_ONLY_NEW, diff->head + newer++);
    }
    while (older < diff->span[old_side])
        push(diff, LINE_DIFF_ONLY_OLD, diff->head + older++);
    while (newer < diff->span[new_side])
        push(diff, LINE_DIFF_ONLY_NEW, diff->head + newer++);
}

static bool too_different(const struct line_diff *_Nonnull diff)
{
    return diff->span[new_side] != 0 &&
           diff->span[old_side] > line_diff_cell_limit / diff->span[new_side];
}

/* 行の並びを作る。先頭の同じ行、残り、末尾の同じ行の順。 */
static enum line_diff_outcome build(struct line_diff *_Nonnull diff)
{
    trim(diff);
    if (too_different(diff))
        return LINE_DIFF_TOO_DIFFERENT;
    diff->rows = calloc(diff->lines[old_side] + diff->lines[new_side] + 1, sizeof *diff->rows);
    if (diff->rows == nullptr || !fill_table(diff))
        return LINE_DIFF_OUT_OF_MEMORY;
    for (size_t line = 0; line < diff->head; ++line)
        push(diff, LINE_DIFF_SAME, line);
    walk_table(diff);
    for (size_t line = diff->head + diff->span[old_side]; line < diff->lines[old_side]; ++line)
        push(diff, LINE_DIFF_SAME, line);
    return LINE_DIFF_READY;
}

static void release_work(struct line_diff *_Nonnull diff)
{
    for (size_t side = 0; side < sides; ++side)
    {
        free(diff->starts[side]);
        free(diff->lengths[side]);
        diff->starts[side] = nullptr;
        diff->lengths[side] = nullptr;
    }
    free(diff->table);
    diff->table = nullptr;
}

enum line_diff_outcome line_diff_create(const struct line_diff_text *_Nonnull older,
                                        const struct line_diff_text *_Nonnull newer,
                                        struct line_diff *_Nullable *_Nonnull out)
{
    struct line_diff *_Nullable diff = calloc(1, sizeof *diff);
    if (diff == nullptr)
        return LINE_DIFF_OUT_OF_MEMORY;
    enum line_diff_outcome outcome = LINE_DIFF_OUT_OF_MEMORY;
    if (split(diff, old_side, older) && split(diff, new_side, newer))
        outcome = build(diff);
    release_work(diff);
    if (outcome != LINE_DIFF_READY)
    {
        line_diff_destroy(diff);
        return outcome;
    }
    *out = diff;
    return LINE_DIFF_READY;
}

size_t line_diff_count(const struct line_diff *_Nonnull diff)
{
    return diff->count;
}

size_t line_diff_changes(const struct line_diff *_Nonnull diff)
{
    return diff->changes;
}

bool line_diff_at(const struct line_diff *_Nonnull diff, size_t index,
                  struct line_diff_row *_Nonnull out)
{
    if (index >= diff->count || diff->rows == nullptr)
        return false;
    *out = diff->rows[index];
    return true;
}

void line_diff_destroy(struct line_diff *_Nullable diff)
{
    if (diff == nullptr)
        return;
    release_work(diff);
    free(diff->rows);
    free(diff);
}
