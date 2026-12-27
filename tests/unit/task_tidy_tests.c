/* #1544 / ADR0137 decision 6: which done tasks leave a task list, what stays, and the archive they
 * are added to. Core only. */
#include "allocation_probe.h"
#include "note_text.h"
#include "persisted_size_limit.h"
#include "task_lines.h"
#include "task_shelf.h"
#include "task_tidy.h"
#include "text_buffer.h"
#include "unit_tests.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIST "---\ntasks: true\n---\n"
#define KEPT "---\narchive: true\n---\n"

static const struct diagram_date today = {2026, 12, 20};

static struct note_text *_Nonnull tidy_note(const char *_Nonnull source)
{
    struct note_text *value = nullptr;
    require(note_text_create(source, strlen(source), &value) == NOTE_TEXT_ACCEPTED,
            "tidy fixture is valid");
    return value;
}

static struct task_tidy *_Nullable tidied(const char *_Nonnull source)
{
    struct note_text *text = tidy_note(source);
    struct task_tidy *tidy = nullptr;
    enum task_tidy_outcome made = task_tidy_create(text, &tidy);
    require(made == (tidy != nullptr ? TASK_TIDY_READY : TASK_TIDY_NOTHING),
            "done tasks are found, or there are none");
    note_text_destroy(text);
    return tidy;
}

static bool reads(const struct note_text *_Nullable text, const char *_Nonnull expected)
{
    bool same = text != nullptr && strcmp(note_text_bytes(text), expected) == 0;
    if (!same)
        printf("expected:\n%s\nmade:\n%s\n", expected,
               text == nullptr ? "(nothing)" : note_text_bytes(text));
    return same;
}

/* source with its done tasks gone is rest, and an empty archive with them is shelf (after its
 * header). */
static void moves(const char *_Nonnull source, const char *_Nonnull rest,
                  const char *_Nonnull shelf, const char *_Nonnull message)
{
    struct task_tidy *tidy = tidied(source);
    struct note_text *left = nullptr;
    struct note_text *empty = nullptr;
    struct note_text *archive = nullptr;
    require(tidy != nullptr && task_tidy_rest(tidy, &left) == TASK_TIDY_READY && reads(left, rest),
            message);
    require(task_shelf_empty(LINE_ENDING_LF, &empty) == TASK_TIDY_READY && empty != nullptr &&
                reads(empty, KEPT) &&
                task_shelf_add(empty, tidy, today, &archive) == TASK_TIDY_READY &&
                archive != nullptr && strncmp(note_text_bytes(archive), KEPT, sizeof KEPT - 1) == 0,
            message);
    struct note_text *body = tidy_note(note_text_bytes(archive) + sizeof KEPT - 1);
    require(reads(body, shelf), message);
    note_text_destroy(body);
    note_text_destroy(archive);
    note_text_destroy(empty);
    note_text_destroy(left);
    task_tidy_destroy(tidy);
}

static void stays(const char *_Nonnull source, const char *_Nonnull message)
{
    struct task_tidy *tidy = tidied(source);
    require(tidy == nullptr, message);
}

static void verify_items(void)
{
    struct note_text *text =
        tidy_note(LIST "- [x] a\n  more\nlazy\n\n  - child\n    ```\n    code\n\n    ```\n\n"
                       "- [ ] b\n> - [ ] q\n\n1. [x] c");
    struct task_lines *lines = nullptr;
    require(task_lines_create(text, &lines) == TASK_LINES_READY && task_lines_count(lines) == 4,
            "four tasks");
    const char *source = note_text_bytes(text);
    struct note_byte_span first = task_lines_item(lines, 0);
    struct note_byte_span second = task_lines_item(lines, 1);
    struct note_byte_span third = task_lines_item(lines, 2);
    struct note_byte_span last = task_lines_item(lines, 3);
    require(strncmp(source + first.start, "- [x] a", 7) == 0 && first.end == second.start &&
                second.end == third.start && strncmp(source + third.start, "> - [ ] q", 9) == 0 &&
                strncmp(source + third.end, "\n1. [x]", 7) == 0 &&
                last.end == note_text_length(text),
            "an item is all its lines, to the first one that is not in it");
    require(task_lines_level(lines, 0) == 1 && task_lines_level(lines, 3) == 1, "top items");
    task_lines_destroy(lines);
    note_text_destroy(text);
}

