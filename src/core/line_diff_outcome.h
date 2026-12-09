#ifndef NENEFOLIO_LINE_DIFF_OUTCOME_H
#define NENEFOLIO_LINE_DIFF_OUTCOME_H

enum line_diff_outcome : unsigned char
{
    LINE_DIFF_READY,
    /* 違う部分が大きすぎて、行ごとの対応を取らない（上限は line_diff_cell_limit）。 */
    LINE_DIFF_TOO_DIFFERENT,
    LINE_DIFF_OUT_OF_MEMORY
};

#endif
