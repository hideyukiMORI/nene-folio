# 開発ワークフロー — NeNe Folio

> Status: normative（規範）/ 2026-09-09 初版

ワークフローは制約系の一部である。**追跡可能な手順の外で作られた技術的に正しいパッチは、未完成である。**

---

## 1. 作業の単位

production コード・ビルド・依存・方針・利用者向けドキュメントの変更は、すべて 1 つの焦点を持つ Issue から始める。Issue には次を書く。

- 問題と根拠
- 意図する結果
- 影響する規則 ID とモジュール
- 受け入れ条件
- 検証の計画
- **やらないこと**

読み取りだけで、リポジトリを変更しない調査は Issue 無しで行ってよい。

---

## 2. 標準の流れ

1. 焦点を持つ Issue を 1 つ作る／選ぶ
2. 正本のドキュメントと関係する ADR・waiver を読む
3. **編集の前に**正典の実装経路を特定する
4. 最新の `main` からブランチを切る
5. 設計そのものを変えるなら、**先に**方針文書か ADR を変える
6. 最小で完結する変更を実装する
7. 受け入れ条件を確認する既存テストを選び、不足する場合だけ追加／更新する（QLT-008）
8. 一区切りの実装と影響した規則IDの自己レビューが揃ったら、変更と直接影響する境界の対象検証をまとめる（QLT-012）
9. PR を **draft** で出す
10. head・タイトル・本文を確定する。Ready前のローカルフルゲートは一律必須にせず、最終headの必須CIで同じ `pwsh -NoProfile -File ./eng/check.ps1` を通す
11. 必須ゲートが通ってから squash merge する。統合の手順は `tools/merge-pr.ps1 -Number N -Subject "…"` の 1 本で行う（字面検査 → Ready → CI 待ち → squash merge → main の ff → 統合した枝の作業木の整理）
12. 統合・必要反映・恒久成果物の収載を確認して追加作業木と不要な一時物を整理する。ブランチと commit は保持する（hide の 2026-10-04 指定）
    - 統合した枝の追加作業木は、統合の道具が消す（#1538）。結果の JSON の `worktrees` で、消えたか・残った理由を読む。
    - 道具が消すのは、未コミットの変更と追跡していないファイルが無く、先頭が統合した head と同じで、locked でない作業木だけ（強制なし。無視されるファイルは数えない。結合点は結び目だけを外し、指す先は残す）。残ったものは理由を見て、人が判断する。
    - 区切りには `pwsh -NoProfile -File ./tools/list-merged-worktrees.ps1` で、統合済みなのに残っている作業木を数える（読むだけ。`count` が 0 なら残りは無い）。
    - 道具が消さないもの: 構築・試験の出力の置き場（`outputs`）、一時物、証跡。これは今までどおり席が整理する。

統合ツールは枝の削除オプションを渡さず、GitHub の `delete_branch_on_merge` も `false` とする。
追加作業木を手で削除する前には、絶対パス・取込状態・未保存／未追跡／無視ファイル・唯一の成果物・稼働参照・リンクを確認する。
統合の道具は、無視されるファイル（`build`・`out`・ログなど）を作り直せる出力として扱い、確かめずに作業木ごと消す。そこにしか無い証跡は、統合の前に D の置き場へ移す。

検証の規範は[QLT-008 / QLT-012](QUALITY_GATES.md)、判断の根拠は[ADR0044](adr/0044-tests-at-completion-and-integration.md)。実行時点を次にまとめる。

| 時点 | 行うこと |
| --- | --- |
| 編集中 | 原則として起動しない。修正前redや実装判断に必要な最小診断だけ、理由を記録して行う |
| 機能の一区切りの完成時 | 自己レビュー後に変更境界の対象検証をまとめ、入力・コマンド・結果・環境・範囲・証跡を残す |
| 統合時 | head・タイトル・本文を確定してReadyにし、最終headの必須CI成功を待つ |
| 担当交代・レビュー・push・merge | 関係入力が不変なら対象検証結果を再利用する |

Ready後のhead変更は先にDraftへ戻してまとめる。CI結果はPR Checksと外部証跡に残し、結果追記だけの本文編集でCIを再起動しない。
文書変更は差分・参照・関係する規約検査、ツール変更はそのツールの確認をローカルでまとめる。文書PRの必須CIも維持する。

