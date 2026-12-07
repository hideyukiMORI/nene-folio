#include "category_ledger.h"
#include "chip_flow.h"
#include "drawer_layout.h"
#include "note_ledger.h"
#include "unit_tests.h"

#include <stdint.h>
#include <string.h>

static const struct drawer_metrics metrics = {.top_padding = 8,
                                              .row_height = 28,
                                              .category_height = 34,
                                              .category_gap = 6,
                                              .category_indent = 12,
                                              .note_indent = 32};

/* ノート行とカテゴリ行のカーソルを 1 つ作る。 */
static struct drawer_cursor at_note(size_t category, size_t note)
{
    struct drawer_cursor cursor = {.kind = DRAWER_ROW_NOTE,
                                   .ref = {.category = category, .note = note}};
    return cursor;
}

static struct drawer_cursor at_category(size_t category)
{
    struct drawer_cursor cursor = {.kind = DRAWER_ROW_CATEGORY,
                                   .ref = {.category = category, .note = 0}};
    return cursor;
}

/* 台帳の列を配置の入力に束ねる。絞り込みを渡さなければ今までどおりの索引になる（ADR 0024）。 */
static struct drawer_source plain_source(const struct category_ledger *_Nonnull categories,
                                         const struct note_ledger *_Nonnull const *_Nonnull notes)
{
    struct drawer_source source = {.categories = categories, .notes = notes, .filter = nullptr};
    return source;
}

static struct category_ledger *_Nonnull categories_from(const char *_Nonnull text)
{
    struct category_ledger *ledger = nullptr;
    require(category_ledger_parse(text, strlen(text), &ledger) == CATEGORY_LEDGER_ACCEPTED,
            "layout categories");
    return ledger;
}

static struct note_ledger *_Nonnull notes_from(const char *_Nonnull text)
{
    struct note_ledger *ledger = nullptr;
    require(note_ledger_parse(text, strlen(text), &ledger) == NOTE_LEDGER_ACCEPTED, "layout notes");
    return ledger;
}

/* 台帳を先に破棄してから行を読む。名前が layout に複製されていなければ ASan が止める。 */
static struct drawer_layout *_Nonnull build_layout(void)
{
    struct category_ledger *categories =
        categories_from("{\"version\": 1, \"categories\": ["
                        "{\"name\": \"work\", \"color\": \"#3D7EFF\", \"expanded\": true},"
                        "{\"name\": \"closed\", \"color\": \"#00FF00\", \"expanded\": false}]}");
    struct note_ledger *first = notes_from("{\"version\": 1, \"notes\": [\"alpha\", \"beta\"]}");
    struct note_ledger *second = notes_from("{\"version\": 1, \"notes\": [\"hidden\"]}");
    const struct note_ledger *const notes[] = {first, second};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    require(drawer_layout_create(&source, metrics, &layout) == DRAWER_LAYOUT_CREATED,
            "layout create");
    note_ledger_destroy(second);
    note_ledger_destroy(first);
    category_ledger_destroy(categories);
    return layout;
}

/* 行の上端は含み、下端は含まない。行の外では index を触らない。 */
static void verify_hits(const struct drawer_layout *_Nonnull layout)
{
    size_t index = 99;
    require(!drawer_layout_hit(layout, 13, &index) && index == 99, "above first row");
    require(drawer_layout_hit(layout, 14, &index) && index == 0, "top edge of first row");
    require(drawer_layout_hit(layout, 47, &index) && index == 0, "bottom edge of first row");
    require(drawer_layout_hit(layout, 48, &index) && index == 1, "first note row");
    require(drawer_layout_hit(layout, 143, &index) && index == 3, "last row");
    require(!drawer_layout_hit(layout, 144, &index), "below last row");
}

/* 面は選択・角はカーソル。どちらも無ければ何にも付かない（ADR 0015 の決定 8）。 */
static void verify_marks(struct drawer_layout *_Nonnull layout)
{
    struct note_ref chosen = {.category = 0, .note = 1};
    struct drawer_cursor cursor = at_note(0, 1);
    drawer_layout_mark(layout, &chosen, &cursor);
    require(!drawer_layout_row(layout, 1).selected && drawer_layout_row(layout, 2).selected,
            "the selection marks one note row");
    require(drawer_layout_row(layout, 2).cursor && !drawer_layout_row(layout, 1).cursor,
            "and the cursor marks the same row");
    struct note_ref hidden = {.category = 1, .note = 0};
    cursor = at_category(1);
    drawer_layout_mark(layout, &hidden, &cursor);
    require(!drawer_layout_row(layout, 2).selected && !drawer_layout_row(layout, 3).selected,
            "selection of a hidden note marks nothing");
    require(drawer_layout_row(layout, 3).cursor && !drawer_layout_row(layout, 2).cursor,
            "a category cursor marks the collapsed category row");
    cursor = at_note(1, 0);
    drawer_layout_mark(layout, &hidden, &cursor);
    require(!drawer_layout_row(layout, 3).cursor,
            "a note cursor never marks the category row of its hidden note");
    drawer_layout_mark(layout, nullptr, nullptr);
    require(!drawer_layout_row(layout, 2).selected && !drawer_layout_row(layout, 2).cursor,
            "without a selection nothing is marked");
    require(!drawer_layout_row(layout, 3).cursor, "and without a cursor no corner is marked");
}

