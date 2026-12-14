#include "view_motion.h"

/* Ctrl+D / Ctrl+U は WM_CHAR の制御文字として届く。 */
constexpr unsigned control_d = 0x04;
constexpr unsigned control_u = 0x15;

void view_motion_reset(struct view_motion_keys *_Nonnull keys)
{
    keys->count = 0;
    keys->prefix = VIEW_MOTION_PREFIX_NONE;
}

/* 1 打で決まる鍵。無ければ NONE。 */
static enum view_motion_kind single_key(unsigned character)
{
    switch (character)
    {
    case 'h':
        return VIEW_MOTION_LEFT;
    case 'j':
        return VIEW_MOTION_DOWN;
    case 'k':
        return VIEW_MOTION_UP;
    case 'l':
        return VIEW_MOTION_RIGHT;
    case 'w':
        return VIEW_MOTION_WORD_NEXT;
    case 'b':
        return VIEW_MOTION_WORD_PREVIOUS;
    case '0':
    case '^':
        return VIEW_MOTION_LINE_START;
    case '$':
        return VIEW_MOTION_LINE_END;
    case 'G':
        return VIEW_MOTION_DOCUMENT_END;
    case 'd':
    case control_d:
        return VIEW_MOTION_HALF_PAGE_DOWN;
    case 'u':
    case control_u:
        return VIEW_MOTION_HALF_PAGE_UP;
    case 'H':
        return VIEW_MOTION_SCREEN_TOP;
    case 'M':
        return VIEW_MOTION_SCREEN_MIDDLE;
    case 'L':
        return VIEW_MOTION_SCREEN_BOTTOM;
    case '{':
        return VIEW_MOTION_PARAGRAPH_PREVIOUS;
    case '}':
        return VIEW_MOTION_PARAGRAPH_NEXT;
    default:
        /* WM_CHAR の文字は開いた集合（C-017）。 */
        return VIEW_MOTION_NONE;
    }
}

/* 1 打目の後の 2 打目。合わなければ CONSUMED（並びを捨てて、何もしない）。 */
static enum view_motion_kind second_key(enum view_motion_prefix prefix, unsigned character)
{
    switch (prefix)
    {
    case VIEW_MOTION_PREFIX_NONE:
        return VIEW_MOTION_NONE;
    case VIEW_MOTION_PREFIX_G:
        return character == 'g' ? VIEW_MOTION_DOCUMENT_START : VIEW_MOTION_CONSUMED;
    case VIEW_MOTION_PREFIX_Z:
        if (character == 't')
            return VIEW_MOTION_CARET_TO_TOP;
        if (character == 'z')
            return VIEW_MOTION_CARET_TO_MIDDLE;
        return character == 'b' ? VIEW_MOTION_CARET_TO_BOTTOM : VIEW_MOTION_CONSUMED;
    }
    return VIEW_MOTION_NONE;
}

/* 数の 1 桁を足す。先頭の 0 は数ではない（行頭の鍵）。 */
static bool count_digit(struct view_motion_keys *_Nonnull keys, unsigned character)
{
    if (character < '0' || character > '9' || (character == '0' && keys->count == 0))
        return false;
    unsigned grown = keys->count * 10 + (character - '0');
    keys->count = grown > view_motion_count_limit ? view_motion_count_limit : grown;
    return true;
}

static enum view_motion_kind decided(struct view_motion_keys *_Nonnull keys,
                                     enum view_motion_kind kind, unsigned *_Nonnull count)
{
    /* 数を付けた G・gg は、先頭・末尾ではなく、その行番号へ（#1410 / ADR 0127）。 */
    if (keys->count != 0 &&
        (kind == VIEW_MOTION_DOCUMENT_START || kind == VIEW_MOTION_DOCUMENT_END))
        kind = VIEW_MOTION_LINE_NUMBER;
    *count = keys->count == 0 ? 1 : keys->count;
    view_motion_reset(keys);
    return kind;
}

enum view_motion_kind view_motion_feed(struct view_motion_keys *_Nonnull keys, unsigned character,
                                       unsigned *_Nonnull count)
{
    if (keys->prefix != VIEW_MOTION_PREFIX_NONE)
        return decided(keys, second_key(keys->prefix, character), count);
    if (count_digit(keys, character))
        return VIEW_MOTION_CONSUMED;
    if (character == 'g' || character == 'z')
    {
        keys->prefix = character == 'g' ? VIEW_MOTION_PREFIX_G : VIEW_MOTION_PREFIX_Z;
        return VIEW_MOTION_CONSUMED;
    }
    return decided(keys, single_key(character), count);
}
