/* ブックマーク 1 件（#1417 / ADR 0132）。ノートの中の場所を指す。category と note は名前（拡張子
 * なし）、line は原文（.md）の行番号（1 始まり）、text は付けたときのその行の字（前後の空白を除いた
 * もの。空のこともある）。文字列は借りもので、受け取った側が要るなら写す。全メンバーが独立に読める
 * 値（C-003 の例外）。 */
#ifndef NENEFOLIO_BOOKMARK_ENTRY_H
#define NENEFOLIO_BOOKMARK_ENTRY_H

#include <stddef.h>

struct bookmark_entry
{
    const char *_Nonnull category;
    const char *_Nonnull note;
    size_t line;
    const char *_Nonnull text;
};

#endif
