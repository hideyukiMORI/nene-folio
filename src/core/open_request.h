/* #1071 / ADR0118: 指定したノートを開いて箇所を選ぶ依頼。外から来た文字列（リンク、後に依頼の
 * ファイル）がこの型になる唯一の入口で、ここを通った値だけが application へ渡る（ARC-008）。
 * できるのは「開く」だけ。書く・作る・消す動作はこの型に無い。 */
#ifndef NENEFOLIO_OPEN_REQUEST_H
#define NENEFOLIO_OPEN_REQUEST_H
#include "open_request_lines.h"
#include "open_request_outcome.h"
#include <stddef.h>
struct category_name;
struct note_name;
struct json_writer;
struct open_request;
/* リンク全体の上限（UTF-8 のバイト数）。コマンドラインと Shell の上限の内側に置く。 */
constexpr size_t open_request_byte_limit = 2048;
/* 探す文の上限（% を戻した後の UTF-8 のバイト数）。 */
constexpr size_t open_request_text_limit = 1024;
/* 行の番号の上限。 */
constexpr size_t open_request_line_limit = 9999999;
/* `nenefolio://open?category=…&note=…[&lines=N|N-M][&text=…]` を読む。
 * スキームと `open` は ASCII の大小を問わない。`//` と `open` の後の `/` は省ける。
 * 値は % で符号化した UTF-8。`+` は空白にしない。値に制御文字（C0・DEL・C1）と行の区切り
 * （U+2028 / U+2029）は置けない。キーは小文字で、大小を区別する。
 * category と note は必須で、既存の名前の規則（category_name / note_name）を通す。
 * 知らないキーは値を読まずに読み飛ばす（重複していてもよい）。知っているキーの重複、`#`、空の区切りは
 * 不正。空の text は無いのと同じ。
 * 失敗では out を変えない。 */
[[nodiscard]] enum open_request_outcome
open_request_create(const char *_Nonnull bytes, size_t length,
                    struct open_request *_Nullable *_Nonnull out);
/* 依頼のファイル（ADR0119 の決定 6）の上限（バイト数）。これより大きいものは読まない。 */
constexpr size_t open_request_file_limit = 64 * 1024;
/* 依頼のファイルの中身を読む。JSON のオブジェクト 1 つで、
 * `{"version":1,"action":"open","category":"…","note":"…","lines":"N|N-M","text":"…"}`。
 * version（1）・action（"open"）・category・note は必須、lines と text は任意。値の規則はリンクと
 * 同じ（名前の規則、制御文字と行の区切りは置けない、行の範囲、探す文の上限）で、同じ受け取り手を
 * 通る。値は JSON の文字列そのままで、% の符号化はしない。知らないキーは値ごと読み飛ばす。
 * 知っているキーの重複、文字列でない値、別の version や action は不正。失敗では out を変えない。 */
[[nodiscard]] enum open_request_outcome
open_request_create_json(const char *_Nonnull bytes, size_t length,
                         struct open_request *_Nullable *_Nonnull out);
[[nodiscard]] const struct category_name *_Nonnull open_request_category(
    const struct open_request *_Nonnull request);
[[nodiscard]] const struct note_name *_Nonnull open_request_note(
    const struct open_request *_Nonnull request);
/* lines があれば true で out へ入れる。無ければ false で out は変えない。 */
[[nodiscard]] bool open_request_lines(const struct open_request *_Nonnull request,
                                      struct open_request_lines *_Nonnull out);
/* 探す文（終端付きの UTF-8）。無ければ空文字列で、長さは 0。request が生きている間だけ有効。 */
[[nodiscard]] const char *_Nonnull open_request_text(const struct open_request *_Nonnull request);
[[nodiscard]] size_t open_request_text_length(const struct open_request *_Nonnull request);
/* #1442 / ADR0133: 依頼のファイルと同じ形で、「このノートを開く」を書く（箇所は無い）。
 * `{"version":1,"action":"open","category":"…","note":"…"}`。名前は確かめない: 読む側
 * （open_request_create_json）が確かめる。 */
void open_request_write_json(const char *_Nonnull category, const char *_Nonnull note,
                             struct json_writer *_Nonnull writer);
void open_request_destroy(struct open_request *_Nullable request);
#endif
