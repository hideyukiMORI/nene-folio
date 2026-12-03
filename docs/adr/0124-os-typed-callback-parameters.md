# ADR 0124: OS が型で決めるコールバックの引数の数は、C-012 の上限の外にする

Status: accepted / 2026-12-04 / Issue #1320（hideの判断: 2026-12-04、選ぶ形で聞いて「ADRで恒久の例外に」）

## 背景

C-012 は関数の引数を 4 つまでにする（clang-tidy `readability-function-size.ParameterThreshold`）。
ところが、Windows に渡すコールバックの中には、引数の数を OS の型が決めているものがある。

- WinHTTP の状態の知らせ `WINHTTP_STATUS_CALLBACK`（5 引数。`src/adapters/win32/image_download.c#status_callback`。ADR 0085）
- RichEdit の `IRichEditOleCallback` の `QueryAcceptData`（`this` を含めて 6）と `GetContextMenu`（同じく 5）（`src/ui/win32/note_pane_ole.c#ole_accept`・`#ole_menu`。ADR 0120）

引数の少ない関数を型へ cast して渡すのは ABI 違反（C では未定義の動作）で、こちらで減らす手は無い。
これまでは期限付きの例外（[WVR-0001](../waivers/WVR-0001-winhttp-callback-abi.md)・[WVR-0002](../waivers/WVR-0002-richedit-ole-callback-abi.md)）で抑制していた。
解除の条件は「OS の型の引数だけを検査の外にできる方法を評価し、同じ行数・ネストの検査を保って置き換える」だった。

WVR-0001 は 2026-12-02 に期限が切れ、main の全検査が CNF-004 で落ちた（2026-12-04 に見つけた）。
OS の型は変わらないので、期限を延ばしても、同じ評価を繰り返すだけになる。

### 抑制で一緒に外れていたもの

`NOLINTNEXTLINE(readability-function-size)` は、同じ検査の行数（60）とネスト（3）の診断も黙らせる。
例外の台帳は「60 行・ネスト 3 以内に保つ」と書いて、人の目で守っていた。

### 確かめたこと（2026-12-04、LLVM 19.1.5 の clang-tidy）

`google-readability-function-size` は `readability-function-size` の別名の検査で、閾値を別に持つ。
NOLINT は検査の名前で効くので、本体を抑制しても別名は抑制されない。
試料（5 引数・ネスト 4・9 行の関数に `NOLINTNEXTLINE(readability-function-size)`）で、別名だけを `LineThreshold: 5`・`ParameterThreshold: none` にすると、
別名が行数とネストで落とし、引数の数は誰も報告しないことを確かめた（D:/NeNeFolio/temp/20261204/tidy-alias/）。
`ParameterThreshold: none` も受け付ける（`--dump-config` の既定の表記と同じ）。

## 決定

1. **OS の型が引数の数を決めているコールバックの定義に限り、引数の数を C-012 の上限の外にする。** 外れるのは引数の数だけで、行数 60・ネスト 3・認知的複雑度 10 はそのまま守る。
2. **行数とネストは、別名の検査で機械に残す。** `.clang-tidy` で `google-readability-function-size` を有効にし、`LineThreshold`・`NestingThreshold` を本体と同じ値に、`ParameterThreshold` を `none` にする。ふつうの関数では、二つの検査が同じ行数・ネストを見る（落ちたときに 2 つ並ぶことがある）。
3. **抑制の書き方は 1 つ**: 定義の直前に `// ABI: <型名>` と `// NOLINTNEXTLINE(readability-function-size)` の 2 行。抑制する検査は `readability-function-size` だけ（ほかの検査名を並べない）。
4. **型名は表にあるものだけ**（`eng/conformance-rules.json` の `abiCallbacks.types`。いまは `WINHTTP_STATUS_CALLBACK` と `IRichEditOleCallbackVtbl`）。新しい OS の型を足すのは、その型が引数の数を決めていることを PR で示してから。**自分で作った型を表に入れない**（それは引数の上限を外す抜け道になる）。
5. **型名は、同じファイルのコードで使われていなければならない**（関数をその型の変数や表へ入れて、署名をコンパイラに照合させる）。WinHTTP は `WINHTTP_STATUS_CALLBACK callback = status_callback;` を足した。RichEdit は `IRichEditOleCallbackVtbl` の表の初期化がそれに当たる。
6. **機械の検査（CNF-003）**: `eng/conformance.py` が、`// ABI:` の行の型名が表にあること・コードで使われていること・抑制が `readability-function-size` だけであることを見る。`.clang-tidy` に別名の検査があり、`LineThreshold`・`NestingThreshold` が本体と同じで、`ParameterThreshold` が `none` であることも見る。
7. **WVR-0001・WVR-0002 は `removed` にする**（この ADR が置き換える）。例外の台帳の仕組み（C-015・CNF-003・CNF-004）は、ほかの抑制にはそのまま効く。

## 採らなかった案

- 期限を延ばして例外を更新する（「検査を強めて更新」）: hideが ADR を選んだ。OS の型は変わらず、期限ごとに同じ評価を繰り返すだけになる。
- コールバックを使わない作りに書き直す（WinHTTP なら COM の `IWinHttpRequest` など）: 通信・取り消し・期限の作りを変える大きな変更で、RichEdit 側には代わりが無い（WVR-0002 の「却下した代替案」）。
- 引数の上限そのものを 5 や 6 に上げる: OS の型と関係の無い関数まで緩む。
- 引数の少ない関数を cast して渡す・マクロで定義を包んで検査の目から外す: ABI 違反か、検査を弱めること（QLT-010）。

## 検証

- `tests/conformance/test_conformance.py`: `// ABI:` の正例（表の型・コードで使用・抑制は 1 つ）と負例（表に無い型／コードで使っていない型／ほかの検査名も並べた抑制／`// ABI:` も `// Waiver:` も無い抑制）、`.clang-tidy` の別名の検査の正例と負例（無い・行数が違う・引数の上限が `none` でない）。
- `pwsh -NoProfile -File ./eng/check.ps1`（clang-tidy が別名の検査で全ファイルを見る）。

## 残していること

- 「型名がコードで使われている」は字句の検査で、その型の変数へ入れた関数が、抑制した関数そのものかまでは見ていない（レビューで見る）。
- 別名の検査は clang-tidy の版に依る。版を上げるときは、`--dump-config` で別名の閾値が効いていることを確かめる。
