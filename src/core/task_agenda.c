/* #1518 / ADR0137 decision 4: the agenda collected from the task list notes. Two passes over the
 * notes: the first reads every task list's lines (kept until the end) and counts what the agenda
 * needs, the second fills it, so the strings live in one block whose address never moves. */
#include "task_agenda.h"
#include "bookmark_list.h"
#include "bookmark_place.h"
#include "note_metadata.h"
#include "note_text.h"
#include "task_lines.h"
#include <stdlib.h>
#include <string.h>

struct task_agenda
{
    int32_t today;
    size_t count;
    struct task_agenda_entry *_Nullable entries;
    size_t done_count;
    struct task_agenda_done *_Nullable done; /* #1520: the done tasks with a day */
    size_t notes_count;
    struct task_agenda_note *_Nullable notes;
    char *_Nullable pool; /* every string of the agenda, each terminated */
    size_t used;          /* the bytes of the pool written so far */
    size_t sizes[task_agenda_group_count];
    size_t open;
    size_t held;
    size_t unread; /* notes whose body or tasks could not be read */
};

static bool dated(enum task_date_kind kind)
{
    switch (kind)
    {
    case TASK_DATE_NONE:
        return false;
    case TASK_DATE_DAY:
    case TASK_DATE_TIME:
    case TASK_DATE_TIME_RANGE:
    case TASK_DATE_DAY_RANGE:
        return true;
    }
    return false;
}

static bool timed(enum task_date_kind kind)
{
    return kind == TASK_DATE_TIME || kind == TASK_DATE_TIME_RANGE;
}

static enum task_agenda_group group_of_date(struct task_date date, int32_t today)
{
    if (!dated(date.kind))
        return TASK_AGENDA_UNDATED;
    if (date.last_day < today)
        return TASK_AGENDA_OVERDUE;
    if (date.first_day <= today)
        return TASK_AGENDA_TODAY;
    return date.first_day - today <= 7 ? TASK_AGENDA_WEEK : TASK_AGENDA_LATER;
}

bool task_agenda_group_of(enum task_state state, struct task_date date, int32_t today,
                          enum task_agenda_group *_Nonnull out)
{
    switch (state)
    {
    case TASK_STATE_DONE:
        return false;
    case TASK_STATE_ON_HOLD:
        *out = TASK_AGENDA_ON_HOLD;
        return true;
    case TASK_STATE_IN_PROGRESS:
        *out = group_of_date(date, today);
        return true;
    }
    return false;
}

/* The day an entry is placed on in its group; 0 in the groups without days. */
static int32_t placed_day(const struct task_agenda_entry *_Nonnull entry, int32_t today)
{
    switch (entry->group)
    {
    case TASK_AGENDA_OVERDUE:
        return entry->date.last_day;
    case TASK_AGENDA_TODAY:
        return today;
    case TASK_AGENDA_WEEK:
    case TASK_AGENDA_LATER:
        return entry->date.first_day;
    case TASK_AGENDA_UNDATED:
    case TASK_AGENDA_ON_HOLD:
        return 0;
    }
    return 0;
}

static int compare(int left, int right)
{
    if (left == right)
        return 0;
    return left < right ? -1 : 1;
}

/* -1 when left's time comes first on their day, 1 when right's does, 0 when neither does. A task
 * with a time comes before an all-day one; times go by their start, then their end. */
static int earlier_time(const struct task_agenda_entry *_Nonnull left,
                        const struct task_agenda_entry *_Nonnull right)
{
    bool left_timed = timed(left->date.kind);
    if (left_timed != timed(right->date.kind))
        return left_timed ? -1 : 1;
    if (!left_timed)
        return 0;
    int first = compare(left->date.first_minute, right->date.first_minute);
    return first != 0 ? first : compare(left->date.last_minute, right->date.last_minute);
}

bool task_agenda_before(const struct task_agenda_entry *_Nonnull left,
                        const struct task_agenda_entry *_Nonnull right, int32_t today)
{
    if (left->group != right->group)
        return left->group < right->group;
    int32_t left_day = placed_day(left, today);
    int32_t right_day = placed_day(right, today);
    if (left_day != right_day)
        return left_day < right_day;
    bool placed = left->group != TASK_AGENDA_ON_HOLD && left->group != TASK_AGENDA_UNDATED;
    int timed = placed ? earlier_time(left, right) : 0;
    if (timed != 0)
        return timed < 0;
    if (left->note != right->note)
        return left->note < right->note;
    return left->line < right->line;
}

/* Heap sort: in place, without allocating (the order is total, so stability is not needed). */
static void exchange(struct task_agenda_entry *_Nonnull entries, size_t left, size_t right)
{
    struct task_agenda_entry held = entries[left];
    entries[left] = entries[right];
    entries[right] = held;
}

