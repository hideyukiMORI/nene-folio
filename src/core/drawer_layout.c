#include "drawer_layout.h"

#include "category_ledger.h"
#include "index_filter.h"
#include "note_ledger.h"
#include "ui_text.h"

#include <stdlib.h>
#include <string.h>

struct drawer_layout
{
    struct drawer_row *_Nullable rows;
    size_t count;
    char *_Nullable texts;         /* 全行の名前を終端付きで並べた所有領域 */
    size_t *_Nullable notes;       /* カテゴリごとの台帳のノート数（折り畳んでいても持つ） */
    int bottom;                    /* 最後に置いた行の下端（内部の座標） */
    int scroll;                    /* 丸めたスクロール量。表示座標は内部の座標からこれを引く */
    bool favorites_first;          /* ★のノートを先に並べたか。落とし先を同じ段に収めるのに要る */
    struct drawer_metrics metrics; /* 挿入線の位置と上限に要る */
};

/* 1 カテゴリぶんの行数と名前のバイト数（終端込み）を足す。 */
static void measure_category(const struct drawer_source *_Nonnull source, size_t category,
                             size_t *_Nonnull rows, size_t *_Nonnull bytes)
{
    *rows += 1;
    *bytes += strlen(category_ledger_name(source->categories, category)) + 1;
    if (!drawer_source_expanded(source, category))
    {
        return;
    }
    size_t notes_count = note_ledger_count(source->notes[category]);
    for (size_t note = 0; note < notes_count; ++note)
    {
        if (drawer_source_shown_note(source, (struct note_ref){.category = category, .note = note}))
        {
            *rows += 1;
            *bytes += strlen(note_ledger_name(source->notes[category], note)) + 1;
        }
    }
}

/* 1 カテゴリぶんの、末尾に並べるアーカイブのノートの行（#1545）。 */
static void measure_listed(const struct drawer_source *_Nonnull source, size_t category,
                           size_t *_Nonnull rows, size_t *_Nonnull bytes)
{
    size_t notes_count = note_ledger_count(source->notes[category]);
    for (size_t note = 0; note < notes_count; ++note)
    {
        if (drawer_source_listed_archive(source,
                                         (struct note_ref){.category = category, .note = note}))
        {
            *rows += 1;
            *bytes += strlen(note_ledger_name(source->notes[category], note)) + 1;
        }
    }
}

/* 末尾の「アーカイブにも n 件」の行と、その下に並べるアーカイブのノートの行（#1545）。 */
static void measure_archives(const struct drawer_source *_Nonnull source, size_t *_Nonnull rows,
                             size_t *_Nonnull bytes)
{
    if (drawer_source_archive_hits(source) == 0)
    {
        return;
    }
    *rows += 1;
    *bytes += 1;
    size_t categories_count = category_ledger_count(source->categories);
    for (size_t category = 0; category < categories_count; ++category)
    {
        measure_listed(source, category, rows, bytes);
    }
}

/* 行数と名前の総バイト数（終端込み）を数える。 */
static void measure(const struct drawer_source *_Nonnull source, size_t *_Nonnull rows,
                    size_t *_Nonnull bytes)
{
    size_t categories_count = category_ledger_count(source->categories);
    for (size_t category = 0; category < categories_count; ++category)
    {
        if (drawer_source_shown_category(source, category))
        {
            measure_category(source, category, rows, bytes);
        }
    }
    measure_archives(source, rows, bytes);
}

/* 行を 1 つ書き、名前を texts へ写す。次の書き込み位置を返す。 */
static size_t place(struct drawer_layout *_Nonnull layout, size_t offset, struct drawer_row row)
{
    size_t length = strlen(row.text) + 1;
    memcpy(layout->texts + offset, row.text, length);
    row.text = layout->texts + offset;
    layout->rows[layout->count] = row;
    layout->count += 1;
    layout->bottom = row.top + row.height;
    return offset + length;
}

/* カテゴリ行を、直前の行の下端から間を空けて置く。 */
static struct drawer_row category_row(const struct drawer_layout *_Nonnull layout,
                                      struct drawer_metrics metrics,
                                      const struct drawer_source *_Nonnull source, size_t category)
{
    struct drawer_row row = {
        .kind = DRAWER_ROW_CATEGORY,
        .top = layout->bottom + metrics.category_gap,
        .height = metrics.category_height,
        .indent = metrics.category_indent,
        .text = category_ledger_name(source->categories, category),
        .color = category_ledger_color(source->categories, category),
        .category = category,
        .note = 0,
        .ordinal = category + 1,
        .expanded = drawer_source_expanded(source, category),
        .selected = false,
        .cursor = false,
        .favorite = false,
    };
    return row;
}

