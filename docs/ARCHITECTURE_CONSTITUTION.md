# アーキテクチャ憲章 — NeNe Folio

> Status: normative（規範）/ 2026-09-09 初版
> 判断の根拠は [ADR 0001](adr/0001-strictness-is-mechanically-enforced.md)。
> 本書が沈黙している領域は [CODING_RULES.md](CODING_RULES.md) と公式の C (C23, clang-cl) 標準に従う。

---

## 0. この文書の読み方

**すべての規則は「機械強制」の状態を持つ。**

| 表記 | 意味 |
| --- | --- |
| **active** | 違反すると `pwsh -NoProfile -File ./eng/check.ps1` が落ちる。人の記憶に依存しない |
| **planned** | 規範だが、まだ機械が見ていない。**この行に触れる変更は PR で明示的に自己レビューすること** |
| **不能** | 言語・道具の仕様上、機械では塞げない。塞げないことを明記して残す |
| **不採用** | 検討して採らなかった。理由を必ず併記する（再提案は同じ理由への反論から始める） |

🔴 **planned を active と書き換えないこと。** 未実装の強制を実装済みに見せるのは、
規約全体の信頼を壊す唯一の行為である。実装してから書き換える。
どの規則がいまどの状態かの正本は [QUALITY_GATES.md](QUALITY_GATES.md) の強制マトリクスであり、
文書整合検査が「本書に定義があるのにマトリクスに行が無い」状態を拒否する。

### 強制の実体は N 層ある

| 層 | 実体 | 守るもの |
| --- | --- | --- |
| コンパイラ | clang-cl（C23・`/WX`・`eng/targets.cmake` の警告集合）。不完全型による隠蔽・網羅性・`const` の剥がし・VLA | **不正な状態を「書けなく」する** |
| ビルドのモジュールグラフ | eng/architecture.json（`eng/targets.cmake` が宣言外の依存と OS ライブラリを拒否） | 層の依存方向 |
| API 単位の禁止 | `eng/symbols.py`（`llvm-nm` で中核の静的ライブラリの**未定義シンボル**を許可リストと照合）＋ `eng/conformance.py` の字句検査 | **シンボル単位**で「呼べなくする」。時刻・乱数・環境・OS の import |
| 静的解析 | clang-tidy（`.clang-tidy`。clang-analyzer の null 逆参照・複雑度・関数の大きさ） | 書けてしまうが書くべきでないこと |
| 規約検査 | `eng/conformance.py`（依存ゼロ） | **NeNe Folio として守るべきこと** |

道具が重なっても責務は重ねない。同じ規則を 2 か所で設定すると、片方を緩めても誰も気づかなくなる。

### C (C23, clang-cl) がどこまで届いたか

先行事例（NENE-PIXEL＝Kotlin / nene-recall＝Go / xi-tools＝Rust / NeNeCommander＝C# / NeNeClock＝Java）が
到達した点との比較。**本リポジトリの列は Phase 0 の実測で埋める。** 出典は
`_work/reports/ayane-strict-repo-policy/LINEAGE.md` 第 2 節。

| 規則 | Kotlin | Go | Rust | C# | Java | **C (C23, clang-cl)（本リポジトリの実測）** |
| --- | --- | --- | --- | --- | --- | --- |
| 不正状態を表現不能に・網羅性 | ある | 無い | ある | ある | ある | 不十分。`-Wswitch-enum` で分岐漏れ、`-Wcovered-switch-default` で網羅済みの `default` を拒否（K3）。範囲外の enum 値はキャストで作れる（K12） |
| 公開状態は不変 | ある | 無い | ある | ある | ほぼある | 不十分だが C++ より届く。不完全型（opaque）なら外からメンバーに触れない（M2-opaque）。`const` の剥がしは `-Wcast-qual` が拒否（K13）。`uintptr_t` 経由の洗浄は通る（M2-const-launder） |
| `null` の意味は一つ | 不十分 | 不十分 | ある | ある | 不十分 | 不十分。未初期化は拒否（K7）。`nullptr` の逆参照はコンパイルが通り（K5）、clang-analyzer が拒否する（T2）。`{0}` のゼロ値は通る（K15） |
| 非公開コンストラクタ＋唯一のファクトリ | ある | 不十分 | ある | ある | ある | ある（opaque に限る）。不完全型は直接構築もコピーもできない（M4-private / M4-copy）。`malloc`＋キャストによる偽造は通る（K14） |
| 決定性（時刻・乱数・環境を読ませない） | planned | planned | ある | ある | ある | 言語では無い（M5）。**リンカ段で補う**: `llvm-nm` の未定義シンボルに `_time64` / `__imp_GetTickCount` が現れる（L1 / L2）。`dumpbin` を `time` で grep しても見つからない（L1-dumpbin） |
| 依存方向は物理的 | ある | ある | ある | ある | ある | 言語では無い（M6）。CMake の宣言グラフ＋File API の実グラフ照合と、`llvm-nm` の `__imp_*` 検査で補う |
| 抑制は例外であって道具ではない | waiver 台帳 | 理由必須 | forbid 層 | 全面禁止 | waiver 台帳 | 無い。`#pragma clang diagnostic ignored` で `-Werror` を抑制できる（K4）。waiver 台帳＋CNF-003 で補う |