static void sift(struct task_agenda_entry *_Nonnull entries, size_t count, size_t root,
                 int32_t today)
{
    for (size_t child = root * 2 + 1; child < count; child = root * 2 + 1)
    {
        if (child + 1 < count && task_agenda_before(&entries[child], &entries[child + 1], today))
            child += 1;
        if (!task_agenda_before(&entries[root], &entries[child], today))
            return;
        exchange(entries, root, child);
        root = child;
    }
}

static void sort(struct task_agenda *_Nonnull agenda)
{
    for (size_t root = agenda->count / 2; root > 0; --root)
        sift(agenda->entries, agenda->count, root - 1, agenda->today);
    for (size_t end = agenda->count; end > 1; --end)
    {
        exchange(agenda->entries, 0, end - 1);
        sift(agenda->entries, end - 1, 0, agenda->today);
    }
}

static bool task_list(const struct task_agenda_source *_Nonnull source)
{
    if (source->text == nullptr)
        return false;
    const struct note_metadata *_Nonnull metadata = note_text_metadata(source->text);
    return note_metadata_tasks(metadata) == NOTE_TASKS_MARK_ON && !note_metadata_archived(metadata);
}

/* A task list note of the agenda: its tasks were read (lines is not null). */
static bool collected(const struct task_agenda_source *_Nonnull source,
                      const struct task_lines *_Nullable lines)
{
    return task_list(source) && lines != nullptr;
}

/* The start of the line the byte at `at` is on. */
static size_t line_start(const char *_Nonnull source, size_t at)
{
    while (at > 0 && source[at - 1] != '\n')
        at -= 1;
    return at;
}

/* What one task needs in the pool: its words (never longer than its line) and its line as a
 * bookmark keeps it (at most bookmark_list_text_limit bytes), each terminated. */
static size_t entry_bytes(const char *_Nonnull source, const struct task_line *_Nonnull line)
{
    size_t length = line->text.end - line_start(source, line->mark);
    return length + 1 + (length < bookmark_list_text_limit ? length : bookmark_list_text_limit) + 1;
}

/* #1520: the day a done task is kept on: its own date, else the day of its `@done(…)`. */
static struct task_date done_date(const struct task_line *_Nonnull line)
{
    return dated(line->date.kind) ? line->date : line->done;
}

/* Reads one source's lines (kept in *lines) and counts the entries and the pool bytes it needs. */
static enum task_agenda_outcome measure_source(const struct task_agenda_source *_Nonnull source,
                                               struct task_lines *_Nullable *_Nonnull lines,
                                               struct task_agenda *_Nonnull agenda)
{
    switch (task_lines_create(source->text, lines))
    {
    case TASK_LINES_READY:
        break;
    case TASK_LINES_LIMIT:
    case TASK_LINES_UNREADABLE:
        agenda->unread += 1; /* its tasks are not known: it is no task list with a count */
        return TASK_AGENDA_READY;
    case TASK_LINES_OUT_OF_MEMORY:
        return TASK_AGENDA_OUT_OF_MEMORY;
    }
    agenda->notes_count += 1;
    agenda->used += strlen(source->category) + 1 + strlen(source->note) + 1;
    const char *_Nonnull bytes = note_text_bytes(source->text);
    for (size_t index = 0; index < task_lines_count(*lines); ++index)
    {
        struct task_line line = task_lines_at(*lines, index);
        bool done = line.state == TASK_STATE_DONE;
        if (done && !dated(done_date(&line).kind))
            continue;
        agenda->count += done ? 0 : 1;
        agenda->done_count += done ? 1 : 0;
        agenda->used += entry_bytes(bytes, &line);
    }
    return TASK_AGENDA_READY;
}

static enum task_agenda_outcome measure(const struct task_agenda_source *_Nonnull sources,
                                        size_t count, struct task_lines *_Nullable *_Nonnull lines,
                                        struct task_agenda *_Nonnull agenda)
{
    for (size_t index = 0; index < count; ++index)
    {
        agenda->unread += sources[index].text == nullptr ? 1 : 0;
        if (!task_list(&sources[index]))
            continue;
        if (measure_source(&sources[index], &lines[index], agenda) != TASK_AGENDA_READY)
            return TASK_AGENDA_OUT_OF_MEMORY;
    }
    return TASK_AGENDA_READY;
}

static const char *_Nonnull keep(struct task_agenda *_Nonnull agenda, const char *_Nonnull text,
                                 size_t length)
{
    char *_Nonnull at = agenda->pool + agenda->used;
    memcpy(at, text, length);
    at[length] = '\0';
    agenda->used += length + 1;
    return at;
}

static bool inside(struct note_byte_span word, size_t at)
{
    return word.start < word.end && at >= word.start && at < word.end;
}

