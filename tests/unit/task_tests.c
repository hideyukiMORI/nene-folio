/* #1521 / ADR0137: the task list mark, task lines and the replacement that changes one line's
 * state. Core only; nothing reads a clock (the day is given). */
#include "allocation_probe.h"
#include "diagram_calendar.h"
#include "note_metadata.h"
#include "note_tag.h"
#include "note_tags.h"
#include "note_text.h"
#include "persisted_size_limit.h"
#include "replace_edit.h"
#include "task_lines.h"
#include "task_mark_target.h"
#include "text_buffer.h"
#include "unit_tests.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct diagram_date today = {2026, 12, 19};

static struct note_text *_Nonnull note(const char *_Nonnull source)
{
    struct note_text *value = nullptr;
    require(note_text_create(source, strlen(source), &value) == NOTE_TEXT_ACCEPTED,
            "task note fixture is valid");
    return value;
}

static enum note_tasks_mark mark_of(const char *_Nonnull source)
{
    struct note_text *body = note(source);
    enum note_tasks_mark mark = note_metadata_tasks(note_text_metadata(body));
    note_text_destroy(body);
    return mark;
}

static void mark_reading(void)
{
    require(mark_of("# Body\n- [ ] a") == NOTE_TASKS_MARK_OFF,
            "a note without a header is ordinary");
    require(mark_of("---\ntitle: x\n---\nBody") == NOTE_TASKS_MARK_OFF,
            "a header without the key is ordinary");
    require(mark_of("---\ntasks: false\n---\nBody") == NOTE_TASKS_MARK_OFF, "false is ordinary");
    require(mark_of("---\ntasks: FALSE # off\n---\nBody") == NOTE_TASKS_MARK_OFF,
            "every core schema spelling of false");
    require(mark_of("---\ntasks: true\n---\nBody") == NOTE_TASKS_MARK_ON, "true is a task list");
    require(mark_of("---\ntitle: x\ntasks: True # mark\ntags: [a]\n---\nBody") ==
                NOTE_TASKS_MARK_ON,
            "True with a comment among other keys");
    require(mark_of("---\r\ntasks: TRUE\r\n---\r\nBody") == NOTE_TASKS_MARK_ON, "CRLF header");
    static const char *const unreadable[] = {
        "---\ntasks: \"true\"\n---\nBody",  "---\ntasks: yes\n---\nBody",
        "---\ntasks: 1\n---\nBody",         "---\ntasks: ~\n---\nBody",
        "---\ntasks:\n---\nBody",           "---\ntasks: [true]\n---\nBody",
        "---\ntasks:\n  - true\n---\nBody", "---\ntasks: |\n  true\n---\nBody",
        "---\ntasks: true\nBody",           "---\ntasks: true\nnested:\n  key: 1\n---\nBody"};
    for (size_t index = 0; index < sizeof unreadable / sizeof unreadable[0]; ++index)
        require(mark_of(unreadable[index]) == NOTE_TASKS_MARK_UNREADABLE,
                "a value that is not true or false, or an unreadable header, is unreadable");
    struct note_text *body = note("---\ntasks: true\ntags: [a, b]\n---\nBody");
    require(note_metadata_status(note_text_metadata(body)) == NOTE_METADATA_SUPPORTED &&
                note_tags_count(note_metadata_tags(note_text_metadata(body))) == 2,
            "the mark is read by the same parser as the tags");
    note_text_destroy(body);
}

static size_t units_length(const char16_t *_Nonnull units)
{
    size_t count = 0;
    while (units[count] != u'\0')
        ++count;
    return count;
}

static void require_edit(const struct replace_edit *_Nonnull edit, struct note_search_span span,
                         const char16_t *_Nonnull units, const char *_Nonnull description)
{
    size_t count = units_length(units);
    struct note_search_span actual = replace_edit_span(edit);
    require(actual.start == span.start && actual.end == span.end &&
                replace_edit_length(edit) == count &&
                memcmp(replace_edit_units(edit), units, (count + 1) * sizeof *units) == 0,
            description);
}

static void mark_edit(const char *_Nonnull source, enum note_tasks_mark wanted,
                      struct note_search_span span, const char16_t *_Nonnull units)
{
    struct note_text *body = note(source);
    struct replace_edit *edit = nullptr;
    enum note_tasks_edit_outcome outcome =
        wanted == NOTE_TASKS_MARK_ON ? note_metadata_mark_tasks(note_text_metadata(body), &edit)
                                     : note_metadata_unmark_tasks(note_text_metadata(body), &edit);
    require(outcome == NOTE_TASKS_EDIT_READY && edit != nullptr, "the mark changes");
    require_edit(edit, span, units, "the mark is one native replacement of the expected range");
    replace_edit_destroy(edit);
    note_text_destroy(body);
}

