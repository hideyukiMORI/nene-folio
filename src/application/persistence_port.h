/* 永続化ポート（ARC-003 / ARC-007）。data/ の走査と台帳の読み書きを、型のある関数ポインタの束として
 * 中核へ渡す。実装は adapters/win32 の persistence_adapter だけで、application はその型を不完全型
 * としてしか知らない（void * を使わないため・C-006）。
 * 台帳は最初の境界（アダプタ）で core の codec により検証済みの型へ変換される（ARC-008 /
 * ARC-009）。 */
#ifndef NENEFOLIO_PERSISTENCE_PORT_H
#define NENEFOLIO_PERSISTENCE_PORT_H

struct note_file_times;

#include "category_remove_outcome.h"
#include "history_version.h"
#include "note_store_outcome.h"
#include "persistence_outcome.h"
#include "rename_attempt.h"
#include "rename_outcome.h"
#include "request_outcome.h"
#include "reveal_outcome.h"
#include "trash_outcome.h"

struct category_ledger;
struct bookmark_list;
struct folio_settings;
struct name_list;
struct note_ledger;
struct rename_plan;
struct note_text;
struct persistence_adapter;
struct note_store_request;

struct persistence_port
{
    struct persistence_adapter *_Nonnull adapter;
    /* data/ 直下のディレクトリ名。data/ が無ければ ABSENT。 */
    enum persistence_outcome (*_Nonnull scan_categories)(
        struct persistence_adapter *_Nonnull adapter, struct name_list *_Nullable *_Nonnull out);
    /* data/<category>/ にある拡張子 .md のファイル名（拡張子なし）。 */
    enum persistence_outcome (*_Nonnull scan_notes)(struct persistence_adapter *_Nonnull adapter,
                                                    const char *_Nonnull category,
                                                    struct name_list *_Nullable *_Nonnull out);
    /* data/categories.json。無ければ ABSENT。 */
    enum persistence_outcome (*_Nonnull read_category_ledger)(
        struct persistence_adapter *_Nonnull adapter,
        struct category_ledger *_Nullable *_Nonnull out);
    /* data/categories.json を置き換える。途中で落ちても壊れた台帳を残さない。 */
    enum persistence_outcome (*_Nonnull write_category_ledger)(
        struct persistence_adapter *_Nonnull adapter,
        const struct category_ledger *_Nonnull ledger);
    /* data/<category>/<note>.md の本文。無ければ ABSENT、UTF-8 でなければ MALFORMED。 */
    enum persistence_outcome (*_Nonnull read_note)(struct persistence_adapter *_Nonnull adapter,
                                                   const char *_Nonnull category,
                                                   const char *_Nonnull note,
                                                   struct note_text *_Nullable *_Nonnull out);
    /* File attributes only. No body read or write; unavailable attributes do not fail a save. */
    enum persistence_outcome (*_Nonnull read_note_times)(
        struct persistence_adapter *_Nonnull adapter, const char *_Nonnull category,
        const char *_Nonnull note, struct note_file_times *_Nullable *_Nonnull out);
    /* One existing-note save: expected-body check (every save of the application passes one;
     * `recreate` lets the ordinary save write a removed file again), raw history, atomic
     * publication. The final comparison is not a filesystem CAS (ADR0093). History may rotate on
     * write failure. Expected-source refusals and UNCHANGED do not rotate history or publish a
     * body. */
    enum note_store_outcome (*_Nonnull store_note)(
        struct persistence_adapter *_Nonnull adapter,
        const struct note_store_request *_Nonnull request);
    /* data/.history/<category>/<note>/<version>.md の本文（ADR 0038 の決定 2）。which->version は
     * 1（最新）〜note_history_depth で、範囲の外は MALFORMED。無ければ ABSENT、UTF-8 でなければ
     * MALFORMED、読めなければ UNREADABLE（read_note と同じ意味論）。書く側と同じパス組みで読む。 */
    enum persistence_outcome (*_Nonnull read_history)(struct persistence_adapter *_Nonnull adapter,
                                                      const struct history_version *_Nonnull which,
                                                      struct note_text *_Nullable *_Nonnull out);
    /* 履歴の 1 版のファイルの時刻（#1419 / ADR 0130）。本文は読まない。updated は、その版が次の
     * 保存で置き換えられた時刻（履歴へ書かれた時刻）。無ければ ABSENT、読めなければ UNREADABLE。
     * 時刻が取れなくても、一覧は時刻なしで出せる。 */
    enum persistence_outcome (*_Nonnull read_history_times)(
        struct persistence_adapter *_Nonnull adapter, const struct history_version *_Nonnull which,
        struct note_file_times *_Nullable *_Nonnull out);
    /* 新規mdを完書き後に公開。同名はNAME_TAKEN、上書きしない（ADR0020）。 */
    enum persistence_outcome (*_Nonnull create_note)(struct persistence_adapter *_Nonnull adapter,
                                                     const char *_Nonnull category,
                                                     const char *_Nonnull note,
                                                     const struct note_text *_Nonnull body);
    /* data/<category>/ を新しく作る（ADR 0039 の決定 10）。data/ が無ければ先に作り、錠を
     * 持っていなければ取り、取った直後に未完了の改名の記録が無いことを確かめる（ADR 0022 の
     * 決定 3 の予告）。作れたら STORED、その名前が既に在れば NAME_TAKEN、それ以外は UNWRITABLE
     * （カテゴリは作っていない）。名前は呼ぶ側が検証済み。index.json は作らない。 */
    enum persistence_outcome (*_Nonnull create_category)(
        struct persistence_adapter *_Nonnull adapter, const char *_Nonnull category);
    /* 錠と記録不在、index.json だけ又は空を確認。孤立履歴を専用 API で送り、
     * 保持した index/category handle に削除を求める。部分成功は FAILED（ADR 0039 補正 5）。 */
    enum category_remove_outcome (*_Nonnull remove_category)(
        struct persistence_adapter *_Nonnull adapter, const char *_Nonnull category);
    /* 錠と記録不在を確認し、md の事前確認 → 履歴 → md の順で OS のごみ箱へ送る。
     * md が不在でも履歴を送って ABSENT。完全削除への代替は無い（ADR 0040）。 */
    enum trash_outcome (*_Nonnull trash_note)(struct persistence_adapter *_Nonnull adapter,
                                              const char *_Nonnull category,
                                              const char *_Nonnull note);
    /* data/<from_category>/<note>.md を data/<to_category>/ へ移す（ADR 0008 の決定 4）。
     * 移動先に同じ名前の md があれば置き換えずに UNWRITABLE。
     * 名前の文字列は呼び出しの間だけ有効で、実装は複製せずに使い切る（他の関数と同じ約束）。 */
    enum persistence_outcome (*_Nonnull move_note)(struct persistence_adapter *_Nonnull adapter,
                                                   const char *_Nonnull from_category,
                                                   const char *_Nonnull note,
                                                   const char *_Nonnull to_category);
    /* 種別付きの版2記録を data/.rename.json に公開し、履歴 → 本体 → 完成台帳を確定する。
     * NOTE は md/index.json、CATEGORY はディレクトリ/categories.json（ADR0041）。
     * 記録を消して完了とする。同じ意図をもう一度渡すと、記録と
     * 実体から段階を確定して続きだけを行う。記録の公開前に断った理由と、公開した後の
     * PENDING / HALTED を値で区別する。plan は呼び出しの間だけ借りる。
     * attempt が RESUME のとき記録が無ければ、同一性を確かめられないので新規開始へは落とさない。 */
    enum rename_outcome (*_Nonnull apply_rename)(struct persistence_adapter *_Nonnull adapter,
                                                 const struct rename_plan *_Nonnull plan,
                                                 enum rename_attempt attempt);
    /* 起動時に data/.rename.json を読み、あれば同じ処理で終わらせる（ADR 0022 の決定 6）。
     * 記録が無ければ NONE。記録が読めない・形が違う・実体と合わないなら消さずに理由を返す。 */
    /* #1551: finished が受け取るのは、この呼び出しで記録から終わらせた改名の意図（COMPLETED のとき
     * だけ。呼び出し側が rename_plan_destroy する）。それ以外では触らない。 */
    enum rename_outcome (*_Nonnull recover_rename)(
        struct persistence_adapter *_Nonnull adapter,
        struct rename_plan *_Nullable *_Nonnull finished);
    /* data/<category>/index.json。無ければ ABSENT。 */
    enum persistence_outcome (*_Nonnull read_note_ledger)(
        struct persistence_adapter *_Nonnull adapter, const char *_Nonnull category,
        struct note_ledger *_Nullable *_Nonnull out);
    /* data/<category>/index.json を置き換える。途中で落ちても壊れた台帳を残さない（FR-008）。 */
    enum persistence_outcome (*_Nonnull write_note_ledger)(
        struct persistence_adapter *_Nonnull adapter, const char *_Nonnull category,
        const struct note_ledger *_Nonnull ledger);
    /* ADR0119 の決定 6: data/.requests/ の「開く」依頼のファイルを、古い順に 1 つ取り出して消す。
     * 中身（capacity バイトまで）を buffer へ写して TAKEN。大きすぎる・古すぎるものは読まずに
     * 消して、渡さない。中身は解釈しない（検証は core の open_request）。 */
    /* #1381 / ADR0125: note が在れば data/<category>/<note>.md を選んだ状態でその場所を、無ければ
     * data/<category>/ をエクスプローラーで開く。ファイル・フォルダーが無ければ
     * ABSENT。何も書かない。 */
    enum reveal_outcome (*_Nonnull reveal)(struct persistence_adapter *_Nonnull adapter,
                                           const char *_Nonnull category,
                                           const char *_Nullable note);
    enum request_outcome (*_Nonnull take_open_request)(struct persistence_adapter *_Nonnull adapter,
                                                       char *_Nonnull buffer, size_t capacity,
                                                       size_t *_Nonnull length);
    /* data/settings.json。無ければ ABSENT で、そのときだけ既定値で始める（ADR 0025 の決定 4）。 */
    enum persistence_outcome (*_Nonnull read_settings)(
        struct persistence_adapter *_Nonnull adapter,
        struct folio_settings *_Nullable *_Nonnull out);
    /* data/settings.json を台帳と同じ原子的な置き換えで書く。最初の変更で初めて作られる。 */
    enum persistence_outcome (*_Nonnull write_settings)(
        struct persistence_adapter *_Nonnull adapter,
        const struct folio_settings *_Nonnull settings);
    /* data/bookmarks.json（ADR 0132）。無ければ ABSENT で、空の一覧で始める。形が違えば MALFORMED。
     */
    enum persistence_outcome (*_Nonnull read_bookmarks)(
        struct persistence_adapter *_Nonnull adapter,
        struct bookmark_list *_Nullable *_Nonnull out);
    /* data/bookmarks.json を台帳と同じ原子的な置き換えで書く。最初の変更で初めて作られる。 */
    enum persistence_outcome (*_Nonnull write_bookmarks)(
        struct persistence_adapter *_Nonnull adapter,
        const struct bookmark_list *_Nonnull bookmarks);
};

#endif
