/* folio_state の生成と派生値の結果（C-005）。合成ルートはこれを起動できなかった理由 1 行に写す。 */
#ifndef NENEFOLIO_FOLIO_STATE_OUTCOME_H
#define NENEFOLIO_FOLIO_STATE_OUTCOME_H

enum folio_state_outcome : unsigned char
{
    FOLIO_STATE_READY,
    FOLIO_STATE_EXPORT_TOO_LARGE,
    FOLIO_STATE_EXPORT_EXISTS,
    FOLIO_STATE_EXPORT_FAILED,
    FOLIO_STATE_EXPORT_EXTERNAL_IMAGES,
    FOLIO_STATE_EXPORT_IMAGE_UNREADABLE,
    FOLIO_STATE_TRANSFER_UNAVAILABLE,

    FOLIO_STATE_WEB_LINK_REJECTED,
    FOLIO_STATE_WEB_LINK_UNAVAILABLE,
    /* #1381 / ADR0125: エクスプローラーへ渡せなかった。何も変えていない。 */
    FOLIO_STATE_REVEAL_UNAVAILABLE,
    /* #1381: 見せるファイル・フォルダーが外で消されていた。何も変えていない。 */
    FOLIO_STATE_REVEAL_ABSENT,
    /* 現在の閲覧表示に無いコードブロックへのコピー。クリップボードには触れていない（ADR0098） */
    FOLIO_STATE_CODE_COPY_REJECTED,
    /* #1012 / ADR0116: the reading view and its source map disagree, or the place has no source
     * line (or the note cannot be edited). Nothing was changed or copied. */
    FOLIO_STATE_SOURCE_UNMAPPED,
    /* #1069 / ADR0117: the list was read again before a ledger write and the note or category
     * this operation is about is no longer there. The list is the fresh one; nothing was
     * written. */
    FOLIO_STATE_LEDGER_CHANGED_OUTSIDE,
    /* Not a failure: the list was read again, differed, and the operation went through on the
     * fresh one. Only ever a notice (folio_state_ledger_outcome), never an intent's result. */
    FOLIO_STATE_LEDGER_REFRESHED,
    FOLIO_STATE_CLIPBOARD_BUSY,        /* ほかのプログラムがクリップボードを開いている */
    FOLIO_STATE_CLIPBOARD_UNAVAILABLE, /* クリップボードへ書けなかった。本文も選択も変えていない */
    FOLIO_STATE_DATA_UNREADABLE,       /* data/ の走査や台帳の読み込みが失敗した */
    FOLIO_STATE_LEDGER_MALFORMED,      /* 台帳が版 1 の形ではない。既定値へは落とさない（FR-015） */
    FOLIO_STATE_STORE_FAILED,          /* 台帳を書き戻せなかった。表示上の状態は変えていない */
    FOLIO_STATE_NO_SUCH_CATEGORY,      /* 索引に無いカテゴリへの意図 */
    FOLIO_STATE_NO_SUCH_NOTE,          /* 索引に無いノートへの意図 */
    FOLIO_STATE_NOTE_UNREADABLE,  /* ノートが無い・読めない・UTF-8 ではない。表示は変えていない */
    FOLIO_STATE_NOTHING_SELECTED, /* ノートを選ばずに編集へ入ろうとした */
    FOLIO_STATE_NOT_EDITING,      /* 閲覧中に保存の意図が来た */
    FOLIO_STATE_NOTE_MALFORMED,   /* 編集本文が不正UnicodeまたはNULを含む。保存していない */
    FOLIO_STATE_NOTE_TOO_LARGE,   /* 正規化後本文が共通上限を超える。今回の本文は保存していない */
    /* 本文に編集で保てない文字がある。閲覧のまま・保存していない（Issue #242） */
    FOLIO_STATE_NOTE_UNEDITABLE,
    FOLIO_STATE_NOTE_STORE_FAILED, /* md を書き戻せなかった。モードも読んだ本文も変えていない */
    FOLIO_STATE_HISTORY_FAILED,    /* 履歴を書けなかったので md も書いていない（ADR 0012） */
    FOLIO_STATE_UNSAVED_CHANGES,   /* :q は未保存の変更を破棄せず、終了を拒否した（ADR 0016） */
    FOLIO_STATE_NAME_TAKEN,     /* 移動先に同じ名前のノートがある。ファイルも索引も変えていない */
    FOLIO_STATE_NAME_UNCHANGED, /* 完全同名の改名。先行同期以外の保存・改名は行っていない */
    /* 今回 md を移した・公開したが index.json を書けなかった。次回の起動で揃う */
    FOLIO_STATE_LEDGER_STALE,
    /* 前回書けなかった index.json の修復を先に試みたが失敗した。
     * 今回の意図は何も実行しておらず、ファイルも索引も表示も変えていない。 */
    FOLIO_STATE_LEDGER_UNSYNCED,
    /* 改名の記録は公開したが、本体・履歴・台帳のどこかで止まっている（ADR0041）。
     * 先行同期の未完了では今回の要求は未実行。保持中の同じ改名を再試行する。 */
    FOLIO_STATE_RENAME_PENDING,
    /* data/ に書けないので改名できない。記録は公開しておらず、意図も残っていない（決定 3 の補正）
     */
    FOLIO_STATE_RENAME_UNLOCKED,
    /* ローカル NTFS でない・照会できない・シンボリックリンク／junction。
     * 何も動かしていない（決定 4 と 2026-09-17 の補正） */
    FOLIO_STATE_RENAME_UNSUPPORTED,
    /* 元の本体や履歴の識別子を取れないので、再開できる記録を作れない（決定 4） */
    FOLIO_STATE_RENAME_IDENTITY_FAILED,
    /* 改名の記録を公開できなかった。data/ には何も残っていない（決定 5） */
    FOLIO_STATE_RENAME_JOURNAL_FAILED,
    /* 改名の記録の版や形を読めない。既定値へは落とさず、記録も消さない（ADR0041） */
    FOLIO_STATE_RENAME_JOURNAL_BROKEN,
    /* 改名の記録と data/ の実体が合わない。意図は保持したまま、手当てするまで進めない（決定 5） */
    FOLIO_STATE_RENAME_HALTED,
    /* 検索の語が壊れている。語も絞り込みも前のまま（ADR 0023 の決定 3・ADR 0024 の決定 2） */
    FOLIO_STATE_SEARCH_MALFORMED,
    FOLIO_STATE_DISCOVERY_QUERY_LIMIT,
    FOLIO_STATE_DISCOVERY_QUERY_INVALID,
    /* 絞り込み中に断る操作（並び替え・開閉など）が来た。台帳もファイルも表示も変えていない
     * （ADR 0024 の決定 4・ADR 0039 の決定 6） */
    FOLIO_STATE_FILTERED,
    FOLIO_STATE_MOVE_ROLLBACK_PENDING, /* md移動失敗。移動先の先行台帳の戻しも未完了 */
    /* 設定が版 1 の形ではない・読めない。既定値で起動し、このセッションは設定を変えず、
     * 人が直すか消すまで上書きもしない（ADR 0025 の決定 6） */
    FOLIO_STATE_SETTINGS_UNREADABLE,
    /* 設定を書けなかった。値は変えていない（決定 5）。台帳の STORE_FAILED とは場所が違う */
    FOLIO_STATE_SETTINGS_STORE_FAILED,
    /* OS外観を取得できない。最後の有効配色を保ち、初回は通常LIGHTへ退避（ADR0057）。 */
    FOLIO_STATE_APPEARANCE_UNAVAILABLE,
    /* 右ペインが表示している平文を取り出せない。探していないし、表示も選択も変えていない */
    FOLIO_STATE_PANE_UNAVAILABLE,
    /* RichEditへの投入が未完了。不完全本文は保存/検索/置換へ渡さない（ADR0054） */
    FOLIO_STATE_PANE_LOAD_FAILED,
    /* 再着色できなかった。投入済み本文のreadiness・未保存本文は保つ（ADR0057）。 */
    FOLIO_STATE_PANE_RECOLOR_FAILED,
    /* 置換のパターンが空。下見も本文も変えていない（ADR 0028 の決定 6） */
    FOLIO_STATE_REPLACE_NO_PATTERN,
    /* パターンが正規表現の文法に合わない。位置は folio_state_replace_error_offset が持つ */
    FOLIO_STATE_REPLACE_BAD_PATTERN,
    /* 置換文字列が文法に合わない（未知の `\x`・末尾の単独の `\`・決定 5） */
    FOLIO_STATE_REPLACE_BAD_TEMPLATE,
    /* 1 回の一致操作が上限の steps を超えた。時計は誰も読んでいない（決定 4(a)） */
    FOLIO_STATE_REPLACE_TIMED_OUT,
    /* 後戻りが深すぎてパターンを当てられなかった（決定 4(a)） */
    FOLIO_STATE_REPLACE_TOO_COMPLEX,
    /* 一致が多すぎる。走査を打ち切ったので下見も作っていない（決定 4(b)） */
    FOLIO_STATE_REPLACE_TOO_MANY,
    /* 置き換えた本文が上限を超える。確保の前に断ったので何も変えていない（決定 4(c)） */
    FOLIO_STATE_REPLACE_TOO_LARGE,
    /* 下見が無い、または下見を取ったときと本文か宛先が違う。何も変えていない（決定 6） */
    FOLIO_STATE_REPLACE_STALE,
    /* 置換の anchor の start が end より後ろ。公開契約の違反なので黙って直さず拒む */
    FOLIO_STATE_REPLACE_BAD_SPAN,
    FOLIO_STATE_TAG_INVALID,
    FOLIO_STATE_TAG_LIMIT,
    FOLIO_STATE_TAGS_UNAVAILABLE,
    FOLIO_STATE_TAGS_STALE,
    FOLIO_STATE_NOTE_SOURCE_CHANGED,
    FOLIO_STATE_OUT_OF_MEMORY,
    FOLIO_STATE_NAME_REQUIRED,
    FOLIO_STATE_INVALID_NAME,
    FOLIO_STATE_ALREADY_NAMED,
    FOLIO_STATE_CANCELLED,
    /* 同梱の書体を読めなかった。OS の書体で起動は続ける。状態は変えていない（ADR 0036 の決定 5） */
    FOLIO_STATE_FONT_BUNDLE_UNAVAILABLE,
    /* 現在のノートの履歴が 1 版も無い。一覧は持っていない（ADR 0038 の決定 7） */
    FOLIO_STATE_HISTORY_EMPTY,
    /* 選んだ版は読めない（無い・UTF-8 でない・読めない）。何も変えていない（決定 9） */
    FOLIO_STATE_HISTORY_UNREADABLE,
    /* data/bookmarks.json が読めない形。上書きしないよう、ブックマークは変えない（ADR 0132） */
    FOLIO_STATE_BOOKMARKS_UNREADABLE,
    /* ブックマークが上限の件数ある。何も変えていない（ADR 0132 の決定 3） */
    FOLIO_STATE_BOOKMARKS_FULL,
    /* カテゴリ名が空か、カテゴリ名の規則に合わない。何も変えていない（ADR 0039 の補正 1） */
    FOLIO_STATE_CATEGORY_NAME_INVALID,
    /* 同じ名前のカテゴリがある（大小文字だけ違う名前を含む）。何も変えていない（補正 1） */
    FOLIO_STATE_CATEGORY_NAME_TAKEN,
    /* カテゴリのフォルダを作れなかった。台帳も索引も変えていない（補正 1） */
    FOLIO_STATE_CATEGORY_NOT_CREATED,
    /* カテゴリの操作はフォルダに反映したが categories.json を書けなかった。次に書くときに揃う */
    FOLIO_STATE_CATEGORY_LEDGER_STALE,
    FOLIO_STATE_TRASH_UNAVAILABLE, /* この場所ではごみ箱を使えない。ノートは移していない */
    FOLIO_STATE_TRASH_BUSY,        /* ほかのプログラムが使用中。ノートは移していない */
    FOLIO_STATE_TRASH_FAILED,      /* 移動完了を確認できない。実体とごみ箱の確認が必要 */
    FOLIO_STATE_CATEGORY_NOT_EMPTY,
    FOLIO_STATE_CATEGORY_HAS_FILES,
    FOLIO_STATE_CATEGORY_HISTORY_NOT_RECYCLED,
    FOLIO_STATE_CATEGORY_REMOVE_FAILED,
    FOLIO_STATE_CATEGORY_NOT_SELECTED, /* カーソルも現在文書のカテゴリも無い（ADR 0039 補正 6） */
    /* #1517 / ADR0137: いまのノートはタスクの一覧ではない（印が無い・false）。何も変えていない */
    FOLIO_STATE_TASKS_OFF,
    /* 前書きの tasks が true でも false でもない。印も行も変えない（決定 1） */
    FOLIO_STATE_TASKS_UNREADABLE,
    /* 前書きが未対応・破損・上限で、印を書き換えられない（決定 1・ADR 0092 のまま） */
    FOLIO_STATE_TASKS_UNAVAILABLE,
    /* 指した行（キャレットの行・押した印の行）にタスクが無い。何も変えていない */
    FOLIO_STATE_TASK_NOT_FOUND,
    /* タスクの行が 1 ノートの上限（task_lines_max_count）を超える。何も変えていない */
    FOLIO_STATE_TASK_LIMIT,
    /* #1543 / ADR0137 の決定 9: このノートのアーカイブ（同じカテゴリの、付ける語で終わる名前で、
     * archive: true のノート）は、分かっている中に無い。何も変えていない */
    FOLIO_STATE_NO_ARCHIVE,
    /* #1544 / ADR0137 の決定 6: 片付けられる完了のタスクが無い。何も変えていない */
    FOLIO_STATE_TIDY_NONE,
    /* 見せた後に、このノートかアーカイブが変わった。何も書いていない。準備からやり直すと新しい数に
     * なる */
    FOLIO_STATE_TIDY_CHANGED,
    /* 片付けると、残る行か移した行の読まれ方が変わる書き方。何も書いていない */
    FOLIO_STATE_TIDY_UNFIT,
    /* アーカイブには入れたが、このノートから消せず、戻すこともできなかった。行は両方にある */
    FOLIO_STATE_TIDY_LEFT_BOTH,
    /* 片付けた後にどちらかのノートが変わったので、元に戻さない。何も書いていない */
    FOLIO_STATE_TIDY_UNDO_CHANGED,
    /* アーカイブの名前のノートがあるが、archive: true の印が無い。何も書いていない */
    FOLIO_STATE_ARCHIVE_NAME_TAKEN,
    /* 元に戻せる片付けが無い（していない・もう戻せない）。何も変えていない */
    FOLIO_STATE_TIDY_NO_UNDO,
    /* #1551 / ADR0137 の決定 13: 名前の変更・移動に付いて行くアーカイブの、変えた後の名前（移動なら
     * 移動先の同じ名前）のノートが既にある。ノートもアーカイブも変えていない */
    FOLIO_STATE_ARCHIVE_PLACE_TAKEN,
    /* 付いて行くアーカイブの新しい名前（新しい名前＋空白＋付ける語）が、ノートの名前にできない
     * （長すぎる）。ノートもアーカイブも変えていない */
    FOLIO_STATE_ARCHIVE_NAME_INVALID,
    /* 別のカテゴリへ、アーカイブは移したがノートを移せず、アーカイブを戻すこともできなかった。
     * アーカイブは移動先にある。ノートをもう一度そこへ移すと揃う */
    FOLIO_STATE_ARCHIVE_PARTED,
    /* 付いて行くアーカイブかどうかを確かめるファイルが読めない。ノートもアーカイブも変えていない */
    FOLIO_STATE_ARCHIVE_UNREADABLE,
    /* 付いて行くアーカイブの新しい名前の md か履歴が、台帳に無いまま保存先に残っている。ノートも
     * アーカイブも変えていない */
    FOLIO_STATE_ARCHIVE_NAME_LEFT,
    /* #1575: ノートと一緒にごみ箱へ送るアーカイブは送れたが、ノートを送れなかった。ノートは一覧に
     * 残っている。もう一度送るか、ごみ箱からアーカイブを戻す */
    FOLIO_STATE_TRASH_ARCHIVE_ONLY,
    /* #1575: 左の欄に並ばないアーカイブだけが残っているカテゴリは削除しない。何も変えていない */
    FOLIO_STATE_CATEGORY_HOLDS_ARCHIVES
};

#endif
