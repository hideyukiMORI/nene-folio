# モジュール構成と依存規則 — NeNe Folio

> Status: normative（規範）/ 2026-09-09 初版
> パッケージルート: `nenefolio`

モジュールグラフはアーキテクチャの一部である。**パッケージの命名規約だけでは依存の境界にならない。**
承認された一覧の機械可読な正本は `eng/architecture.json` で、規約検査がそれと実際のビルドグラフを突き合わせる（ARC-002）。

---

## 1. 承認されたモジュール

```text
src/app（wWinMain）
    合成ルート。ポートに実装を結び、UI を起動する。端末出力と終了コードを持つ唯一の場所

src/ui/win32
    画面。枠なし窓・自前描画のドロワー・RichEdit のビュー／編集。状態を描き、意図を発行する

src/adapters/win32
    data/ の走査・md と json の読み書き・時刻ポートの実装。現在時刻・乱数・環境を読め、ファイルに触れる唯一のモジュール

src/application
    ポートの宣言、状態の所有者（folio_state）、意図を受ける reducer、表示値の生成、結果型

src/core
    値・不変条件・閉じた選択肢。ドロワーのレイアウト計算・json の読み書き・md → RTF 変換・全文検索。標準ライブラリ以外に依存しない
```

---

## 2. 許可された依存グラフ

```text
src/core
    -> 標準ライブラリのみ

src/application
    -> src/core

adapters/win32 / adapters/win32
    -> src/application, src/core

src/ui/win32
    -> src/application, src/core

src/app
    -> すべて（明示的な合成のためだけに）

tests/win32（専用desktopと専用portable dataの検証合成ルート）
    -> core, application, adapters/win32, ui/win32
```

ここに無い依存はすべて禁止である。とくに:

- core -> Win32 / `stdio.h` / `time.h`: **禁止**（`#include` は言語では塞げないので、`eng/symbols.py` のシンボル検査と字句検査で塞ぐ）
- core -> application: 禁止
- application -> アダプタ: 禁止
- ui -> アダプタ: 禁止
- アダプタ -> 別のアダプタ: 禁止
- 何か -> 合成ルート: 禁止

---

## 3. 各モジュールの責務

### `src/core`

`note_text`が不変の`note_metadata`を所有する。front matterの読取・表示開始位置・GUIの変更範囲は
同じparserから導く。`note_tag`の名前factoryと`note_tags`の集合を手入力/GUI/絞り込みで共有し、
同じbyte patch生成/再検証から、`note_metadata_edit`は既存`replace_edit`へ一つのUTF-16置換を返し、
全体管理は完成した`note_text`を受け取る。未知のメタデータや本文を再構築しない（ADR0092/0093）。
保存済み候補は`tag_catalog`が不変の集合と使用数へ集計する。現在の台帳にあるcorpusの解析結果だけを借り、
完成値は名前を複製して所有する。別タグ台帳やファイル読込経路を作らない。
`tag_edit_snapshot`は正規化済み本文と複製した宛先名を所有する不変値。applicationがstaged集合と
ともに面の寿命で所有し、適用前の照合と文書変更時の取消を管理する。
全体管理の一件変更も元本文/完成本文/宛先名を持つ不変値とし、可変な準備・適用の進捗は
既存`folio_state`だけが所有する。共通corpusの新しい読込、期待本文付きの共通保存、公開成功直後の採用を使う。