🔴 **穴が残ることを書かずに厳格さを主張しない。** 塞げなかったものはここと第 1 節に「不能」として残す。

---

## 1. 憲章規則

### ARC-001 — 一つの意味に一つの正典経路

一つの意味には、正典となる型・所有者・振る舞いの経路が **ちょうど 1 つ**存在する。
並行するサービス、同義の別モデル、アダプタ固有の業務ロジック、同じ概念の別名を作らない。
置き換えが必要なら、呼び出し側の移行と旧経路の削除を**同じ変更で**行う。段階移行が要るときは期限付きの waiver に書く。

- 機械強制: **planned**（レビュー事項。「意味が同じか」は機械が判定できない）
- 補助: CNF-001（総称名の禁止）が「役割の分からない第 2 経路」の温床を減らす

### ARC-002 — 依存方向は物理的である

依存は [PROJECT_LAYOUT.md](PROJECT_LAYOUT.md) のグラフに従う。禁じた依存は「レビューで気をつけること」ではなく
**import できないこと**でなければならない。循環は許さない。

- 機械強制: **active** → `eng/targets.cmake`（宣言外の `nenefolio_link` / `nenefolio_system_link` を configure で拒否。CMake の既定リンクライブラリは kernel32 だけに絞る）＋ `eng/conformance.py --build-dir`（CMake File API の実グラフと include の照合）。2026-09-09 の最初の縦切り（Issue #3 / ADR 0004）で実ターゲットが生まれた

### ARC-003 — 中核はプラットフォームから独立している

中核（domain / application）は 素の Win32・ファイル・ネットワーク・現在時刻・既定ロケール・既定タイムゾーンを知らない。
プラットフォームは**型のあるポート**から入る。

🔑 標準ライブラリに同梱される枠組み（Swing・`java.util.prefs` 等）は、依存を宣言しなくても import できてしまう。
その場合はビルドグラフでは塞げず、パッケージ単位の検査層が塞ぐ。

- 機械強制: **active** → `eng/symbols.py --require core application`（core / application の静的ライブラリが、アーカイブ内と宣言済み依存で解決した後も `__imp_*` や許可リスト外のシンボルを要求したら落とす）＋ `eng/conformance.py`（`windows.h` / `stdio.h` / `time.h` の include を字句で拒否）。2026-09-09 に結線（Issue #3 / ADR 0004）

### ARC-004 — 状態には唯一の所有者がいる