static void mark_refused(const char *_Nonnull source, enum note_tasks_mark wanted,
                         enum note_tasks_edit_outcome expected)
{
    struct note_text *body = note(source);
    struct replace_edit *held = nullptr;
    require(replace_edit_create((struct note_search_span){1, 2}, 0, &held) == REPLACE_EDIT_READY,
            "held edit fixture");
    struct replace_edit *out = held;
    enum note_tasks_edit_outcome outcome =
        wanted == NOTE_TASKS_MARK_ON ? note_metadata_mark_tasks(note_text_metadata(body), &out)
                                     : note_metadata_unmark_tasks(note_text_metadata(body), &out);
    require(outcome == expected && out == held, "a refused mark change preserves out");
    replace_edit_destroy(held);
    note_text_destroy(body);
}

static void full_header(char *_Nonnull out, size_t capacity)
{
    size_t at = (size_t)snprintf(out, capacity, "---\n");
    for (size_t key = 0; key < note_metadata_max_keys; ++key)
        at += (size_t)snprintf(out + at, capacity - at, "k%zu: v\n", key);
    snprintf(out + at, capacity - at, "---\nBody");
}

static void mark_edits(void)
{
    mark_edit("# Body", NOTE_TASKS_MARK_ON, (struct note_search_span){0, 0},
              u"---\rtasks: true\r---\r");
    mark_edit("---\ntitle: x # keep\n---\nBody", NOTE_TASKS_MARK_ON,
              (struct note_search_span){20, 20}, u"tasks: true\r");
    mark_edit("---\r\ntitle: x\r\n---\r\nBody", NOTE_TASKS_MARK_ON,
              (struct note_search_span){13, 13}, u"tasks: true\r");
    mark_edit("---\ntasks: false # keep\n---\nBody", NOTE_TASKS_MARK_ON,
              (struct note_search_span){11, 16}, u"true");
    mark_edit("---\ntitle: \"日本\"\ntasks: TRUE\n---\nBody", NOTE_TASKS_MARK_OFF,
              (struct note_search_span){23, 27}, u"false");
    mark_refused("---\ntasks: true\n---\nBody", NOTE_TASKS_MARK_ON, NOTE_TASKS_EDIT_UNCHANGED);
    mark_refused("---\ntasks: false\n---\nBody", NOTE_TASKS_MARK_OFF, NOTE_TASKS_EDIT_UNCHANGED);
    mark_refused("Body", NOTE_TASKS_MARK_OFF, NOTE_TASKS_EDIT_UNCHANGED);
    mark_refused("---\ntasks: yes\n---\nBody", NOTE_TASKS_MARK_ON, NOTE_TASKS_EDIT_UNREADABLE);
    mark_refused("---\ntasks: yes\n---\nBody", NOTE_TASKS_MARK_OFF, NOTE_TASKS_EDIT_UNREADABLE);
    mark_refused("---\ntasks: true\nBody", NOTE_TASKS_MARK_OFF, NOTE_TASKS_EDIT_UNAVAILABLE);
    mark_refused("---\n\"title\": x\n---\nBody", NOTE_TASKS_MARK_ON, NOTE_TASKS_EDIT_UNAVAILABLE);
    static char header[2048];
    full_header(header, sizeof header);
    require(mark_of(header) == NOTE_TASKS_MARK_OFF, "the full header is readable");
    mark_refused(header, NOTE_TASKS_MARK_ON, NOTE_TASKS_EDIT_LIMIT);
}

/* The tag edit already copies unknown keys; the `tasks` line is one, and stays as written. */
static void tags_keep_the_mark(void)
{
    struct note_tag *owned[2] = {nullptr, nullptr};
    require(note_tag_create("a", 1, &owned[0]) == NOTE_TAG_READY &&
                note_tag_create("b", 1, &owned[1]) == NOTE_TAG_READY,
            "tag fixtures");
    const struct note_tag *names[2] = {owned[0], owned[1]};
    struct note_tags *desired = nullptr;
    require(note_tags_create(names, 2, &desired) == NOTE_TAGS_READY, "desired tags");
    static const char *const sources[] = {"---\ntasks: true # list\ntags: [a]\n---\nBody",
                                          "---\ntags:\n  - a\ntasks: True\n---\nBody",
                                          "---\ntasks: true\n---\nBody"};
    static const char *const expected[] = {
        "---\ntasks: true # list\ntags: [a, \"b\"]\n---\nBody",
        "---\ntags:\n  - a\n  - \"b\"\ntasks: True\n---\nBody",
        "---\ntasks: true\ntags:\n  - \"a\"\n  - \"b\"\n---\nBody"};
    for (size_t index = 0; index < 3; ++index)
    {
        struct note_text *body = note(sources[index]);
        struct note_text *changed = nullptr;
        require(note_metadata_rewrite(note_text_metadata(body), desired, &changed) ==
                        NOTE_TAG_EDIT_READY &&
                    same_text(note_text_bytes(changed), expected[index]) &&
                    note_metadata_tasks(note_text_metadata(changed)) == NOTE_TASKS_MARK_ON,
                "a tag change leaves the tasks line and its mark as they were");
        note_text_destroy(changed);
        note_text_destroy(body);
    }
    note_tags_destroy(desired);
    note_tag_destroy(owned[0]);
    note_tag_destroy(owned[1]);
}

