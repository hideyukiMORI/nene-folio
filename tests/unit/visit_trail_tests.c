/* #1447 / ADR 0134: 「戻る／進む」のための、たどった所の並び（中核と、状態の側）。 */
#include "allocation_probe.h"
#include "appearance_port.h"
#include "folio_state.h"
#include "persistence_port.h"
#include "regex_port.h"
#include "unit_tests.h"
#include "visit_trail.h"

#include <string.h>

static struct visit_trail *_Nonnull created(void)
{
    struct visit_trail *_Nullable trail = nullptr;
    require(visit_trail_create(&trail) == VISIT_TRAIL_ACCEPTED && trail != nullptr,
            "a trail is created");
    return trail;
}

static void visit(struct visit_trail *_Nonnull trail, const char *_Nonnull note, size_t line)
{
    struct visit_place place = {.category = "alpha", .note = note, .line = line};
    require(visit_trail_visit(trail, &place) == VISIT_TRAIL_ACCEPTED, note);
}

static void expect_place(const struct visit_trail *_Nonnull trail, size_t index,
                         const char *_Nonnull note, size_t line)
{
    struct visit_place place = {.category = "", .note = "", .line = 0};
    require(visit_trail_at(trail, index, &place) && strcmp(place.note, note) == 0 &&
                place.line == line,
            note);
}

static void expect_shape(const struct visit_trail *_Nonnull trail, size_t count, size_t position)
{
    require(visit_trail_count(trail) == count, "the trail has the expected length");
    require(visit_trail_position(trail) == position, "the trail stands at the expected place");
}

