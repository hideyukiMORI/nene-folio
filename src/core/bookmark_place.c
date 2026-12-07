#include "bookmark_place.h"

#include <string.h>

constexpr unsigned char lead_mask = 0xC0;
constexpr unsigned char continuation = 0x80;

/* at から始まる行の終わり（LF の位置か、本文の終わり）。 */
static size_t line_end(const char *_Nonnull body, size_t length, size_t at)
{
    while (at < length && body[at] != '\n')
        at += 1;
    return at;
}

static bool blank(char unit)
{
    return unit == ' ' || unit == '\t' || unit == '\r';
}

/* [start, end) の行の字を、前後の空白を除き、上限で切って out へ写す。 */
static void trimmed(const char *_Nonnull body, size_t start, size_t end,
                    char out[_Nonnull static bookmark_list_text_limit + 1])
{
    while (start < end && blank(body[start]))
        start += 1;
    while (end > start && blank(body[end - 1]))
        end -= 1;
    size_t count = end - start;
    if (count > bookmark_list_text_limit)
    {
        count = bookmark_list_text_limit;
        while (count > 0 && ((unsigned char)body[start + count] & lead_mask) == continuation)
            count -= 1;
    }
    memcpy(out, body + start, count);
    out[count] = '\0';
}

void bookmark_place_text(const char *_Nonnull body, size_t length, size_t line,
                         char out[_Nonnull static bookmark_list_text_limit + 1])
{
    out[0] = '\0';
    size_t start = 0;
    for (size_t number = 1; start < length || number == 1; ++number)
    {
        size_t end = line_end(body, length, start);
        if (number == line)
        {
            trimmed(body, start, end, out);
            return;
        }
        if (end >= length)
            return;
        start = end + 1;
    }
}

static size_t distance(size_t left, size_t right)
{
    return left > right ? left - right : right - left;
}

size_t bookmark_place_resolve(const char *_Nonnull body, size_t length, size_t line,
                              const char *_Nonnull text)
{
    char found[bookmark_list_text_limit + 1];
    size_t best = 0;
    size_t last = 1;
    size_t start = 0;
    for (size_t number = 1; start < length; ++number)
    {
        size_t end = line_end(body, length, start);
        trimmed(body, start, end, found);
        bool closer = best == 0 || distance(number, line) < distance(best, line);
        if (text[0] != '\0' && closer && strcmp(found, text) == 0)
            best = number;
        last = number;
        start = end + 1;
    }
    if (best != 0)
        return best;
    return line < last ? line : last;
}