static struct task_lines *_Nonnull lines_of(const struct note_text *_Nonnull body)
{
    struct task_lines *lines = nullptr;
    require(task_lines_create(body, &lines) == TASK_LINES_READY, "task lines are collected");
    return lines;
}

static int32_t day(int year, int month, int date)
{
    int32_t value = 0;
    require(diagram_calendar_day((struct diagram_date){year, month, date}, &value), "a real day");
    return value;
}

/* The one task line of `- [ ] <text>` in a task list. */
static struct task_line single(const char *_Nonnull text, size_t *_Nonnull count)
{
    char source[256];
    snprintf(source, sizeof source, "---\ntasks: true\n---\n- [ ] %s\n", text);
    struct note_text *body = note(source);
    struct task_lines *lines = lines_of(body);
    *count = task_lines_count(lines);
    struct task_line line = {.state = TASK_STATE_IN_PROGRESS};
    if (*count == 1)
        line = task_lines_at(lines, 0);
    task_lines_destroy(lines);
    note_text_destroy(body);
    return line;
}

static struct task_date date_of(const char *_Nonnull text)
{
    size_t count = 0;
    struct task_line line = single(text, &count);
    require(count == 1, "the fixture is one task line");
    return line.date;
}

static void states_and_numbers(void)
{
    struct note_text *body = note("---\ntasks: true\n---\n# Today\n- [ ] open\n- [-] held\r\n"
                                  "- [x] done\r* [X] DONE\n\n1. [ ] numbered\n- [y] no\n- [ ]\n"
                                  "- []  no\n[ ] not an item\n- [ ]x no\n");
    struct task_lines *lines = lines_of(body);
    require(task_lines_count(lines) == 5, "four bullet tasks and a numbered one");
    static const enum task_state states[] = {TASK_STATE_IN_PROGRESS, TASK_STATE_ON_HOLD,
                                             TASK_STATE_DONE, TASK_STATE_DONE,
                                             TASK_STATE_IN_PROGRESS};
    static const size_t numbers[] = {5, 6, 7, 8, 10};
    for (size_t index = 0; index < 5; ++index)
        require(task_lines_at(lines, index).state == states[index] &&
                    task_lines_number(lines, index) == numbers[index],
                "state and source line (LF, CRLF and a lone CR each end one line)");
    struct task_tally tally = task_lines_tally(lines);
    require(tally.open + tally.held + tally.done == 5, "every line is counted in one state");
    struct task_line first = task_lines_at(lines, 0);
    const char *source = note_text_bytes(body);
    require(source[first.mark] == ' ' && source[first.mark - 1] == '[' &&
                first.text.start == first.mark + 3 && first.text.end - first.text.start == 4 &&
                memcmp(source + first.text.start, "open", 4) == 0 &&
                first.date.kind == TASK_DATE_NONE && first.done.kind == TASK_DATE_NONE &&
                first.date_word.start == first.text.end && first.done_word.start == first.text.end,
            "byte ranges of the mark and the text; no date");
    task_lines_destroy(lines);
    note_text_destroy(body);
}

static void containers(void)
{
    struct note_text *body =
        note("---\ntasks: true\n---\n> - [ ] quoted\n\n- parent\n  - [-] child\n    - [x] deep\n\n"
             "```\n- [ ] fenced\n```\n\n    - [ ] indented code\n\n- item\n\n  [ ] second "
             "paragraph\n\n| a |\n| - |\n| - [ ] cell |\n");
    struct task_lines *lines = lines_of(body);
    require(task_lines_count(lines) == 3 && task_lines_number(lines, 0) == 4 &&
                task_lines_number(lines, 1) == 7 && task_lines_number(lines, 2) == 8 &&
                task_lines_at(lines, 1).state == TASK_STATE_ON_HOLD,
            "quotes and nested items follow the reading view; code and tables are never read");
    task_lines_destroy(lines);
    note_text_destroy(body);
}

static void ordinary_notes(void)
{
    static const char *const sources[] = {"- [ ] a\n- [x] b\n", "---\ntasks: false\n---\n- [ ] a\n",
                                          "---\ntasks: yes\n---\n- [ ] a\n",
                                          "---\ntasks: true\n---\nNo list\n"};
    for (size_t index = 0; index < 4; ++index)
    {
        struct note_text *body = note(sources[index]);
        struct task_lines *lines = lines_of(body);
        require(task_lines_count(lines) == 0, "a note without the mark has no task lines");
        task_lines_destroy(lines);
        note_text_destroy(body);
    }
}

