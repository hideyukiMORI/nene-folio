# アーキテクチャ決定記録（ADR）

トレードオフのある判断を、**理由ごと**残す場所。正本ドキュメントが「いま何が規範か」を書くのに対し、
ADR は「なぜそう決めたか」「何を却下したか」を書く。

## 書き方

- 連番 4 桁 ＋ kebab の題名: `NNNN-short-kebab-title.md`
- `0000-template.md` を複製して書く
- 状態は `提案` / `受理` / `却下` / `置換（→ NNNN）`
- **却下した選択肢を必ず書く。** 再提案は、その理由への反論から始めること
- 受理された ADR を後から書き換えない。変えるときは新しい ADR で置き換える
- 文脈は可能な限り実データ（コード・履歴・計測・コンパイラの出力）で裏を取る

## 一覧

| ADR | 題名 | 状態 |
| --- | --- | --- |
| [0138](0138-window-adjustment.md) | ウィンドウ調整の配置と手動操作は同じ作業領域で計算する | 受理 |
| [0097](0097-about-surface-and-product-links.md) | アプリの情報は設定の副面で示し、公式リンクは閉じた表から既存ポートへ渡す | 受理 |
| [0094](0094-name-discovery-and-source-preview.md) | 名前検索と原文プレビューを既存engineと文書選択へ結ぶ | 受理 |
| [0001](0001-strictness-is-mechanically-enforced.md) | 厳格さは機械で強制する | 受理 |
| [0002](0002-plain-win32-no-ui-library.md) | 素の Win32 で作り、UI ライブラリを入れない。ドロワーは自前描画にする | 受理 |
| [0003](0003-c23-clang-cl-foundation-and-measured-limits.md) | C23 / clang-cl の検査基盤と実測できた限界を固定する | 受理 |
| [0004](0004-first-drawer-slice.md) | 最初の縦切りで中核を生み、リンカ段と分岐の検査を結線する | 受理 |
| [0005](0005-rigid-design-and-os-theme.md) | 画面の見た目は「案2 堅」を採り、テーマは OS のアプリのモードに従う | 受理 |
| [0006](0006-edit-mode-and-save-path.md) | 編集中の本文は RichEdit だけが持ち、編集モードを抜けるときと Ctrl+S で元の形に揃えて書き戻す | 受理 |
| [0007](0007-drag-reorder-and-index-write-back.md) | ドロップ先は core が決め、並び替えの意図で台帳を作り直して categories.json / index.json を書き戻す | 受理 |
| [0008](0008-cross-category-note-move.md) | 別カテゴリへの移動は md の rename が先で、両方の index.json はそれに追随し、同名は拒む | 受理 |
| [0009](0009-drawer-scroll-and-overflow-fade.md) | スクロール量は application が要求量で持ち、上限と表示座標は core が決め、UI はあふれをフェードで示す | 受理 |
| [0010](0010-category-color-via-choose-color.md) | カテゴリの色は右クリックで OS の色の選択から選び、expanded と同じ経路で categories.json へ書き戻す | 受理 |
| [0011](0011-frameless-client-min-size-and-breadcrumb-ellipsis.md) | 枠なし窓の client は自分で決め、最小サイズを持ち、パンくずはノート名 → カテゴリ名の順に省略する | 受理 |
| [0012](0012-note-history-before-save.md) | md を書き戻す直前の本文を data/.history に連番で 5 版まで残し、残せなければ保存しない | 受理 |
| [0013](0013-index-focus-vim-keys-and-persistent-mode.md) | フォーカスは索引と本文の 2 区画、vim の鍵で選択を動かし、モードを保ったまま保存して次のノートを開く | 受理 |
| [0014](0014-frameless-window-answers-ncactivate.md) | 枠なし窓は WM_NCACTIVATE と WM_NCPAINT も自分で答え、非アクティブ化で OS に枠を描かせない | 受理 |
| [0015](0015-cursor-stops-on-collapsed-categories.md) | 索引のカーソルは、ノート行と「見えるノート行を持たないカテゴリ行」に止まる | 受理 |
| [0016](0016-command-catalog-and-shared-execution.md) | Ex・操作パレット・既存ショートカットは共通の操作へ変換し、一つの経路で実行する | 受理 |
| [0017](0017-powerline-breadcrumb.md) | パンくずをPowerline風の連続した色面で描く | 受理 |
| [0018](0018-japanese-operation-entry-points.md) | 日本語GUI・ヘルプ・閲覧からの編集開始を共通操作へ接続する | 受理 |
| [0019](0019-editor-caret-accelerators.md) | 編集本文のCtrl＋hjklをRichEdit自身の移動へ結ぶ | 受理 |
| [0020](0020-untitled-note-and-first-save.md) | 無題の本文を保持し、初回保存だけ新しいmdを公開する | 受理 |
| [0021](0021-save-as-preserves-original.md) | 別名保存は元を保存せず新しいmdを作る | 受理 |
| [0022](0022-note-rename-and-recovery.md) | 改名の意図を記録し履歴・md・索引を再開可能に移す | 受理 |
| [0023](0023-in-note-search.md) | 現在ノートの検索は表示中の本文を対象にし、判断はcore・語と方向はapplication | 受理 |
| [0024](0024-index-filter.md) | 全ノートの絞り込みは遅延して載せた本文をcoreで判定し、配置は同じdrawer_layoutに絞り込みを渡す | 受理 |
| [0025](0025-settings-file.md) | 設定はdata/settings.jsonの版1をnumberだけで始め、キーを足すたびに版を上げる | 受理 |
| [0026](0026-line-numbers.md) | 原文の行番号はcoreが論理行を数え、主窓が本文の左の空きに描く | 受理 |
| [0027](0027-failure-line-table.md) | 失敗の文言は値ごとの表から引き、表の網羅は字句検査（CNF-009）が守る | 受理 |
| [0028](0028-regex-replace.md) | 正規表現置換はOS同梱のICUをadaptersに閉じ、置換文字列の文法と組み立てはcoreが持つ | 受理 |
| [0029](0029-settings-theme-language-split.md) | 設定・テーマ・言語（#38）は4つの単位に分け、portを束ねてから文言の正本を1表に集め、版は効果のあるキーごとに上げる | 受理 |
| [0030](0030-ui-text-catalog.md) | 利用者に見える文言はcoreのui_textの表1か所からIDと言語で引き、句の中の語と数は置換子で埋め、置き場所を字句検査（CNF-010）で守る | 受理 |
| [0031](0031-theme-and-settings-surface.md) | テーマは3値の選択をsettings.jsonの版2に置き、OSの変更に主窓が追従し、編集中の再着色はTOMのUndo停止と変更印の退避で守る | 受理 |
| [0032](0032-languages.md) | 表示言語はui_textの表を3列にしてsettings.jsonの版3で選び、言語ごとのfaceはcoreの表から引き、訳し残しと列の欠落は機械で守る | 受理 |
| [0033](0033-vector-icons.md) | 閉じる・設定・折畳・選択の印は24のviewBoxの面のパスとしてuiに持ち、OS同梱のGDI+を型定義の無い自前の宣言で結んで既存のDCに直接塗る | 受理 |
| [0034](0034-agent-seats-by-job.md) | 背景席のモデル固定と1席1仕事（旧運用） | 置換（→ 0043） |
| [0035](0035-dialog-theme.md) | 名前入力面と失敗の箱はcomctl32 v5のままdialog_themeの1本の塗りでテーマに従い、失敗の箱はMessageBoxWをやめて同じ塗りの自前のモーダルにする | 受理 |
| [0036](0036-bundled-fonts.md) | 日本語・简体中文・欧文の書体を固定版でfonts/に同梱し、exeの隣からFR_PRIVATEで登録してui_fontの表で選ぶ | 受理 |
| [0037](0037-required-check-verdict.md) | 必須checkは判定jobにし、フルゲートが成功していないhead（Draftのskipped・cancelled）をfailureで止める | 受理 |
| [0038](0038-history-restore.md) | 現在のノートの履歴（1.md〜5.md）を一覧から選び、選んだ版の本文を編集中の本文へ流し込む（ファイルは触らず、保存は既存の経路） | 受理 |
| [0039](0039-note-trash-and-category-operations.md) | ノートの削除とカテゴリの作成／削除／改名は単位に分け、対象は行で名指しし、ファイルを真実・台帳を追随とし、消すものはOSのごみ箱へ送る | 受理 |
| [0040](0040-trash-note-via-recycle-bin.md) | ノートは専用のITransferSource::RecycleItemでOSのごみ箱へ送り、失敗しても完全削除へ進まない | 受理 |
| [0041](0041-category-rename-and-journal-kind.md) | 改名意図を閉じた種別に広げ、カテゴリと履歴と台帳を一つの記録から復旧する | 受理 |
| [0042](0042-bom-at-file-boundary.md) | BOMはファイル境界で一度だけ解釈し、本文のU+FEFFを編集・複製・保存・履歴で保持する | 受理 |
| [0043](0043-current-instructions-and-single-agent.md) | 単体実行を既定とし、現在の指示・状態と過去の記録を分ける | 受理 |
| [0044](0044-tests-at-completion-and-integration.md) | 有意味な対象テストを機能完成時、フルゲートを統合時へ集約する | 受理 |
| [0045](0045-single-version-and-verified-release-bundle.md) | CMakeの版からWindows資源と検証済み配布ZIPを作る | 受理 |
| [0046](0046-distinct-settings-dialog.md) | 設定は既存の採用経路を保ち、独立した中央の面として描く | 受理 |
| [0047](0047-three-layout-modes.md) | 一覧・両方・ノートを一つの状態で切り替え、一覧では窓幅も縮める | 受理 |
| [0048](0048-layout-controls-and-native-tooltips.md) | 表示3択を一群として描き、直接キーと標準tooltipを共通コマンドへ結ぶ | 受理 |
| [0049](0049-builtin-theme-catalog.md) | 固定配色を一つの表へ集め、125種類を設定から検索して選ぶ | 受理 |
| [0050](0050-unsaved-note-departure.md) | 無題から離れるときだけ保存しない選択を受け、移動先の準備後に置き換える | 受理 |
| [0051](0051-drawer-new-note.md) | ドロワーの新規入口は対象カテゴリを共通作成処理へ渡す | 受理 |
| [0052](0052-note-search-surface.md) | ノート内検索を本文上部へ置き、閉じる操作と配置を既存経路へ揃える | 受理 |
| [0053](0053-session-end-and-exit-contract.md) | OS終了は保存後に同意し、取消と入力停止を管理して最終破棄を共有する | 受理 |
| [0054](0054-checked-rich-edit-load.md) | RichEdit投入の完成を確認し、未完成本文の取得・置換・保存を拒否する | 受理 |
| [0055](0055-accessibility-and-system-contrast-scope.md) | 基本操作のUIA公開・OS高コントラスト・補助画面の公開を別の受理単位にする | 受理 |
| [0056](0056-ui-automation-provider-lifetime.md) | UIAをUIスレッドのCOM公開・native入力名の直接注釈・失効可能な行参照で構成する | 受理 |
| [0057](0057-system-contrast-snapshot.md) | 失敗と区別したOS外観snapshotを一つの実効paletteへ解決し、UI/RTFへ共有する | 受理 |
| [0058](0058-accessible-command-surfaces.md) | 補助面の候補・設定値・通知を既存UIA hostと操作状態から公開する | 受理 |
| [0059](0059-common-new-note-and-content-alignment.md) | 新規ノートを共通ヘッダーへ集約し、本文操作列を36pxの基準へ揃える | 受理 |
| [0065](0065-candidate-index-and-input-presentation.md) | 候補対応を所有者で共有し、入力後の描画をUIA通知待ちにしない | 受理 |
| [0066](0066-disabled-pane-theme-background.md) | 無効な本文の背景も実効テーマで描く | 受理 |
| [0067](0067-note-display-zoom.md) | 本文の倍率を一つのRichEdit表示状態として扱う | 受理 |
| [0068](0068-idle-index-preparation.md) | 初回検索の本文準備を入力待機中に一件ずつ進める | 受理 |
| [0069](0069-markdown-reading-density-and-code-surface.md) | 閲覧の密度とコード面を既存のRTFへ揃える | 受理 |
| [0070](0070-markdown-syntax-and-native-tables.md) | Markdownの基本構文と表を一つのRTF変換へ加える | 受理 |
| [0071](0071-ordered-markdown-containers.md) | 引用とリストの親子関係を一つの順序付きownerで解釈する | 受理 |
| [0072](0072-native-table-container-indent.md) | native表の字下げと残幅を既存container位置へ揃える | 受理 |
| [0073](0073-bounded-index-matching.md) | 全ノートの一致計算を同じengineの有限workで継続する | 受理 |
| [0074](0074-linear-index-matching.md) | 部分一致を保持して総比較workを線形に抑える | 受理 |
| [0075](0075-window-shell-controls-and-layout-chooser.md) | 窓操作を常設し、狭幅の表示選択を同じMENUへまとめる | 受理 |
| [0085](0085-lazy-markdown-images.md) | 原文を保ち、画像だけを遅延表示してZIPへ持ち出す | 受理 |
| [0098](0098-code-block-copy.md) | コードブロックのコピーは見出し行のリンクから、描画時に集めた原文を渡す | 受理 |
| [0099](0099-bare-url-links.md) | 囲まないURLを、決まった後のただの文字からGFMの規則でリンクにする（ADR0079の裸URLの一文を置換） | 受理 |
| [0104](0104-mermaid-state-diagram.md) | 状態遷移図はフローチャートの模型へ読み、既存の配置と描画を使う | 受理 |
| [0105](0105-mermaid-er-diagram.md) | ER図はフローチャートの模型へ読み、多重度は線のラベルの文字で示す | 受理 |
| [0106](0106-note-body-context-menu.md) | 本文の右クリックメニューはアプリのメニュー面で出し、編集は本文のキーと同じ経路で行う | 受理 |
| [0107](0107-mermaid-class-diagram.md) | クラス図はフローチャートの模型へ読み、UMLの印を矢印の種類として足す | 受理 |
| [0117](0117-refresh-ledgers-before-write.md) | 一覧（台帳）を書く直前に、ディスクの状態を読み直して合わせ、その上に1つの操作だけを当てる（ADR0007の決定4の一部とADR0090の限界を改める） | 受理（第1〜7段をすべて実装: ノートの台帳、カテゴリの台帳、改名、実ファイルの試験） |
| [0118](0118-open-note-by-link.md) | 指定したノートを開いて箇所を選ぶ入口（`nenefolio://`のリンク）。検証は中核の1か所、開く経路は既存の1本 | 受理（リンクを受けて開く側を実装: 検証・箇所探し・窓・起動の引数・動いている窓への受け渡し。クリックで開くためのMSIXの登録は実機の確認の後。依頼のファイルは#1070） |
| [0119](0119-watch-data-folder-and-open-requests.md) | dataフォルダの外からの変更を、スレッドを増やさずに見つけて読み直し、依頼のファイルで開く | 受理（未実装。読み直しの意図は枝にあり未統合） |
| [0120](0120-image-drop.md) | 画像をドラッグ＆ドロップで取り込み、画像のMarkdownを書く（ADR0085の「取り込みしない」を改める） | 受理（未実装。中核とアダプタの製品側は枝にあり未統合） |
| [0123](0123-collapse-note-header.md) | ノートの上部を、山形の釦で細い1行に畳む（状態は設定の版8に覚える） | 受理 |
| [0124](0124-os-typed-callback-parameters.md) | OS が型で決めるコールバックの引数の数は、C-012 の上限の外にする（WVR-0001・0002 を置き換え） | 受理 |
| [0125](0125-reveal-in-explorer.md) | 左の欄の右クリックから、ノートのファイルとカテゴリのフォルダーをエクスプローラーで見せる | 受理 |
| [0126](0126-view-motions.md) | 閲覧の本文を、Vim 風の文字のキーで動く（hjkl・w/b・0/$・gg/G・d/u・H/M/L・zt/zz/zb・{/}・数の前置き） | 受理 |
| [0127](0127-line-number-jump.md) | 行番号で移動する（`:行番号`・`数G`）。行は原文の行で、閲覧では対応表から段落を引く | 受理 |
| [0128](0128-jump-labels.md) | 閲覧の本文で、見えている所へ札で跳ぶ（`s`。行の札、次に語の札。塗りの札） | 受理 |
| [0129](0129-caret-motion-and-sparks.md) | キャレットの動き（尾を引く四角形）と打ったときの粒。形は NeNeNib と同じで、本文の上に重ねる子窓に描く。設定は版 9 の 3 つ | 受理 |
| [0131](0131-history-preview.md) | 履歴の面に、選んでいる版のプレビューを並べる。はじめは今との違い、Tab でその版の全文。色はテーマから導く | 受理 |
| [0132](0132-bookmarks.md) | ブックマークはノートの中の場所（カテゴリ・ノート・行）を指し、`data/bookmarks.json` の 1 つの一覧に持つ。名前変更・移動・ごみ箱に付いて行く | 受理 |
| [0133](0133-reopen-last-note.md) | 閉じたときに開いていたノートを PC ごとのファイル（依頼のファイルと同じ形）に覚え、次の起動で既存の「開く」道から開く。開けなければ黙って今までどおり | 受理 |
| [0134](0134-back-and-forward.md) | たどった所（ノートと行）を動いている間だけ覚え、戻る・進むは既存の 1 本の切り替えで移る | 受理 |
| [0135](0135-tag-surfaces-in-place.md) | タグの 3 つの仕事を、対象のそばの別々の形にする（付ける＝ノートの頭の札の列／絞る＝左の欄のそばに暗幕なし／整理＝広い表）。実装は段ごと | 受理 |
| [0136](0136-fullscreen.md) | 全画面（F11・Alt+Enter）は主窓が動いている間だけ持つ。上の帯は隠して上端で出す。Esc では抜けず、次の起動に持ち越さない | 受理 |
| [0137](0137-task-notes.md) | タスクは「タスクの一覧」の印（front matter の `tasks: true`）を付けたノートの行。状態は進行中・保留・完了、日付は `@…`。予定の面とアーカイブはそこから導く | 受理 |
| [0130](0130-history-row-times.md) | 履歴の一覧に、各版が保存された時刻を出す。時刻は履歴のファイルから引き、分からない版は「より前」（ADR 0038 の決定 8 を置換） | 受理 |
| [0122](0122-sidebar-header-redesign.md) | 左の欄の上の部分を、検索の枠1つと重ねて効く絞り込みの札に作り直す（段に分ける。1段目は畳む印を行の左へ） | 受理（1段目と、2段目の見出しの数の単位を実装。数の説明と読み上げ・札・解除・検索の範囲は未実装） |
| [0121](0121-markdown-follows-the-spec.md) | Markdownの読みは仕様（CommonMark）に準拠するのが基本で、外すときは理由を書いたFolioの決まりにする | 受理 |
| [0116](0116-reading-view-source-map.md) | 閲覧の段落と原文の行の対応は、描画と同じ一巡で記録し、閲覧欄の段落の記号の数で照らす | 受理 |
| [0115](0115-mermaid-gantt.md) | ガントは作業を節点、区分を群、目盛りを模型の欄として持ち、日付は整数の暦で解いて今日を読まない | 受理 |
| [0114](0114-heading-marks-and-outline.md) | 見出しの階層は段落のスタイルで渡し、閲覧欄が段落を読んで索引にする。欄の開閉は設定の版 10 に覚える（2026-12-19 の補正・#1512） | 受理 |
| [0113](0113-definition-list.md) | 定義リストは用語をリンクの色、説明を左罫線だけの1セルの行で描く | 受理 |
| [0112](0112-mermaid-pie-chart.md) | 円グラフは扇を節点として持ち、角度は整数で渡し、色はアクセント色の濃淡にする | 受理 |
| [0111](0111-move-note-to-category-picker.md) | ノートのカテゴリ移動は、移動先を選ぶ面を開き、既存の移動へ合流する | 受理 |
| [0110](0110-finder-mode-keys-and-two-opens.md) | 「ノートを探す」の名前/本文は←→とAlt+←→で切り替え、Enterは読む・Ctrl+Enterは直す | 受理 |
| [0109](0109-finder-typing-keys-and-wrapped-preview.md) | 「ノートを探す」は入力欄のまま候補を選び、原文previewは折り返す | 受理 |
| [0108](0108-window-placement.md) | 起動時の窓の位置と大きさは、PCごとの別ファイルに持ち、使えない値は初期値へ戻す | 受理 |
| [0103](0103-footnotes.md) | 脚注は定義の表へ記録し、初めて参照された順の番号で文書の最後にまとめる | 受理 |
| [0102](0102-reference-images.md) | 画像の参照形式は定義の行を既存の画像の経路へ渡す（ADR0101の画像の一文を置換） | 受理 |
| [0101](0101-reference-links.md) | 参照形式のリンクは描画の前に定義の表を作り、ただの括弧の対から引く | 受理 |
| [0100](0100-web-link-instruction-scheme-case.md) | Webリンクのfield命令はschemeを大文字で書き、URIは小文字のschemeで持つ（ADR0079のautoURLの色の一文を置換） | 受理 |
