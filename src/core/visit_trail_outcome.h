/* visit_trail の生成と記録の結果（#1447 / ADR 0134。C-005 / ARC-010）。 */
#ifndef NENEFOLIO_VISIT_TRAIL_OUTCOME_H
#define NENEFOLIO_VISIT_TRAIL_OUTCOME_H

enum visit_trail_outcome : unsigned char
{
    VISIT_TRAIL_ACCEPTED,
    VISIT_TRAIL_INVALID, /* 名前が空・長すぎる、行が 0 */
    VISIT_TRAIL_OUT_OF_MEMORY
};

#endif
