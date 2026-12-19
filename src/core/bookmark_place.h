/* ブックマークが指す行と、本文の突き合わせ（#1417 / ADR 0132 の決定 2・7）。本文は UTF-8 の原文で、
 * 行は LF で区切る（行末の CR は行に含めない）。行番号は 1 始まり。OS・時計に触れない。 */
#ifndef NENEFOLIO_BOOKMARK_PLACE_H
#define NENEFOLIO_BOOKMARK_PLACE_H

#include "bookmark_list.h"

/* line 行目の字を、前後の空白（空白とタブ）を除いて out へ写す（終端つき）。長い行は
 * bookmark_list_text_limit バイトまでで、文字の途中では切らない。行が無ければ空。 */
void bookmark_place_text(const char *_Nonnull body, size_t length, size_t line,
                         char out[_Nonnull static bookmark_list_text_limit + 1]);
/* #1518: bookmark_place_text と同じ字を、行の番号でなく、その行の中の位置 at（バイト）から取る。
 * at が本文より先なら最後の行。行を頭から数え直さないので、1 つのノートの多くの行に使える。 */
void bookmark_place_text_at(const char *_Nonnull body, size_t length, size_t at,
                            char out[_Nonnull static bookmark_list_text_limit + 1]);
/* 開く行を決める。line 行目の字が text と同じなら line。違えば、字が text と同じ行のうち line に
 * いちばん近い行（同じ近さなら前の行）。text が空・同じ字の行が無いときは line（本文より先なら
 * 最後の行。本文が空なら 1）。 */
/* 一覧に見せる字の始まり。text の頭の Markdown の印（見出しの #、箇条書きの - * +、番号、引用の >、
 * チェックの [ ] / [x]、コードの囲いの ```）と、その後の空白を飛ばした先の位置（バイト）。
 * heading は、見出し（# が 1〜6 個と空白）だったか。印だけの行は 0 を返す（字を空にしない）。 */
[[nodiscard]] size_t bookmark_place_label(const char *_Nonnull text, bool *_Nonnull heading);
[[nodiscard]] size_t bookmark_place_resolve(const char *_Nonnull body, size_t length, size_t line,
                                            const char *_Nonnull text);

#endif
