/* 本文の下の余白の付け直し 1 回ぶんの値（#1387）。最後の段落の始まりの文字位置と、その段落が
 * いま持っている後ろの間隔、付けたい後ろの間隔（どちらもポイント）。note_pane が段落を調べて
 * 作り、付け直す関数へ渡して捨てる。全メンバーが独立に妥当なので完全型で置く（C-003 の例外）。 */
#ifndef NENEFOLIO_NOTE_PANE_TAIL_H
#define NENEFOLIO_NOTE_PANE_TAIL_H

struct note_pane_tail
{
    long last_start; /* 最後の段落の始まりの文字位置 */
    float now;       /* 最後の段落がいま持っている後ろの間隔 */
    float wanted;    /* 付けたい後ろの間隔（元の間隔＋余白） */
};

#endif