統合ツールが今回Readyを送った後の確定failure/cancelledは、その場で停止して原因を確認する（#769）。
Ready前の既存check-suiteを取得して除外し、10秒の時計許容内にある旧Draft結果も今回の成否へ流用しない。取得失敗時はReady/Undo前に停止する。
同じ失敗をReady再送で再実行しない。由来が不明な既存Ready結果の一回再同期、未起動時の既存再送と必須CI成功条件は維持する。
[機械確認と限界](quality/2026-11-06-merge-ready-failure.md)を参照する。

### 対象実行の記録

対象検証や途中診断の記録には `tools/record-run.py` を使う。明示した既存コマンドを実行し、
指定入力の実行前snapshot、指定成果物の終了時snapshot、raw stdout/stderrと終了値を同じ新規directoryへ保存する。
#422で途中exe/inputの同名上書きが起きたため、#424で既存run-dirへの再実行を子起動前に拒否する経路を設けた。
Python標準libraryだけを使い、テストの意味・対象範囲・再実行判断・必須CIは変えない。

```powershell
python -B tools/record-run.py --run-dir D:/NeNeFolio/outputs/424-run-record/attempt-01 --cwd C:/Users/info/WORKS/NeNeFolio --input C:/Users/info/WORKS/NeNeFolio/tools/record-run.py -- python -B tools/record-run.py --help
```

run-dirは未作成の絶対pathで、親directoryを先に用意する。cwd・input・artifactも絶対pathを使う。
`--input` は実行前のsource/test/config/exe等、`--artifact` は終了後に保管するbuild生成exe等を繰り返し指定する。
入力が多い場合は `--input-list ABS_JSON` を一回指定する。JSONはUTF-8（BOM可）の絶対file pathの文字列配列で、
同時に指定した直接`--input`の順序、その後に一覧内の順序で展開する。一覧自身を先頭inputとして自動収載する。
たとえば`D:/NeNeFolio/outputs/432-run-record-input-list/inputs.json`へ次を保存し、親directoryが存在する新run-dirを指定する。

```json
[
  "C:/Users/info/WORKS/NeNeFolio/tools/record-run.py",
  "C:/Users/info/WORKS/NeNeFolio/tests/conformance/test_run_record.py"
]
```

```powershell
python -B tools/record-run.py --run-dir D:/NeNeFolio/outputs/432-run-record-input-list/attempt-01 --cwd C:/Users/info/WORKS/NeNeFolio --input-list D:/NeNeFolio/outputs/432-run-record-input-list/inputs.json -- python -B tools/record-run.py --help
```

#430の739入力/62518文字の外側argvが起動前に失敗したため、#432でこの入口を既存のsnapshot/実行処理へ加えた。
空配列は一覧自身だけを記録し、重複pathの既存許容は維持する。複数の一覧指定、不正UTF-8/JSON、非配列、文字列以外、
相対path/NULはrun-dir作成・子起動前に拒否する。glob・再帰・環境展開・shell評価はせず、子の`--`以降のargvを解釈しない。
子argv自体やartifact列のOS長さ制限を解消するものではない。

一覧は一度読んだbytesを解析し、そのbytesを同じchunk-copy/hash処理でsnapshotする。解析後に原一覧が変化しても、
新しいbytesを解析元として成功記録しない。validationで非file等を拒否した場合は従来どおりrun/resultがなく、bytesの保存も保証しない。
snapshotまで進んだ場合は解析bytesを保存してから原fileを照合し、変更/消失/読込失敗なら子を起動せず記録失敗にする。
子終了後の一覧も既存inputと同じ再照合を行う。詳細と境界確認は[品質記録](quality/2026-10-29-run-record-input-list.md)を参照する。

環境変数・ノート・未指定依存は自動収集しない。機微な値をargvや指定ファイルへ入れない。
artifactは終了時に存在したbytesの記録であり、そのコマンドが生成した証明ではない。