static void verify_rows(void)
{
    struct drawer_layout *layout = build_layout();
    require(drawer_layout_row_count(layout) == 4, "collapsed notes make no rows");
    struct drawer_row row = drawer_layout_row(layout, 0);
    require(row.kind == DRAWER_ROW_CATEGORY && row.top == 14 && row.height == 34 &&
                row.indent == 12 && same_text(row.text, "work") && row.color.blue == 0xFF,
            "category row");
    require(row.ordinal == 1 && row.expanded && !row.selected, "category row marks");
    row = drawer_layout_row(layout, 1);
    require(row.kind == DRAWER_ROW_NOTE && row.top == 48 && row.height == 28 && row.indent == 32 &&
                same_text(row.text, "alpha") && row.color.blue == 0xFF,
            "first note row");
    row = drawer_layout_row(layout, 2);
    require(row.kind == DRAWER_ROW_NOTE && row.top == 76 && same_text(row.text, "beta"),
            "second note row");
    row = drawer_layout_row(layout, 3);
    require(row.kind == DRAWER_ROW_CATEGORY && row.top == 110 && same_text(row.text, "closed") &&
                row.color.green == 0xFF && row.ordinal == 2 && !row.expanded,
            "collapsed category row");
    verify_marks(layout);
    require(drawer_layout_row(layout, 0).category == 0 &&
                drawer_layout_row(layout, 2).category == 0 && row.category == 1,
            "rows know their category");
    require(drawer_layout_row(layout, 1).note == 0 && drawer_layout_row(layout, 2).note == 1,
            "note rows know their note");
    verify_hits(layout);
    drawer_layout_destroy(layout);
    drawer_layout_destroy(nullptr);
}

/* build_layout と同じ行（work 14..48 / alpha 48..76 / beta 76..104 / closed 110..144）を、
 * 100 px の窓と 10 px の下余白で見る。上限は 144 + 10 − 100 = 54。 */
static const struct drawer_metrics scrolled_metrics = {.top_padding = 8,
                                                       .row_height = 28,
                                                       .category_height = 34,
                                                       .category_gap = 6,
                                                       .category_indent = 12,
                                                       .note_indent = 32,
                                                       .viewport_height = 100,
                                                       .bottom_padding = 10};

static struct drawer_layout *_Nonnull build_scrolled_layout(struct drawer_metrics used)
{
    struct category_ledger *categories =
        categories_from("{\"version\": 1, \"categories\": ["
                        "{\"name\": \"work\", \"color\": \"#3D7EFF\", \"expanded\": true},"
                        "{\"name\": \"closed\", \"color\": \"#00FF00\", \"expanded\": false}]}");
    struct note_ledger *first = notes_from("{\"version\": 1, \"notes\": [\"alpha\", \"beta\"]}");
    struct note_ledger *second = notes_from("{\"version\": 1, \"notes\": [\"hidden\"]}");
    const struct note_ledger *const notes[] = {first, second};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    require(drawer_layout_create(&source, used, &layout) == DRAWER_LAYOUT_CREATED,
            "scrolled layout create");
    note_ledger_destroy(second);
    note_ledger_destroy(first);
    category_ledger_destroy(categories);
    return layout;
}

/* 収まっているときは上限 0 で、どんな量を渡しても表示座標は動かず、フェードもどちらも要らない。 */
static void verify_scroll_fits(void)
{
    struct drawer_metrics roomy = scrolled_metrics;
    roomy.viewport_height = 200;
    struct drawer_layout *layout = build_scrolled_layout(roomy);
    require(drawer_layout_scroll_limit(layout) == 0, "a layout that fits has no reach");
    require(!drawer_layout_overflow_above(layout) && !drawer_layout_overflow_below(layout),
            "nothing overflows when everything fits");
    drawer_layout_scroll(layout, 50);
    require(drawer_layout_row(layout, 0).top == 14, "scrolling a layout that fits does nothing");
    require(!drawer_layout_overflow_above(layout) && !drawer_layout_overflow_below(layout),
            "still nothing overflows");
    drawer_layout_destroy(layout);
}

