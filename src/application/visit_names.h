/* たどった所から外すノートの名前の写し（#1447 / ADR 0134）。一覧を替える前に取っておくための
 * 入れ物。全メンバーが独立に読める値（C-003 の例外）。 */
#ifndef NENEFOLIO_VISIT_NAMES_H
#define NENEFOLIO_VISIT_NAMES_H

#include "visit_trail.h"

struct visit_names
{
    char category[visit_trail_name_limit + 1];
    char note[visit_trail_name_limit + 1];
};

#endif
