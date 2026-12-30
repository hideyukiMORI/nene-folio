/* 右ペイン（FR-005 の閲覧側と FR-006 の編集側）。Msftedit.dll の RICHEDIT50W を所有し、
 * application が作った RTF を EM_STREAMIN で写し、本文を UTF-16 のまま渡すだけで、
 * 判断を持たない（ARC-011 / ADR 0002 / ADR 0006）。 */
#ifndef NENEFOLIO_NOTE_PANE_H
#define NENEFOLIO_NOTE_PANE_H

#include "caret_effects.h"
#include "folio_text_edit.h"
#include "gutter_row.h"
#include "image_bitmap.h"
#include "markdown_source_selection.h"
#include "note_pane_assist_view.h"
#include "note_pane_bar_request.h"
#include "note_pane_geometry.h"
#include "note_pane_heading.h"
#include "note_pane_heading_label.h"
#include "note_pane_link_outcome.h"
#include "note_pane_load_outcome.h"
#include "note_pane_month_view.h"
#include "note_pane_outcome.h"
#include "note_pane_readiness.h"
#include "note_pane_recolor_outcome.h"
#include "note_pane_sample.h"
#include "note_pane_text_outcome.h"
#include "note_search_span.h"
#include "pane_mode.h"
#include "view_motion_keys.h"
#include "view_motion_kind.h"

#include <stddef.h>
#include <uchar.h>
#include <windows.h>

#include <richedit.h>

struct note_pane;
[[nodiscard]] enum image_outcome note_pane_prepare_images(struct note_pane *_Nonnull pane,
                                                          size_t count);
[[nodiscard]] bool note_pane_next_image(const struct note_pane *_Nonnull pane,
                                        size_t *_Nonnull index);
[[nodiscard]] enum image_outcome note_pane_insert_image(struct note_pane *_Nonnull pane,
                                                        size_t index,
                                                        const struct image_bitmap *_Nonnull bitmap);
void note_pane_finish_image(struct note_pane *_Nonnull pane, size_t index);
/* One already-decoded image per idle tick after native width changes. */
[[nodiscard]] enum image_outcome note_pane_resize_image(struct note_pane *_Nonnull pane);
/* At most 16 display rows per call, using one independent TOM range. */
[[nodiscard]] bool note_pane_samples(struct note_pane *_Nonnull pane, const int *_Nonnull lines,
                                     size_t count, struct note_pane_sample *_Nonnull out);
/* 既存の閲覧リンクが準備済みで、IME/無効化に遮断されていない。 */
[[nodiscard]] bool note_pane_link_available(const struct note_pane *_Nonnull pane);
struct utf8_text;
/* Target is owned by the caller on READY; absent/guarded input has no side effect. */
[[nodiscard]] enum note_pane_link_outcome
note_pane_link_selection(struct note_pane *_Nonnull pane,
                         struct utf8_text *_Nullable *_Nonnull out);
[[nodiscard]] enum note_pane_link_outcome
note_pane_link_click(struct note_pane *_Nonnull pane, const ENLINK *_Nonnull notice,
                     struct utf8_text *_Nullable *_Nonnull out);
/* コードブロックのコピー操作へ重ねるボタンの配色（既存の役割だけ。高コントラストでは飾らない）と、
 * コピーに成功した札を短い間だけ済みの表示にする知らせ（ADR0098 第3版）。text は終端付き。 */
struct theme_palette;
/* #1414: キャレットの動きと粒の、実際に見せる形を渡す（設定と OS の設定の積）。 */
void note_pane_caret_shown(struct note_pane *_Nonnull pane, struct caret_effects effects);
void note_pane_code_palette(struct note_pane *_Nonnull pane,
                            const struct theme_palette *_Nonnull theme);
void note_pane_code_copied(struct note_pane *_Nonnull pane, size_t slot,
                           const char16_t *_Nonnull text);

/* 本文の RichEdit の control id。主窓は WM_COMMAND を送り手の HWND と id で振り分ける
 * （#40 の絞り込みの欄の EN_CHANGE と同じ窓に届く・ADR 0026 の決定 4）。 */
