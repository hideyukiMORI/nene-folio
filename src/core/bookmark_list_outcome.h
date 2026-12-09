/* bookmark_list の生成・解釈・変更の結果（#1417 / ADR 0132。C-005 / ARC-010）。 */
#ifndef NENEFOLIO_BOOKMARK_LIST_OUTCOME_H
#define NENEFOLIO_BOOKMARK_LIST_OUTCOME_H

enum bookmark_list_outcome : unsigned char
{
    BOOKMARK_LIST_ACCEPTED,
    BOOKMARK_LIST_MALFORMED,           /* JSON として、または版 1 の形として読めない */
    BOOKMARK_LIST_UNSUPPORTED_VERSION, /* version が 1 ではない */
    BOOKMARK_LIST_INVALID,             /* 名前が空・長すぎる、行が 0、字が長すぎる */
    BOOKMARK_LIST_DUPLICATE,           /* 同じノートの同じ行に、もうある */
    BOOKMARK_LIST_FULL,                /* bookmark_list_limit 件ある */
    BOOKMARK_LIST_OUT_OF_MEMORY
};

#endif
