/* ブックマークが指す行と、本文の突き合わせ（#1417 / ADR 0132 の決定 2・7）。本文は UTF-8 の原文で、
 * 行は LF で区切る（行末の CR は行に含めない）。行番号は 1 始まり。OS・時計に触れない。 */
#ifndef NENEFOLIO_BOOKMARK_PLACE_H
#define NENEFOLIO_BOOKMARK_PLACE_H

#include "bookmark_list.h"

/* line 行目の字を、前後の空白（空白とタブ）を除いて out へ写す（終端つき）。長い行は
 * bookmark_list_text_limit バイトまでで、文字の途中では切らない。行が無ければ空。 */
void bookmark_place_text(const char *_Nonnull body, size_t length, size_t line,
                         char out[_Nonnull static bookmark_list_text_limit + 1]);
/* 開く行を決める。line 行目の字が text と同じなら line。違えば、字が text と同じ行のうち line に
 * いちばん近い行（同じ近さなら前の行）。text が空・同じ字の行が無いときは line（本文より先なら
 * 最後の行。本文が空なら 1）。 */
[[nodiscard]] size_t bookmark_place_resolve(const char *_Nonnull body, size_t length, size_t line,
                                            const char *_Nonnull text);

#endif