`run.json` は開始情報、`result.json` は完了情報、`stdout.log` / `stderr.log` はraw出力。
完了情報は子の終了値と記録側の終了値を分け、入力変化・起動失敗・記録失敗を成功扱いしない。
resultが欠落または破損した試行は未完了であり、終了値だけから成功を認定しない。
失敗時も部分記録を残し、再実行には新しいrun-dirを使う。入力選定の十分性、記録間に変化して戻った入力、
snapshot後から子起動までの外部改変や実行中の外部環境までは自動保証しない。必要な環境条件と対象範囲はQLT-012に従い別途記録する。
保全・整理は本節の完了時手順に従い、このツールは既存成果物を削除しない。

---

## 3. ブランチとコミット

Issue・ブランチ・コミット・PR の形は [COMMIT_CONVENTIONS.md](COMMIT_CONVENTIONS.md)（GIT-001〜004）だけが定める。ここには複製しない。
1 つの PR にアーキテクチャ移行・無関係な整理・依存更新・機能追加を混ぜない。

---

## 4. 決定の記録（ADR）

### ADR が要るもの

- 憲章規則・依存方向の変更
- モジュール境界・状態の所有者・隔離区画の変更
- 公開 API の変更
- 保存形式の方針
- 合成／DI の方針
- 並行性・スレッドモデル
- 整形器・静的解析器・テスト枠組み・主要なビルドプラグインの変更
- 対応プラットフォームの変更
- 品質ゲートの重大度・閾値・除外の変更（QLT-010）
- 実行時依存の追加

### ADR が要らないもの

- 承認済みの境界の内側に閉じた実装の詳細
- 文書化された振る舞いを回復するだけの不具合修正
- 方針を変えないテストとドキュメント
- 契約に影響しない小さな依存更新
- **ゲートを強める変更**（弱める変更だけが ADR 事項）

---

## 5. 規則を変える手順

MUST / MUST NOT を変えるには次がそろう必要がある。

1. 矛盾と根拠を書いた Issue
2. 受理された ADR
3. 正本ドキュメントの更新
4. 強制（ゲート）の更新
5. コードの移行
6. **旧経路が拒否されることを示す回帰テスト**

これらは同時に入るのが原則である。段階移行が避けられないときは、期限付きの waiver を作って二重状態を明示する。

`V2` / `Legacy` / `New` / `Alternative` という名の並行実装を作らない。2 つの経路を保つ feature flag には期限と撤去の証明を持つ ADR が要る。

---

## 6. 依存の方針

新しい実行時依存を受け入れるのは、次がすべて満たされるときだけである。

- その機能が具体的にいま必要である
- 自前で書くほうが危険か、保守しにくい
- ライセンスと保守状況が受け入れられる
- 正しい境界の裏に隔離できる
- 版が固定でき再現可能である（QLT-011）
- ADR がある

**便利だから、は理由にならない。**

---

## 7. PR に書くこと

```text
Issue:
目的:
使った正典経路:
規則 ID:
振る舞い・スキーマの変更:
検証（実行したコマンドと結果）:
Waivers: none | WVR-NNNN
残るリスク:
```

レビューは次を拒否する。

- 既存の意味に対する第 2 の経路
- 所有者の書かれていない状態
- 弱められた／飛ばされたゲート
- 範囲の広い抑制
- アダプタ固有の業務ロジック
- 「将来使うかもしれない」公開 API
- 機能変更に紛れ込んだ無関係な整理

---

## 8. ドキュメントの方針

重要な決定を、チャット・Issue のコメント・コミットメッセージ・AI との会話ログだけに残さない。

- 長生きする不変条件 → 正本ドキュメント
- 判断とトレードオフ → ADR
- 一時的な逸脱 → waiver
- いまのタスク状態 → Issue / PR（`docs/todo/current.md` は要約）。要約は現在の到達点・未確認事項・次の判断条件に置き換える。
  完了済みの履歴や機能一覧を現在欄に積み上げず、日報・引き継ぎ・README・仕様へ参照を置く。
- メモリ → 正本への短い参照。現在の指示の代わりにせず、古い状態や許可を複製しない（ADR0043）
- その日の到達点と実測 → `docs/reports/YYYY-MM-DD.md`（日報）。次の人が再開するための状態 → `docs/handoffs/YYYY-MM-DD.md`（引き継ぎ書）。
  **日付は実時計から取る**（`Get-Date` か直前のコミットの時刻）。前の文書の日付を 1 日進めて名付けない。同じ日の 2 回目以降のセッションは同じファイルに節を足す
  （2026-09-22 夜からの 3 日分のずれは Issue #147 で直した。[正誤表](reports/ERRATA.md)）
