#ifndef NENEFOLIO_JUMP_LABEL_MATCH_H
#define NENEFOLIO_JUMP_LABEL_MATCH_H

/* 打った字と札の照らし合わせ（#1411 / ADR 0128）。 */
enum jump_label_match : unsigned char
{
    JUMP_LABEL_NONE,    /* どの札にも合わない */
    JUMP_LABEL_PARTIAL, /* 2 字の札の 1 字目まで合っている */
    JUMP_LABEL_EXACT    /* 1 つの札に決まった */
};

#endif