/* ヒットテストも表示座標で受ける（丸めた量が 20 のとき、行はすべて 20 px 上）。
 * work の行は 14..48 から -6..28 へ動き、上半分が頭の帯（top_padding = 8）の下へ潜る。 */
static void verify_scrolled_hits(const struct drawer_layout *_Nonnull layout)
{
    size_t index = 99;
    require(!drawer_layout_hit(layout, -7, &index) && index == 99,
            "nothing above the drawer, scrolled or not");
    require(!drawer_layout_hit(layout, 7, &index) && index == 99,
            "the header band is not a row, even with a row scrolled under it");
    require(drawer_layout_hit(layout, 8, &index) && index == 0,
            "the band's lower edge belongs to the row drawn there");
    require(drawer_layout_hit(layout, 27, &index) && index == 0, "the rest of that row");
    require(drawer_layout_hit(layout, 28, &index) && index == 1, "the first note row moved up");
    require(drawer_layout_hit(layout, 123, &index) && index == 3, "the last row moved up");
    require(!drawer_layout_hit(layout, 124, &index), "below the last row moved up");
}

/* 落とし先の y も挿入線も表示座標。番号は動かない（同じ内部の位置を指している）。 */
static void verify_scrolled_drops(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 0, -20);
    require(target.index == 0 && target.line_y == -9, "the drop line is in display coordinates");
    target = drawer_layout_drop(layout, 0, 108);
    require(target.index == 1 && target.line_y == 124, "the same midpoint, moved up");
    target = drawer_layout_drop(layout, 1, 43);
    require(target.kind == DROP_NOTE && target.index == 0 && target.line_y == 56,
            "a note drop counts on the moved rows too");
}

/* 丸め（負 → 0・超過 → 上限）と、表示座標へ写った row / hit / drop / line_y。 */
static void verify_scroll(void)
{
    verify_scroll_fits();
    struct drawer_layout *layout = build_scrolled_layout(scrolled_metrics);
    require(drawer_layout_scroll_limit(layout) == 54,
            "reach is bottom plus padding minus viewport");
    require(!drawer_layout_overflow_above(layout) && drawer_layout_overflow_below(layout),
            "at the top only the lower edge overflows");
    drawer_layout_scroll(layout, -5);
    require(drawer_layout_row(layout, 0).top == 14 && !drawer_layout_overflow_above(layout),
            "a negative amount rounds to zero");
    drawer_layout_scroll(layout, 20);
    require(drawer_layout_row(layout, 0).top == -6 && drawer_layout_row(layout, 1).top == 28,
            "rows move up by the rounded amount");
    require(drawer_layout_overflow_above(layout) && drawer_layout_overflow_below(layout),
            "in the middle both edges overflow");
    verify_scrolled_hits(layout);
    verify_scrolled_drops(layout);
    drawer_layout_scroll(layout, 999);
    require(drawer_layout_row(layout, 0).top == -40, "too much rounds to the reach");
    require(drawer_layout_overflow_above(layout) && !drawer_layout_overflow_below(layout),
            "at the bottom only the upper edge overflows");
    drawer_layout_destroy(layout);
}

/* カーソルの行を見える位置へ寄せる最小の量（ADR 0013 の決定 6・ADR 0015 の決定 6）。
 * 行は work 14..48 / alpha 48..76 / beta 76..104 / closed 110..144（hidden
 * は折り畳みで行にならない）。 帯は 8・窓は 100・上限は 54。 */
static void verify_reveal(void)
{
    struct drawer_layout *layout = build_scrolled_layout(scrolled_metrics);
    require(drawer_layout_reveal(layout, at_note(0, 0)) == 0,
            "a row already in view keeps the amount");
    require(drawer_layout_reveal(layout, at_note(0, 1)) == 4,
            "a row hidden below rises until its bottom edge reaches the viewport");
    require(drawer_layout_reveal(layout, at_note(1, 0)) == 0,
            "a note inside a collapsed category has no row, so the amount stays");
    require(drawer_layout_reveal(layout, at_note(0, 9)) == 0,
            "a note that is not there keeps the amount");
    require(drawer_layout_reveal(layout, at_category(1)) == 44,
            "a collapsed category row is revealed like a note row");
    require(drawer_layout_reveal(layout, at_category(0)) == 0,
            "a category row already in view keeps the amount");
    drawer_layout_scroll(layout, 54);
    require(drawer_layout_reveal(layout, at_note(0, 1)) == 54,
            "at the end that row is still in view");
    require(drawer_layout_reveal(layout, at_note(1, 0)) == 54,
            "a missing row keeps the scrolled amount");
    require(drawer_layout_reveal(layout, at_category(2)) == 54,
            "a category that is not there keeps the amount");
    require(drawer_layout_reveal(layout, at_category(0)) == 6,
            "a category row hidden above sinks until its top edge reaches the band");
    require(drawer_layout_reveal(layout, at_note(0, 0)) == 40,
            "a row hidden above sinks until its top edge reaches the band");
    drawer_layout_scroll(layout, drawer_layout_reveal(layout, at_note(0, 0)));
    require(drawer_layout_row(layout, 1).top == 8, "the revealed row sits at the band");
    drawer_layout_destroy(layout);
}