constexpr int note_pane_control_id = 3;

/* background は地の色、text は編集モードの本文色（テーマの正本 folio_palette から）。 */
[[nodiscard]] enum note_pane_outcome note_pane_create(HWND _Nonnull parent, COLORREF background,
                                                      COLORREF text,
                                                      struct note_pane *_Nullable *_Nonnull out);
/* 親が配置に使う。ウィンドウが既に破棄されていれば nullptr。 */
[[nodiscard]] HWND _Nullable note_pane_handle(const struct note_pane *_Nonnull pane);
/* 未確定入力中は親がキーを操作へ変換せず、RichEdit/IMEへ渡す（ADR 0018）。 */
[[nodiscard]] bool note_pane_composing(const struct note_pane *_Nonnull pane);
/* 外から来る文字（貼り付け・OLE の投下）を、いま本文へ入れてよいか。window は本文の欄の窓
 * （OLE のコールバックは欄の窓しか持たない）。欄の窓でなければ偽。貼り付けと同じ 1 つの判定。 */
[[nodiscard]] bool note_pane_text_open(HWND _Nonnull window);
/* #1409 / ADR 0126: 閲覧の本文のキャレットと送り位置を、Vim 風の移動 1 つぶん動かす。閲覧（読み取り
 * 専用）で、準備ができていて、変換の途中でないときだけ。それ以外は何もしない。 */
/* 閲覧の、打ちかけの移動の鍵。本文の窓が持ち、鍵が離れる・押される・中身が入れ替わるときに自分で
 * 忘れる。 */
/* #1410 / ADR 0127: キャレットを ordinal 番目（0 から）の段落の頭へ置いて、見える所へ送る。段落が
 * 足りなければ最後の段落。準備ができていない・本文を読めないときは false。 */
[[nodiscard]] bool note_pane_caret_paragraph(struct note_pane *_Nonnull pane, size_t ordinal);
/* #1411 / ADR 0128: 札で跳ぶ。start は見えている行の頭に札を出す（閲覧で、準備ができていて、変換の
 * 途中でないときだけ。出せなければ false）。letter は札の字を 1 つ受ける:
 * 行が決まれば語の札へ進み、
 * 行き先が決まればキャレットを置いて終わる。札に無い字ならやめる。本文・Undo は変えない。 */
/* #1611 / ADR0137 decision 16: the candidates at the caret of the text being edited. start shows
 * the view's rows under the caret's line (false while composing, when not writable, with a
 * selection, or where the list cannot be shown). While it is up the keyboard stays in the body;
 * step moves the selected row (it stops at the ends) and returns it; choice is the selected row.
 * The list stops by itself when the keyboard leaves the body, the body is pressed, scrolled,
 * resized or zoomed, its text or selection is changed by anything, or a composition starts. */
[[nodiscard]] bool note_pane_assist_start(struct note_pane *_Nonnull pane,
                                          const struct note_pane_assist_view *_Nonnull view);
[[nodiscard]] bool note_pane_assisting(const struct note_pane *_Nonnull pane);
size_t note_pane_assist_step(struct note_pane *_Nonnull pane, int rows);
[[nodiscard]] size_t note_pane_assist_choice(const struct note_pane *_Nonnull pane);
void note_pane_assist_stop(struct note_pane *_Nonnull pane);
/* #1617 / ADR0137 decisions 15 and 16: the small month at the caret (the candidate
 * 「日付を選ぶ…」). start shows the view under the caret's line (false while composing, when not
 * writable, with a selection, or where the month cannot be shown); update draws another view at the
 * same place. While it is up the keyboard stays in the body, and the body's IME context is taken
 * off so that the month's one-letter keys arrive as keys with the IME on; stop (and every way the
 * month ends) puts it back. The month stops by itself in the cases the candidates do. */
[[nodiscard]] bool note_pane_month_start(struct note_pane *_Nonnull pane,
                                         const struct note_pane_month_view *_Nonnull view);
[[nodiscard]] bool note_pane_monthing(const struct note_pane *_Nonnull pane);
void note_pane_month_update(struct note_pane *_Nonnull pane,
                            const struct note_pane_month_view *_Nonnull view);