static void verify_moved(void)
{
    moves(LIST "# A\n\n- [ ] p @2026-12-18\n- [x] d @done(2026-12-17)\n  - [x] e "
               "@done(2026-11-16)\n  - memo\n- [-] h\n\n## B\n\n- [x] m @done(2026-12-18)\n"
               "- [ ] n\n",
          LIST "# A\n\n- [ ] p @2026-12-18\n- [-] h\n\n## B\n\n- [ ] n\n",
          "\n## 2026-12\n\n- [x] d @done(2026-12-17)\n  - [x] e @done(2026-11-16)\n  - memo\n"
          "- [x] m @done(2026-12-18)\n",
          "a done task goes with what hangs under it; the headings stay");
    struct task_tidy *tidy = tidied(LIST "# A\n\n- [x] d\n  - [x] e\n\n  text\n- [ ] h\n- [X] m\n");
    require(tidy != nullptr && task_tidy_count(tidy) == 2 && task_tidy_rows(tidy) == 4 &&
                task_tidy_at(tidy, 0).level == 1 && task_tidy_at(tidy, 0).column == 0 &&
                task_tidy_kept(tidy) == 0,
            "two tasks on four lines: a child and a blank line are not counted");
    struct task_tidy *some = tidied(LIST "- [x] a\n- [x] b\n  - [ ] open\n- [x] c\n  - [x] d\n"
                                         "    - [-] held\n- [ ] p\n  - [x] q\n> - [x] quoted\n");
    require(some != nullptr && task_tidy_count(some) == 1 && task_tidy_kept(some) == 2,
            "the done tasks that stay for a task under them are counted; one under a task in "
            "progress or inside a quote is not");
    task_tidy_destroy(some);
    const char *source = note_text_bytes(task_tidy_text(tidy));
    struct note_byte_span lines = task_tidy_at(tidy, 0).lines;
    require(strncmp(source + lines.start, "- [x] d", 7) == 0 &&
                strncmp(source + lines.end, "- [ ] h", 7) == 0,
            "the lines of the first");
    task_tidy_destroy(tidy);
    moves(LIST "- [x] a", LIST, "\n## 2026-12\n\n- [x] a\n", "without a last newline");
    moves(LIST "- [ ] b\n- [x] a", LIST "- [ ] b\n", "\n## 2026-12\n\n- [x] a\n", "at the end");
    moves(LIST "- [x] a\n  one\ntwo\n\n  three\n\n\n- [ ] b\n", LIST "\n\n- [ ] b\n",
          "\n## 2026-12\n\n- [x] a\n  one\ntwo\n\n  three\n",
          "its paragraphs go, the blank lines after it stay");
    moves(LIST "# H\n\n- [x] a\n\n- [x] b\n\n\n- [ ] c\n", LIST "# H\n\n- [ ] c\n",
          "\n## 2026-12\n\n- [x] a\n- [x] b\n", "blank lines do not pile up");
    moves(LIST "- [x] a @done(2026-11-30)\n- [x] b\n- [x] c @done(2027-01-01)\n- [x] d "
               "@done(2026-11-02)\n",
          LIST,
          "\n## 2027-01\n\n- [x] c @done(2027-01-01)\n\n## 2026-12\n\n- [x] b\n\n## 2026-11\n\n"
          "- [x] a @done(2026-11-30)\n- [x] d @done(2026-11-02)\n",
          "the newest month is first; in a month the source's order");
    moves(LIST "- [x] a\n  ```\n  - [x] code\n\n  x\n  ```\n- [ ] b\n", LIST "- [ ] b\n",
          "\n## 2026-12\n\n- [x] a\n  ```\n  - [x] code\n\n  x\n  ```\n",
          "a code block goes whole");
}