意味の正本を持つ。値型・閉じた選択肢・拒否理由と結果型。ドロワーのレイアウト（どの行が何ピクセルに見えるか・ヒットテスト・
ドロップ先・スクロール上限）、カテゴリと索引の json 読み書き、md → RTF のサブセット変換を**純関数**として持つ。
全文検索は`index_filter_build`だけに非公開の継続状態を認め、有限workの同一matcherから不変の`index_filter`を作る（ADR0073）。
名前検索も同じbuildのscopeと18順位bucketを使う。全一致番号は台帳順のまま、上位200の順位projectionだけを別順にする。
`note_excerpt`は同じnote_textから原文先頭または最初の一致周辺80行/16KiB以内と行位置を所有する不変値で、本文cacheや保存経路を増やさない（ADR0094/0095）。
`note_identity`は検証済みのカテゴリ名と台帳stemの不変な所有copyで、保存prompt後の宛先再解決と検索候補の保持に共有する（ADR0094）。
本文modeの最初の一致位置は同じbuildの有限POSITION phaseで完成させ、同じ不変結果へ保存する。
`note_source`のscalar/改行単位をタグ編集と位置/抜粋が共有し、`note_excerpt`は一致周辺80行/16KiBも同じ生成経路で所有する。
`discovery_target`は宛先・原文snapshot・位置を保存prompt越しに保持する不変な確定要求であり、第二の可変本文cacheではない（ADR0095）。
step自体を純関数とは呼ばず、同じ構築状態・入力・work列から同じ結果になる決定性を守る。
`note_ledger`は手動順・星とその安定した優先順を所有し、`drawer_source`は検索/星の可視条件と展開を共有する。
`folio_settings`の優先表示設定と`folio_state`の実行中の星scopeを入力し、台帳の順序自体は変えない（ADR0090）。
設定の`motion`（版7から）と`note_header`（版8から・#1264）と、キャレットの3つ（版9から・#1414）と、「見出し」の欄の開閉`outline`（版10から・#1512）も同じ不変設定のparser/writerで保持する。OSの動作可否は`appearance_motion`の三値を
既存snapshotで渡し、applicationが保存選択・観測結果・コントラストから実効値を一度だけ判定する（ADR0096）。
テーマの固定ID/名前/UI・RTF配色は `folio_theme` の一表、systemを含む名前の解析・解決は `folio_theme_choice` が持つ（ADR0049）。
`note_file_times`はadapterが得たローカルの作成・更新日時を検証した不変の表示値で、時計やファイルを読まない（ADR0087）。
Markdown生成物は`markdown_rtf`、leafと段落spanは`markdown_blocks`、順序付きquote/list pathとitem連番・未表示の印は
`markdown_containers`が所有する。通常受理は旧段落のflushを要求でき、fence/tableの所属先読みは同ownerへの純粋な厳密照合を使う。
inline、tableの解釈も同じcore内の処理へ分け、RTF文字escapeは`rtf_text`へ集約する。
fenceの言語・aliases・字句規則は`code_language`、ブロック内の色分けと継続状態は`code_syntax`が所有し、
同じ`markdown_blocks`の行入力とRTF出力へ合流する。info先頭語の借用queryは色分けと言語ラベルで共有し、
ラベルも同じコード面の通常テキストとして生成する。配色は既存の`folio_theme`表だけに置く（ADR0086）。
`web_uri`がWeb起動対象の条件を所有し、`markdown_web_link`は既存字句処理でdestinationを展開して同じfactoryへ渡す（ADR0079）。
`product_link`は製品の公式リンクの閉じた集合と絶対https URLの唯一の表で、applicationが同じ`web_uri`検証と`web_link`ポートへ渡す（ADR0097）。
`note_archive`は検証済み本文のsnapshotから、UTF-8名・固定日時・CRC32を持つZIP32 STOREを純粋に生成する（ADR0082）。
同じparserの`markdown_images`が画像参照と原文destination範囲を収集する。`markdown_destination`の展開をリンクと共有し、
`markdown_image_copy`は出力コピーの該当範囲だけを変更する。`archive_assets`の画像bytesも同じZIP writerへ渡す（ADR0085）。
`markdown_media`は同じ走査で画像参照とMermaid原文の表示slotを所有し、画像の書き出しcollectionを分離して保つ。
通常のコードブロックのコピー用原文も同じownerが別の番号で持ち、`code_copy_target`が見出し行のリンク宛先の書式と解釈を一つにする。閲覧RTFは書体名と文言の言語を`markdown_rtf_locale`で、配色と高コントラストかどうかを実効の`theme_palette`で受ける。操作の札は既存の色表の対を使い、色を足さない（ADR0098）。
`mermaid_diagram`が種類を判定し、`mermaid_flow` / `mermaid_sequence`が一時的なcollectorから不変`diagram_model`を作る。
実文字計測の`diagram_metrics`を受け、`diagram_layout`からflow/sequenceの有界な配置を一回生成し、
不変`diagram_scene`を返す。`diagram_ranks`の循環除去・順位付け、`diagram_geometry`の向き変換を共有する（ADR0089）。
表の借用表示入力`markdown_table_format`はkindとcontainer owner由来のtwip字下げを持つ。
`markdown_table_native`の純粋な対応判定（1〜63列・字下げ32767twip以下）をblocksと直接row入力で共有し、
範囲外は同じ全行literal経路へ渡す。nativeの`trleft`と絶対`cellx`もtableが生成する（ADR0072）。
原文は長さ付きで借用し、tab途中の残余列も短命queryで表す。表示用の第2の本文や永続ASTは持たない（ADR0070/0071）。
UI 状態・ファイル・現在時刻を持たない。実行時依存の許可表は空で、外部シンボルは `eng/symbol-allowlist.json` の libc の一部だけ（ARC-003）。

