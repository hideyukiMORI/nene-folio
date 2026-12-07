#include "line_place.h"

static size_t skip_spaces(const char *_Nonnull bytes, size_t length, size_t at)
{
    while (at < length && (bytes[at] == ' ' || bytes[at] == '\t'))
        at += 1;
    return at;
}

/* at から続く数字を読み、読んだ後の位置を返す。数字が無ければ at のまま。 */
static size_t read_number(const char *_Nonnull bytes, size_t length, size_t at,
                          size_t *_Nonnull line)
{
    size_t value = 0;
    while (at < length && bytes[at] >= '0' && bytes[at] <= '9')
    {
        value = value * 10 + (size_t)(bytes[at] - '0');
        value = value > line_place_limit ? line_place_limit : value;
        at += 1;
    }
    *line = value == 0 ? 1 : value;
    return at;
}

bool line_place_parse(const char *_Nonnull bytes, size_t length, size_t *_Nonnull out)
{
    size_t at = skip_spaces(bytes, length, 0);
    if (at < length && bytes[at] == ':')
        at = skip_spaces(bytes, length, at + 1);
    size_t line = line_place_last;
    size_t after = at < length && bytes[at] == '$' ? at + 1 : read_number(bytes, length, at, &line);
    if (after == at || skip_spaces(bytes, length, after) != length)
        return false;
    *out = line;
    return true;
}

size_t line_place_span(const char *_Nonnull source, size_t length, size_t line,
                       struct note_byte_span *_Nonnull out)
{
    size_t number = 1;
    size_t start = 0;
    size_t at = 0;
    while (at < length && number < line)
    {
        /* 改行の後ろに何かあるときだけ、次の行が始まる。 */
        if (source[at] == '\n' && at + 1 < length)
        {
            number += 1;
            start = at + 1;
        }
        at += 1;
    }
    size_t end = start;
    while (end < length && source[end] != '\n')
        end += 1;
    if (end > start && source[end - 1] == '\r')
        end -= 1;
    *out = (struct note_byte_span){.start = start, .end = end};
    return number;
}