void note_pane_month_stop(struct note_pane *_Nonnull pane);
[[nodiscard]] bool note_pane_jump_start(struct note_pane *_Nonnull pane);
[[nodiscard]] bool note_pane_jumping(const struct note_pane *_Nonnull pane);
void note_pane_jump_letter(struct note_pane *_Nonnull pane, unsigned character);
void note_pane_jump_stop(struct note_pane *_Nonnull pane);
[[nodiscard]] struct view_motion_keys *_Nonnull note_pane_view_keys(
    struct note_pane *_Nonnull pane);
void note_pane_view_motion(struct note_pane *_Nonnull pane, enum view_motion_kind kind,
                           unsigned count);
/* 本文のzoomは両モード、Ctrl+hjklは編集だけで翻訳する。処理済みなら再翻訳しない。 */
[[nodiscard]] bool note_pane_translate(const struct note_pane *_Nonnull pane,
                                       const MSG *_Nonnull message, enum pane_mode mode);
/* 実行中だけ共有する本文倍率（百分率）。nativeの倍率はこの値の投影（ADR0067）。 */
[[nodiscard]] int note_pane_zoom_percent(const struct note_pane *_Nonnull pane);
/* 同じUTF-8 RTF経路で閲覧/編集を投入する。完成した編集だけ書込可能にし変更印を消す。
 * 失敗は未準備にし、読み取り専用（それも失敗なら入力停止）にする。本文rollbackはしない。 */
[[nodiscard]] enum note_pane_load_outcome note_pane_load(struct note_pane *_Nonnull pane,
                                                         const char *_Nonnull rtf, size_t length,
                                                         enum pane_mode mode);
/* #1387: 本文が変わった後に、最後の段落の後ろの間隔（見えている高さの半分）を付け直す。
 * 文字・選択・変更印・Undo は変えない。準備ができていなければ何もしない。 */
void note_pane_settle_tail(struct note_pane *_Nonnull pane);
/* Reflow the native VIEW tables after layout or zoom; no RTF reinsertion. */
[[nodiscard]] enum note_pane_load_outcome note_pane_reflow(struct note_pane *_Nonnull pane,
                                                           enum pane_mode mode);
[[nodiscard]] enum note_pane_readiness note_pane_readiness(const struct note_pane *_Nonnull pane);
/* いま表示している本文を変換せず UTF-16 で取り出す（閲覧なら描画後・編集なら未保存本文）。
 * 段落区切りは CR 1 つで、位置は note_pane_select / note_pane_selection と 1 対 1。
 * 保存時の改行正規化は core が担う（ADR 0006 の #234 補正）。
 * pane が所有し、次の note_pane の呼び出しまで有効。失敗時は出力引数を変えない。 */
[[nodiscard]] enum note_pane_text_outcome note_pane_text(struct note_pane *_Nonnull pane,
                                                         const char16_t *_Nonnull *_Nonnull units,
                                                         size_t *_Nonnull count);
/* 一致 1 つを選択して見える位置へ寄せる。フォーカスも本文も Undo も触らない。 */
void note_pane_select(struct note_pane *_Nonnull pane, size_t start, size_t end);
/* #945: 脚注の番号の先頭へキャレットを置いて見える位置へ寄せる。back
 * が真なら脚注の側の番号、偽なら本文の側の 最初の参照。その番号が表示に無ければ何もせず false。 */
bool note_pane_show_footnote(struct note_pane *_Nonnull pane, bool back, size_t number);
/* #975 / ADR0114: 閲覧表示の見出し（文書順）。position は見出しの段落の先頭の native 位置、level は
 * 1〜6。索引は読み込みのあと最初に尋ねられたときに作る。編集表示・未読込・索引を作れなかったときは
 * 0 件。index が件数以上なら false で out を変えない。 */
[[nodiscard]] size_t note_pane_heading_count(struct note_pane *_Nonnull pane);
[[nodiscard]] bool note_pane_heading(struct note_pane *_Nonnull pane, size_t index,
                                     struct note_pane_heading *_Nonnull out);
