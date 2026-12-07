/* 見比べの 1 行の表示値（#1413 / ADR 0131）。text は folio_state が持つ本文の中を指し（UTF-8・終端
 * なし・改行なし）、次の意図まで有効。kind の ONLY_OLD は「この版にだけある行」、ONLY_NEW は
 * 「保存してある本文にだけある行」。全メンバーが独立に読める値（C-003 の例外）。 */
#ifndef NENEFOLIO_HISTORY_DIFF_LINE_H
#define NENEFOLIO_HISTORY_DIFF_LINE_H

#include "line_diff_kind.h"

#include <stddef.h>

struct history_diff_line
{
    enum line_diff_kind kind;
    const char *_Nonnull text;
    size_t length;
};

#endif