### `src/application`

振る舞いの調整を持つ。ポートの宣言・状態の所有者（`folio_state`）・意図を受ける reducer・表示値の生成・結果型。
Win32・永続化・ファイル・ネットワークを知らない。
Webリンク起動は`folio_state`の意図から`web_link_port`へ渡し、合成rootが必須portを明示する（ADR0079）。
コードブロックのコピーは`folio_state_copy_code`が現在の描画のslotを検証し、UTF-8の原文を`clipboard_port`へ1回渡す（ADR0098）。
取り込み/書き出しも`folio_state`が所有し、`transfer_port`で外部ファイルを扱う。取り込みは既存create_note/台帳同期、
単票書き出しは既存copied_text、ZIPは保存済み本文の読込とcore archiveへ渡す（ADR0082）。
画像の要求/取消/結果は必須`image_port`へ渡し、`image_export`が同じ解析情報とportでZIP素材を揃える。
カテゴリ移動/改名の画像基準の改訂も`folio_state`が所有する（ADR0085）。
図は同じ`image_port`の`diagram_request`から原文・実効配色・書体を渡す。取消・結果・完了は画像と共通（ADR0089）。
現在ノートの日時snapshotも`folio_state`が所有し、既存`persistence_port.read_note_times`から取得する。
未選択・未保存・取得不能・取得済みを`note_times_state`で区別し、描画への借用値は`note_times_view`で渡す（ADR0087）。
ノート保存先は`storage_state`が現在/次回/初回・復旧phaseを所有し、`storage_port`へ検証と設定保存を渡す。
coreの`storage_path`と`startup_settings`がpath検証と版1のcodecを持ち、ノート側の設定版5とは分離する（ADR0077）。
全文検索の要求・読込位置・corpus・pending build handleと数値cursorは`folio_state`が所有する。
本文準備は一件、入力/初回末尾のmatchingは有限workで継続し、完成時だけ採用する。
確定filter修復の同期driverも同じcore engine/entry解決helperを使う（ADR0068/0073）。

表示だけの設定変更（行番号/ミニマップ）は同じ保存成功後の採用へ渡す。設定版5の`minimap`を
既存codecが読み書きし、旧1〜4はtrueを補う（ADR0084）。

### `src/adapters/win32`

