/* 履歴の版と保存してある本文の見比べの、いまの状態（#1413 / ADR 0131）。閉じた集合（C-002）。 */
#ifndef NENEFOLIO_HISTORY_DIFF_STATE_H
#define NENEFOLIO_HISTORY_DIFF_STATE_H

enum history_diff_state : unsigned char
{
    HISTORY_DIFF_NONE,         /* 見比べていない（一覧が無い・読めない版・用意できなかった） */
    HISTORY_DIFF_LINES,        /* 行ごとの違いがある（違いが 0 行のこともある） */
    HISTORY_DIFF_TOO_DIFFERENT /* 違う部分が大きすぎて、行ごとには並べない */
};

#endif