static void verify_shapes(void)
{
    moves(LIST "- group\n    - [x] a\n        - b\n      text\n- [ ] c\n",
          LIST "- group\n- [ ] c\n", "\n## 2026-12\n\n- [x] a\n    - b\n  text\n",
          "moved to the left edge with its shape");
    moves(LIST "1. one\n   1) [x] a\n\n      text\n   2) [ ] b\n", LIST "1. one\n\n   2) [ ] b\n",
          "\n## 2026-12\n\n1) [x] a\n\n   text\n",
          "a numbered item: what stays keeps reading as a list");
    moves(LIST "- g\n\t- [x] a\n\t\t- b\n", LIST "- g\n", "\n## 2026-12\n\n- [x] a\n\t- b\n",
          "tabs of whole stops stay tabs");
    moves(LIST "- g\n  -\t[x] a\n\t- b\n\t\tcode\n", LIST "- g\n",
          "\n## 2026-12\n\n- [x] a\n  - b\n      code\n", "other tabs become the blanks they were");
}

static void verify_stays(void)
{
    stays("- [x] a\n", "an ordinary note");
    stays(LIST "- [ ] a\n- [-] b\n- c\n\n[x] d\n", "nothing is done");
    stays(LIST "- [ ] a\n  - [x] b\n- [-] c\n  - d\n    - [x] e\n",
          "a done child of a task not done stays, at any depth");
    stays(LIST "- [x] a\n  - [ ] b\n- [x] c\n  - d\n    - [-] e\n- [x] f\n  - [x] g\n    - [ ] h\n",
          "a done task over one that is not done stays whole");
    stays(LIST "- [x] a\n      - [ ] read as text\n- [x] b\n  ```\n  - [-] in code\n  ```\n"
               "- [x] c\n  > 1. [ ] quoted\n- [x] d\n  - - [ ]\n- [x] e\n  + [ ]\tf\n",
          "so does one over a line that only looks like one");
    stays(LIST "> - [x] a\n\n- - [x] b\n", "in a quote, or after another marker");
    stays(LIST "```\n- [x] a\n```\n\n    - [x] b\n", "code is no task");
    moves(LIST "- [x] a\n  [link] [x] - [ and \\[ ]\n  -[ ] c\n", LIST,
          "\n## 2026-12\n\n- [x] a\n  [link] [x] - [ and \\[ ]\n  -[ ] c\n",
          "other brackets do not keep it");
}

/* What stays reads as it did. */
static void verify_joins(void)
{
    moves(LIST "text\n- [x] a\n---\nend\n", LIST "text\n\n---\nend\n", "\n## 2026-12\n\n- [x] a\n",
          "a rule does not become a heading");
    moves(LIST "text\n1. [x] a\n2. [ ] b\n", LIST "text\n\n2. [ ] b\n",
          "\n## 2026-12\n\n1. [x] a\n", "a list does not become text");
    moves(LIST "- p\n  - [x] a\n  ---\n", LIST "- p\n\n  ---\n", "\n## 2026-12\n\n- [x] a\n",
          "a list item does not become a heading");
    /* Without its child the empty item ends at the blank line, and the text would be code. */
    struct task_tidy *tidy = tidied(LIST "-\n  1. [x] a\n\n    t\n");
    struct note_text *left = nullptr;
    require(tidy != nullptr && task_tidy_rest(tidy, &left) == TASK_TIDY_UNFIT && left == nullptr,
            "nothing is made when what stays would be read as code");
    task_tidy_destroy(tidy);
}