static void date_shapes(void)
{
    struct task_date date = date_of("call @2026-12-22");
    require(date.kind == TASK_DATE_DAY && date.first_day == day(2026, 12, 22) &&
                date.last_day == date.first_day,
            "a whole day");
    date = date_of("@2026-12-22T14:05 meeting");
    require(date.kind == TASK_DATE_TIME && date.first_minute == 14 * 60 + 5 &&
                date.last_minute == date.first_minute && date.first_day == day(2026, 12, 22),
            "a time");
    date = date_of("x @2026-12-22T14:00-15:30");
    require(date.kind == TASK_DATE_TIME_RANGE && date.first_minute == 840 &&
                date.last_minute == 930,
            "a time range");
    date = date_of("x @2026-12-22..2026-12-26");
    require(date.kind == TASK_DATE_DAY_RANGE && date.first_day == day(2026, 12, 22) &&
                date.last_day == day(2026, 12, 26),
            "a due range");
    require(date_of("x @2028-02-29").kind == TASK_DATE_DAY &&
                date_of("x @0001-01-01T00:00").kind == TASK_DATE_TIME &&
                date_of("x @2026-12-22T00:00-23:59").kind == TASK_DATE_TIME_RANGE &&
                date_of("x @2026-12-22T09:00-09:00").kind == TASK_DATE_TIME_RANGE &&
                date_of("x @2026-12-22..2026-12-22").kind == TASK_DATE_DAY_RANGE,
            "a leap day, the first year and ranges that end where they start");
}

static void dates_not_read(void)
{
    static const char *const texts[] = {"x @2026-02-30",
                                        "x @2027-02-29",
                                        "x @2026-13-01",
                                        "x @0000-01-01",
                                        "x @2026-12-22T24:00",
                                        "x @2026-12-22T14:60",
                                        "x @2026-12-26..2026-12-22",
                                        "x @2026-12-22T15:00-14:00",
                                        "x @2026-12-22T1:00",
                                        "x @2026-12-2",
                                        "x@2026-12-22",
                                        "x @2026-12-22,",
                                        "x (@2026-12-22)",
                                        "x `@2026-12-22`",
                                        "x ``a ` @2026-12-22``",
                                        "x \\@2026-12-22",
                                        "x @2026/12/22",
                                        "x @2026-12-22T14:00+15:00",
                                        "x @2026-12-22.2026-12-26",
                                        "x `code @2026-12-22\n  more` end",
                                        "x @2026x12-22",
                                        "x @2026-12x22",
                                        "x @20a6-12-22",
                                        "x @2026-1/-22",
                                        "x @2026-12-22X14:00",
                                        "x @2026-02-30T14:00",
                                        "x @2026-12-22T1x:00",
                                        "x @2026-12-22T14x00",
                                        "x @2026-12-22T14:x0",
                                        "x @2026-12-22T14:00-1x:00",
                                        "x @2026-02-30T14:00-15:00",
                                        "x @2026-12-22.x2026-12-26",
                                        "x @2026-02-30..2026-12-26",
                                        "x @2026-12-22..2026-02-30",
                                        "x \xe3\x80\x81@2026-12-22",
                                        "x \xe3\x81\x80@2026-12-22",
                                        "x \xe6\x97\xa5@2026-12-22",
                                        "x \\`@2026-12-22`"};
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; ++index)
        require(date_of(texts[index]).kind == TASK_DATE_NONE,
                "a day that does not exist, a range backwards, a word not on its own or a word "
                "in code is ordinary text");
}

static void first_date_only(void)
{
    size_t count = 0;
    struct task_line line = single("a @2026-02-30 b @2026-12-23 c @2026-12-24", &count);
    require(count == 1 && line.date.first_day == day(2026, 12, 23) &&
                line.date_word.end - line.date_word.start == 11,
            "the first word that reads as a date; later ones are ordinary text");
    line = single("`x` @2026-12-23 ``` `` ``` @2026-12-24", &count);
    require(line.date.first_day == day(2026, 12, 23), "code that closes on the line is skipped");
    line = single("a\xe3\x80\x80@2026-12-25\xe3\x80\x80"
                  "b",
                  &count);
    require(line.date.first_day == day(2026, 12, 25), "an ideographic space separates words");
    line = single("a\t@2026-12-26\tb", &count);
    require(line.date.first_day == day(2026, 12, 26), "a tab separates words");
    line = single("\\` @2026-12-27 `", &count);
    require(line.date.first_day == day(2026, 12, 27), "an escaped backtick opens no code");
    line = single("@2026-12-28 \\", &count);
    require(line.date.first_day == day(2026, 12, 28), "a backslash at the end is text");
    line = single("a @done[2026-12-19) @done(2026-12-19] @done(2026-12-30)", &count);
    require(line.done.first_day == day(2026, 12, 30), "only @done(...) is a completion day");
    line = single("``unclosed @2026-12-22", &count);
    require(line.date.first_day == day(2026, 12, 22), "a backtick run that never closes is text");
    line = single("a @done(2026-12-19) @done(2026-12-20) @2026-12-22", &count);
    require(line.done.kind == TASK_DATE_DAY && line.done.first_day == day(2026, 12, 19) &&
                line.done_word.end - line.done_word.start == 17 &&
                line.date.first_day == day(2026, 12, 22),
            "the first completion day, apart from the date");
    line = single("a @done(2026-02-30) @done(2026-12-1) @done(2026-12-19", &count);
    require(line.done.kind == TASK_DATE_NONE, "a completion day must exist and be written whole");
    /* #1517: verbatim parts come from the reading view's own pairing (markdown_inline_tokens). */
    line = single("see <https://example.com/ @2026-12-22> @2026-12-23", &count);
    require(line.date.first_day == day(2026, 12, 23), "an autolink is not read");
    line = single("`a @2026-12-22 `` @2026-12-23 ` @2026-12-24", &count);
    require(line.date.first_day == day(2026, 12, 24),
            "a code span closes only on a run of its own length, as the reading view draws it");
}