/* ノート行を、直前の行の直下に置く。カテゴリ行の色と番号を引き継ぐ。 */
static struct drawer_row note_row(const struct drawer_layout *_Nonnull layout,
                                  struct drawer_metrics metrics, struct drawer_row category,
                                  size_t note)
{
    struct drawer_row row = category;
    row.kind = DRAWER_ROW_NOTE;
    row.top = layout->bottom;
    row.height = metrics.row_height;
    row.indent = metrics.note_indent;
    row.note = note;
    row.expanded = true;
    return row;
}

/* 1 カテゴリぶんの行を置く。寸法は layout が既に持っている。次の書き込み位置を返す。 */
static size_t fill_category(struct drawer_layout *_Nonnull layout,
                            const struct drawer_source *_Nonnull source, size_t category,
                            size_t offset)
{
    struct drawer_row row = category_row(layout, layout->metrics, source, category);
    offset = place(layout, offset, row);
    if (!row.expanded)
    {
        return offset;
    }
    size_t notes_count = note_ledger_count(source->notes[category]);
    for (size_t position = 0; position < notes_count; ++position)
    {
        size_t note = note_ledger_ordered(source->notes[category], source->order, position);
        if (!drawer_source_shown_note(source,
                                      (struct note_ref){.category = category, .note = note}))
        {
            continue;
        }
        struct drawer_row line = note_row(layout, layout->metrics, row, note);
        line.text = note_ledger_name(source->notes[category], note);
        line.favorite = note_ledger_favorite(source->notes[category], note);
        offset = place(layout, offset, line);
    }
    return offset;
}

/* #1584 / ADR0137 decision 12: the bytes of an archive's name before the space and the archive's
 * word of any display language: its note's name. The whole name when it ends with none. */
static size_t origin_bytes(const char *_Nonnull name)
{
    size_t length = strlen(name);
    for (size_t language = 0; language < folio_language_count; ++language)
    {
        const char *_Nonnull word =
            ui_text_line(UI_TEXT_ARCHIVE_NAME_WORD, (enum folio_language)language);
        size_t tail = strlen(word) + 1;
        if (length > tail && name[length - tail] == ' ' &&
            strcmp(name + length - tail + 1, word) == 0)
        {
            return length - tail;
        }
    }
    return length;
}

/* 1 カテゴリぶんの、末尾に並べるアーカイブのノートの行。色と番号はそのカテゴリのもの。 */
static size_t fill_listed(struct drawer_layout *_Nonnull layout,
                          const struct drawer_source *_Nonnull source, size_t category,
                          size_t offset)
{
    struct drawer_row head = category_row(layout, layout->metrics, source, category);
    size_t notes_count = note_ledger_count(source->notes[category]);
    for (size_t position = 0; position < notes_count; ++position)
    {
        size_t note = note_ledger_ordered(source->notes[category], source->order, position);
        if (!drawer_source_listed_archive(source,
                                          (struct note_ref){.category = category, .note = note}))
        {
            continue;
        }
        struct drawer_row line = note_row(layout, layout->metrics, head, note);
        line.text = note_ledger_name(source->notes[category], note);
        line.favorite = note_ledger_favorite(source->notes[category], note);
        line.archived = true;
        line.origin_bytes = origin_bytes(line.text);
        line.place = head.text;
        offset = place(layout, offset, line);
    }
    return offset;
}

/* 「アーカイブにも n 件」の行を、カテゴリ行と同じ間を空けて末尾に置く。開いていれば、その下に
 * 当たったアーカイブのノートを、カテゴリの順・その中はいつもの順で並べる（#1545）。 */
static void fill_archives(struct drawer_layout *_Nonnull layout,
                          const struct drawer_source *_Nonnull source, size_t offset)
{
    size_t hits = drawer_source_archive_hits(source);
    if (hits == 0)
    {
        return;
    }
    struct drawer_row row = {
        .kind = DRAWER_ROW_ARCHIVES,
        .top = layout->bottom + layout->metrics.category_gap,
        .height = layout->metrics.row_height,
        .indent = layout->metrics.note_indent,
        .text = "",
        .expanded = source->section == DRAWER_ARCHIVES_LISTED,
        .archives = hits,
    };
    offset = place(layout, offset, row);
    size_t categories_count = category_ledger_count(source->categories);
    for (size_t category = 0; row.expanded && category < categories_count; ++category)
    {
        offset = fill_listed(layout, source, category, offset);
    }
}

