# 最大化でタスクバーが消える欠陥の測定と直し — #1400

## 範囲

主窓を最大化するとタスクバーが消える（hide の報告 2026-12-05。「ずっと前からあるよ」）。
直しは `src/ui/win32/folio_window.c` の `WM_GETMINMAXINFO` と、窓に付ける印 1 つ。判断は [ADR 0011 の 2026-12-07 の補正](../adr/0011-frameless-client-min-size-and-breadcrumb-ellipsis.md)。

## 測り方

道具: D:/NeNeFolio/agents/1400-maximize-taskbar/measure-maximize.ps1（席が書いた PowerShell。リポジトリには入れていない）。

- 実デスクトップで exe を立ち上げ、`WM_SYSCOMMAND`（`SC_MAXIMIZE`）を `PostMessage` で送り、2 秒後に読む。そのあと `SC_RESTORE`、`WM_CLOSE`。
- 読むもの: 窓の矩形（`GetWindowRect`）、client の画面上の矩形、モニターと作業領域（`GetMonitorInfoW`）、窓が前面か（`GetForegroundWindow`）、タスクバー（`Shell_TrayWnd`）が最前面の印（`WS_EX_TOPMOST`）を持つか、タスクバーの中央の点にある窓のクラス名（`WindowFromPoint`）。
- 道具は DPI をモニターごとに扱う（`SetProcessDpiAwarenessContext(-4)`）。窓を前面に出す操作（`SetForegroundWindow`・`SendKeys`）は使っていない。前面になるかどうかは OS 任せ。
- 環境: 3840×2160 のモニター 1 台、タスクバーは下に 60 px、自動で隠さない設定。hide は不在で、画面に窓が数秒出る。

## 結果

| 回 | exe | 前面 | 最大化した窓の矩形 | client | タスクバーが最前面 | タスクバーの中央の窓 |
| --- | --- | --- | --- | --- | --- | --- |
| 直す前 1 | main `c4bb4c7` 相当（確認用の枝の構築） | いいえ | (-8, -8)-(3848, 2168) | (0, 0)-(3840, 2100) | はい | Shell_TrayWnd |
| 直す前 2 | 同じ | はい | (-8, -8)-(3848, 2168) | (0, 0)-(3840, 2100) | **いいえ** | **NeNeFolioWindow** |
| 直した後 | `fix/1400-maximize-keeps-taskbar` | はい | (-8, -8)-(3848, 2108) | (0, 0)-(3840, 2100) | はい | Shell_TrayWnd |

- 直す前は、最大化した窓の矩形がモニター全体（＋枠 8 px）を覆う。窓が前面になると、タスクバーは最前面から外れ、タスクバーの場所の点は主窓のものになる（＝タスクバーが隠れる）。前面でない回は隠れない。
- 直した後は、窓の下端が作業領域の下端＋枠 8 px（2108）で止まり、前面でもタスクバーは最前面のまま。client は前後で同じ。
- 元の大きさへ戻したときの矩形は、前後とも最大化の前と同じ。
- 生の数字と、画面の下 160 px の写しは D:/NeNeFolio/agents/1400-maximize-taskbar/（`1400-before.json`・`1400-before-2.json`・`1400-after.json` と同名の png）。

## 試験

- `tests/win32/image_status_tests.c` の `maximize_keeps_taskbar`（`layout_edit_native` が流す）: `WM_GETMINMAXINFO` へ、OS が入れる形の値（左上が枠ぶん外）を渡し、返った位置と大きさが「作業領域＋枠」であること、最小の大きさも今までどおり答えること、印 `NonRudeHWND` が付いていることを求める。
- 試験の desktop にはタスクバーが無く、作業領域がモニター全体と同じになる。試験が見るのは計算の式で、タスクバーが見えたままかは上の測定と hide の実機で見る。
- 直しを外した構築（`limit_size` から最大化の矩形の計算を呼ばない）では、この試験は「the maximized size is the work area plus the frame on both sides」で落ちる（2026-12-07。D:/NeNeFolio/temp/20261207/1400-mut-ctest.log）。戻した構築で通る。

## 確かめ（手元。ほかの席と端末を分け合うので、対象だけ）

- `python eng/conformance.py`: 0 violation。
- 変えた `.c` に `clang-format --dry-run --Werror`: 差なし。
- 構築（Debug、`--parallel 4`）。
- 実窓の試験を 1 本ずつ: `layout_edit_native`（新しい試験を含む）、`image_status`、`window_place_native`（最大化の位置の記録と復元）。どれも通過。
- 全部の試験と残りの検査（symbols・coverage・prove-gates・test-release）は、最後の head の必須 CI に任せる（QLT-012）。

## 確かめられていないこと

- タスクバーを自動で隠す設定（印 `NonRudeHWND` の効き目）。席の機械の設定は変えていない。
- 複数のモニター、タスクバーが上・左・右にある配置。
- Windows 11 のスナップレイアウト（#1386）からの最大化を、実際のマウスで。試験の `maximize_answers_snap`（最大化のボタンを押して最大化・元に戻す）は通っている。
- hide の実機での見た目。