時刻ポートと永続化ポートの実装を持つ。🔑 **決定性の禁止を適用しない唯一のモジュール**であり（ARC-007）、その差分は
`eng/symbols.py` と `eng/conformance.py` の区画判定に明示されている。台帳・md・改名記録のファイル形式の版と移行（ARC-009）も DTO もここに閉じる（設定 `data/settings.json` の解析と版は ADR 0025 の決定 3 に従い core の `folio_settings` が持つ）。
`data/` の走査・`*.md` と `*.json` の読み書き・UTF-8 と UTF-16 の変換はここだけが行う。OS のテーマ（レジストリ）を読む `appearance_adapter` もここ。
`storage_adapter`は配布形式/Known Folder/起動設定を扱い、`persistence_adapter`は確定rootを明示的に受ける。
両者の`.nenefolio.lock`取得は`data_lock`、native path変換は`storage_native_path`へ集約する（ADR0077）。
dataフォルダの変更の通知は`data_watch`が持ち、合成ルートの入口の待ちがそれを待つ（背景スレッドは無い。ADR0119）。
`data/.requests/`の依頼のファイルの一覧・読み・削除は`request_file`が持ち、保存先のアダプタのポートから呼ぶ（ADR0119の決定6）。
`web_link_adapter`だけが検証済みURIをShellExecuteExWへ渡し、COM初期化/解放とOS失敗を扱う（ADR0079）。
`clipboard_adapter`だけがOSのクリップボードを書く。UTF-16・CRLFへ変換し、所有者の表示しない窓と確保した領域の所有を閉じる（ADR0098）。
`transfer_adapter`は外部Markdownの読込と検証済み本文/ZIPの新規公開だけを扱い、`file_bytes`の原子的な公開へ合流する（ADR0082）。
`clock_adapter`は`clock_port`の実装で、今日のローカルの日付（`GetLocalTime`）と、週の最初の曜日（地域の設定。`GetLocaleInfoEx`の`LOCALE_IFIRSTDAYOFWEEK`。月曜 = 0 〜 日曜 = 6・#1617）を返す。タスクの`@done(…)`の日付はここから来て、core と application は時計を読まない（ARC-007・ADR0137）。試験は決まった日付を返す偽物を結ぶ。
core の`task_agenda`は、タスクの一覧のノートの本文から予定の面の行（群・日付・ノート・行・文の頭）を導く純粋な部品で、暦の計算と並べ替えを持つ。`task_agenda_when`は日付を 3 言語の字にする。application の`folio_state`が、検索の corpus の読みの終わりに`task_agenda`を作り直して持ち、ui/win32 の`folio_window`（面）と`drawer_window`（「予定」の行と件数）は読むだけ（ADR0137 の決定 7）。カレンダー（#1520・決定 15）: `task_agenda`は日のある完了のタスク（`task_agenda_done`）も集めて持ち、core の`task_calendar`が、集めた予定と選んだ日から、右の一覧の行（`task_calendar_row`）・日ごとの印（`task_calendar_marks`）・月の件数（`task_calendar_summary`）を導く純粋な部品。選んでいる日と月は`task_month_pick`（日付を選ぶ小さい月と同じ）。`folio_window`は予定の面の 2 つ目の見え方として月と一覧を描き、選んだ日か予定が変わるたびに`task_calendar`を作り直す。
core の`task_assist`は、編集中の 1 行・キャレットの位置・今日から、出す候補（状態の 3 つ／日付の 7 つ）と置き換える範囲・入れる字を決める純粋な部品（ADR 0137 の決定 16・#1609）。タスクの行かどうかは`task_line`に聞く。`task_date_text`は選んだ日・レンジを`@YYYY-MM-DD`／`@YYYY-MM-DD..YYYY-MM-DD`の字にし、`task_month`は小さい月の升（6 週 × 7 日の最初の升・月の初日と末日・前後の月）を`diagram_calendar`の日の番号で出す。今日と週の始まりは引数で受け、時計も設定も読まない（ARC-007）。
候補の窓（#1611）: core の`task_assist_row`が候補 1 つの読み方（左の言葉と、右に見せる入る字）を`ui_text`の言葉で作り、曜日の言葉は`weekday_text`（予定の面の日付と同じ 1 つの表）から引く。application の`folio_state_task_offer`が、編集中の本文とキャレットから行を切り出し、今日（`clock_port`）を足して core に聞き、タスクの一覧の印を確かめて`task_offer`（行と、置き換える範囲の UTF-16 の位置）を返す。字を入れるものだけを並べる（PICK・RANGE を外すのはここ 1 か所）。`folio_state_task_offer_edit`は、選んだ候補を入れる 1 回の置き換え（`replace_edit`）を作る。`src/ui/win32/note_pane_assist`は、本文の窓の上に重ねる子窓（一覧の大きさ・マウスを受ける・鍵と前面は取らない）と、その絵・選んでいる行・押した行の判定を持つ。きっかけの字を見るのは`note_pane`（RichEdit が字を入れた後の`WM_CHAR`と、変換の終わり）、キーを取るのは`folio_window_translate`、置き換えは今までの`apply_note_edit`の道。
書き方の一覧の面（#1622）: core の`task_guide`が、面に並べる 7 つの見本の字（状態の 3 つ・日付の 4 つ。今日は渡される）と、見本を 1 行のどこへ入れるか（状態は行の頭、日付はキャレット。リストの印の読み方は`task_assist_item_text`で候補と同じ）を決める純粋な部品。application の`folio_state_task_guide_edit`が、編集中のタスクの一覧の本文の行（前書きの行は除く）へ入れる 1 つの置き換えを作り、`folio_state_task_guide_text`が面に出す字を返す。面は ui/win32 の`COMMAND_SURFACE_TASK_GUIDE`（EDIT を持たない一覧の面）で、入れる道は候補と同じ`note_pane_replace`。
小さい月（#1617）: core の`task_month_pick`が、月の中で選んでいる日・出している月・レンジの始まりを持つ値と、その決まり（日・週・月の移動、暦の端で止まること、`.`の印、`Enter`の答え、升 1 つの見え方`task_month_cell`）を持つ。日付を選ぶ月と、次に作るカレンダーが同じ決まりを使う。月の名前は`month_text`。application の`folio_state_task_month`が、今日と週の始まり（`clock_port`）から最初の値を作り、`folio_state_task_pick_edit`が、選んだ日・レンジ（`task_picked`）を`task_date_text`の字にして、候補と同じ場所（`@`）を置き換える 1 回の置き換えを作る。候補の PICK・RANGE は字を入れない行として並び、選ぶと主窓が月を開く。`src/ui/win32/note_pane_month`は、本文の窓の上に重ねる子窓（鍵と前面は取らない・日と題の矢印を押せる）と、その絵・押した所の判定を持つ。月が出ているあいだ、`note_pane`は本文から IME の文脈を外す（1 文字のキーが変換へ行かないように）。キーを取るのは`folio_window_translate`、置き換えは今までの`apply_note_edit`の道。
core の`task_counts`は、集めた予定からノートごとの進行中の件数だけを取り出し、PC ごとの控えのファイル`nenefolio-task-counts.json`の版 1 の形で読み書きする純粋な部品。ファイルを読む・書くのは adapters/win32 の`storage_adapter`だけで（`storage_port`の 2 つ。`storage_state`が今の保存先の道を添え、違う保存先の控えは core が読まない）、起動時に`folio_window`が読んで`folio_state`へ渡し、集め直して数が変わったら`folio_state`が渡す控えを`folio_window`が書く（ADR0137 の決定 8）。
同じ控えに、core の`archive_names`（アーカイブの印の付いたノートの名前の集合）を`task_counts`が一緒に持つ。`folio_state`が本文を読むたびに印から付け直し、`drawer_source`がその名前の行を左の欄に並べない（ADR0137 の決定 9）。
`image_adapter`だけが画像workerと有界cacheを所有する。通常ファイルのreadは`image_file`、HTTPSは`image_download`、
PNG/JPEGのWIC復号/縮小は`image_decode`へ閉じる。WinHTTP callbackは通知だけを渡す（ADR0085）。
同じworkerの図要求は`diagram_render`が解析・計測・配置・描画を順に行う。`diagram_canvas`だけがGDI資源と
2倍のDIB/縮小bufferを所有し、`diagram_native_shape`は選択済みDCへ幾何を写す。cacheは原文・配色・書体の一致で再利用する。
図に別worker・ブラウザー・JavaScript実行時依存を持たせない（ADR0089）。