static void fill(struct drawer_layout *_Nonnull layout, const struct drawer_source *_Nonnull source)
{
    size_t offset = 0;
    layout->bottom = layout->metrics.top_padding;
    size_t categories_count = category_ledger_count(source->categories);
    for (size_t category = 0; category < categories_count; ++category)
    {
        layout->notes[category] = note_ledger_count(source->notes[category]);
        if (drawer_source_shown_category(source, category))
        {
            offset = fill_category(layout, source, category, offset);
        }
    }
    fill_archives(layout, source, offset);
}

enum drawer_layout_outcome drawer_layout_create(const struct drawer_source *_Nonnull source,
                                                struct drawer_metrics metrics,
                                                struct drawer_layout *_Nullable *_Nonnull out)
{
    size_t rows = 0;
    size_t bytes = 0;
    measure(source, &rows, &bytes);
    struct drawer_layout *_Nullable layout = calloc(1, sizeof *layout);
    if (layout == nullptr)
    {
        return DRAWER_LAYOUT_OUT_OF_MEMORY;
    }
    /* 行が 0 でも 1 要素ぶん確保し、確保の失敗と空の区別を残す。 */
    layout->rows = malloc((rows + 1) * sizeof *layout->rows);
    layout->texts = malloc(bytes + 1);
    layout->notes = malloc((category_ledger_count(source->categories) + 1) * sizeof *layout->notes);
    if (layout->rows == nullptr || layout->texts == nullptr || layout->notes == nullptr)
    {
        drawer_layout_destroy(layout);
        return DRAWER_LAYOUT_OUT_OF_MEMORY;
    }
    layout->metrics = metrics;
    layout->favorites_first = source->order == NOTE_ORDER_FAVORITES_FIRST;
    fill(layout, source);
    *out = layout;
    return DRAWER_LAYOUT_CREATED;
}

/* 行がカーソルの行か。カテゴリ行のカーソルはノート行に付かず、その逆も付かない。 */
static bool holds_cursor(const struct drawer_row *_Nonnull row,
                         const struct drawer_cursor *_Nullable cursor)
{
    if (cursor == nullptr || row->kind != cursor->kind || row->category != cursor->ref.category)
    {
        return false;
    }
    switch (row->kind)
    {
    case DRAWER_ROW_CATEGORY:
    case DRAWER_ROW_ARCHIVES:
        return true;
    case DRAWER_ROW_NOTE:
        return row->note == cursor->ref.note;
    }
    return false;
}

void drawer_layout_mark(struct drawer_layout *_Nonnull layout,
                        const struct note_ref *_Nullable selection,
                        const struct drawer_cursor *_Nullable cursor)
{
    for (size_t index = 0; index < layout->count; ++index)
    {
        struct drawer_row *_Nonnull row = &layout->rows[index];
        row->selected = selection != nullptr && row->kind == DRAWER_ROW_NOTE &&
                        row->category == selection->category && row->note == selection->note;
        row->cursor = holds_cursor(row, cursor);
    }
}

int drawer_layout_scroll_limit(const struct drawer_layout *_Nonnull layout)
{
    int reach = layout->bottom + layout->metrics.bottom_padding - layout->metrics.viewport_height;
    return reach > 0 ? reach : 0;
}

void drawer_layout_scroll(struct drawer_layout *_Nonnull layout, int offset)
{
    int limit = drawer_layout_scroll_limit(layout);
    if (offset < 0)
    {
        offset = 0;
    }
    layout->scroll = offset > limit ? limit : offset;
}

/* カーソルの行を探す。無ければ count（＝見つからなかった印）。 */
static size_t cursor_row_of(const struct drawer_layout *_Nonnull layout,
                            struct drawer_cursor cursor)
{
    for (size_t index = 0; index < layout->count; ++index)
    {
        if (holds_cursor(&layout->rows[index], &cursor))
        {
            return index;
        }
    }
    return layout->count;
}

int drawer_layout_reveal(const struct drawer_layout *_Nonnull layout, struct drawer_cursor cursor)
{
    size_t index = cursor_row_of(layout, cursor);
    if (index == layout->count)
    {
        return layout->scroll;
    }
    const struct drawer_row *_Nonnull row = &layout->rows[index];
    /* 上端が帯の下に来る量が上限、下端が viewport に収まる量が下限。いまの量が間なら動かさない。 */
    int highest = row->top - layout->metrics.top_padding;
    int lowest = row->top + row->height - layout->metrics.viewport_height;
    if (layout->scroll > highest)
    {
        return highest;
    }
    return layout->scroll < lowest ? lowest : layout->scroll;
}