static void verify_empty(void)
{
    struct category_ledger *categories = categories_from("{\"version\": 1, \"categories\": []}");
    const struct note_ledger *const notes[] = {nullptr};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    require(drawer_layout_create(&source, metrics, &layout) == DRAWER_LAYOUT_CREATED,
            "empty layout");
    require(drawer_layout_row_count(layout) == 0, "no rows");
    size_t index = 0;
    require(!drawer_layout_hit(layout, 0, &index), "nothing to hit");
    drawer_layout_destroy(layout);
    category_ledger_destroy(categories);
}

/* build_layout の配置は 塊 0 = work(14..48) + alpha(48..76) + beta(76..104)、
 * 塊 1 = closed(110..144)。塊の中点は 59 と 127、ノート行の中点は 62 と 90。
 * カテゴリ行を掴むと候補は塊の境界で、掴んだ塊の前後では番号が変わらない。 */
static void verify_category_drops(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 0, 0);
    require(target.kind == DROP_CATEGORY && target.category == 0 && target.index == 0 &&
                target.line_y == 11,
            "above everything keeps the first category and draws over its gap");
    target = drawer_layout_drop(layout, 0, 59);
    require(target.index == 0 && target.line_y == 11, "the midpoint itself is still above");
    target = drawer_layout_drop(layout, 0, 60);
    require(target.index == 0 && target.line_y == 107,
            "just past its own midpoint the number does not change");
    target = drawer_layout_drop(layout, 0, 127);
    require(target.index == 0 && target.line_y == 107, "the second midpoint is still above");
    target = drawer_layout_drop(layout, 0, 128);
    require(target.index == 1 && target.line_y == 144,
            "past the second midpoint the category moves to the end");
    target = drawer_layout_drop(layout, 3, 10);
    require(target.kind == DROP_CATEGORY && target.category == 1 && target.index == 0 &&
                target.line_y == 11,
            "the collapsed category moves to the front");
    target = drawer_layout_drop(layout, 3, 60);
    require(target.index == 1 && target.line_y == 107, "just after the first chunk it stays");
    target = drawer_layout_drop(layout, 3, 500);
    require(target.index == 1 && target.line_y == 144, "below everything it stays last");
}

/* ノート行を掴む。候補は同じカテゴリのノート行だけで、外は端に寄る。 */
static void verify_note_drops(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 1, 0);
    require(target.kind == DROP_NOTE && target.category == 0 && target.index == 0 &&
                target.line_y == 48,
            "the first note stays first above everything");
    target = drawer_layout_drop(layout, 1, 62);
    require(target.index == 0 && target.line_y == 48, "the midpoint itself is still above");
    target = drawer_layout_drop(layout, 1, 63);
    require(target.index == 0 && target.line_y == 76,
            "just past its own midpoint the number does not change");
    target = drawer_layout_drop(layout, 1, 91);
    require(target.index == 1 && target.line_y == 104, "past the second midpoint it moves down");
    target = drawer_layout_drop(layout, 1, 500);
    require(target.category == 1 && target.index == 1 && target.line_y == 144,
            "below everything it lands at the end of the collapsed category");
    target = drawer_layout_drop(layout, 2, 0);
    require(target.category == 0 && target.index == 0 && target.line_y == 48,
            "the second note moves to the front");
    target = drawer_layout_drop(layout, 2, 63);
    require(target.index == 1 && target.line_y == 76, "before its own row it stays");
    target = drawer_layout_drop(layout, 2, 91);
    require(target.index == 1 && target.line_y == 104, "past its own midpoint it stays");
}

/* 4 つの塊: work(展開・alpha, beta)・spare(展開・gamma, delta)・empty(展開・ノート 0)・
 * closed(折り畳み・台帳は 2 本)。行は work 14..48 / alpha 48..76 / beta 76..104 /
 * spare 110..144 / gamma 144..172 / delta 172..200 / empty 206..240 / closed 246..280。
 * 塊の境界（間の中ほど）は 11・107・203・243。 */