static void verify_visit(void)
{
    struct visit_trail *_Nonnull trail = created();
    struct visit_place place = {.category = "", .note = "", .line = 0};
    expect_shape(trail, 0, 0);
    require(!visit_trail_at(trail, 0, &place), "an empty trail has no place");
    require(!visit_trail_peek(trail, VISIT_BACK, &place) &&
                !visit_trail_peek(trail, VISIT_FORWARD, &place),
            "an empty trail has no neighbour");
    visit_trail_mark(trail, 5);
    visit_trail_step(trail, VISIT_BACK);
    visit_trail_step(trail, VISIT_FORWARD);
    expect_shape(trail, 0, 0);

    visit(trail, "one", 1);
    visit(trail, "one", 1);
    expect_shape(trail, 1, 0);
    visit(trail, "one", 9);
    visit(trail, "two", 1);
    expect_shape(trail, 3, 2);
    expect_place(trail, 1, "one", 9);
    require(strcmp(place.category, "") == 0, "a refused read leaves the output alone");

    struct visit_place bad = {.category = "", .note = "one", .line = 1};
    require(visit_trail_visit(trail, &bad) == VISIT_TRAIL_INVALID, "an empty category is refused");
    bad = (struct visit_place){.category = "alpha", .note = "", .line = 1};
    require(visit_trail_visit(trail, &bad) == VISIT_TRAIL_INVALID, "an empty note is refused");
    bad = (struct visit_place){.category = "alpha", .note = "one", .line = 0};
    require(visit_trail_visit(trail, &bad) == VISIT_TRAIL_INVALID, "line zero is refused");
    char wide[visit_trail_name_limit + 2];
    memset(wide, 'x', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    bad = (struct visit_place){.category = wide, .note = "one", .line = 1};
    require(visit_trail_visit(trail, &bad) == VISIT_TRAIL_INVALID, "a long category is refused");
    bad = (struct visit_place){.category = "alpha", .note = wide, .line = 1};
    require(visit_trail_visit(trail, &bad) == VISIT_TRAIL_INVALID, "a long note is refused");
    expect_shape(trail, 3, 2);
    visit_trail_destroy(trail);
    visit_trail_destroy(nullptr);
}

static void verify_steps(void)
{
    struct visit_trail *_Nonnull trail = created();
    struct visit_place place = {.category = "", .note = "", .line = 0};
    visit(trail, "one", 1);
    visit(trail, "two", 1);
    visit(trail, "three", 1);
    require(!visit_trail_peek(trail, VISIT_FORWARD, &place), "the newest place has nothing ahead");
    require(visit_trail_peek(trail, VISIT_BACK, &place) && strcmp(place.note, "two") == 0,
            "the place behind is the one visited before");
    expect_shape(trail, 3, 2);
    visit_trail_mark(trail, 40);
    visit_trail_mark(trail, 0);
    expect_place(trail, 2, "three", 40);
    visit_trail_step(trail, VISIT_BACK);
    visit_trail_step(trail, VISIT_BACK);
    visit_trail_step(trail, VISIT_BACK);
    expect_shape(trail, 3, 0);
    require(!visit_trail_peek(trail, VISIT_BACK, &place), "the oldest place has nothing behind");
    visit_trail_step(trail, VISIT_FORWARD);
    require(visit_trail_peek(trail, VISIT_FORWARD, &place) && strcmp(place.note, "three") == 0 &&
                place.line == 40,
            "the place ahead keeps the line it was left at");
    /* 途中から新しい所へ行くと、先（進む側）は捨てる。 */
    visit(trail, "four", 2);
    expect_shape(trail, 3, 2);
    expect_place(trail, 1, "two", 1);
    expect_place(trail, 2, "four", 2);
    visit_trail_step(trail, VISIT_FORWARD);
    expect_shape(trail, 3, 2);
    visit_trail_destroy(trail);
}

static void verify_limit(void)
{
    struct visit_trail *_Nonnull trail = created();
    for (size_t line = 1; line <= visit_trail_limit + 3; ++line)
        visit(trail, "one", line);
    expect_shape(trail, visit_trail_limit, visit_trail_limit - 1);
    expect_place(trail, 0, "one", 4);
    expect_place(trail, visit_trail_limit - 1, "one", visit_trail_limit + 3);
    visit_trail_destroy(trail);
}

static void verify_follow(void)
{
    struct visit_trail *_Nonnull trail = created();
    visit(trail, "one", 1);
    visit(trail, "two", 3);
    visit(trail, "one", 7);
    visit(trail, "three", 1);
    visit_trail_step(trail, VISIT_BACK);
    struct visit_place one = {.category = "alpha", .note = "one", .line = 1};
    struct visit_place uno = {.category = "beta", .note = "uno", .line = 1};
    visit_trail_retarget(trail, &one, &uno);
    expect_shape(trail, 4, 2);
    expect_place(trail, 0, "uno", 1);
    expect_place(trail, 2, "uno", 7);
    struct visit_place place = {.category = "", .note = "", .line = 0};
    require(visit_trail_at(trail, 2, &place) && strcmp(place.category, "beta") == 0,
            "a moved note carries its new category");
    visit_trail_recategorize(trail, "beta", "gamma");
    require(visit_trail_at(trail, 0, &place) && strcmp(place.category, "gamma") == 0,
            "a renamed category is followed");
    require(visit_trail_at(trail, 1, &place) && strcmp(place.category, "alpha") == 0,
            "other categories stay");

    /* いま居る所のノートを捨てると、その 1 つ古い側がいま居る所になる。 */
    struct visit_place gone = {.category = "gamma", .note = "uno", .line = 1};
    visit_trail_forget(trail, &gone);
    expect_shape(trail, 2, 0);
    expect_place(trail, 0, "two", 3);
    expect_place(trail, 1, "three", 1);

    /* 受け取れない名前へは向け直せないので、その件は捨てる。 */
    char wide[visit_trail_name_limit + 2];
    memset(wide, 'x', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    struct visit_place two = {.category = "alpha", .note = "two", .line = 1};
    struct visit_place far = {.category = "alpha", .note = wide, .line = 1};
    visit_trail_retarget(trail, &two, &far);
    expect_shape(trail, 1, 0);
    expect_place(trail, 0, "three", 1);
    visit_trail_recategorize(trail, "alpha", wide);
    expect_shape(trail, 0, 0);
    far = (struct visit_place){.category = wide, .note = "x", .line = 1};
    visit_trail_retarget(trail, &two, &far);
    expect_shape(trail, 0, 0);
    visit_trail_destroy(trail);
}

/* 間の件が消えて、同じ所が隣り合ったら 1 つにまとめる。 */
static void verify_merge(void)
{
    struct visit_trail *_Nonnull trail = created();
    visit(trail, "one", 1);
    visit(trail, "two", 1);
    visit(trail, "one", 1);
    visit(trail, "three", 1);
    struct visit_place two = {.category = "alpha", .note = "two", .line = 1};
    visit_trail_forget(trail, &two);
    expect_shape(trail, 2, 1);
    expect_place(trail, 0, "one", 1);
    expect_place(trail, 1, "three", 1);
    /* 先頭の件が消え、いま居る所より古い件が無くなったら、残りの先頭に立つ。 */
    visit_trail_step(trail, VISIT_BACK);
    struct visit_place one = {.category = "alpha", .note = "one", .line = 1};
    visit_trail_forget(trail, &one);
    expect_shape(trail, 1, 0);
    expect_place(trail, 0, "three", 1);
    visit_trail_destroy(trail);
}

/* 偽物の走査（A・B・C）と合うカテゴリ。 */
static const char *const categories_text =
    "{\"version\": 1, \"categories\": ["
    "{\"name\": \"B\", \"color\": \"#111111\", \"expanded\": true},"
    "{\"name\": \"A\", \"color\": \"#222222\", \"expanded\": true}]}";
static const char *const notes_text = "{\"version\": 1, \"notes\": [\"one\", \"two\"]}";

static struct persistence_port port;
static struct appearance_port looks;
static struct regex_port finder;

static struct folio_state *_Nonnull trail_state(struct persistence_adapter *_Nonnull adapter)
{
    port = test_adapter_port(adapter);
    looks = test_appearance_port();
    finder = test_regex_port();
    struct folio_state *state = nullptr;
    require(folio_state_create(test_ports(&port, &looks, &finder), &state) == FOLIO_STATE_READY,
            "state for the trail");
    return state;
}

static void open_note(struct folio_state *_Nonnull state, size_t category, size_t note)
{
    require(folio_state_select_note(state, category, note, FOLIO_UNTITLED_PROTECT) ==
                FOLIO_STATE_READY,
            "a note opens");
}

static void expect_target(struct folio_state *_Nonnull state, enum visit_direction direction,
                          struct note_ref wanted, size_t wanted_line)
{
    struct note_ref ref = {.category = 99, .note = 99};
    size_t line = 0;
    require(folio_state_visit_target(state, direction, &ref, &line), "there is a place to go");
    require(ref.category == wanted.category && ref.note == wanted.note, "the place is the note");
    require(line == wanted_line, "the place keeps its line");
    struct visit_place place = {.category = "", .note = "", .line = 0};
    require(folio_state_visit_peek(state, direction, &place) && place.line == wanted_line &&
                place.note[0] != '\0',
            "the same place can be read by name without changing anything");
}

static void expect_no_target(struct folio_state *_Nonnull state, enum visit_direction direction)
{
    struct note_ref ref = {.category = 99, .note = 99};
    size_t line = 77;
    require(!folio_state_visit_target(state, direction, &ref, &line), "there is nowhere to go");
    require(ref.category == 99 && line == 77, "a refused target leaves the outputs alone");
    struct visit_place place = {.category = "", .note = "", .line = 77};
    require(!folio_state_visit_peek(state, direction, &place) && place.line == 77,
            "and there is no name to read");
}

static void verify_state(void)
{
    struct persistence_adapter *_Nonnull adapter = test_adapter_create(categories_text, notes_text);
    struct folio_state *_Nonnull state = trail_state(adapter);
    /* 何も開いていないときは覚えない。 */
    folio_state_visit(state, 1);
    folio_state_mark_visit(state, 3);
    expect_no_target(state, VISIT_BACK);
    expect_no_target(state, VISIT_FORWARD);

    open_note(state, 0, 0);
    folio_state_visit(state, 1);
    folio_state_mark_visit(state, 12);
    open_note(state, 0, 1);
    /* いま居る所（0/0）が開いているノート（0/1）でなければ、行は直さない。 */
    folio_state_mark_visit(state, 30);
    folio_state_visit(state, 1);
    expect_target(state, VISIT_BACK, (struct note_ref){.category = 0, .note = 0}, 12);
    expect_no_target(state, VISIT_FORWARD);
    folio_state_visit_step(state, VISIT_BACK);
    expect_target(state, VISIT_FORWARD, (struct note_ref){.category = 0, .note = 1}, 1);
    expect_no_target(state, VISIT_BACK);

    /* ごみ箱へ移したノートへは進まない。 */
    open_note(state, 0, 0);
    require(folio_state_trash_note(state, (struct note_ref){.category = 0, .note = 1}, u"", 0) ==
                FOLIO_STATE_READY,
            "the other note is binned");
    expect_no_target(state, VISIT_FORWARD);
    folio_state_destroy(state);
    test_adapter_destroy(adapter);
}

/* #1518: the agenda is a place of the trail without names; Alt+← returns to it from a note. */
static void verify_agenda_place(void)
{
    struct visit_trail *_Nonnull trail = created();
    struct visit_place agenda = {
        .category = "x", .note = "y", .line = 9, .kind = VISIT_PLACE_AGENDA};
    visit(trail, "one", 4);
    require(visit_trail_visit(trail, &agenda) == VISIT_TRAIL_ACCEPTED &&
                visit_trail_visit(trail, &agenda) == VISIT_TRAIL_ACCEPTED,
            "the agenda is a place, and the same place twice is one");
    expect_shape(trail, 2, 1);
    visit_trail_mark(trail, 7);
    struct visit_place place = {.category = "", .note = "", .line = 0};
    require(visit_trail_at(trail, 1, &place) && place.kind == VISIT_PLACE_AGENDA &&
                place.category[0] == '\0' && place.note[0] == '\0' && place.line == 0,
            "the agenda keeps no names and no line, even when marked");
    visit(trail, "two", 1);
    visit_trail_step(trail, VISIT_BACK);
    require(visit_trail_peek(trail, VISIT_BACK, &place) && place.kind == VISIT_PLACE_NOTE &&
                strcmp(place.note, "one") == 0,
            "back from the agenda is the note before it");
    struct visit_place gone = {.category = "alpha", .note = "one", .line = 1};
    visit_trail_forget(trail, &gone);
    visit_trail_recategorize(trail, "", "beta");
    expect_shape(trail, 2, 0);
    require(visit_trail_at(trail, 0, &place) && place.kind == VISIT_PLACE_AGENDA,
            "forgetting a note and renaming a category leave the agenda as it is");
    struct visit_place note = {.category = "alpha", .note = "two", .line = 1};
    require(visit_trail_visit(trail, &note) == VISIT_TRAIL_ACCEPTED, "same note from the agenda");
    expect_shape(trail, 2, 1);
    visit_trail_destroy(trail);
}

void run_visit_trail_tests(void)
{
    verify_agenda_place();
    verify_visit();
    verify_steps();
    verify_limit();
    verify_follow();
    verify_merge();
    verify_state();
}