- コードのコメント → その場の非自明な理由（方針そのものは書かない）

設定ファイルとドキュメントが食い違ったら、**ドキュメントが決定の記録**である。ただし両方がそろうまで merge は止める。

**事故が起きたら、直すだけでなく再発を機械で塞ぐ規則を足し、Issue 番号と実測を規則本文に残す。**

---

## 9. リリース

製品の版入力は **CMakeLists.txt の project(... VERSION)** だけとする。設定画面・manifest・VERSIONINFO・配布物名はビルドがそこから導出し、
2 か所目に手で書かない。配布物の正規生成経路は次の 1 本である。

```powershell
pwsh -NoProfile -File ./eng/package-release.ps1 `
  -WorkDirectory D:/NeNeFolio/outputs/release-work `
  -OutputDirectory D:/NeNeFolio/outputs/release
```

両ディレクトリはcheckoutの外にある未作成の絶対パスを指定する。既存・重複・包含・reparse point経由のパスは拒否し、
既存の出力やdataを削除しない。親ディレクトリは先に用意し、再実行は新しい名前を使う。
作業先は成功・失敗とも確認用に残り、完了後に§2の確認で整理する。

固定toolchainで **単一ゲートとは別のRelease build** を作り、実exeのAMD64、宣言されたOS DLLだけのimport、
固定/文字列版、埋め込みmanifest、同梱ファイル集合、書体のサイズ/hash/licenseを検査する。
ZIPの内容と展開結果を照合してから出力先へ`NeNeFolio-<version>-win-x64.zip`と`SHA256SUMS`を公開する。
ZIP内は同名の製品フォルダ一つで、その中は`NeNeFolio.exe`、`README.txt`、`LICENSE`、`fonts/`。
同梱一覧は`eng/release-layout.json`、書体とそのlicenseは`fonts/manifest.json`から導出し、dataや開発用生成物を含めない。
版のWindows表現は不足成分を0で補った4成分とする。実装判断は[ADR0045](adr/0045-single-version-and-verified-release-bundle.md)。

配布コマンドでDebugのフルゲートを繰り返さない。**この成果物検査はPR最終HEADの必須CIの代わりではない。**
検査器の反例は単一ゲートへ結び、完成候補の配布生成・dataなし起動・設定の版表示は変更した境界として確認する（QLT-012）。

公開の依頼を受けたら、squash統合後のcleanな`main`から同じコマンドで作り、短い実機起動を確認してから
`v<version>` の tag と同名 Release へ配布物と `SHA256SUMS` を添付する。公開後に再ダウンロードして照合する。
MSIX出力は#484/ADR0080で同じ入口へ追加した。`-Format Msix`を付けると、同一Release buildとpayload検証を使い、
登録済みStore identity・版・PNGと、固定SDKのMakePRIが生成したresources.priを含め、MakeAppxで作成/展開する。
PRIの全画像候補/qualifierと生成bytes、全ファイルとSHA256 block mapを照合し、
`NeNeFolio-<version>-win-x64.msix`と`SHA256SUMS`を新出力先へ置く。
版の先頭は1以上、4成分目は0を要求する。identity/PNG一覧は`eng/msix.json`、画像原本は`packaging/windows/`。
MSIXだけは保存先に合う`README-msix.txt`を`README.txt`として同梱する。
追加SDKのdirectory版とMakeAppx/MakePRIの実file版は`eng/tool-versions.json`で固定し、ZIPや通常buildには要求しない。
MSIXは未署名の候補であり、生成コマンドは証明書の信頼登録・インストール・Storeへの送信を行わない。
実インストール/更新/アンインストール/WACKとStore申請は別段階として記録する。独自自動更新は対象外。

