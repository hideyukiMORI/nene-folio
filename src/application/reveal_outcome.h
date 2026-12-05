#ifndef NENEFOLIO_REVEAL_OUTCOME_H
#define NENEFOLIO_REVEAL_OUTCOME_H
/* #1381 / ADR0125: ノートのファイルやカテゴリのフォルダーを、エクスプローラーで見せた結果。 */
enum reveal_outcome : unsigned char
{
    REVEAL_SHOWN,       /* エクスプローラーへ渡した（開いた窓の中までは確かめない） */
    REVEAL_ABSENT,      /* ファイル・フォルダーが無い */
    REVEAL_UNAVAILABLE, /* 道が組み立てられない、またはシェルが断った */
    REVEAL_OUT_OF_MEMORY
};
#endif
