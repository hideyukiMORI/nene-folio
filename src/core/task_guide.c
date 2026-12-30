#include "task_guide.h"

#include "bounded_text.h"
#include "task_assist.h"
#include "task_date_text.h"

#include <string.h>

/* The range sample ends four days after today. */
constexpr int32_t range_days = 4;
constexpr size_t box_bytes = 3; /* `[ ]` */

static bool state_sample(enum task_guide_sample sample)
{
    return sample < TASK_GUIDE_SAMPLE_DAY;
}

/* The box of a state, with the blank after it. */
static const char *_Nonnull box_of(enum task_guide_sample sample)
{
    switch (sample)
    {
    case TASK_GUIDE_SAMPLE_IN_PROGRESS:
        return "[ ] ";
    case TASK_GUIDE_SAMPLE_ON_HOLD:
        return "[-] ";
    case TASK_GUIDE_SAMPLE_DONE:
        return "[x] ";
    case TASK_GUIDE_SAMPLE_DAY:
    case TASK_GUIDE_SAMPLE_TIME:
    case TASK_GUIDE_SAMPLE_SPAN:
    case TASK_GUIDE_SAMPLE_RANGE:
        break;
    }
    return "";
}

/* What follows the day in a date's sample. */
static const char *_Nonnull time_of(enum task_guide_sample sample)
{
    switch (sample)
    {
    case TASK_GUIDE_SAMPLE_TIME:
        return "T14:00";
    case TASK_GUIDE_SAMPLE_SPAN:
        return "T14:00-15:00";
    case TASK_GUIDE_SAMPLE_IN_PROGRESS:
    case TASK_GUIDE_SAMPLE_ON_HOLD:
    case TASK_GUIDE_SAMPLE_DONE:
    case TASK_GUIDE_SAMPLE_DAY:
    case TASK_GUIDE_SAMPLE_RANGE:
        break;
    }
    return "";
}

/* The `@…` word of a date's sample. */
static enum task_guide_outcome date_word(enum task_guide_sample sample, int32_t today,
                                         char *_Nonnull out, size_t capacity)
{
    char word[task_date_text_range_capacity + sizeof "T14:00-15:00"];
    enum task_date_text_outcome written =
        sample == TASK_GUIDE_SAMPLE_RANGE
            ? task_date_text_range(today, today + range_days, word, task_date_text_range_capacity)
            : task_date_text_day(today, word, task_date_text_range_capacity);
    if (written != TASK_DATE_TEXT_WRITTEN)
        return TASK_GUIDE_NO_SUCH_DAY;
    (void)bounded_text_append(word, sizeof word, time_of(sample));
    if (strlen(word) >= capacity)
        return TASK_GUIDE_TOO_LONG;
    memcpy(out, word, strlen(word) + 1);
    return TASK_GUIDE_READY;
}

enum task_guide_outcome task_guide_sample_text(enum task_guide_sample sample, int32_t today,
                                               char *_Nonnull out, size_t capacity)
{
    if (!state_sample(sample))
        return date_word(sample, today, out, capacity);
    char text[sizeof "- [ ] "] = "- ";
    (void)bounded_text_append(text, sizeof text, box_of(sample));
    if (strlen(text) >= capacity)
        return TASK_GUIDE_TOO_LONG;
    memcpy(out, text, strlen(text) + 1);
    return TASK_GUIDE_READY;
}

static bool space_or_tab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* U+3000 IDEOGRAPHIC SPACE at `at`, a blank for task_line too. */
static bool wide_blank(const char *_Nonnull line, size_t length, size_t at)
{
    return at + 3 <= length && (unsigned char)line[at] == 0xe3 &&
           (unsigned char)line[at + 1] == 0x80 && (unsigned char)line[at + 2] == 0x80;
}

static bool blank_before(const char *_Nonnull line, size_t length, size_t at)
{
    if (at == 0 || space_or_tab(line[at - 1]))
        return true;
    return at >= 3 && wide_blank(line, length, at - 3);
}

static bool blank_after(const char *_Nonnull line, size_t length, size_t at)
{
    return at == length || space_or_tab(line[at]) || wide_blank(line, length, at);
}

/* A box (`[`, one byte, `]`, then a blank or the line's end) where a list item's text starts. */
static bool boxed(const char *_Nonnull line, size_t length, size_t at)
{
    return at + box_bytes <= length && line[at] == '[' && line[at + 2] == ']' &&
           blank_after(line, length, at + box_bytes);
}

/* Past the indentation and the block quote marks. */
static size_t head_of(const char *_Nonnull line, size_t length)
{
    size_t at = 0;
    while (at < length && (space_or_tab(line[at]) || line[at] == '>'))
        ++at;
    return at;
}

static enum task_guide_outcome put_state(const char *_Nonnull line, size_t length,
                                         enum task_guide_sample sample,
                                         struct task_guide_edit *_Nonnull out)
{
    struct task_guide_edit edit = {.text = ""};
    size_t at = 0;
    if (task_assist_item_text(line, length, &at))
    {
        if (boxed(line, length, at))
            return TASK_GUIDE_ALREADY_TASK;
    }
    else
    {
        at = head_of(line, length);
        (void)bounded_text_append(edit.text, sizeof edit.text, "- ");
    }
    (void)bounded_text_append(edit.text, sizeof edit.text, box_of(sample));
    edit.replace = (struct note_byte_span){at, at};
    *out = edit;
    return TASK_GUIDE_READY;
}

/* Where a date goes: the caret, or the line's end for a caret before a list item's text. */
static size_t date_place(const char *_Nonnull line, size_t length, size_t caret)
{
    size_t text = 0;
    if (!task_assist_item_text(line, length, &text))
        return caret;
    if (boxed(line, length, text))
        text += box_bytes;
    return caret < text ? length : caret;
}

static enum task_guide_outcome put_date(const struct task_assist_request *_Nonnull place,
                                        const char *_Nonnull word,
                                        struct task_guide_edit *_Nonnull out)
{
    const char *_Nonnull line = place->line;
    size_t length = place->length;
    size_t at = date_place(line, length, place->caret < length ? place->caret : length);
    struct task_guide_edit edit = {.replace = {at, at}, .text = ""};
    if (!blank_before(line, length, at))
        (void)bounded_text_append(edit.text, sizeof edit.text, " ");
    (void)bounded_text_append(edit.text, sizeof edit.text, word);
    if (!blank_after(line, length, at))
        (void)bounded_text_append(edit.text, sizeof edit.text, " ");
    *out = edit;
    return TASK_GUIDE_READY;
}

enum task_guide_outcome task_guide_put(const struct task_assist_request *_Nonnull place,
                                       enum task_guide_sample sample,
                                       struct task_guide_edit *_Nonnull out)
{
    if (state_sample(sample))
        return put_state(place->line, place->length, sample, out);
    char word[task_guide_text_capacity - 2];
    enum task_guide_outcome written = date_word(sample, place->today, word, sizeof word);
    if (written != TASK_GUIDE_READY)
        return written;
    return put_date(place, word, out);
}