static struct drawer_layout *_Nonnull build_wide_layout(void)
{
    struct category_ledger *categories =
        categories_from("{\"version\": 1, \"categories\": ["
                        "{\"name\": \"work\", \"color\": \"#3D7EFF\", \"expanded\": true},"
                        "{\"name\": \"spare\", \"color\": \"#00FF00\", \"expanded\": true},"
                        "{\"name\": \"empty\", \"color\": \"#FF0000\", \"expanded\": true},"
                        "{\"name\": \"closed\", \"color\": \"#FFFFFF\", \"expanded\": false}]}");
    struct note_ledger *first = notes_from("{\"version\": 1, \"notes\": [\"alpha\", \"beta\"]}");
    struct note_ledger *second = notes_from("{\"version\": 1, \"notes\": [\"gamma\", \"delta\"]}");
    struct note_ledger *third = notes_from("{\"version\": 1, \"notes\": []}");
    struct note_ledger *fourth = notes_from("{\"version\": 1, \"notes\": [\"one\", \"two\"]}");
    const struct note_ledger *const notes[] = {first, second, third, fourth};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    require(drawer_layout_create(&source, metrics, &layout) == DRAWER_LAYOUT_CREATED,
            "wide layout create");
    note_ledger_destroy(fourth);
    note_ledger_destroy(third);
    note_ledger_destroy(second);
    note_ledger_destroy(first);
    category_ledger_destroy(categories);
    return layout;
}

/* 別カテゴリの塊へ落とす（ADR 0008 の決定 1）。補正が入るのは自分のカテゴリだけ。 */
static void verify_cross_drops(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 1, 107);
    require(target.kind == DROP_NOTE && target.category == 1 && target.index == 0 &&
                target.line_y == 144,
            "the boundary itself belongs to the next chunk and inserts before its first note");
    target = drawer_layout_drop(layout, 1, 106);
    require(target.category == 0 && target.index == 1 && target.line_y == 104,
            "just above the boundary it is still its own chunk");
    target = drawer_layout_drop(layout, 1, 159);
    require(target.category == 1 && target.index == 1 && target.line_y == 172,
            "past the first note of another category there is no correction");
    target = drawer_layout_drop(layout, 1, 187);
    require(target.category == 1 && target.index == 2 && target.line_y == 200,
            "past every note of another category it lands at its end");
    target = drawer_layout_drop(layout, 1, 203);
    require(target.category == 2 && target.index == 0 && target.line_y == 240,
            "an expanded category without notes takes 0 and draws under its category row");
    target = drawer_layout_drop(layout, 1, 243);
    require(target.category == 3 && target.index == 2 && target.line_y == 280,
            "a collapsed category takes the count of its ledger");
    target = drawer_layout_drop(layout, 1, 1000);
    require(target.category == 3 && target.index == 2 && target.line_y == 280,
            "below everything it stays in the last chunk");
    target = drawer_layout_drop(layout, 1, 0);
    require(target.category == 0 && target.index == 0 && target.line_y == 48,
            "above everything it stays in the first chunk");
}

/* 2 つ目のカテゴリのノートを掴む。自分のカテゴリでは ADR 0007 のまま詰まる。 */
static void verify_cross_source(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 4, 159);
    require(target.category == 1 && target.index == 0 && target.line_y == 172,
            "its own row is where it already is");
    target = drawer_layout_drop(layout, 4, 187);
    require(target.category == 1 && target.index == 1 && target.line_y == 200,
            "one step down inside its own category");
    target = drawer_layout_drop(layout, 4, 0);
    require(target.category == 0 && target.index == 0 && target.line_y == 48,
            "the front of another category");
    target = drawer_layout_drop(layout, 4, 91);
    require(target.category == 0 && target.index == 2 && target.line_y == 104,
            "the end of another category is its note count");
}

/* ★を先に並べた 2 つの塊（#1382）。work の手動の順は a, b★, c, d★, e で、見える順は
 * b, d, a, c, e。spare は p★, q, r★ で、見える順は p, r, q。行は work 14..48 / b 48..76 /
 * d 76..104 / a 104..132 / c 132..160 / e 160..188 / spare 194..228 / p 228..256 / r 256..284 /
 * q 284..312。 */
static struct drawer_layout *_Nonnull build_starred_layout(void)
{
    struct category_ledger *categories =
        categories_from("{\"version\": 1, \"categories\": ["
                        "{\"name\": \"work\", \"color\": \"#3D7EFF\", \"expanded\": true},"
                        "{\"name\": \"spare\", \"color\": \"#00FF00\", \"expanded\": true}]}");
    struct note_ledger *first =
        notes_from("{\"version\": 2, \"notes\": [\"a\", \"b\", \"c\", \"d\", \"e\"], "
                   "\"favorites\": [\"b\", \"d\"]}");
    struct note_ledger *second = notes_from("{\"version\": 2, \"notes\": [\"p\", \"q\", \"r\"], "
                                            "\"favorites\": [\"p\", \"r\"]}");
    const struct note_ledger *const notes[] = {first, second};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    source.order = NOTE_ORDER_FAVORITES_FIRST;
    require(drawer_layout_create(&source, metrics, &layout) == DRAWER_LAYOUT_CREATED,
            "starred layout create");
    note_ledger_destroy(second);
    note_ledger_destroy(first);
    category_ledger_destroy(categories);
    return layout;
}

