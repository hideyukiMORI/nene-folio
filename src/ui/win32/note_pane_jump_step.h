#ifndef NENEFOLIO_NOTE_PANE_JUMP_STEP_H
#define NENEFOLIO_NOTE_PANE_JUMP_STEP_H

/* 札で跳ぶ途中に 1 字打った結果（#1411 / ADR 0128）。 */
enum note_pane_jump_step : unsigned char
{
    NOTE_PANE_JUMP_WAITING,  /* まだ札が出ている */
    NOTE_PANE_JUMP_ARRIVED,  /* 行き先が決まった */
    NOTE_PANE_JUMP_CANCELLED /* 札に無い字。やめた */
};

#endif