bool drawer_layout_overflow_above(const struct drawer_layout *_Nonnull layout)
{
    return layout->scroll > 0;
}

bool drawer_layout_overflow_below(const struct drawer_layout *_Nonnull layout)
{
    return layout->scroll < drawer_layout_scroll_limit(layout);
}

size_t drawer_layout_row_count(const struct drawer_layout *_Nonnull layout)
{
    return layout->count;
}

struct drawer_row drawer_layout_row(const struct drawer_layout *_Nonnull layout, size_t index)
{
    struct drawer_row row = layout->rows[index];
    row.top -= layout->scroll;
    return row;
}

bool drawer_layout_hit(const struct drawer_layout *_Nonnull layout, int y, size_t *_Nonnull index)
{
    /* 頭の帯（top_padding より上）は行ではない。内部の座標では行がそこへ来ることは無いが、
     * スクロールすると潜るので、表示座標で先に落とす（ADR 0009）。 */
    if (y < layout->metrics.top_padding)
    {
        return false;
    }
    int inner = y + layout->scroll;
    /* 行の下端は配置順に増える。下端が inner を越える最初の行だけが候補になる。 */
    size_t low = 0;
    size_t high = layout->count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        const struct drawer_row *_Nonnull candidate = &layout->rows[middle];
        if (inner >= candidate->top + candidate->height)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }
    if (low == layout->count || inner < layout->rows[low].top)
    {
        return false;
    }
    *index = low;
    return true;
}

/* start のカテゴリ行に続くノート行を飛ばし、次の塊の先頭の番号を返す。 */
static size_t chunk_end(const struct drawer_layout *_Nonnull layout, size_t start)
{
    size_t end = start + 1;
    while (end < layout->count && layout->rows[end].kind == DRAWER_ROW_NOTE)
    {
        end += 1;
    }
    return end;
}

/* 塊（カテゴリ行と展開中のノート行）の上端と下端の中点。 */
static int chunk_middle(const struct drawer_layout *_Nonnull layout, size_t start, size_t end)
{
    const struct drawer_row *_Nonnull last = &layout->rows[end - 1];
    return (layout->rows[start].top + last->top + last->height) / 2;
}

/* 掴んだ行と挿入位置から移動後の番号を出す。掴んだ行より後ろへ入れるときは 1 つ詰まる。 */
static size_t moved_to(size_t position, size_t source)
{
    return position > source ? position - 1 : position;
}

/* カテゴリの塊の中点で数え、線は次の塊のカテゴリ行の間の中ほどに引く。 */
static struct drop_target category_drop(const struct drawer_layout *_Nonnull layout,
                                        struct drawer_row source, int y)
{
    struct drop_target target = {
        .kind = DROP_CATEGORY, .category = source.category, .index = 0, .line_y = layout->bottom};
    size_t position = 0;
    bool settled = false;
    size_t start = 0;
    while (start < layout->count)
    {
        size_t end = chunk_end(layout, start);
        if (chunk_middle(layout, start, end) < y)
        {
            position += 1;
        }
        else if (!settled)
        {
            settled = true;
            target.line_y = layout->rows[start].top - layout->metrics.category_gap / 2;
        }
        start = end;
    }
    target.index = moved_to(position, source.category);
    return target;
}

/* y のある塊の先頭の行番号。境界は隣り合う塊の間の中ほどで、上端より上は最初の塊、
 * 下端より下は最後の塊になる（ADR 0008 の決定 1）。 */
static size_t chunk_at(const struct drawer_layout *_Nonnull layout, int y)
{
    size_t found = 0;
    size_t start = 0;
    while (start < layout->count)
    {
        if (layout->rows[start].top - layout->metrics.category_gap / 2 <= y)
        {
            found = start;
        }
        start = chunk_end(layout, start);
    }
    return found;
}

/* 落とせる範囲（塊の中の表示の番号。lo 以上 hi 以下の線）。★を先に並べているときは、掴んだ
 * ノートと同じ段（★どうし・★の無いどうし）の中だけ（#1382 / ADR 0090 の 2026-12-07 の補正）。
 * ★を先に並べると★の行が塊の先頭に続くので、段の境目は★の行の数になる。 */