/* Whether the byte at `at` is left out of the task's words: in its date or `@done(…)` word. */
static bool left_out(const struct task_line *_Nonnull line, size_t at)
{
    return inside(line->date_word, at) || inside(line->done_word, at);
}

/* The length to keep of `written` bytes: at most bookmark_list_text_limit, between characters. */
static size_t cut(const char *_Nonnull text, size_t written)
{
    if (written <= bookmark_list_text_limit)
        return written;
    written = bookmark_list_text_limit;
    while (written > 0 && ((unsigned char)text[written] & 0xC0) == 0x80)
        written -= 1;
    return written;
}

/* The task's words without its date and `@done(…)` words, each run of blanks one space, no blank at
 * either end, cut to bookmark_list_text_limit bytes between characters. */
static const char *_Nonnull keep_words(struct task_agenda *_Nonnull agenda,
                                       const char *_Nonnull source,
                                       const struct task_line *_Nonnull line)
{
    char *_Nonnull out = agenda->pool + agenda->used;
    size_t written = 0;
    bool blank = false;
    for (size_t at = line->text.start; at < line->text.end; ++at)
    {
        bool space = source[at] == ' ' || source[at] == '\t';
        if (left_out(line, at) || space)
        {
            blank = blank || (space && written > 0);
            continue;
        }
        if (blank)
            out[written++] = ' ';
        blank = false;
        out[written++] = source[at];
    }
    written = cut(out, written);
    out[written] = '\0';
    agenda->used += written + 1;
    return out;
}

static void fill_entry(struct task_agenda *_Nonnull agenda, const struct note_text *_Nonnull text,
                       const struct task_lines *_Nonnull lines, size_t index)
{
    const char *_Nonnull source = note_text_bytes(text);
    struct task_line line = task_lines_at(lines, index);
    enum task_agenda_group group = TASK_AGENDA_UNDATED;
    char place[bookmark_list_text_limit + 1];
    bookmark_place_text_at(source, note_text_length(text), line.mark, place);
    if (!task_agenda_group_of(line.state, line.date, agenda->today, &group))
    {
        if (dated(done_date(&line).kind))
            agenda->done[agenda->done_count++] =
                (struct task_agenda_done){.date = done_date(&line),
                                          .note = agenda->notes_count - 1,
                                          .line = task_lines_number(lines, index),
                                          .text = keep_words(agenda, source, &line),
                                          .place = keep(agenda, place, strlen(place))};
        return;
    }
    struct task_agenda_note *_Nonnull note = &agenda->notes[agenda->notes_count - 1];
    note->open += line.state == TASK_STATE_IN_PROGRESS ? 1 : 0;
    note->held += line.state == TASK_STATE_ON_HOLD ? 1 : 0;
    agenda->sizes[group] += 1;
    agenda->entries[agenda->count++] =
        (struct task_agenda_entry){.group = group,
                                   .state = line.state,
                                   .date = line.date,
                                   .note = agenda->notes_count - 1,
                                   .line = task_lines_number(lines, index),
                                   .text = keep_words(agenda, source, &line),
                                   .place = keep(agenda, place, strlen(place))};
}

static void fill_source(struct task_agenda *_Nonnull agenda,
                        const struct task_agenda_source *_Nonnull source,
                        const struct task_lines *_Nonnull lines)
{
    const char *_Nonnull category = keep(agenda, source->category, strlen(source->category));
    agenda->notes[agenda->notes_count++] = (struct task_agenda_note){
        .category = category, .note = keep(agenda, source->note, strlen(source->note))};
    for (size_t index = 0; index < task_lines_count(lines); ++index)
        fill_entry(agenda, source->text, lines, index);
    agenda->open += agenda->notes[agenda->notes_count - 1].open;
    agenda->held += agenda->notes[agenda->notes_count - 1].held;
}

/* Makes room for what measure counted, then fills it in the same order. */
static enum task_agenda_outcome fill(struct task_agenda *_Nonnull agenda,
                                     const struct task_agenda_source *_Nonnull sources,
                                     size_t count, struct task_lines *_Nullable *_Nonnull lines)
{
    agenda->entries = calloc(agenda->count + 1, sizeof *agenda->entries);
    agenda->done = calloc(agenda->done_count + 1, sizeof *agenda->done);
    agenda->notes = calloc(agenda->notes_count + 1, sizeof *agenda->notes);
    agenda->pool = malloc(agenda->used + 1);
    if (agenda->entries == nullptr || agenda->done == nullptr || agenda->notes == nullptr ||
        agenda->pool == nullptr)
        return TASK_AGENDA_OUT_OF_MEMORY;
    agenda->count = 0;
    agenda->done_count = 0;
    agenda->notes_count = 0;
    agenda->used = 0;
    for (size_t index = 0; index < count; ++index)
        if (collected(&sources[index], lines[index]))
            fill_source(agenda, &sources[index], lines[index]);
    sort(agenda);
    return TASK_AGENDA_READY;
}