/* その見出しの、表示されている文字（1行・最大127単位・終端付き）。リンクの宛先などの非表示の文字、
 * 画像や表の構造を表す文字は入らない。長さを返す。index が範囲外・読み込み中・変換中は 0 で空。 */
[[nodiscard]] size_t note_pane_heading_text(struct note_pane *_Nonnull pane, size_t index,
                                            struct note_pane_heading_label *_Nonnull out);
/* いま読んでいる見出し: 表示の先頭の行か、それより上にある最後の見出し。最初の見出しより上を
 * 見ているとき・見出しが無いときは false で out を変えない。 */
[[nodiscard]] bool note_pane_heading_current(struct note_pane *_Nonnull pane, size_t *_Nonnull out);
/* #1056: その見出しの行の始まりが、いま本文の表示の中にあるか。範囲外や準備中は false。 */
[[nodiscard]] bool note_pane_heading_in_view(struct note_pane *_Nonnull pane, size_t index);
/* その見出しへキャレットを置き、見出しの行を表示の先頭へ寄せる。index が範囲外なら何もせず false。
 */
bool note_pane_show_heading(struct note_pane *_Nonnull pane, size_t index);
/* テーマの切り替えで地と本文の色を当て直す（ADR 0031 の決定 6）。閲覧・編集の両方で呼ぶ
 * （地の色は RTF に入らない）。本文・選択・Undo の段数・変更印は変わらない。
 * ITextDocument / Undo停止の失敗時は色を変えない。本文のreadinessは変えず再試行できる。
 * **閲覧は既定書式だけ**（直後に RTF を流し直すので SCF_ALL はちらつきの元）、
 * **編集は本文と既定書式の両方**を塗る。
 * EN_CHANGE は編集で 2 件・閲覧で 1 件出る（受け手は番号の表に印を付けるだけ）。 */
[[nodiscard]] enum note_pane_recolor_outcome note_pane_recolor(struct note_pane *_Nonnull pane,
                                                               COLORREF background, COLORREF text,
                                                               enum pane_mode mode);
/* 既定書式の face を当て直す（ADR 0032 の決定 6）。窓が本文を作った直後と、言語を採り直した
 * ときに呼ぶ。**モードによらず当てる**（SCF_DEFAULT は既存の run を塗らないので、RTF が face を
 * 明示している閲覧の見た目は変わらないが、次に平文を流し込む編集はこの既定書式で描かれる）。
 * 閲覧の本文そのものは、新しい fonttbl の RTF を流し直すのが正典である。
 * 本文・選択・Undo の段数・変更印は変わらないが、**face を変えると再折り返しが起きる**ので、
 * 呼び出し側が note_pane_first_visible_line で退避して note_pane_scroll_to_line で戻す。
 * face は終端付きで LF_FACESIZE に収まること。収まらなければ何もしない。 */
void note_pane_reface(struct note_pane *_Nonnull pane, const wchar_t *_Nonnull face);
/* 退避しておいた選択を戻す（EM_EXSETSEL だけ。EM_SCROLLCARET を送らない）。
 * 閲覧の RTF を流し直すと選択が消えるので、一致のハイライトを戻すのに使う（ADR 0023）。 */
void note_pane_restore_selection(struct note_pane *_Nonnull pane, struct note_search_span span);
/* span の範囲を units で置き換える（ADR 0028 の決定 7）。EM_EXSETSEL → EM_REPLACESEL(TRUE) の
 * 1 回なので Undo も 1 単位になる。units は終端付きで、長さは EM_REPLACESEL が終端で決める
 * （ADR 0028 は 5 引数で書いていたが C-012 の上限に収めて span へ束ねた）。
 * 流し込みの印も EM_SETMODIFY も触らない。EN_CHANGE は既存の経路で 1 回出る。 */
void note_pane_replace(struct note_pane *_Nonnull pane, struct note_search_span span,
                       const char16_t *_Nonnull units);