実機で見るときは [`tools/prepare-real-machine.ps1`](../tools/prepare-real-machine.ps1) で main を進めてビルドする（起動は別の 1 行）。
対象の `build/NeNeFolio.exe` が起動中なら、本文を保存して閉じてから実行する。ツールは対象の起動中や実行パスの確認不能を理由付きで拒否し、アプリを終了しない。別 checkout の同名アプリは操作しない（#217）。
設計席が枝の exe を自分で動かして絵を撮るときは、キーは [`tools/post-keys.ps1`](../tools/post-keys.ps1)（`PostMessage`・`-TargetPid`）、
絵は [`tools/capture-window.ps1`](../tools/capture-window.ps1)（`PrintWindow`・DPI 対応・`-TargetPid`）で、hide の実機とは PID で区別する。
`SetForegroundWindow` / `SendKeys` と、席が作った DPI 非対応の写し（`out/agents/*/capwin.ps1`）は使わない
（125% の画面では窓の右と下の 20% が黙って切れる。#151 / #156）。

実行ファイルは`/MT`で静的に結ぶ。配布検査のOS DLL許可集合は`eng/architecture.json`のplatformLibrariesから導出し、
`VCRUNTIME` / `UCRTBASE` / `MSVCP`などの外部ランタイムを含む宣言外importを拒否する。

---

## 10. エージェントの運用

正本の判断は [ADR 0043](adr/0043-current-instructions-and-single-agent.md)。ADR0034の固定モデル分担は置換済み。

- 調査・設計・実装・検証は現在の対話席が直接行う。必要な独立レビューだけ、読み取り専用で依頼する。
  hideが対象プロジェクトまたは現在の作業に明示した分担は指定範囲で優先し、他案件や次の作業へ広げない。
- 委任が必要な場合は[指示書テンプレート](IMPL_SEAT_BRIEF_TEMPLATE.md)を参考に、目的・受け入れ条件・
  指示の適用範囲・読取/編集範囲・対象検証・成果物を明確にする。モデル名・工程ごとの新規席・報告行数を一律に固定しない。
  対話席が実出力を確認して受理し、使った席の仕事・モデル・成果物を日報に記録する。
- 現在状態は `docs/todo/current.md`、履歴は日付付きの日報・引き継ぎへ。古い停止・自走・全権委譲・merge許可だけを
  新しい作業の根拠にしない。現在の依頼に含まれる仕事は、検証・必要反映・整理まで完了させる。
- 文書と道具出力は必要な範囲だけ読む。長いログはファイルに保存し、判断に必要な結果と失敗箇所を確認する。
  検証の実行時点・直接影響する境界・成功済み結果の再利用・必須CIはQLT-008 / QLT-012と§2に従う。
- 追加作業木は `D:/NeNeFolio/worktrees/<issue>-<名前>`、報告・ログは `D:/NeNeFolio/agents/<issue>-<仕事>/`。
  測定/設計の絵は `D:/NeNeFolio/design/`、実機の絵は `D:/NeNeFolio/check/`。Dが使えなければCへ代替しない。
  編集先は絶対パスで確定し、本体mainと他の作業木へ誤って書かない。完了後は§2の確認で整理し、枝とcommitを保持する。
  旧C側41作業木とD側`210-rename-state`は2026-10-17に取込/変更/稼働参照を確認し、証跡収載後に整理済み（#321の品質記録）。
- 繰り返しの手作業は既存の `tools/` を先に探す。自動化を足すのは具体的な効果がある場合に限り、
  既存の品質ゲートを弱めたり、同じ意味の別経路を増やしたりしない。

### アプリアイコンの再生成（#533 / ADR0088）

`packaging/windows/app-icon.svg`を唯一の図案原本とする。`eng/windows-icons.json`の寸法・名前と固定rendererを使い、
`pwsh -NoProfile -File packaging/windows/render-icons.ps1 -OutputDirectory D:/NeNeFolio/outputs/icon-assets-<task-id> -Chrome <absolute-chrome.exe>`
で未作成のrepo外出力へ生成する。透明なsheet上に各サイズのSVGを描き、同寸切出ししてPNG/ICOへ派生させる。
PNG/ICOと明暗・小サイズの外観を確認し、出力msix.jsonの宣言画像・ICO・metadataを同時に収載する。
図形の手描きコピーやサイズ別の別原本を増やさない。生成失敗の出力は診断用に残す。
通常buildとCIはrendererを要求せず、追跡済み資産/hash・native resourceを既存release proofで検査する。
rendererを更新する場合は版とbinary hashを明示更新し、再生成・外観・対象検証を行う。