### `src/ui/win32`

名前検索も既存command surface/menu/paletteへ接続し、`discovery_text`はapplicationの表示値を
3言語catalogへ投影する。readonly native previewは`note_excerpt`だけを表示し、元のnote_paneとは別の
表示先にする。原文の再読込/検索/保存をUIで実装せず、Openは共通の文書切替へ渡す。
検索の演出は`folio_window`所有のframeと単一timerで、既存command layerの装飾線だけを描く。
時計を読まず、実update clipを同じbuffered paintへ渡す。検索pending中のtickはtimerを一度止め、
既存idleが一単位進んだ後だけ再armして、第二の検索driverを作らない（ADR0096）。
本文modeも同じ面・RadioButton/SelectionItemとpreviewを使い、採用本文との照合後だけ既存EDITのnative選択へ渡す（ADR0094/0095）。

`note_minimap`はRichEdit表示行の最大256sample・画像最大256矩形と構築進捗を持つ。主窓の120ms timerと
入力優先のidleで16件ずつ更新し、完成像だけ描く。`note_pane_geometry`は同じnative範囲から文書pixel座標を導く。
本文・位置はRichEditが所有し、`note_pane_scroll_pixels`から同じ全高/可視高の上限でnative scrollへ渡す。同一geometryとpaletteを
描画/pointer/focus/UIAで共有し、RangeValue providerは一覧幅と共用する（ADR0084）。