static void release_lines(struct task_lines *_Nullable *_Nullable lines, size_t count)
{
    if (lines == nullptr)
        return;
    for (size_t index = 0; index < count; ++index)
        task_lines_destroy(lines[index]);
    free(lines);
}

static enum task_agenda_outcome collect(struct task_agenda *_Nonnull agenda,
                                        const struct task_agenda_source *_Nonnull sources,
                                        size_t count, struct task_lines *_Nullable *_Nonnull lines)
{
    if (measure(sources, count, lines, agenda) != TASK_AGENDA_READY)
        return TASK_AGENDA_OUT_OF_MEMORY;
    return fill(agenda, sources, count, lines);
}

enum task_agenda_outcome task_agenda_create(const struct task_agenda_source *_Nonnull sources,
                                            size_t count, int32_t today,
                                            struct task_agenda *_Nullable *_Nonnull out)
{
    struct task_agenda *_Nullable agenda = calloc(1, sizeof *agenda);
    struct task_lines *_Nullable *_Nullable lines = calloc(count + 1, sizeof *lines);
    enum task_agenda_outcome outcome = TASK_AGENDA_OUT_OF_MEMORY;
    if (agenda != nullptr && lines != nullptr)
    {
        agenda->today = today;
        outcome = collect(agenda, sources, count, lines);
    }
    release_lines(lines, count);
    if (outcome != TASK_AGENDA_READY)
    {
        task_agenda_destroy(agenda);
        return outcome;
    }
    *out = agenda;
    return TASK_AGENDA_READY;
}

int32_t task_agenda_today(const struct task_agenda *_Nonnull agenda)
{
    return agenda->today;
}

size_t task_agenda_count(const struct task_agenda *_Nonnull agenda)
{
    return agenda->count;
}

struct task_agenda_entry task_agenda_at(const struct task_agenda *_Nonnull agenda, size_t index)
{
    return agenda->entries[index];
}

size_t task_agenda_group_size(const struct task_agenda *_Nonnull agenda,
                              enum task_agenda_group group)
{
    return agenda->sizes[group];
}

size_t task_agenda_note_count(const struct task_agenda *_Nonnull agenda)
{
    return agenda->notes_count;
}

struct task_agenda_note task_agenda_note_at(const struct task_agenda *_Nonnull agenda, size_t index)
{
    return agenda->notes[index];
}

bool task_agenda_find(const struct task_agenda *_Nonnull agenda, const char *_Nonnull category,
                      const char *_Nonnull note, size_t *_Nonnull out)
{
    for (size_t index = 0; index < agenda->notes_count; ++index)
    {
        if (strcmp(agenda->notes[index].note, note) == 0 &&
            strcmp(agenda->notes[index].category, category) == 0)
        {
            *out = index;
            return true;
        }
    }
    return false;
}

static size_t distance(size_t left, size_t right)
{
    return left > right ? left - right : right - left;
}

bool task_agenda_locate(const struct task_agenda *_Nonnull agenda,
                        const struct task_agenda_mark *_Nonnull mark, size_t *_Nonnull out)
{
    size_t note = 0;
    if (!task_agenda_find(agenda, mark->category, mark->note, &note))
        return false;
    bool found = false;
    size_t best = 0;
    for (size_t index = 0; index < agenda->count; ++index)
    {
        const struct task_agenda_entry *_Nonnull entry = &agenda->entries[index];
        if (entry->note != note || strcmp(entry->text, mark->text) != 0)
            continue;
        if (!found ||
            distance(entry->line, mark->line) < distance(agenda->entries[best].line, mark->line))
            best = index;
        found = true;
    }
    if (found)
        *out = best;
    return found;
}

size_t task_agenda_done_count(const struct task_agenda *_Nonnull agenda)
{
    return agenda->done_count;
}

struct task_agenda_done task_agenda_done_at(const struct task_agenda *_Nonnull agenda, size_t index)
{
    return agenda->done[index];
}

size_t task_agenda_open(const struct task_agenda *_Nonnull agenda)
{
    return agenda->open;
}

size_t task_agenda_held(const struct task_agenda *_Nonnull agenda)
{
    return agenda->held;
}

size_t task_agenda_unread(const struct task_agenda *_Nonnull agenda)
{
    return agenda->unread;
}

void task_agenda_destroy(struct task_agenda *_Nullable agenda)
{
    if (agenda == nullptr)
        return;
    free(agenda->entries);
    free(agenda->done);
    free(agenda->notes);
    free(agenda->pool);
    free(agenda);
}
