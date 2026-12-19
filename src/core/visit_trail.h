/* 「戻る／進む」のための、たどった所の並び（#1447 / ADR 0134）。古い順に並び、その中の 1 件が
 * 「いま居る所」。新しい所へ行くと、いま居る所より先（進む側）は捨てて末尾に足す。件数が上限なら
 * いちばん古い件を捨てる。動いている間だけのもので、ファイルには書かない。OS・時計に触れない。
 * 名前は中に写して持つ（確保は作るときの 1 回だけ）。 */
#ifndef NENEFOLIO_VISIT_TRAIL_H
#define NENEFOLIO_VISIT_TRAIL_H

#include "visit_direction.h"
#include "visit_place.h"
#include "visit_trail_outcome.h"

struct visit_trail;

constexpr size_t visit_trail_limit = 50;
/* category・note の名前の長さの上限（バイト。終端を含まない）。 */
constexpr size_t visit_trail_name_limit = 255;

[[nodiscard]] enum visit_trail_outcome
visit_trail_create(struct visit_trail *_Nullable *_Nonnull out);
/* place へ行ったことを覚える。いま居る所と同じノートの同じ行なら、何も変えない。予定の面
 * （kind が VISIT_PLACE_AGENDA）は名前と行を見ずに覚え、いま居る所も予定の面なら何も変えない。 */
[[nodiscard]] enum visit_trail_outcome visit_trail_visit(struct visit_trail *_Nonnull trail,
                                                         const struct visit_place *_Nonnull place);
/* いま居る所の行を line に直す（離れる前の、読んでいた場所）。並びが空か、line が 0、いま居る所が
 * 予定の面なら何もしない。
 */
void visit_trail_mark(struct visit_trail *_Nonnull trail, size_t line);
[[nodiscard]] size_t visit_trail_count(const struct visit_trail *_Nonnull trail);
/* いま居る所の番号（0 から）。並びが空なら 0。 */
[[nodiscard]] size_t visit_trail_position(const struct visit_trail *_Nonnull trail);
/* index 番目。文字列は trail を次に変えるまで有効。範囲の外は false で out に触れない。 */
[[nodiscard]] bool visit_trail_at(const struct visit_trail *_Nonnull trail, size_t index,
                                  struct visit_place *_Nonnull out);
/* いま居る所の、direction の側の隣の件。無ければ false で out に触れない。何も変えない。 */
[[nodiscard]] bool visit_trail_peek(const struct visit_trail *_Nonnull trail,
                                    enum visit_direction direction,
                                    struct visit_place *_Nonnull out);
/* いま居る所を direction の側へ 1 つ移す。移れなければ何も変えない。 */
void visit_trail_step(struct visit_trail *_Nonnull trail, enum visit_direction direction);
/* from のノート（category と note。line は見ない）の件を、to のノートへ向け直す。to の名前が
 * 受け取れない形なら、その件は捨てる。 */
void visit_trail_retarget(struct visit_trail *_Nonnull trail,
                          const struct visit_place *_Nonnull from,
                          const struct visit_place *_Nonnull to);
/* from の名前のカテゴリの件を、to の名前へ向け直す。 */
void visit_trail_recategorize(struct visit_trail *_Nonnull trail, const char *_Nonnull from,
                              const char *_Nonnull to);
/* note のノート（category と note）の件を捨てる。いま居る所が捨てられたら、その 1
 * つ古い側（無ければ 残りの先頭）がいま居る所になる。隣り合って同じ所になった件は 1 つにまとめる。
 */
void visit_trail_forget(struct visit_trail *_Nonnull trail,
                        const struct visit_place *_Nonnull note);
void visit_trail_destroy(struct visit_trail *_Nullable trail);

#endif
