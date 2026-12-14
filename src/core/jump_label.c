#include "jump_label.h"

static const char letters[jump_label_letters + 1] = "asdfghjklqwertyuiopzxcvbnm";

static size_t letter_index(char letter)
{
    for (size_t index = 0; index < jump_label_letters; ++index)
    {
        if (letters[index] == letter)
            return index;
    }
    return jump_label_letters;
}

static size_t capped(size_t count)
{
    return count > jump_label_capacity ? jump_label_capacity : count;
}

size_t jump_label_width(size_t count)
{
    if (count == 0)
        return 0;
    return count <= jump_label_letters ? 1 : jump_label_longest;
}

void jump_label_text(size_t count, size_t index, char out[_Nonnull static jump_label_longest + 1])
{
    if (jump_label_width(count) == 1)
    {
        out[0] = letters[index % jump_label_letters];
        out[1] = '\0';
        return;
    }
    out[0] = letters[index / jump_label_letters % jump_label_letters];
    out[1] = letters[index % jump_label_letters];
    out[2] = '\0';
}

/* 打った字の列を札の番号にする。札の字でない字があれば jump_label_capacity。1 字だけ打った 2 字の
 * 札は、その字で始まる最初の札の番号。 */
static size_t typed_index(const char *_Nonnull typed, size_t length, size_t width)
{
    size_t index = 0;
    for (size_t at = 0; at < width; ++at)
    {
        size_t letter = at < length ? letter_index(typed[at]) : 0;
        if (letter == jump_label_letters)
            return jump_label_capacity;
        index = index * jump_label_letters + letter;
    }
    return index;
}

enum jump_label_match jump_label_find(size_t count, const char *_Nonnull typed, size_t length,
                                      size_t *_Nonnull out)
{
    size_t width = jump_label_width(count);
    if (length == 0 || length > width)
        return JUMP_LABEL_NONE;
    size_t index = typed_index(typed, length, width);
    if (index >= capped(count))
        return JUMP_LABEL_NONE;
    if (length < width)
        return JUMP_LABEL_PARTIAL;
    *out = index;
    return JUMP_LABEL_EXACT;
}