/* いまの選択範囲（表示中の平文の位置）。窓が無ければ false で start も end も触らない。 */
/* #1062: position へ units を入れる（Undo は 1 回）。キャレットは入れた文字の後ろへ行く。
 * 入れた文字の数だけ本文が伸びたら真。用意ができていない・変換の途中・入力を止めている・
 * 読み取り専用のときは、何もせずに偽。 */
[[nodiscard]] bool note_pane_insert(struct note_pane *_Nonnull pane, size_t position,
                                    const char16_t *_Nonnull units);
[[nodiscard]] bool note_pane_selection(const struct note_pane *_Nonnull pane,
                                       size_t *_Nonnull start, size_t *_Nonnull end);
/* 論理行の表を「古い」と印を付ける（EN_CHANGE と本文の差し替え・ADR 0026 の決定 3）。
 * ここでは本文へ問い合わせず、次に番号を描くときに作り直す。 */
void note_pane_invalidate_lines(struct note_pane *_Nonnull pane);
/* いま見えている表示行のうち、論理行の先頭になっている行だけを rows へ並べる（決定 3）。
 * y は主窓の client 座標へ直して返し、高さは表示行ごとに EM_POSFROMCHAR から得る
 * （行高は一定でないので番号 × 行高では求めない）。baselineは選択を動かさずTOMで読む。
 * capacity を超えたら描けるぶんだけで止める。
 * 本文が古ければ先に表を作り直す。取り出せなければ false（帯を描かない）。 */
[[nodiscard]] bool note_pane_visible_rows(struct note_pane *_Nonnull pane,
                                          struct gutter_row *_Nonnull rows, size_t capacity,
                                          size_t *_Nonnull count);
/* #1426 / ADR 0132 の決定 16・21: 本文の左に印を描くための、行の場所。numbers は論理行の番号
 * （1 始まり。編集の本文の行）、ordinals は段落の番号（0 始まり・昇順。閲覧の本文は表の升目も
 * 1 段落）。いま見えているものだけを rows へ詰めて並べ、その数を返す（count 件まで）。top と
 * baseline は主窓の client 座標、height は上端から baseline まで、number は 0。本文・選択・送りは
 * 変えない。本文を読めなければ 0。 */
[[nodiscard]] size_t note_pane_line_places(struct note_pane *_Nonnull pane,
                                           const size_t *_Nonnull numbers, size_t count,
                                           struct gutter_row *_Nonnull rows);
[[nodiscard]] size_t note_pane_paragraph_places(struct note_pane *_Nonnull pane,
                                                const size_t *_Nonnull ordinals, size_t count,
                                                struct gutter_row *_Nonnull rows);
/* #1544 / ADR0137 decision 11: while done tasks wait to be put away.
 * Chars: the characters of each run of the reading view's paragraphs (first up to, not including,
 * last; ascending, never overlapping, none empty): from the run's first character up to its last
 * paragraph's mark (the end of the text when it has none). The text is read once, so the caller
 * keeps them while the text stays. False when the text is not ready or has fewer paragraphs.
 * Fade: every character outside the kept runs takes the colour `faded`. It is no edit: the text,
 * the changed mark, Undo, the selection and the scroll stay. The view's own colours come back
 * with the next load. False when the control refuses it.
 * Bars: for each run that is in view, the top of its first line and the bottom of its last, in
 * the parent's client coordinates (`top` and `baseline`; `height` is the distance, `number` the
 * index into the request's runs), packed into its rows. Returns how many. Reads no text. */
[[nodiscard]] bool
note_pane_paragraph_chars(struct note_pane *_Nonnull pane,
                          const struct markdown_source_selection *_Nonnull paragraphs, size_t count,
                          struct note_search_span *_Nonnull chars);
[[nodiscard]] bool note_pane_fade_others(struct note_pane *_Nonnull pane,
                                         const struct note_search_span *_Nonnull kept, size_t count,
                                         COLORREF faded);
[[nodiscard]] size_t note_pane_paragraph_bars(struct note_pane *_Nonnull pane,
                                              const struct note_pane_bar_request *_Nonnull request);
/* 番号の桁数（帯の幅を決める・決定 6）。古ければ表ごと作り直す（平文を取り出すのは
 * 本文が変わったあとの 1 回だけで、配置のたびではない）。取り出せなければ最小の桁数。 */