/* 同じカテゴリの中: 線は掴んだノートと同じ段に収まり、番号は手動の順の番号になる。 */
static void verify_starred_reorder(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 3, 0);
    require(target.category == 0 && target.index == 0 && target.line_y == 104,
            "a note without a star stops under the starred rows; a stays where it is");
    target = drawer_layout_drop(layout, 5, 0);
    require(target.index == 0 && target.line_y == 104,
            "e pulled over the stars lands before a, the first of its own kind");
    target = drawer_layout_drop(layout, 5, 140);
    require(target.index == 2 && target.line_y == 132, "e before c is the place before c");
    target = drawer_layout_drop(layout, 3, 180);
    require(target.index == 4 && target.line_y == 188, "a past e is the end of the ledger");
    target = drawer_layout_drop(layout, 1, 180);
    require(target.index == 3 && target.line_y == 104,
            "a star pulled below stops at the end of the stars: b goes right after d");
    target = drawer_layout_drop(layout, 2, 50);
    require(target.index == 1 && target.line_y == 48, "d before b takes b's place");
    target = drawer_layout_drop(layout, 2, 180);
    require(target.index == 3 && target.line_y == 104,
            "the last star pulled below stays: the line under it changes nothing");
}

/* 別のカテゴリへ: 落とした先でも同じ段の中に入る。 */
static void verify_starred_transfer(const struct drawer_layout *_Nonnull layout)
{
    struct drop_target target = drawer_layout_drop(layout, 3, 230);
    require(target.category == 1 && target.index == 1 && target.line_y == 284,
            "a dropped on the stars of spare lands before q, the first without a star");
    target = drawer_layout_drop(layout, 3, 1000);
    require(target.category == 1 && target.index == 2 && target.line_y == 312,
            "a below everything lands right after q");
    target = drawer_layout_drop(layout, 1, 1000);
    require(target.category == 1 && target.index == 3 && target.line_y == 284,
            "b dropped below the stars of spare lands right after r, the last star");
    target = drawer_layout_drop(layout, 1, 230);
    require(target.category == 1 && target.index == 0 && target.line_y == 228,
            "b on the first star lands before p");
    target = drawer_layout_drop(layout, 9, 0);
    require(target.category == 0 && target.index == 0 && target.line_y == 104,
            "q pulled to the top of work lands before a");
    target = drawer_layout_drop(layout, 8, 130);
    require(target.category == 0 && target.index == 4 && target.line_y == 104,
            "r pulled among the plain notes of work lands right after d");
}

/* 段にノートが無いとき: ★は先頭、★の無いノートは末尾（見える並びはどこでも同じ）。 */
static void verify_starred_empty_tier(void)
{
    struct category_ledger *categories =
        categories_from("{\"version\": 1, \"categories\": ["
                        "{\"name\": \"stars\", \"color\": \"#3D7EFF\", \"expanded\": true},"
                        "{\"name\": \"plain\", \"color\": \"#00FF00\", \"expanded\": true}]}");
    struct note_ledger *first = notes_from("{\"version\": 2, \"notes\": [\"a\", \"b\"], "
                                           "\"favorites\": [\"a\", \"b\"]}");
    struct note_ledger *second = notes_from("{\"version\": 2, \"notes\": [\"p\", \"q\"], "
                                            "\"favorites\": []}");
    const struct note_ledger *const notes[] = {first, second};
    struct drawer_layout *layout = nullptr;
    struct drawer_source source = plain_source(categories, notes);
    source.order = NOTE_ORDER_FAVORITES_FIRST;
    require(drawer_layout_create(&source, metrics, &layout) == DRAWER_LAYOUT_CREATED,
            "one-kind layout create");
    /* stars 14..48 / a 48..76 / b 76..104 / plain 110..144 / p 144..172 / q 172..200 */
    struct drop_target target = drawer_layout_drop(layout, 4, 50);
    require(target.category == 0 && target.index == 2 && target.line_y == 104,
            "a plain note among stars only goes to the end");
    target = drawer_layout_drop(layout, 1, 190);
    require(target.category == 1 && target.index == 0 && target.line_y == 144,
            "a star among plain notes only goes to the front");
    drawer_layout_destroy(layout);
    note_ledger_destroy(second);
    note_ledger_destroy(first);
    category_ledger_destroy(categories);
}