/* archive with the done tasks of source added is expected. */
static void shelves(const char *_Nonnull archive, const char *_Nonnull source,
                    const char *_Nonnull expected, const char *_Nonnull message)
{
    struct task_tidy *tidy = tidied(source);
    struct note_text *before = tidy_note(archive);
    struct note_text *after = nullptr;
    require(tidy != nullptr && task_shelf_add(before, tidy, today, &after) == TASK_TIDY_READY &&
                reads(after, expected),
            message);
    note_text_destroy(after);
    note_text_destroy(before);
    task_tidy_destroy(tidy);
}

static void verify_shelves(void)
{
    static const char december[] = LIST "- [x] new @done(2026-12-20)\n";
    shelves(KEPT "\n## 2026-12\n\n- [x] old\n\n## 2026-11\n\n- [x] older\n", december,
            KEPT "\n## 2026-12\n\n- [x] old\n- [x] new @done(2026-12-20)\n\n## 2026-11\n\n- [x] "
                 "older\n",
            "after what its month has");
    shelves(KEPT "\npreface\n\n## 2027-01\n- [x] a\n## 2026-11\n- [x] b", december,
            KEPT "\npreface\n\n## 2027-01\n- [x] a\n\n## 2026-12\n\n- [x] new "
                 "@done(2026-12-20)\n\n## 2026-11\n- [x] b",
            "a new month between a newer and an older one");
    shelves(KEPT "# Mine\n\n## 2027-01\n\n- [x] a", december,
            KEPT "# Mine\n\n## 2027-01\n\n- [x] a\n\n## 2026-12\n\n- [x] new @done(2026-12-20)\n",
            "the oldest month at the end");
    shelves(KEPT "## 2026-12\nby hand\n\n### part\n\nmore\n# Other\n- x\n", december,
            KEPT "## 2026-12\nby hand\n\n### part\n\nmore\n\n- [x] new @done(2026-12-20)\n\n# "
                 "Other\n- x\n",
            "before the next heading of the first two levels, whatever was written");
    shelves(KEPT "## 2026-12", december, KEPT "## 2026-12\n\n- [x] new @done(2026-12-20)\n",
            "an empty month");
    shelves(KEPT "## 2026-12 winter\n\n# 2026-12\n\n## 2026-13\n\n## 2026-00\n\n## 26-12\n\n"
                 "## 2026/12\n\n- ## 2026-12\n\n> ## 2026-12\n\n```\n## 2026-12\n```\n",
            december,
            KEPT "## 2026-12 winter\n\n# 2026-12\n\n## 2026-13\n\n## 2026-00\n\n## 26-12\n\n"
                 "## 2026/12\n\n- ## 2026-12\n\n> ## 2026-12\n\n```\n## 2026-12\n```\n\n"
                 "## 2026-12\n\n- [x] new @done(2026-12-20)\n",
            "only a month's own heading is one");
    shelves("---\r\narchive: true\r\n---\r\n\r\n##  2026-12  \r\n\r\n- [x] old\r\n", december,
            "---\r\narchive: true\r\n---\r\n\r\n##  2026-12  \r\n\r\n- [x] old\r\n- [x] new "
            "@done(2026-12-20)\r\n",
            "the archive's newlines");
    shelves(KEPT "\n## 2026-12\n\n- [x] old\n", "---\r\ntasks: true\r\n---\r\n- [x] a\r\n  b\r\n",
            KEPT "\n## 2026-12\n\n- [x] old\n- [x] a\n  b\n", "and not the source's");
    shelves(KEPT "\n## 2026-12\n\nhand\nTitle\n===\n\n## 2026-11\n", december,
            KEPT "\n## 2026-12\n\n- [x] new @done(2026-12-20)\n\nhand\nTitle\n===\n\n## "
                 "2026-11\n",
            "an underlined heading ends the month too");
    shelves(KEPT "\n## 2026-12\n\n- [x] old\n", LIST "1. [ ] a\n2. [x] b\n\ntext\n\n* [x] c\n",
            KEPT "\n## 2026-12\n\n- [x] old\n2. [x] b\n* [x] c\n", "lists of other kinds");
    shelves(KEPT "\n## 2026-12\n\n- [x] old\n  ```\n  open\n", december,
            KEPT "\n## 2026-12\n\n- [x] old\n  ```\n  open\n- [x] new @done(2026-12-20)\n",
            "a code block ends with its list item");
}

