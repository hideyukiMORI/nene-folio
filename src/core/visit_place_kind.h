/* たどった所の種類（#1518 / ADR 0137 の補正）。ノートの中の場所か、予定の面か。 */
#ifndef NENEFOLIO_VISIT_PLACE_KIND_H
#define NENEFOLIO_VISIT_PLACE_KIND_H

enum visit_place_kind : unsigned char
{
    VISIT_PLACE_NOTE,  /* ノートの line 行目 */
    VISIT_PLACE_AGENDA /* 予定の面。名前は空・line は 0 */
};

#endif