| 状態 | 意味 | 所有者 | 変更経路 |
| --- | --- | --- | --- |
| ノートを探すsession | 語、独立した星/tag条件、順位設定、結果/preview世代と選択 | application（`folio_state`） | 入口でcopyし一覧へ書き戻さない。既存matcher/corpusから派生し、確定だけを共通文書選択へ渡す（ADR0094） |
| 本文検索の確定要求 | 宛先identity、原文snapshot、一致位置の短命な不変値 | applicationが生成するcoreの`discovery_target` | 同じ完成集合/corpusからcopyし、保存prompt後の採用本文と一致する時だけ位置を適用する（ADR0095） |
| 保存promptを越えるノート宛先 | 検証済みカテゴリ名と台帳stemの所有copy | coreの不変`note_identity` | 拡張子を再解釈せず、applicationの同一resolveで現在台帳へ戻す。番号を保存prompt越しに再利用しない（ADR0094） |
| 検索の順位と原文preview | 台帳順一致からの順位projection、最初の本文一致、有限範囲の原文と行位置 | coreの完成`index_filter`と不変`note_excerpt`をapplicationが所有 | 同じbuildから上位200を完成公開。名前は先頭、本文は一致周辺の80行/16KiBを導き、保存対象にしない（ADR0094/0095） |
| 検索の装飾演出 | 開く/選択の有限frame、処理中の線、単一timerと再arm待ち | ui/win32（`folio_window`） | 時計・本文・検索状態を持ち直さず、同じ線の描画だけを変える。検索work中のtickはtimerを破棄し、既存idleの一単位後だけ再arm。抑止/失敗/終了で静止する（ADR0096） |
| 動作の保存選択と実効値 | 設定のmotion（版7から）とOS UNKNOWN/DISABLED/ALLOWED | coreの`folio_settings`と`appearance_snapshot`をapplicationが所有 | OS観測はappearance_adapterだけ。保存ON/外観READY/OS許可/標準コントラストの時だけ有効。OS失敗は保存値を変えない（ADR0096） |
| ノートのタグ | Markdown front matterの名前集合。解析状態と元のbyte位置を伴う | coreの不変`note_metadata`を`note_text`が所有 | 同じparser/byte patchからGUIの`replace_edit`と全体管理の完成本文を導き、共通保存へ渡す（ADR0092/0093） |
| タスクの一覧の印とタスクの状態 | front matter の `tasks: true` と、行の `[ ]`／`[-]`／`[x]`・`@done(…)`。ノートの原文の一部 | coreの不変`note_metadata`／`task_lines`（原文から読むだけ。`note_text`が所有） | 押す・キー・Exの意図からapplication（`folio_state_change_task`・`folio_state_toggle_task_list`）が1つの`replace_edit`を作り、タグと同じ道（閲覧は編集へ移って置き換え、共通保存）で入れる。閲覧の印の位置は描画が書く行番号（`task_mark_target`）だけ。今日の日付は`clock_port`から受け、時計は`clock_adapter`だけが読む（ADR0137） |
| 予定（集めたタスクの一覧） | タスクの一覧のノートの進行中・保留の行の群・日付・ノート・行・文の頭。ファイルに書かない派生物 | coreの不変`task_agenda`をapplication（`folio_state`）が所有 | 検索のcorpus（ADR0024）の本文から、面を求めた後の合間の読み（ADR0068）の終わりにだけ作り直す。corpusを読み直す契機（保存・外からの変更・印・名前の変更・移動・削除）で古いと印し、本文を2回読まない。UIは件数と行を読むだけ（ADR0137の決定7） |
| 左の欄のタスクの件数の控え | タスクの一覧のノートごとの進行中の件数（名前と数だけ）。PCごとの`nenefolio-task-counts.json`。消しても作り直せる表示の控えで、タスクの写しではない。どの保存先の控えか（絶対パス）を1つ持つ | coreの不変`task_counts`をapplication（`folio_state`）が所有。ファイルは`storage_adapter`だけが読み書きする | 起動時に1回読んで最初に集めるまで出す。集めて数が変わったときだけ置き換えて書く（閉じるときは書けていない変化だけ）。別の保存先の控えは無いのと同じ。予定の中身は必ず本文から集め、控えの名前が今の一覧に無ければ出さない（ADR0137の決定8） |
| アーカイブのノートの印 | front matterの`archive: true`。ノートの原文の一部 | coreの不変`note_metadata`（原文から読むだけ）。印の付いた名前の写し`archive_names`は`task_counts`が持ち、件数と同じ控えのファイルに入る | 本文を読んだとき（開く・保存/読み直し・取り込み・集め終わり・探す）はいつも印が写しに勝ち、Folioの中の名前の変更・移動・削除にはその場で付いていく。隠すのは`drawer_source_shown_note`の1か所（ADR0137の決定9） |
| タグ付与の編集中session | 宛先・元本文snapshot・staged集合 | application | 面の開始/トグル/取消/適用。同一性と現本文の照合後だけ編集を返す（ADR0092） |
| タグ全体管理 | 意図、準備済みの不変な一件変更、phase/位置/件別の適用結果 | application（`folio_state`） | 共通corpusの新しい読込から準備し、明示適用後に一件ずつ期待本文付きの共通保存へ渡す。公開済みと後処理失敗を分ける（ADR0093） |
| タグの絞り込み条件 | 所有した名前集合とALL/ANY。catalog寿命から独立 | application（`folio_state`） | 共通queryと既存`index_filter_build`へ渡し、保存済みcorpusから完成集合を生成する（ADR0092） |
| 文書の一覧（索引） | `data/<カテゴリ>/*.md` の存在と順序 | application（`folio_state`） | 起動時の走査と保存後の再読込だけ |
| カテゴリの色・順序・展開状態 | `data/categories.json` | application | 右クリック・ドラッグ・トグルの意図を受けた reducer |
| 文書の手動順と星 | `data/<カテゴリ>/index.json`版2 | core（`note_ledger`）をapplicationが所有 | ドラッグ・星の意図から新台帳を作り、保存成功後に採用する。派生する優先順は同じ台帳から作る（ADR0090） |
| 文書の表示順設定 | MANUAL / FAVORITES_FIRST。設定版6からのnote_order | core（`folio_settings`）をapplicationが所有 | 共通設定保存の成功後に採用し、手動順は保持する（ADR0090） |
| 星だけの絞り込み | ALL / FAVORITES。起動時ALLの実行中状態 | application（`folio_state`） | 同じdrawer_sourceで検索語とのAND・展開・可視行を判定する。本文は再投入しない（ADR0090） |
| 検索の範囲 | ALL / FILTERED（`search_scope`）。起動時ALLの実行中状態で、設定へ保存しない | application（`folio_state`） | 検索語があるあいだ星とタグの条件を掛けるかを`search_widened`の1か所で決め、共通queryと同じdrawer_sourceへ渡す。切り替えは左の欄の2択から`folio_state_set_search_scope`へ渡し、語とタグの両方があるときだけ集合を取り直す（ADR0122） |
| ノートの保存先 | 現在root・次回設定・初回/復旧/稼働phase | application（`storage_state`） | `storage_port`の検証/保存成功後に採用する。稼働中は次回設定だけ更新し、現在のpersistenceと本文を変えない（ADR0077） |
| 配布形式と保存先のOS配置 | package identity・Known Folder・起動設定のnative path | adapters/win32（`storage_adapter`） | 起動時に一度解決し、純粋な`storage_path`をapplicationへ渡す（ADR0077） |
| GDI+の描画寿命 | 窓が所有する起動token | ui/win32（`folio_window` / `storage_prompt`） | `icon_paint_start/stop`の同じ経路で取得/解放し、初回確認も主窓の存在へ依存しない（ADR0077） |
| 選択中の文書と本文モード（閲覧／編集） | 閉じた enum | application | クリックと編集切替の意図 |
| 索引cursorと行識別の改訂 | 文書選択から独立した単一の行参照、layout/行識別の改訂番号 | application（`folio_state`） | focus意図はcursorだけを変更する。選択・移動・改名・削除・絞込で整合させ、公開行の同一性変更で行識別を更新する。展開変更はlayoutだけを更新する（ADR0056） |
| 自前操作のfocus位置 | 実Win32 focusが主窓にある間の操作種類 | ui/win32（`folio_window`） | F6/Tab/クリック/UIAの共通focus経路。行cursorはapplication、native入力focusはHWNDから導く（ADR0056） |
| UIA公開先と参照寿命 | COM参照計数、失効状態、イベント用の直前snapshot | ui/win32（`accessibility_host` / `accessibility_node`） | UIスレッド上で公開・通知・切断する。製品状態を複製せず、破棄前に公開先を切り離す（ADR0056） |
| 補助面のUIA識別 | 現在の面・候補集合に対応する単調な世代番号 | ui/win32（`folio_window`） | 面の開閉/差替え・クエリ・ヘルプ表示の変更で更新し、過去の子参照を再利用しない。選択・設定値は既存状態から読む（ADR0058） |
| 固定UIの派生計測 | 固定操作ラベル幅と名前入力の全理由最大高 | ui/win32（`folio_window` / `name_prompt_metrics`） | 同じGDI計測を描画・hit・UIAで共有する。幅・言語・DPI・字体等の入力変化と資源失敗で失効する。名前入力のHWND・入力値・結果は保持しない（ADR0063） |
| native面の所有境界 | 主窓が所有する非表示のmodal ownerと同期呼出しの深さ | ui/win32（`modal_owner` / `folio_window`） | 最下層はproxy、入れ子は現在のnative面をownerにする。内容操作だけを止め、主窓の移動・終了要求を通す。現在面は実owner chainから導く（ADR0064） |
| 通常終了の要求 | 待機・要求済み・終了処理中の閉じたphase | ui/win32（`folio_window`） | nativeと最外業務dispatchが戻ってから通常終了へ一度だけ渡す。取消/失敗で待機へ戻し、OS session終了のphaseと混同しない（ADR0064） |
| UIAの行layout cache | 既存描画layoutから導く可視行と矩形 | ui/win32（`drawer_window`） | applicationのlayout改訂・DPI・寸法で無効化する。選択・focus・スクロールは現在値を参照する（ADR0056） |
| 表示モード（一覧／両方／ノート） | `folio_layout_mode`の閉じたenum。実行中だけの可視領域 | application（`folio_state`） | 共通コマンドの表示切替の意図。保存や本文再投入を伴わない（ADR0047） |
| 一覧窓からの復元寸法 | 直前の広い通常幅・最大化と通常位置 | ui/win32（`folio_window`） | 一覧へ入るときだけ退避し、両方／ノートへ戻すときに適用するUI一時状態（ADR0047） |
| 全画面 | 全画面か・帯を出しているか・入る前の配置（`WINDOWPLACEMENT`・通常の矩形・DPI・表示モード）・上端を見る timer | ui/win32（`folio_window`） | `FOLIO_COMMAND_TOGGLE_FULLSCREEN` の 1 つの実行で入る/出る。実行中だけの状態で、設定・窓の記録へ保存しない。閉じるときは入る前の配置を記録する。上端の判定は core の `fullscreen_header_pointer`（ADR 0136） |
| 両表示の一覧幅 | 実行中に選んだlogical幅と、capture中だけの取消先/offset | ui/win32（`folio_window`） | pointer・鍵・UIAの幅適用から同じregions/arrangeへ渡す。窓縮小では実幅だけを制限し、選択幅を保持する（ADR0076） |
| 上部の操作説明 | 標準tooltipのHWND・矩形登録・固定UTF-16表示buffer | ui/win32（`folio_window`） | 同じボタン矩形とui_textを参照し、resize/DPI/言語/テーマ・modal境界に追従する。表示状態や文書の別所有者にはしない（ADR0048） |
| 表示キーのIME抑止 | 主窓・入力欄・本文の変換中状態 | ui/win32（各入力窓の所有者） | WM_IME_STARTCOMPOSITION/ENDCOMPOSITIONから追跡し、表示キーの実行前に確認する。通常のIME処理は維持する（ADR0048） |
| 閲覧リンクの位置対応 | native書式から導くhidden区間と押下/解放の状態 | ui/win32（`note_pane_links`） | 同じpaneのRTF投入後に生成、差替えで破棄、READY閲覧だけ操作可。検索/選択を表示位置へ対応する（ADR0079）。コードブロックの「コピー」の見える区間も同じ索引へ入れて検索から除く（ADR0098） |
| コードブロックのコピー用原文 | 現在の閲覧描画に属するブロックごとのコード文字列（最大256個・1個256KiB・Mermaid原文と合計4MiB） | core（`markdown_media`。寿命はapplicationの`folio_state`が持つ閲覧`markdown_rtf`） | 描画と同じ走査で生成し、閲覧RTFの差替えで破棄する。UIはリンク宛先のslot番号だけを受け、文字列を複製しない。`folio_state_copy_code`が現在の描画のslotだけを`clipboard_port`へ渡し、OSのクリップボードは`clipboard_adapter`だけが書く（ADR0098） |
| コピー操作のボタンの見た目 | ポインタの乗っている札・押している札・済みを示している札の番号と、その戻しのタイマー、字のfont | ui/win32（`note_pane_code_button`。`note_pane`が所有） | 位置は持たず、描くたびに`note_pane_links`の文字位置からRichEditへ矩形を尋ねる。文書の投入で破棄し、編集・高コントラストでは働かない。子窓は作らない。下の札が鍵・読み上げ・検索・クリックを担う（ADR0098 第3版） |
| 下線を見せない押せる部分の装飾 | 最後に計った書体（faceと高さ）とその下線の計量、本文の地の色、配色が高コントラストか | ui/win32（`note_pane_quiet_link`。`note_pane`が所有） | 位置は持たず、描くたびに`note_pane_links`の区間からRichEditへ基線と書体を尋ね、書体の下線の計量で帯を地の色へ戻す。どの宛先が当たるかは`note_pane_links.c`の1か所（いまはタスクの印）。選択の中と高コントラストでは働かない。下のリンクが鍵・読み上げ・クリックを担う（ADR0137 #1539） |
| 簡易ミニマップ | 最大256の文字sample・最大256の画像矩形・構築cursor、主窓timerとdrag offset、配置済み左余白 | ui/win32（`note_minimap`・`folio_window`） | RichEditの実矩形から入力待機時16件ずつ派生させ、本文投入/非表示で破棄する。本文・scroll位置は複製せず同じnative ownerへ文書pixelで操作を渡す（ADR0084） |
| 入力待機中の実行順 | 次に優先する検索/ミニマップの閉じた種別 | ui/win32（`folio_window`） | 同じidle入口で両方が実行可能なら交互に一単位ずつ進める。各進捗は既存ownerに残す（ADR0084 #512） |
| 編集中の本文 | 保存前の文字列 | ui/win32（RichEdit が所有） | 保存の意図で application へ渡す |
| 全ノート検索の準備 | 未完了要求の最新語・読込/一致計算の位置・不完全な本文写し・構築ownerのhandle | application（`folio_state`） | 同じUIスレッドで本文を一件ずつ準備し、一致計算は有限workで継続する。完成後だけ最新語の集合を採用する。更新時は進捗を破棄し、未完成本文走査だけを先頭へ戻す。UIは実行可否と通常message待機を担当する（ADR0068/0073） |
| 一致集合の構築進捗 | 比較phase/数値位置・番号列・scratch・名前順位bucket/projection。完成後は不変 | core（`index_filter_build`） | 単一matcherのstepで進め、SEALED時にterm借用を解除する。完成filterが所有を引き取り、配列/内部recordを公開しない。入力/初回末尾のidleと確定集合修復の同期driverが同じengineを使う（ADR0073/0094） |
| 本文の表示倍率 | 閲覧/編集/ノートで共有する実行中だけの百分率 | ui/win32（`note_pane`） | Ctrlキー/ホイールの同じEM_SETZOOM経路で変更し、RTF投入後も再適用する。native倍率と主窓の行番号font/幅はこの値の投影（ADR0067） |
| 本文ホイールの余韻 | 1画面以内の未消化画素・端数・残り期間とタイマ資源 | ui/win32（`note_pane`） | 同じ通常wheel境界から240msで減速し、実位置を所有するRichEditへ反映する。逆転/別操作/無効化/破棄で取消。nativeのwheel慣性とは併用しない（ADR0026の#473補正） |
| 外の変更の読み直し待ち | ほかのアプリへ移っている、の印と、dataの変化の知らせをまとめている、の印と、読み直しを待っている、の印（boolが3つ） | ui/win32（`folio_window`） | `WM_ACTIVATEAPP`と、dataの変化の知らせをまとめるタイマー（300ミリ秒）が立て、入力待機の入口が静かなときに一度だけ読み直して下げる。一覧と本文そのものはapplicationが読み直し、UIは印と描き直しだけを持つ（ADR0119） |
| dataフォルダの見張り | 変更の通知のハンドル（張れなければ無し） | adapters/win32（`data_watch`） | 合成ルートが起動のときに張り、入口の待ちが`data_watch_wait`で待つ。変化で戻った後は、窓がまとめ終わるまで次の知らせを頼まない（`data_watch_listen`）。ハンドルは外へ出さない。何が変わったかは持たず、窓へ「変わった」だけを渡す（ADR0119） |
| 落とされた画像の取り込みの一連 | 宛先のノートの写し、落とされたファイルのパスの写し（64個まで）、次に扱う位置、理由ごとの数、ためたMarkdown | application（`image_adoption`を`folio_state`が所有） | 始める意図で作り、進める意図で1件ずつ`image_port.adopt`へ渡し、閉じる意図で捨てる。始めたときのノートを編集表示で開いていなければ、残りを扱わずに終える。本文へ入れるのはUIで、ここは本文を持たない（ADR0120） |
| 依頼の面で答えた、の印 | 次に依頼を見るときは、たまった中のいちばん新しい1つだけを扱う、の印（bool） | ui/win32（`folio_window`） | 依頼の面を出すときに立て、次に依頼を取るときに下げる。依頼そのもの・残す名前・保存はapplicationが持つ（ADR0119） |
| 画像の取り込みの進行 | 走っている、の印と、止める前に主窓が有効だったか、落とした点の本文の文字の位置、パスにできなかった数 | ui/win32（`folio_window`） | 投下のメッセージで立て、入力待ちの入口が1件ずつ進め、終わりに下げる。走っているあいだは主窓への入力を止める。何を写し何を書くかはapplication（`image_adoption`）が持ち、UIは位置と印だけを持つ（ADR0120） |
| 無題を置き換える許可 | 無題保護／明示破棄の閉じた値 | 同期呼出し元のローカル | 退出用の名前入力面から受け、既存の選択・新規の意図へ一回だけ渡す。次文書の準備後に採用し、永続状態や継続キューを作らない（ADR0050） |
| ドロワーのスクロール量 | 画素 | application（レイアウト値の一部） | ホイール・キーの意図。上限は core が計算 |
| ドロワーの固定ボタン押下 | NONE / NEW_NOTE / FAVORITES / TAG / MORE / TAG_FILTER / MATCH_ALL / MATCH_ANY / SCOPE_ALL / SCOPE_FILTERED / CLEAR / NEW_CATEGORYの閉じた値（`drawer_header_button`。TAGは札の番号と条件の改訂も持つ） | ui/win32（`drawer_window`の`header_pressed`） | 同じ矩形で押下と解放を照合し、capture喪失で解除する。「新しいノート」の印（検索の欄の右。前は共通ヘッダーの釦で`folio_window`が持っていた・#1291）・札・開く札・2択・解除は共通の実行の道（読み上げのInvoke/Selectと同じ）で、新規は共通NEWコマンドへ渡り、文書状態を複製しない。カテゴリ追加は既存受け口へ渡す（ADR0051/0059/0091/0122） |
| 検索語と一致集合 | 文字列と文書 ID の列 | application | 検索窓の入力 |
| テーマの名前と配色 | 127固定配色の識別子・UI/RTF用RGB | core（`folio_theme`の`theme_palette`表） | `folio_theme_choice`がsystemを含む選択・名前解析を集約し、UIはCOLORREFへの変換だけ行う（ADR0049） |
| テーマの選択とOS外観 | 保存する`folio_theme_choice`、最後の有効appearance_snapshot、実効theme_paletteと改訂番号 | application（`folio_state`） | 設定は書込み成功後、OS外観はRTF準備成功後だけ採用する。HCを優先して同じpaletteをUI/RTFへ渡し、選択/カテゴリ保存色は変えない。取得失敗とHC_OFFを区別する（ADR0057） |
| 外観更新の延期・未適用 | 本文投入/終了処理中の通知と再着色の再試行要求 | ui/win32（`folio_window`） | 安全なdispatchへ一つの通知として戻し、同じpaletteでも失敗分は再試行する。新対象の投入成功後にも未適用色を揃える（ADR0057） |
| 再着色が停止したUndo | 再開未完了とその間の編集入力停止 | ui/win32（`note_pane`） | 自分が停止したUndoのResume成功後だけ再Suspend/編集/投入を許す。本文を保持し、次対象投入を拒否した時点ではUNAVAILABLEへ渡す（ADR0057） |
| 利用者に見える文言 | 表示する語・句・1 行 | core（`ui_text` の表 1 か所） | ID で引くだけ。置換子の組み立ても core（`ui_text_format`）で、言語は application （`folio_state_language`）が渡す。ui / app は文言を持たない（C-018 / CNF-010）。表は言語ごとの列を持ち、列の網羅は CNF-011 が守る |
| UI の書体の face | 言語ごとのフォント名 | core（`ui_font` の表。同梱の face は `ui_font.c`、OS の退避の face は `ui_font_fallback.c`。#42 で差し替えた） | `ui_font_face(language)` で引くだけ。ui は同梱 → その言語の退避 → 日本語の退避の順に実在を確かめて UTF-16 へ広げる（`ui_face`・順は core の `ui_font_pick`・ADR 0036 の決定 4）、core の `markdown_rtf` は fonttbl へ入れる。主窓の自前描画と左の欄の等幅は言語で変えない: 同梱の IBM Plex Mono、無ければ Consolas（core の `ui_font_mono_*`・ui の `ui_face_mono`。#1217 / ADR 0036 の 2026-11-23 の補正）。ノートの中のコード（RTF の `\f1`）も同梱の名前を書く（#1223。大きさは変えない） |
| 同梱の書体の登録 | exe の隣の `fonts\` の `*.otf` / `*.ttf` を `FR_PRIVATE` で登録した組 | app の入口（`font_bundle`） | 起動と終了の 1 回ずつ。窓を作る前に `font_bundle_register`、メッセージループのあとに `font_bundle_destroy`。結果の判定は core の `font_bundle_verdict`、知らせるのは窓の最初の描画のあとの 1 回（ADR 0036 の決定 3・5） |

同じ事実を 2 つの区分に独立して持たない。派生値は再計算するか、無効化を明示したキャッシュにする。

- 機械強制: **planned**

### ARC-005 — 可変性は隔離区画にのみ存在する

外から見える domain / application の状態は不変とする。可変な状態を持ってよいのは次の区画だけである。

| 区画 | 何が可変か | なぜ必要か |
| --- | --- | --- |
| `src/ui/win32` | ウィンドウの HWND・描画資源・RichEdit の本文・ドラッグ中の一時状態 | Win32 はメッセージ駆動で可変が前提 |
| `src/adapters/win32` | ファイルハンドル・読み書きバッファ | OS の入出力は可変 |
| `src/core/index_filter_build` ownerのみ | 構築中の比較phase/数値位置・番号列・scratch・名前順位bucket/projection。SEALED後は不変 | 同じmatcherを有限workで中断/再開するため。applicationへは限定操作のopaque handleだけを渡す（ADR0073/0094） |

隔離区画は、可変なコレクション・配列・ビルダを外へ返さず、検証済みの値型だけを受け取り、同じ入力に対して同じ結果を返す。
ADR0073の`index_filter_build`に限り、applicationがcreate/step/finish/destroyのopaque handleを保持できる。
可変配列・内部record・書込viewは返さない。構築状態と入力/work列が同じなら同じ結果となり、SEALEDの完成結果を変更しない。
この限定許可を他のcore/application ownerへ広げない。

🔴 **区画を増やさない。** 必要になったら、この表と ADR を先に変える。区画が増えるたびに検査の除外が伸びるので、伸びること自体が警告になる。

- 機械強制: **planned**

### ARC-006 — 合成は明示的である

依存は合成ルート（`src/app`）で与える。サービスロケータ・リフレクションによる発見・クラスパス走査・
暗黙のシングルトン・可変なグローバル登録簿を使わない。DI フレームワークを入れるには ADR が要る。

合成ルートは**プロセスそのものの責務**も持つ。端末への出力とプロセスの終了コードを扱ってよいのは合成ルートだけである。
出してよいのは**起動できなかった理由 1 行**だけで、ログの手段として使わない。

- 機械強制: **planned**

### ARC-007 — 既定で決定的である

中核は、現在時刻・乱数・既定ロケール・既定タイムゾーン・環境変数・プロセス状態を**直接読まない**。
これらはポートか明示的な引数から入る。読んでよいのは **`adapters/win32` ただ 1 区画**であり、
そのことは「レビューの約束」ではなく、**その区画だけ禁止を適用しない**というビルド設定の差分として残す。

- 機械強制: **active** → `eng/symbols.py`（`llvm-nm` の未定義シンボルに `_time64` / `rand` / `getenv` / `__imp_GetTickCount*` 等が現れたら ARC-007 で落とす。`src/adapters/win32` だけ対象外）＋ 字句検査。2026-09-09 に ARC-003 と同時に結線（Issue #3 / ADR 0004）
- 補足: テストソースにも同じ禁止を適用する。**テストが実時刻を読むことも決定性の破壊である。**

### ARC-008 — 境界は一度だけ検証する

外から来た値（保存済み設定・利用者入力・ネットワーク）は、最初の自前の境界で検証し、その場で domain の型へ変換する。
検証前の生の値を中核へ流さない。UI と永続化で**違う規則の検証を二重に書かない**。

- 機械強制: **planned**（レビュー事項）
- 補助: C-007（唯一のファクトリ）が、検証を通らない値の生成を難しくする

### ARC-009 — 永続化の契約は版を持つ

保存形式・外部契約は明示的な版を持ち、移行規則を決める。読めない版は既定値へ黙って落とさず、型のある失敗として返す。
直列化 DTO は domain と分ける。

- 機械強制: **planned**

### ARC-010 — 期待される結果は型で表す

期待される失敗・検証エラー・非互換は、閉じた結果型で返す。例外はプログラム上の欠陥・キャンセル・下位層の想定外に限る。
`null`・boolean・文字列・汎用例外で複数の業務的な結果を表さない。

- 機械強制: **planned**（C には例外が無い。「`NULL` や `-1` や `bool` で複数の結果を表さない」はレビュー事項。`enum` の結果型と `[[nodiscard]]`＋`-Wunused-result` で戻り値の無視だけを拒否する）

### ARC-011 — UI は状態を描き、意図を発行する

UI 層は、application が作った値を描き、利用者の操作を意図として渡すだけを行う。
整形の判断・状態遷移・永続化の呼び出しを UI に置かない。

- 機械強制: **planned**（`src/ui/win32` から `src/adapters/win32` への依存を ARC-002 が拒否する。「判断を UI に置かない」はレビュー事項）

### ARC-012 — アーキテクチャは利便性に優先する

道具の近道・ライブラリの便利機能・最適化が、状態の所有者・モジュールグラフ・契約の境界を迂回することを許さない。
アーキテクチャが間違っているなら ADR で明示的に変える。ユーティリティを装った局所的な例外を作らない。

- 機械強制: **不能**（判断そのものが対象。QLT-010 の手続きで担保する）

---

## 2. 強制を置く順番

規則は、確実に効く**いちばん早い層**に置く。

1. 言語の型・可視性・網羅性
2. ビルドシステムのモジュールグラフ
3. コンパイラオプション（警告はエラー）
4. API 単位の禁止
5. 静的解析とアーキテクチャテスト
6. 規約検査（`eng/conformance.py`）
7. CI のマージゲート
8. まだ自動化できない判断だけをレビューへ

レビューだけの強制は一時的な状態であり、[QUALITY_GATES.md](QUALITY_GATES.md) に `planned` として残す。