static void drop_range(const struct drawer_layout *_Nonnull layout, size_t start, bool favorite,
                       size_t range[_Nonnull static 2])
{
    size_t end = chunk_end(layout, start);
    size_t stars = 0;
    while (start + 1 + stars < end && layout->rows[start + 1 + stars].favorite)
    {
        stars += 1;
    }
    range[0] = 0;
    range[1] = end - start - 1;
    if (layout->favorites_first)
    {
        range[favorite ? 1 : 0] = stars;
    }
}

/* 線の位置を、台帳の番号（そこへ差し込む、移動前の番号）へ直す。線のすぐ下のノートの前。
 * 線が範囲の最後なら、範囲の最後のノートのすぐ後。範囲にノートが無ければ、★は先頭、★の無い
 * ノートは末尾（どこへ入れても、見える並びは同じ）。 */
static size_t drop_place(const struct drawer_layout *_Nonnull layout, size_t start,
                         const size_t range[_Nonnull static 2], size_t position)
{
    if (position < range[1])
    {
        return layout->rows[start + 1 + position].note;
    }
    if (range[1] > range[0])
    {
        return layout->rows[start + range[1]].note + 1;
    }
    return range[1] == 0 ? 0 : layout->notes[layout->rows[start].category];
}

/* y より上に中点のあるノート行の数（塊の中の表示の番号）。 */
static size_t rows_above(const struct drawer_layout *_Nonnull layout, size_t start, size_t end,
                         int y)
{
    size_t position = 0;
    for (size_t index = start + 1; index < end; ++index)
    {
        const struct drawer_row *_Nonnull row = &layout->rows[index];
        position += row->top + row->height / 2 < y ? 1 : 0;
    }
    return position;
}

/* 移動先の塊のノート行の中点で数え、掴んだノートと同じ段の中に収める。自分のカテゴリなら
 * 掴んだ行のぶんだけ詰まる（ADR 0007）。自分のすぐ上と下の線は「変わらない」。 */
static struct drop_target note_drop(const struct drawer_layout *_Nonnull layout, size_t source_row,
                                    int y)
{
    struct drawer_row source = layout->rows[source_row];
    size_t start = chunk_at(layout, y);
    size_t end = chunk_end(layout, start);
    struct drawer_row head = layout->rows[start];
    struct drop_target target = {
        .kind = DROP_NOTE, .category = head.category, .index = 0, .line_y = head.top + head.height};
    if (end == start + 1)
    {
        /* 台帳のノート数（末尾）。折り畳んだカテゴリ、ノートの無いカテゴリ、隠したノート
         * （アーカイブ）だけのカテゴリのどれでも、見える並びは同じ。 */
        target.index = layout->notes[head.category];
        return target;
    }
    size_t range[2] = {0, 0};
    drop_range(layout, start, source.favorite, range);
    size_t position = rows_above(layout, start, end, y);
    position = position < range[0] ? range[0] : position;
    position = position > range[1] ? range[1] : position;
    const struct drawer_row *_Nonnull last = &layout->rows[end - 1];
    target.line_y = start + 1 + position < end ? layout->rows[start + 1 + position].top
                                               : last->top + last->height;
    bool same = head.category == source.category;
    size_t held =
        source_row - start - 1; /* 掴んだ行の、塊の中の表示の番号（same のときだけ使う） */
    if (same && (position == held || position == held + 1))
    {
        target.index = source.note;
        return target;
    }
    size_t place = drop_place(layout, start, range, position);
    target.index = same ? moved_to(place, source.note) : place;
    return target;
}

/* 内部の座標で落とし先を決める。表示座標との往復は drawer_layout_drop 1 か所で行う。 */
static struct drop_target inner_drop(const struct drawer_layout *_Nonnull layout, size_t source_row,
                                     int y)
{
    struct drawer_row source = layout->rows[source_row];
    switch (source.kind)
    {
    case DRAWER_ROW_CATEGORY:
    case DRAWER_ROW_ARCHIVES: /* 絞り込みのあいだだけある行で、並び替えは始まらない */
        return category_drop(layout, source, y);
    case DRAWER_ROW_NOTE:
        return note_drop(layout, source_row, y);
    }
    return category_drop(layout, source, y);
}

struct drop_target drawer_layout_drop(const struct drawer_layout *_Nonnull layout,
                                      size_t source_row, int y)
{
    struct drop_target target = inner_drop(layout, source_row, y + layout->scroll);
    target.line_y -= layout->scroll;
    return target;
}

void drawer_layout_destroy(struct drawer_layout *_Nullable layout)
{
    if (layout == nullptr)
    {
        return;
    }
    free(layout->rows);
    free(layout->texts);
    free(layout->notes);
    free(layout);
}