/* #1517 / ADR0137 decision 3: the reading view's mark target carries the source line. */
static void mark_targets(void)
{
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "target buffer");
    task_mark_target_append(out, 1204);
    require(text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED &&
                strcmp(text_buffer_bytes(out), "nenefolio-task:1204") == 0,
            "the target is the scheme and the line in decimal");
    size_t line = 7;
    require(task_mark_target_parse(text_buffer_bytes(out), text_buffer_length(out), &line) ==
                    TASK_MARK_TARGET_LINE &&
                line == 1204,
            "the written target reads back");
    text_buffer_destroy(out);
    static const char *const others[] = {"nenefolio-task:",           "nenefolio-task:0",
                                         "nenefolio-task:012",        "nenefolio-task:1x",
                                         "nenefolio-task:1234567890", "nenefolio-code:1",
                                         "https://example.com/",      "nenefolio-task:-1"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; ++index)
    {
        line = 7;
        require(task_mark_target_parse(others[index], strlen(others[index]), &line) ==
                        TASK_MARK_TARGET_OTHER &&
                    line == 7,
                "only the canonical form is a task's mark, and out is kept");
    }
    char beyond[32];
    int written = snprintf(beyond, sizeof beyond, "nenefolio-task:%zu", persisted_size_limit + 2);
    require(written > 0 &&
                task_mark_target_parse(beyond, (size_t)written, &line) == TASK_MARK_TARGET_OTHER,
            "no note has a line past its size");
}

static void many_lines(size_t count, enum task_lines_outcome expected)
{
    size_t length = 20 + count * 8;
    char *source = malloc(length + 1);
    if (source == nullptr)
        test_failure("large fixture memory");
    memcpy(source, "---\ntasks: true\n---\n", 20);
    for (size_t index = 0; index < count; ++index)
        memcpy(source + 20 + index * 8, "- [ ] t\n", 8);
    source[length] = '\0';
    struct note_text *body = note(source);
    struct note_text *small = note("---\ntasks: true\n---\n- [ ] held\n");
    struct task_lines *held = lines_of(small);
    struct task_lines *out = held;
    require(task_lines_create(body, &out) == expected, "the count limit is typed");
    if (expected == TASK_LINES_READY)
    {
        require(task_lines_count(out) == count && task_lines_number(out, count - 1) == count + 3,
                "the limit itself is accepted");
        task_lines_destroy(out);
    }
    else
        require(out == held, "a refused collection preserves out");
    task_lines_destroy(held);
    note_text_destroy(small);
    note_text_destroy(body);
    free(source);
}

/* The editor's text of an ASCII source: every newline is one CR. */
static size_t editor_text(const char *_Nonnull source, char *_Nonnull editor)
{
    size_t units = 0;
    for (size_t at = 0; source[at] != '\0'; ++at)
        if (!(source[at] == '\r' && source[at + 1] == '\n'))
            editor[units++] = source[at] == '\n' ? '\r' : source[at];
    return units;
}

/* The editor's text of an ASCII source with the edit applied. */
static char *_Nonnull applied(const char *_Nonnull source, const struct replace_edit *_Nonnull edit)
{
    size_t length = strlen(source);
    char *editor = malloc(length + 1);
    char *out = malloc(length + replace_edit_length(edit) + 1);
    if (editor == nullptr || out == nullptr)
        test_failure("editor fixture memory");
    size_t units = editor_text(source, editor);
    struct note_search_span span = replace_edit_span(edit);
    require(span.start <= span.end && span.end <= units, "the span is inside the editor text");
    memcpy(out, editor, span.start);
    size_t written = span.start;
    for (size_t index = 0; index < replace_edit_length(edit); ++index)
    {
        char16_t unit = replace_edit_units(edit)[index];
        require(unit < 0x80 && unit != u'\r', "an ASCII replacement within the line");
        out[written++] = (char)unit;
    }
    memcpy(out + written, editor + span.end, units - span.end);
    out[written + units - span.end] = '\0';
    free(editor);
    return out;
}