static void verify_drops(void)
{
    struct drawer_layout *layout = build_layout();
    verify_category_drops(layout);
    verify_note_drops(layout);
    drawer_layout_destroy(layout);
    layout = build_wide_layout();
    verify_cross_drops(layout);
    verify_cross_source(layout);
    drawer_layout_destroy(layout);
    layout = build_starred_layout();
    verify_starred_reorder(layout);
    verify_starred_transfer(layout);
    drawer_layout_destroy(layout);
    verify_starred_empty_tier();
}

static void require_hit(const struct drawer_layout *_Nonnull layout, int y, size_t expected)
{
    size_t actual = SIZE_MAX;
    bool found = drawer_layout_hit(layout, y, &actual);
    require(found == (expected != SIZE_MAX) && actual == expected,
            "displayed intervals select their row and blank space preserves the output");
}

/* The expected intervals are the fixture's stated geometry, not read back from the layout. */
static size_t expected_small_row(int inner, size_t notes)
{
    if (inner >= 14 && inner < 48)
    {
        return 0;
    }
    if (inner >= 48 && inner < 48 + 28 * (int)notes)
    {
        return 1 + (size_t)(inner - 48) / 28;
    }
    return SIZE_MAX;
}

static void verify_small_hit_positions(struct drawer_layout *_Nonnull layout, size_t notes)
{
    int reach = 48 + 28 * (int)notes + 10 - 100;
    int limit = reach > 0 ? reach : 0;
    const int scrolls[] = {0, limit / 2, limit};
    for (size_t offset = 0; offset < 3; ++offset)
    {
        drawer_layout_scroll(layout, scrolls[offset]);
        for (int y = -2; y <= 310; ++y)
        {
            size_t expected = y < 8 ? SIZE_MAX : expected_small_row(y + scrolls[offset], notes);
            require_hit(layout, y, expected);
        }
    }
}

static void verify_hit_row_counts(void)
{
    static const char *const names[] = {"one", "two",   "three", "four", "five",
                                        "six", "seven", "eight", "nine"};
    struct category_ledger *categories =
        categories_from("{\"version\":1,\"categories\":[{\"name\":\"work\",\"color\":\"#3D7EFF\","
                        "\"expanded\":true}]}");
    struct note_ledger *notes = notes_from("{\"version\":1,\"notes\":[]}");
    for (size_t count = 0; count <= 9; ++count)
    {
        const struct note_ledger *const ledgers[] = {notes};
        struct drawer_source source = plain_source(categories, ledgers);
        struct drawer_layout *layout = nullptr;
        require(drawer_layout_create(&source, scrolled_metrics, &layout) == DRAWER_LAYOUT_CREATED,
                "one through ten displayed rows");
        verify_small_hit_positions(layout, count);
        drawer_layout_destroy(layout);
        if (count < 9)
        {
            struct note_ledger *next = nullptr;
            require(note_ledger_inserted(
                        notes, count, (struct note_entry){.name = names[count], .favorite = false},
                        &next) == NOTE_LEDGER_ACCEPTED,
                    "append a normal notebook entry");
            note_ledger_destroy(notes);
            notes = next;
        }
    }
    note_ledger_destroy(notes);
    category_ledger_destroy(categories);
}

static size_t expected_wide_row(int y)
{
    static const int tops[] = {14, 48, 76, 110, 144, 172, 206, 246};
    static const int heights[] = {34, 28, 28, 34, 28, 28, 34, 34};
    for (size_t row = 0; row < 8; ++row)
    {
        if (y >= tops[row] && y < tops[row] + heights[row])
        {
            return row;
        }
    }
    return SIZE_MAX;
}

static void verify_wide_hit_intervals(void)
{
    struct drawer_layout *layout = build_wide_layout();
    for (int y = -2; y <= 290; ++y)
    {
        require_hit(layout, y, expected_wide_row(y));
    }
    drawer_layout_destroy(layout);
}

/* #1199 / ADR0122: 絞り込みの札の並び。札の高さ 21、札の間 5、行の間 5、「+N」30、開く札 60。 */
static struct chip_flow_input flow_input(const int *_Nonnull widths, size_t count, int available)
{
    struct chip_flow_input input = {.widths = widths,
                                    .count = count,
                                    .opener_width = 60,
                                    .more_width = 30,
                                    .available = available,
                                    .height = 21,
                                    .gap = 5,
                                    .row_gap = 5,
                                    .rows = 2};
    return input;
}

static void require_place(struct chip_flow_place place, struct chip_flow_place expected,
                          const char *_Nonnull description)
{
    require(place.left == expected.left && place.top == expected.top &&
                place.width == expected.width,
            description);
}

