#ifndef NENEFOLIO_LINE_DIFF_KIND_H
#define NENEFOLIO_LINE_DIFF_KIND_H

enum line_diff_kind : unsigned char
{
    LINE_DIFF_SAME,     /* 両方にある行 */
    LINE_DIFF_ONLY_OLD, /* 古い側にだけある行 */
    LINE_DIFF_ONLY_NEW, /* 新しい側にだけある行 */
    LINE_DIFF_GAP       /* 要約で省いた、同じ行の並び（line_diff_digest_at だけが返す） */
};

#endif