static void verify_refusals(void)
{
    struct task_tidy *tidy = tidied(LIST "- [x] a\n");
    struct note_text *archive = tidy_note(KEPT "```\nnever closed\n");
    struct note_text *out = nullptr;
    require(tidy != nullptr && task_shelf_add(archive, tidy, today, &out) == TASK_TIDY_UNFIT &&
                out == nullptr,
            "an archive that ends in an open code block takes nothing");
    note_text_destroy(archive);
    size_t length = persisted_size_limit;
    char *large = malloc(length + 1);
    require(large != nullptr, "a large archive");
    if (large == nullptr)
        return; /* never: require stops */
    memset(large, 'a', length);
    for (size_t at = 4096; at < length; at += 4096)
        large[at] = '\n';
    memcpy(large, KEPT, sizeof KEPT - 1);
    large[length] = '\0';
    archive = tidy_note(large);
    free(large);
    require(task_shelf_add(archive, tidy, today, &out) == TASK_TIDY_TOO_LARGE && out == nullptr,
            "nor does a full one");
    note_text_destroy(archive);
    task_tidy_destroy(tidy);
    struct text_buffer *many = nullptr;
    require(text_buffer_create(&many) == TEXT_BUFFER_ACCEPTED, "many tasks");
    text_buffer_append_text(many, LIST);
    for (size_t at = 0; at <= task_lines_max_count; ++at)
        text_buffer_append_text(many, "- [x] a\n");
    struct note_text *text = tidy_note(text_buffer_bytes(many));
    tidy = nullptr;
    require(task_tidy_create(text, &tidy) == TASK_TIDY_LIMIT && tidy == nullptr,
            "a list with too many tasks is refused");
    note_text_destroy(text);
    text_buffer_destroy(many);
}

/* True once the nth allocation is past the last one; each earlier one is reported. */
static bool tidy_allocation(size_t nth)
{
    struct note_text *text =
        tidy_note(LIST "text\n- [x] a @done(2026-11-01)\n  - b\n---\n- [x] c\n");
    struct note_text *archive = tidy_note(KEPT "\n## 2026-12\n\n- [x] old\n");
    struct task_tidy *tidy = nullptr;
    struct note_text *rest = nullptr;
    struct note_text *full = nullptr;
    struct note_text *empty = nullptr;
    allocation_probe_fail_at(nth);
    enum task_tidy_outcome made = task_tidy_create(text, &tidy);
    if (made == TASK_TIDY_READY)
        made = task_tidy_rest(tidy, &rest);
    if (made == TASK_TIDY_READY)
        made = task_shelf_empty(LINE_ENDING_CRLF, &empty);
    if (made == TASK_TIDY_READY)
        made = task_shelf_add(archive, tidy, today, &full);
    bool reached = allocation_probe_calls() >= nth;
    allocation_probe_fail_at(0);
    require(made == (reached ? TASK_TIDY_OUT_OF_MEMORY : TASK_TIDY_READY) &&
                (full != nullptr) == !reached,
            "each failed allocation is reported and makes nothing");
    note_text_destroy(empty);
    note_text_destroy(full);
    note_text_destroy(rest);
    task_tidy_destroy(tidy);
    note_text_destroy(archive);
    note_text_destroy(text);
    return !reached;
}

void run_task_tidy_tests(void)
{
    verify_items();
    verify_moved();
    verify_shapes();
    verify_stays();
    verify_joins();
    verify_shelves();
    verify_refusals();
    /* Only the measuring build fails an allocation; elsewhere the first round is a plain run. */
    size_t nth = 1;
    while (nth < 8192 && !tidy_allocation(nth))
        ++nth;
    printf("tidying done tasks: %zu allocation failures\n", nth - 1);
    require(nth < 8192, "every allocation of tidying is failed once");
}