static void verify_chip_flow_rows(void)
{
    struct chip_flow_place places[5];
    const int two[] = {100, 50};
    struct chip_flow_input input = flow_input(two, 2, 300);
    struct chip_flow_result result = chip_flow_arrange(&input, places);
    require(result.shown == 2 && result.hidden == 0 && result.rows == 1,
            "chips that fit stay in one row and nothing is folded");
    require_place(places[0], (struct chip_flow_place){0, 0, 100}, "the first chip starts the row");
    require_place(places[1], (struct chip_flow_place){105, 0, 50}, "the next chip follows a gap");
    require_place(result.opener, (struct chip_flow_place){160, 0, 60}, "the opener ends the row");

    input.available = 220;
    result = chip_flow_arrange(&input, places);
    require(result.rows == 1 && result.opener.left == 160,
            "a row that is exactly full still holds the opener");
    input.available = 219;
    result = chip_flow_arrange(&input, places);
    require(result.shown == 2 && result.hidden == 0 && result.rows == 2,
            "one pixel short sends the opener to the second row without folding");
    require_place(result.opener, (struct chip_flow_place){0, 26, 60},
                  "the second row starts at the left, one height and one row gap down");
}

static void verify_chip_flow_fold(void)
{
    struct chip_flow_place places[5];
    const int four[] = {100, 80, 80, 80};
    struct chip_flow_input input = flow_input(four, 4, 200);
    struct chip_flow_result result = chip_flow_arrange(&input, places);
    require(result.shown == 3 && result.hidden == 1 && result.rows == 2,
            "a third row is not used: the last chip is folded");
    require_place(places[2], (struct chip_flow_place){0, 26, 80}, "the third chip wraps");
    require_place(result.more, (struct chip_flow_place){85, 26, 30}, "the count follows it");
    require_place(result.opener, (struct chip_flow_place){120, 26, 60}, "the opener comes last");

    const int five[] = {100, 80, 80, 80, 80};
    input = flow_input(five, 5, 200);
    result = chip_flow_arrange(&input, places);
    require(result.shown == 3 && result.hidden == 2 && result.rows == 2,
            "a chip is also folded when only the opener would spill over");

    input.rows = 1;
    input.available = 180;
    const int wide[] = {150, 80};
    input.widths = wide;
    input.count = 2;
    result = chip_flow_arrange(&input, places);
    require(result.shown == 1 && result.hidden == 1 && result.rows == 2,
            "the first chip and the opener are placed even past the allowed rows");
    require_place(result.more, (struct chip_flow_place){0, 26, 30}, "the count wraps");
    require_place(result.opener, (struct chip_flow_place){35, 26, 60}, "the opener follows it");
}

static void verify_chip_flow_edges(void)
{
    struct chip_flow_place places[32];
    const int one[] = {100};
    struct chip_flow_input input = flow_input(one, 1, 200);
    struct chip_flow_result result = chip_flow_arrange(&input, places);
    require(result.shown == 1 && result.hidden == 0 && result.rows == 1 &&
                result.opener.left == 105,
            "a single chip is followed by the opener");

    const int broad[] = {300};
    input = flow_input(broad, 1, 200);
    result = chip_flow_arrange(&input, places);
    require_place(places[0], (struct chip_flow_place){0, 0, 200},
                  "a chip wider than the row is cut to the row");
    require_place(result.opener, (struct chip_flow_place){0, 26, 60},
                  "and the opener takes the next row");

    input = flow_input(one, 0, 200);
    result = chip_flow_arrange(&input, places);
    require(result.shown == 0 && result.hidden == 0 && result.rows == 1 && result.opener.left == 0,
            "with no chips the opener starts the row");

    input = flow_input(one, 1, -5);
    result = chip_flow_arrange(&input, places);
    require(places[0].width == 0 && result.opener.width == 0 && result.opener.left == 0,
            "a row with no room gives empty places, never a negative width");

    int many[32];
    for (size_t index = 0; index < 32; ++index)
    {
        many[index] = 40;
    }
    input = flow_input(many, 32, 208);
    result = chip_flow_arrange(&input, places);
    require(result.shown + result.hidden == 32 && result.hidden > 0 && result.rows == 2,
            "thirty-two chips fold into two rows");
    for (size_t index = 0; index < result.shown; ++index)
    {
        require(places[index].left >= 0 && places[index].left + places[index].width <= 208,
                "every shown chip stays inside the row");
    }
    require(result.more.top == 26 && result.opener.left + result.opener.width <= 208,
            "the count and the opener close the second row");
}

void run_layout_tests(void)
{
    verify_chip_flow_rows();
    verify_chip_flow_fold();
    verify_chip_flow_edges();
    verify_rows();
    verify_empty();
    verify_drops();
    verify_scroll();
    verify_reveal();
    verify_hit_row_counts();
    verify_wide_hit_intervals();
}
