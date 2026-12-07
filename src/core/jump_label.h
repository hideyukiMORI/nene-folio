/* #1411 / ADR 0128: 札で跳ぶときの、札の字の割り当て。行き先が count 個あるとき、番号 index の
 * 札の字を決める。26 個までは 1 字、越えたら全部を 2 字にそろえる（1 字の札が 2 字の札の頭と
 * 重ならないように）。字は左手のホームの段から始める。 */
#ifndef NENEFOLIO_JUMP_LABEL_H
#define NENEFOLIO_JUMP_LABEL_H

#include "jump_label_match.h"
#include <stddef.h>

constexpr size_t jump_label_letters = 26;
constexpr size_t jump_label_capacity = jump_label_letters * jump_label_letters;
constexpr size_t jump_label_longest = 2;

/* 札の字数。count が 0 なら 0、capacity を越える分には札が無い。 */
[[nodiscard]] size_t jump_label_width(size_t count);
/* index 番目の札の字（終端つき）。index は count と capacity より小さいこと。 */
void jump_label_text(size_t count, size_t index, char out[_Nonnull static jump_label_longest + 1]);
/* 打った字（小文字。length 字）がどの札か。EXACT のときだけ out へ番号を入れる。 */
[[nodiscard]] enum jump_label_match jump_label_find(size_t count, const char *_Nonnull typed,
                                                    size_t length, size_t *_Nonnull out);

#endif