application が作った値を描き、操作を意図として渡す（ARC-011）。可変性の隔離区画（ARC-005）。
`note_pane_links`はnative書式由来のhidden/visible位置対応とクリック状態をpane寿命内で所有する。
`note_pane_code_button`はコードブロックのコピーの札へ、描画のたびに絵と文言のボタンを重ねる。位置は持たず`note_pane_links`から引く（ADR0098 第3版）。
`note_pane_quiet_link`は下線を見せない押せる部分（タスクの印）の下に RichEdit が引くリンクの下線の帯を、描いた後に地の色へ戻す。区間は`note_pane_links`から引く（ADR0137 #1539）。
`note_pane_images`は同じRichEditのhidden markerと画像blobを対応させ、画面近傍の要求順と幅変更時の再配置を扱う。
画像差替えは既存の選択/scroll/Undo/dirty保持境界で行い、表幅は`note_pane_table`のnative row queryを使う（ADR0085）。
TOMのリンク先をapplicationへ渡し、検索/選択とnative表配置の座標を混同しない（ADR0079）。
`storage_prompt`が初回/復旧/設定変更を同じnative面へまとめ、`folder_picker`はOSのフォルダー選択だけを担当する。
`file_picker`は複数Markdown/出力先のOS選択を担当し、同じmodal_ownerと内容入力guardを使う（ADR0082）。
初回も成立するようpromptがCOMと`icon_paint`の描画寿命を対で所有する。通常時は既存modal ownerへ合流する（ADR0077）。
UIAのCOM寿命は`accessibility_host`、自前要素のABIは`accessibility_node`、native入力の名前注釈は
`accessibility_native`に集約する。主窓・索引・補助面は同じ公開基盤から既存操作を呼ぶ（ADR0056/0058）。
両表示の一覧幅も`folio_window`が実行中だけ所有し、境界drag・鍵・UIA RangeValueを同じ配置へ渡す。
一覧の寸法変更は既存WM_PAINTの全client更新へ合流し、幅ごとの描画経路を作らない（ADR0076）。
固定UIの派生計測は`folio_window`と`name_prompt_metrics`が入力条件付きで保持する（ADR0063）。
操作/テーマ候補の対応は主窓所有の`command_candidates`/`theme_candidates`で共有し、描画・hit・鍵・UIAが
同じ派生列を使う。入力後の可視面の描画は既存通知合流点から既存WM_PAINTへ渡す（ADR0065）。
native同期面のowner境界は`modal_owner`に集約する。主窓のshell操作と内容操作の可否、通常終了の安全な合流は
`folio_window`が所有し、名前入力・失敗箱・色選択へ別のmodal状態を作らない（ADR0064）。
無効な本文の地は`note_pane`の既存subclassが実効paletteから描き、文字/IME/無効化通知はnativeに保つ。
EDITの無効時配色も`folio_window`の一つの配色経路へ合流する（ADR0066）。
本文の実行中の表示倍率は`note_pane`が所有し、キー/ホイールとRTF再投入を同じEM_SETZOOM経路へ渡す。
主窓の行番号font/幅は本文倍率から導く派生資源であり、本文の書式や操作文字用fontは変えない（ADR0067）。
通常ホイールの短い減速も`note_pane`が所有し、message-only窓のtimerから同じnative位置へ反映する。
経過はcallback引数から取り、UIが時計を読んだり別threadで動かしたりしない（ADR0026の#473補正）。
閲覧表の列幅も`note_pane`が同じ本文幅/倍率からnativeのrow書式へ反映する。RTFを再投入せず、
native構造を正本として選択・dirty・Undoを保ち、配置失敗は既存の本文準備契約へ戻す（ADR0070）。
native rowの字下げを引いた非負の残幅を商と余りで均等配分し、列幅0も構造を保つ。
UIはMarkdownを再解釈せず、更新後の字下げ・列数・列幅をnative readbackで照合する（ADR0072）。

