/* 改名の入力値。所有権と妥当性はrename_planの生成側が確定する。 */
#ifndef NENEFOLIO_NOTE_RENAME_TARGET_H
#define NENEFOLIO_NOTE_RENAME_TARGET_H
#include <stddef.h>
struct note_name;
struct note_rename_target
{
    size_t index;
    const struct note_name *_Nonnull name;
    /* #1551 / ADR0137 の決定 13: 同じ意図で一緒に名前を変えるノート（同じ台帳の別の位置と、その
     * 新しい名前）。無ければ nullptr。付いて行くノート自身は、さらに別のノートを連れない。 */
    const struct note_rename_target *_Nullable companion;
};
#endif