[[nodiscard]] size_t note_pane_line_digits(struct note_pane *_Nonnull pane);
/* いま最初に見えている論理行の番号。取れなければ 0（決定 6 の復元の前半）。 */
[[nodiscard]] size_t note_pane_first_visible_line(struct note_pane *_Nonnull pane);
/* その論理行が最初に見えるところまで戻す。本文・Undo・選択は触らない（決定 6 の後半）。
 * 折り返しの途中から見えていた場合は、その論理行の先頭へ寄る。 */
void note_pane_scroll_to_line(struct note_pane *_Nonnull pane, size_t number);
/* 表示行へ移動。wheelの余韻を止め、本文/選択/Undoは変更しない（ADR0084）。 */
void note_pane_scroll_pixels(struct note_pane *_Nonnull pane, int position);
/* #1553: 本文を入れ替えて戻すあいだ、窓へ何も描かない。止めたときだけ true。離すと全体を描き直す。
 * 本文・選択・Undo・フォーカスは触らない。 */
[[nodiscard]] bool note_pane_hold_paint(struct note_pane *_Nonnull pane);
void note_pane_release_paint(struct note_pane *_Nonnull pane);
[[nodiscard]] bool note_pane_viewport(struct note_pane *_Nonnull pane,
                                      struct note_pane_geometry *_Nonnull out);
[[nodiscard]] size_t note_pane_image_count(const struct note_pane *_Nonnull pane);
[[nodiscard]] bool note_pane_image_bounds(struct note_pane *_Nonnull pane, size_t index,
                                          RECT *_Nonnull out);
/* Body and minimap share this wheel motion; position, focus and text stay native-owned. */
void note_pane_scroll_wheel(struct note_pane *_Nonnull pane, int delta);
/* A wheel routed to another region must not retain body motion or a zoom remainder. */
void note_pane_cancel_wheel(struct note_pane *_Nonnull pane);
/* #883: the body's context menu offers the edits the keys already do. Available follows the
 * mode (viewing is read-only), the selection, the clipboard and the pane's input locks. */
/* #1390: when the caret is outside the view, put it at the start of the first line shown, so
 * the paragraph read last is the one in view rather than one scrolled away. Returns the
 * caret's height in the view (pixels from its top, at least 0). */
[[nodiscard]] LONG note_pane_caret_into_view(struct note_pane *_Nonnull pane);
/* #1390: select the source position and scroll so its line is `height` pixels from the top of
 * the view (where it was read in the other mode), as far as the text allows. */
void note_pane_select_at(struct note_pane *_Nonnull pane, size_t position, LONG height);
/* #1012 / ADR0116: the reading view's paragraphs the selection touches, as ordinals (paragraph
 * marks, CR and U+0007, before each end; a selection that ends where a paragraph begins leaves
 * it out), and the marks in the whole text. False when the text is not ready or out of memory. */
[[nodiscard]] bool note_pane_paragraph_selection(struct note_pane *_Nonnull pane,
                                                 struct markdown_source_selection *_Nonnull out,
                                                 size_t *_Nonnull total);
/* #1071 / ADR0118: the marks in the reading view's text (what `total` above reports), or false
 * when the text is not ready. */
[[nodiscard]] bool note_pane_paragraph_total(struct note_pane *_Nonnull pane,
                                             size_t *_Nonnull total);
/* Selects the paragraphs from ordinal `first` up to, not including, `last` (their text without
 * the last one's mark) and brings the start of the selection into view. Focus and Undo are left
 * alone. False when the text is not ready or does not hold those paragraphs. */
[[nodiscard]] bool note_pane_select_paragraphs(struct note_pane *_Nonnull pane,
                                               struct markdown_source_selection paragraphs);
[[nodiscard]] bool note_pane_text_edit_available(const struct note_pane *_Nonnull pane,
                                                 enum folio_text_edit edit);
void note_pane_text_edit(struct note_pane *_Nonnull pane, enum folio_text_edit edit);
void note_pane_destroy(struct note_pane *_Nullable pane);

#endif
