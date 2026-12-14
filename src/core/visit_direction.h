/* たどった所を移る向き（#1447 / ADR 0134）。 */
#ifndef NENEFOLIO_VISIT_DIRECTION_H
#define NENEFOLIO_VISIT_DIRECTION_H

enum visit_direction : unsigned char
{
    VISIT_BACK,   /* 古い側へ（戻る） */
    VISIT_FORWARD /* 新しい側へ（進む） */
};

#endif
