#include "task_mark_target.h"
#include "persisted_size_limit.h"
#include "rtf_text.h"
#include "text_buffer.h"
#include <string.h>

static const char scheme[] = "nenefolio-task:";
constexpr size_t scheme_length = sizeof scheme - 1;
constexpr size_t digit_limit = 9;
/* A note has at most one line per byte, so every line it has fits in nine digits. */
static_assert(persisted_size_limit < 999999999, "a source line is written in at most nine digits");

void task_mark_target_append(struct text_buffer *_Nonnull out, size_t line)
{
    text_buffer_append_text(out, scheme);
    rtf_text_number(out, line);
}

enum task_mark_target_outcome task_mark_target_parse(const char *_Nonnull bytes, size_t length,
                                                     size_t *_Nonnull line)
{
    if (length <= scheme_length || length > scheme_length + digit_limit ||
        memcmp(bytes, scheme, scheme_length) != 0 || bytes[scheme_length] == '0')
        return TASK_MARK_TARGET_OTHER;
    size_t value = 0;
    for (size_t index = scheme_length; index < length; ++index)
    {
        if (bytes[index] < '0' || bytes[index] > '9')
            return TASK_MARK_TARGET_OTHER;
        value = value * 10 + (size_t)(bytes[index] - '0');
    }
    if (value > persisted_size_limit + 1)
        return TASK_MARK_TARGET_OTHER;
    *line = value;
    return TASK_MARK_TARGET_LINE;
}