### `src/app`

依存を結ぶ。通常message loopは、queueが空でUIが準備を継続できるときだけ一件進め、それ以外は待機する（ADR0068）。端末出力と終了コードを扱ってよい唯一の場所（ARC-006）。

---

## 4. ソースの置き場

<!-- テスト・fixture・生成コード・設定の置き場を書く。生成コードは生成場所を宣言し手で編集しない。 -->

| 種類 | 置き場 |
| --- | --- |
| production | `src/core` / `src/application` / `src/adapters/win32` / `src/ui/win32` / `src/app`（2026-09-09 の最初の縦切りで全層を作った。ADR 0004） |
| テスト | `tests/build`（C23 基盤のスモーク）/ `tests/unit`（OS 非依存の中核。ASan / UBSan / nullability 付き。`allocation_probe` は測定ビルドでだけ効く確保失敗の注入口）/ `tests/conformance`（検査器自身の正例・反例。規約検査の対象外だが決定性の禁止は適用する）/ `tests/win32`（実windowの公開UI境界。製品libraryとmanifestを共有し、専用desktop/dataで設定の一意な有限巡回を確認する。ADR0058 / #504） |
| 検査設定 | `.clang-format` / `.clang-tidy` / `eng/*.json`。参照の一覧は `eng/config-bindings.json`（CNF-007） |
| 作業用ツール | `tools/`。対象実行の証跡は `tools/record-run.py` が明示された新規run-dirへ保存し、境界テストは既存 `tests/conformance` に置く。開発時の出力は `D:/NeNeFolio/outputs/`、恒久証跡は `D:/NeNeFolio/agents/` |
| 生成物 | `build/`（CMake・オブジェクト・検証 exe・CMakeから導出したmanifest資源と配布metadata）/ `out/`（Phase 0 の実測・証明 fixture・測定ビルド `out/coverage`・出力）。製品 C/header/RCコードの生成は未採用 |
| 配布入力 | `src/app/NeNeFolio.rc`と`NeNeFolio.manifest.in`は正典app targetに属する。`docs/release/`に配布案内、`eng/release-layout.json`に固定同梱一覧を置く。版はCMake、書体一覧は`fonts/manifest.json`から導出する（ADR0045）。MSIXのidentity/表示情報/画像hashは`eng/msix.json`、SVG正本・ICO・PNG・共有RCは`packaging/windows/`。寸法/resource名/生成rendererは`eng/windows-icons.json`、生成は`render-icons.ps1`一つ。PRIは既存release経路が生成/検証する（ADR0080/0088） |
| 配布出力 | `eng/package-release.ps1`に明示した新しいWorkDirectoryとOutputDirectory。既定ZIPまたは`-Format Msix`。開発作業では`D:/NeNeFolio/outputs/`配下に置く。利用者dataや開発用生成物を配布物に入れない |
| 利用者データ | 選択したroot。portable既定はexe隣の `data/`、package identityを持つ版の候補はDocuments/NeNeFolio（カテゴリ = ディレクトリ・台帳・md・設定・履歴）。リポジトリには入れない |
| 起動設定 | 版1 `nenefolio-startup.json`。portableはexe隣、package identityを持つ版はLocalAppData/NeNeFolio。ノート側settings版5とは別（ADR0077） |
