#ifndef NENEFOLIO_LINE_DIFF_TEXT_H
#define NENEFOLIO_LINE_DIFF_TEXT_H

#include <stddef.h>

/* 見比べる本文の片方（UTF-8・終端は要らない）。呼び出しの間だけ借りる。2 つのメンバーは独立に
 * 妥当（C-003 の例外）。 */
struct line_diff_text
{
    const char *_Nonnull bytes;
    size_t length;
};

#endif