/* Changes line `index` of the source's task lines, saves it the way the editor does, and
 * compares the saved bytes. */
static void change(const char *_Nonnull source, size_t index, enum task_state state,
                   const char *_Nonnull expected)
{
    struct note_text *body = note(source);
    struct task_lines *lines = lines_of(body);
    struct replace_edit *edit = nullptr;
    require(task_lines_change(lines, index, (struct task_change){state, today}, &edit) ==
                    TASK_CHANGE_READY &&
                edit != nullptr,
            "the state changes");
    char *editor = applied(source, edit);
    struct note_text *saved = nullptr;
    require(note_text_from_editor(editor, strlen(editor), note_text_line_ending(body), &saved) ==
                    NOTE_TEXT_ACCEPTED &&
                same_text(note_text_bytes(saved), expected),
            "only the mark and @done change; the newlines keep their shape");
    struct task_lines *again = lines_of(saved);
    require(task_lines_at(again, index).state == state, "the changed line reads as the state");
    task_lines_destroy(again);
    note_text_destroy(saved);
    free(editor);
    replace_edit_destroy(edit);
    task_lines_destroy(lines);
    note_text_destroy(body);
}

static void changes(void)
{
    change("---\ntasks: true\n---\n- [ ] a\n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] a @done(2026-12-19)\n");
    change("---\ntasks: true\n---\n- [ ] a  \n  b\n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] a @done(2026-12-19)  \n  b\n");
    change("---\ntasks: true\n---\n- [ ] a @2026-12-22\n- [ ] b", 1, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [ ] a @2026-12-22\n- [x] b @done(2026-12-19)");
    change("---\ntasks: true\n---\n- [x] a @done(2026-12-01) b\n", 0, TASK_STATE_IN_PROGRESS,
           "---\ntasks: true\n---\n- [ ] a b\n");
    change("---\ntasks: true\n---\n- [X] @done(2026-12-01) a\n", 0, TASK_STATE_ON_HOLD,
           "---\ntasks: true\n---\n- [-] a\n");
    change("---\ntasks: true\n---\n- [ ]  \n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] @done(2026-12-19) \n");
    change("---\ntasks: true\n---\n- [x] a\t@done(2026-12-01)\n", 0, TASK_STATE_IN_PROGRESS,
           "---\ntasks: true\n---\n- [ ] a\n");
    change("---\ntasks: true\n---\n- [x] @done(2026-12-01)\tb\n", 0, TASK_STATE_IN_PROGRESS,
           "---\ntasks: true\n---\n- [ ] b\n");
    change("---\ntasks: true\n---\n- [x] a\n", 0, TASK_STATE_IN_PROGRESS,
           "---\ntasks: true\n---\n- [ ] a\n");
    change("---\ntasks: true\n---\n- [ ] a\n", 0, TASK_STATE_ON_HOLD,
           "---\ntasks: true\n---\n- [-] a\n");
    change("---\ntasks: true\n---\n- [-] a @done(2026-12-01)\n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] a @done(2026-12-01)\n");
    change("---\r\ntasks: true\r\n---\r\n- [ ] a\r\n- [ ] b\r\n", 1, TASK_STATE_DONE,
           "---\r\ntasks: true\r\n---\r\n- [ ] a\r\n- [x] b @done(2026-12-19)\r\n");
    change("---\r\ntasks: true\r\n---\r\n- [x] a @done(2026-12-01)\r\n", 0, TASK_STATE_IN_PROGRESS,
           "---\r\ntasks: true\r\n---\r\n- [ ] a\r\n");
    change("---\ntasks: true\n---\n- [x] `@done(2026-12-01)` a\n", 0, TASK_STATE_IN_PROGRESS,
           "---\ntasks: true\n---\n- [ ] `@done(2026-12-01)` a\n");
}

/* #1517 review: back to in progress or on hold, every `@done(…)` of the line goes; done again adds
 * today only when none is left, so a day written by hand stays. */
static void every_done_word(void)
{
    change("---\ntasks: true\n---\n- [x] a @done(2026-12-01) @done(2026-12-02)\n", 0,
           TASK_STATE_IN_PROGRESS, "---\ntasks: true\n---\n- [ ] a\n");
    change("---\ntasks: true\n---\n- [ ] a\n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] a @done(2026-12-19)\n");
    change("---\ntasks: true\n---\n- [x] @done(2026-12-01) @done(2026-12-02) b\n", 0,
           TASK_STATE_ON_HOLD, "---\ntasks: true\n---\n- [-] b\n");
    change("---\ntasks: true\n---\n- [ ] a @done(2026-12-01) b\n", 0, TASK_STATE_ON_HOLD,
           "---\ntasks: true\n---\n- [-] a b\n");
    change("---\ntasks: true\n---\n- [x] a @done(2026-12-01) `@done(2026-12-02)` "
           "@done(2026-12-03)\n",
           0, TASK_STATE_IN_PROGRESS, "---\ntasks: true\n---\n- [ ] a `@done(2026-12-02)`\n");
    change("---\ntasks: true\n---\n- [ ] a @done(2026-12-01)\n", 0, TASK_STATE_DONE,
           "---\ntasks: true\n---\n- [x] a @done(2026-12-01)\n");
}

static void native_positions(void)
{
    struct note_text *body = note("---\ntasks: true\n---\n- [ ] 日本 a😀\n");
    struct task_lines *lines = lines_of(body);
    struct replace_edit *edit = nullptr;
    require(task_lines_change(lines, 0, (struct task_change){TASK_STATE_DONE, today}, &edit) ==
                TASK_CHANGE_READY,
            "a change after non-ASCII text");
    require_edit(edit, (struct note_search_span){23, 32}, u"x] 日本 a😀 @done(2026-12-19)",
                 "UTF-16 positions from the mark to the end of the line");
    replace_edit_destroy(edit);
    task_lines_destroy(lines);
    note_text_destroy(body);
    body = note("---\ntasks: true\n---\n- [x] 日\xe3\x80\x80@done(2026-12-01)\n- [x] "
                "@done(2026-12-01)\xe3\x80\x80"
                "b\n");
    lines = lines_of(body);
    require(task_lines_change(lines, 0, (struct task_change){TASK_STATE_ON_HOLD, today}, &edit) ==
                TASK_CHANGE_READY,
            "an ideographic space before @done");
    require_edit(edit, (struct note_search_span){23, 45}, u"-] 日",
                 "the ideographic space goes with the word");
    replace_edit_destroy(edit);
    require(task_lines_change(lines, 1, (struct task_change){TASK_STATE_ON_HOLD, today}, &edit) ==
                TASK_CHANGE_READY,
            "an ideographic space after @done");
    require_edit(edit, (struct note_search_span){49, 70}, u"-] ", "the space after the first word");
    replace_edit_destroy(edit);
    task_lines_destroy(lines);
    task_lines_destroy(nullptr);
    note_text_destroy(body);
}

static void change_refusals(void)
{
    struct note_text *body = note("---\ntasks: true\n---\n- [x] a\n");
    struct task_lines *lines = lines_of(body);
    struct replace_edit *held = nullptr;
    require(replace_edit_create((struct note_search_span){1, 2}, 0, &held) == REPLACE_EDIT_READY,
            "held edit fixture");
    struct replace_edit *out = held;
    require(task_lines_change(lines, 0, (struct task_change){TASK_STATE_DONE, today}, &out) ==
                    TASK_CHANGE_UNCHANGED &&
                out == held,
            "the same state makes no replacement");
    require(task_lines_change(lines, 1, (struct task_change){TASK_STATE_DONE, today}, &out) ==
                    TASK_CHANGE_INVALID &&
                out == held,
            "no such line");
    require(task_lines_change(lines, 0, (struct task_change){(enum task_state)7, today}, &out) ==
                    TASK_CHANGE_INVALID &&
                out == held,
            "a state out of range");
    require(task_lines_change(lines, 0, (struct task_change){TASK_STATE_IN_PROGRESS, {2026, 2, 30}},
                              &out) == TASK_CHANGE_INVALID &&
                out == held,
            "a day that does not exist");
    replace_edit_destroy(held);
    task_lines_destroy(lines);
    note_text_destroy(body);
}

/* A note at the saved size limit cannot take `@done(…)`; taking a mark off still works. */
static void change_limit(void)
{
    static const char head[] = "---\ntasks: true\n---\n- [ ] a\n- [x] b @done(2026-12-01)\n```\n";
    size_t length = persisted_size_limit;
    char *source = malloc(length + 1);
    if (source == nullptr)
        test_failure("limit fixture memory");
    size_t at = sizeof head - 1;
    memcpy(source, head, at);
    for (; at < length; at += 1024)
    {
        size_t row = length - at < 1024 ? length - at : 1024;
        memset(source + at, 'a', row);
        source[at + row - 1] = '\n';
    }
    source[length] = '\0';
    struct note_text *body = note(source);
    struct task_lines *lines = lines_of(body);
    struct replace_edit *edit = nullptr;
    require(task_lines_change(lines, 0, (struct task_change){TASK_STATE_DONE, today}, &edit) ==
                    TASK_CHANGE_LIMIT &&
                edit == nullptr,
            "a change past the saved size limit is refused");
    require(task_lines_change(lines, 1, (struct task_change){TASK_STATE_IN_PROGRESS, today},
                              &edit) == TASK_CHANGE_READY,
            "a change that shortens the note is not");
    replace_edit_destroy(edit);
    task_lines_destroy(lines);
    note_text_destroy(body);
    free(source);
}

static bool allocation_enabled(void)
{
    allocation_probe_fail_at(1);
    struct note_text *value = nullptr;
    enum note_text_outcome outcome = note_text_create("x", 1, &value);
    allocation_probe_fail_at(0);
    note_text_destroy(value);
    return outcome == NOTE_TEXT_OUT_OF_MEMORY;
}

static const char allocation_source[] =
    "---\ntasks: true\n---\n- [ ] a @2026-12-22\n> - [x] b @done(2026-12-01)\n";

static void collection_failures(void)
{
    struct note_text *body = note(allocation_source);
    struct task_lines *held = lines_of(body);
    allocation_probe_fail_at(0);
    struct task_lines *created = lines_of(body);
    size_t count = allocation_probe_calls();
    task_lines_destroy(created);
    for (size_t nth = 1; nth <= count; ++nth)
    {
        struct task_lines *out = held;
        allocation_probe_fail_at(nth);
        enum task_lines_outcome outcome = task_lines_create(body, &out);
        allocation_probe_fail_at(0);
        require(outcome == TASK_LINES_OUT_OF_MEMORY && out == held,
                "every collection allocation failure preserves out");
    }
    task_lines_destroy(held);
    note_text_destroy(body);
}

static void change_failures(enum task_state state, size_t index)
{
    struct note_text *body = note(allocation_source);
    struct task_lines *lines = lines_of(body);
    struct replace_edit *held = nullptr;
    require(replace_edit_create((struct note_search_span){1, 2}, 0, &held) == REPLACE_EDIT_READY,
            "held edit fixture");
    struct replace_edit *created = nullptr;
    allocation_probe_fail_at(0);
    require(task_lines_change(lines, index, (struct task_change){state, today}, &created) ==
                TASK_CHANGE_READY,
            "baseline change");
    size_t count = allocation_probe_calls();
    replace_edit_destroy(created);
    for (size_t nth = 1; nth <= count; ++nth)
    {
        struct replace_edit *out = held;
        allocation_probe_fail_at(nth);
        enum task_change_outcome outcome =
            task_lines_change(lines, index, (struct task_change){state, today}, &out);
        allocation_probe_fail_at(0);
        require(outcome == TASK_CHANGE_OUT_OF_MEMORY && out == held,
                "every change allocation failure preserves out");
    }
    replace_edit_destroy(held);
    task_lines_destroy(lines);
    note_text_destroy(body);
}

static void mark_failures(const char *_Nonnull source, enum note_tasks_mark wanted)
{
    struct note_text *body = note(source);
    struct replace_edit *held = nullptr;
    require(replace_edit_create((struct note_search_span){1, 2}, 0, &held) == REPLACE_EDIT_READY,
            "held edit fixture");
    struct replace_edit *created = nullptr;
    const struct note_metadata *metadata = note_text_metadata(body);
    allocation_probe_fail_at(0);
    require((wanted == NOTE_TASKS_MARK_ON
                 ? note_metadata_mark_tasks(metadata, &created)
                 : note_metadata_unmark_tasks(metadata, &created)) == NOTE_TASKS_EDIT_READY,
            "baseline mark change");
    size_t count = allocation_probe_calls();
    replace_edit_destroy(created);
    for (size_t nth = 1; nth <= count; ++nth)
    {
        struct replace_edit *out = held;
        allocation_probe_fail_at(nth);
        enum note_tasks_edit_outcome outcome = wanted == NOTE_TASKS_MARK_ON
                                                   ? note_metadata_mark_tasks(metadata, &out)
                                                   : note_metadata_unmark_tasks(metadata, &out);
        allocation_probe_fail_at(0);
        require(outcome == NOTE_TASKS_EDIT_OUT_OF_MEMORY && out == held,
                "every mark allocation failure preserves out");
    }
    replace_edit_destroy(held);
    note_text_destroy(body);
}

static void allocation_failures(void)
{
    if (!allocation_enabled())
        return;
    collection_failures();
    change_failures(TASK_STATE_DONE, 0);
    change_failures(TASK_STATE_IN_PROGRESS, 1);
    mark_failures("Body", NOTE_TASKS_MARK_ON);
    mark_failures("---\ntitle: x\n---\nBody", NOTE_TASKS_MARK_ON);
    mark_failures("---\ntasks: true\n---\nBody", NOTE_TASKS_MARK_OFF);
}

void run_task_tests(void)
{
    mark_reading();
    mark_edits();
    tags_keep_the_mark();
    states_and_numbers();
    containers();
    ordinary_notes();
    date_shapes();
    dates_not_read();
    first_date_only();
    mark_targets();
    many_lines(task_lines_max_count, TASK_LINES_READY);
    many_lines(task_lines_max_count + 1, TASK_LINES_LIMIT);
    changes();
    every_done_word();
    native_positions();
    change_refusals();
    change_limit();
    allocation_failures();
}
