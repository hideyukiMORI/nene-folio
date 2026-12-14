/* #1410 / ADR 0127: 行番号で移動する先。原文（UTF-8）の行は LF で区切り、1 から数える。
 * 末尾の改行の後ろは行に数えない。 */
#ifndef NENEFOLIO_LINE_PLACE_H
#define NENEFOLIO_LINE_PLACE_H

#include "note_byte_span.h"
#include <stddef.h>

/* 最後の行（Ex の `$`）。 */
constexpr size_t line_place_last = (size_t)-1;
constexpr size_t line_place_limit = 999999999;

/* Ex の 1 行が行番号だけなら true。先頭の `:` 1 つと前後の空白は読み飛ばす。数字だけ（0 は 1 と
 * 同じ・上限で止める）か、`$` 1 つ。それ以外は false で、out は変えない。 */
[[nodiscard]] bool line_place_parse(const char *_Nonnull bytes, size_t length,
                                    size_t *_Nonnull out);
/* line 行目の範囲（改行と、その前の CR は含まない）を out へ入れ、実際に取った行番号を返す。
 * 最後の行を越える番号は最後の行へ切り詰める。空の原文は 1 行目が空。 */
size_t line_place_span(const char *_Nonnull source, size_t length, size_t line,
                       struct note_byte_span *_Nonnull out);

#endif
