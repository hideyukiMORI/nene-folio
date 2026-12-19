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

void bookmark_place_text_at(const char *_Nonnull body, size_t length, size_t at,
                            char out[_Nonnull static bookmark_list_text_limit + 1])
{
    size_t start = at < length ? at : length;
    while (start > 0 && body[start - 1] != '\n')
        start -= 1;
    trimmed(body, start, line_end(body, length, start), out);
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

static size_t blanks(const char *_Nonnull text, size_t at)
{
    while (text[at] == ' ' || text[at] == '\t')
        ++at;
    return at;
}

/* 番号の印（数字と点）の先。番号でなければ at のまま。 */
static size_t numbered(const char *_Nonnull text, size_t at)
{
    size_t end = at;
    while (text[end] >= '0' && text[end] <= '9')
        ++end;
    return end > at && text[end] == '.' ? end + 1 : at;
}

/* at から始まる印を 1 つ飛ばした先。印でなければ at のまま。 */
static size_t marker(const char *_Nonnull text, size_t at)
{
    bool bullet = text[at] == '-' || text[at] == '*' || text[at] == '+' || text[at] == '>';
    size_t end = bullet ? at + 1 : numbered(text, at);
    if (end == at)
        return at;
    return text[end] == ' ' || text[end] == '\t' ? blanks(text, end) : at;
}

static size_t checkbox(const char *_Nonnull text, size_t at)
{
    bool box =
        text[at] == '[' && (text[at + 1] == ' ' || text[at + 1] == 'x' || text[at + 1] == 'X');
    if (!box || text[at + 2] != ']' || text[at + 3] != ' ')
        return at;
    return blanks(text, at + 3);
}

size_t bookmark_place_label(const char *_Nonnull text, bool *_Nonnull heading)
{
    *heading = false;
    size_t at = 0;
    while (text[at] == '#')
        ++at;
    if (at >= 1 && at <= 6 && text[at] == ' ')
    {
        *heading = true;
        at = blanks(text, at);
    }
    else if (strncmp(text, "```", 3) == 0)
        at = blanks(text, 3);
    else
    {
        at = marker(text, 0);
        at = checkbox(text, at);
    }
    if (text[at] != '\0')
        return at;
    *heading = false; /* 印だけの行は、そのまま見せる */
    return 0;
}
