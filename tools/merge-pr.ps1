# PR の統合手順を 1 本にする（GIT-002 / GIT-003 / GIT-004・Issue #102）。
# 字面検査 → Ready → CI 待ち → mergeable の確認 → squash merge → main の ff → 統合した枝の作業木の整理 → 閉じた Issue の状態を JSON で返す。
# 使うのは git と gh だけで、merge 以外の外部状態（ruleset・枝の保護）は変えない。
# 統合の後、統合した枝の追加の作業木を、きれいで push 済みのときだけ強制なしで消す（#1538）。枝とコミットは消さない。
# -WhatIf は字面検査・現在の check・mergeable の判定までを行い、ready / merge / pull はしない。
[CmdletBinding()]
param(
    [Parameter(Mandatory)][int]$Number,
    [Parameter(Mandatory)][string]$Subject,
    [switch]$WhatIf
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$utf8Encoding = [Text.UTF8Encoding]::new($false)
[Console]::InputEncoding = $utf8Encoding
[Console]::OutputEncoding = $utf8Encoding
$OutputEncoding = $utf8Encoding

# PR 本文に要るフィールド行（.github/PULL_REQUEST_TEMPLATE.md が正本）。
$script:RequiredFieldLines = @(
    '目的:',
    '使った正典経路:',
    '規則 ID:',
    '振る舞い・スキーマの変更:',
    '検証',
    'Waivers:',
    '残るリスク:',
    'Closes #'
)
$script:SubjectPattern = '^(feat|fix|docs|refactor|test|build|ci|chore)(\([a-z0-9-]+\))?!?: .+ \(#([1-9][0-9]*)\)$'
$script:PollSeconds = 30
$script:WaitLimitSeconds = 20 * 60
$script:ResendAfterSeconds = 60
$script:IssueCloseWaitSeconds = 30
# Ready を送った時刻（UTC）。これより前に始まった check-run は Draft 時代の結論（ADR 0037 の failure）なので判定から外す（#163）。
$script:ReadyAt = $null
$script:PreviousSuites = @()
. (Join-Path $PSScriptRoot 'worktree-state.ps1')

function Send-Ready {
    param([Parameter(Mandatory)][int]$Pr, [switch]$Undo)
    # 時計の10秒許容内にある直前Draft結果も除く。読取失敗ならReady/Undoを送らない（#769）。
    $head = (Invoke-Gh @('pr', 'view', "$Pr", '--json', 'headRefOid') | ConvertFrom-Json).headRefOid
    $suites = Invoke-Gh @('api', "repos/{owner}/{repo}/commits/$head/check-suites?per_page=100", '--paginate', '--jq', '.check_suites[].id')
    $script:PreviousSuites = @($suites -split "`r?`n" | ForEach-Object { $_.Trim() } | Where-Object { $_.Length -gt 0 })
    if ($Undo) { Invoke-Gh @('pr', 'ready', "$Pr", '--undo') | Out-Null }
    Invoke-Gh @('pr', 'ready', "$Pr") | Out-Null
    # GitHub の started_at と手元の時計のずれを見込んで 10 秒引く。
    $script:ReadyAt = [DateTime]::UtcNow.AddSeconds(-10)
}

# Ready の後に、head へ新しい check suite が出来ているか（CI が起きて、ランナーの空き待ちで check-run がまだ無い）。
# 出来ていれば Ready を送り直さない。送り直すと、ワークフローの concurrency が走り始めた run を取り消す（#1328）。
function Test-NewSuite {
    param([Parameter(Mandatory)][int]$Pr)
    $head = (Invoke-Gh @('pr', 'view', "$Pr", '--json', 'headRefOid') | ConvertFrom-Json).headRefOid
    $suites = Invoke-Gh @('api', "repos/{owner}/{repo}/commits/$head/check-suites?per_page=100", '--paginate', '--jq', '.check_suites[].id')
    $current = @($suites -split "`r?`n" | ForEach-Object { $_.Trim() } | Where-Object { $_.Length -gt 0 })
    return @($current | Where-Object { $script:PreviousSuites -notcontains $_ }).Count -gt 0
}

function Stop-Merge {
    param([Parameter(Mandatory)][string]$Message)
    [Console]::Error.WriteLine("merge-pr: $Message")
    exit 1
}

# 欠けたフィールド行の名前を返す。空の配列なら全部ある。
function Test-PullRequestBody {
    param([Parameter(Mandatory)][AllowEmptyString()][string]$Body)
    $missing = [Collections.Generic.List[string]]::new()
    foreach ($field in $script:RequiredFieldLines) {
        $pattern = '(?m)^[ \t]*' + [regex]::Escape($field)
        if ($field -eq 'Closes #') { $pattern += '[1-9][0-9]*' }
        if ($Body -notmatch $pattern) { $missing.Add($field) }
    }
    return , $missing.ToArray()
}

function Get-ClosedIssueNumber {
    param([Parameter(Mandatory)][AllowEmptyString()][string]$Body)
    $numbers = foreach ($match in [regex]::Matches($Body, '(?m)^[ \t]*Closes #([1-9][0-9]*)')) { [int]$match.Groups[1].Value }
    return , @($numbers | Select-Object -Unique)
}

# 件名の問題を返す。空の配列なら GIT-003 の形で、末尾の (#N) が Closes #N の Issue と一致する。
function Test-MergeSubject {
    param([Parameter(Mandatory)][string]$Text, [Parameter(Mandatory)][AllowEmptyCollection()][int[]]$ClosedIssues)
    $problems = [Collections.Generic.List[string]]::new()
    $match = [regex]::Match($Text, $script:SubjectPattern)
    if (-not $match.Success) {
        $problems.Add('subject is not GIT-003 form: <type>(<scope>): <説明> (#N)')
    } elseif ($ClosedIssues -notcontains [int]$match.Groups[3].Value) {
        $problems.Add("subject ends with (#$($match.Groups[3].Value)) but the body closes #$($ClosedIssues -join ', #')")
    }
    if ($Text.Length -gt 100) { $problems.Add("subject is $($Text.Length) characters; GIT-003 allows 100") }
    return , $problems.ToArray()
}

function Invoke-Gh {
    param([Parameter(Mandatory)][string[]]$Arguments)
    $output = & gh @Arguments 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { Stop-Merge "gh $($Arguments -join ' ') failed: $($output.Trim())" }
    return $output
}

# head の check-run を名前ごとに**最新の 1 つ**へ絞る（Issue #152）。GitHub の merge 判定は名前ごとの最新で行うが、
# `gh pr checks` と `filter=latest` は同じ head に残る前の run（Draft の run が ADR 0037 で failure にした `check` など）も返す。
# 最新は check_suite.id（run ごとに増える）で決め、同じ suite なら started_at の遅い方。conclusion → bucket の対応は gh と同じ。
function Get-CheckState {
    param([Parameter(Mandatory)][int]$Pr)
    $head = (Invoke-Gh @('pr', 'view', "$Pr", '--json', 'headRefOid') | ConvertFrom-Json).headRefOid
    $output = & gh api "repos/{owner}/{repo}/commits/$head/check-runs?filter=all&per_page=100" --jq '.check_runs[] | {name, status, conclusion, suite: .check_suite.id, started: .started_at}' 2>&1 | Out-String
    $text = $output.Trim()
    if ($LASTEXITCODE -ne 0) { Stop-Merge "gh api check-runs for $head failed: $text" }
    if ($text.Length -eq 0) { return , @() }
    $runs = @($text -split "`r?`n" | Where-Object { $_.Trim().Length -gt 0 } | ForEach-Object { $_ | ConvertFrom-Json })
    $latest = @{}
    foreach ($run in $runs) {
        if ($script:PreviousSuites -contains "$($run.suite)") { continue }
        # Ready より前に始まった check-run（Draft 時代の skipped / failure）は見ない（#163）。started_at が無い（queued）ものは新しいとみなす。
        if ($null -ne $script:ReadyAt -and -not [string]::IsNullOrEmpty("$($run.started)")) {
            $startedAt = [DateTime]::Parse("$($run.started)", [Globalization.CultureInfo]::InvariantCulture, [Globalization.DateTimeStyles]::AdjustToUniversal)
            if ($startedAt -lt $script:ReadyAt) { continue }
        }
        $current = $latest[$run.name]
        if ($null -eq $current -or $run.suite -gt $current.suite -or ($run.suite -eq $current.suite -and "$($run.started)" -gt "$($current.started)")) {
            $latest[$run.name] = $run
        }
    }
    $checks = foreach ($run in $latest.Values) {
        $bucket = if ($run.status -ne 'completed') { 'pending' }
        elseif ($run.conclusion -in @('success', 'neutral')) { 'pass' }
        elseif ($run.conclusion -eq 'skipped') { 'skipping' }
        elseif ($run.conclusion -eq 'cancelled') { 'cancel' }
        else { 'fail' }
        [pscustomobject]@{ name = $run.name; bucket = $bucket }
    }
    return , @($checks)
}

function Get-CheckSummary {
    param([Parameter(Mandatory)][AllowEmptyCollection()][object[]]$Checks)
    $failed = @($Checks | Where-Object { $_.bucket -in @('fail', 'cancel') } | ForEach-Object { $_.name })
    $pending = @($Checks | Where-Object { $_.bucket -eq 'pending' } | ForEach-Object { $_.name })
    # Draft の run では gate が skipping になる。完了とは数えず、Ready のあとの本物の pass を待つ。
    $skipped = @($Checks | Where-Object { $_.bucket -eq 'skipping' } | ForEach-Object { $_.name })
    $passed = @($Checks | Where-Object { $_.bucket -eq 'pass' } | ForEach-Object { $_.name })
    return [ordered]@{
        count = $Checks.Count
        failed = $failed
        pending = $pending
        skipped = $skipped
        done = ($Checks.Count -gt 0 -and $pending.Count -eq 0 -and $skipped.Count -eq 0 -and $passed.Count -gt 0)
    }
}

function Wait-Check {
    param([Parameter(Mandatory)][int]$Pr)
    $started = [Diagnostics.Stopwatch]::StartNew()
    $slept = 0
    $resent = $false
    while ($true) {
        $summary = Get-CheckSummary -Checks (Get-CheckState -Pr $Pr)
        # Ready 直後は前の run の failure（Draft の `check`・ADR 0037）だけが残り、新しい run の job はまだ check-run を持たない。
        # pending が 1 つでもあるあいだは落ちたと判断せず、揃ってから failed を見る（#152）。
        if ($summary.pending.Count -eq 0 -and $summary.failed.Count -gt 0) {
            # Ready を送っていない（元から Ready の PR）と、見えている failure が Draft 時代のものか本物か区別できない。
            # 1 回だけ Ready を送り直して新しい run を起こし、それでも failure なら本物として止まる（#163）。
            # 今回 Ready を送った後の結果は既存suiteと時刻で絞る。同じ確定失敗で CI を再起動しない（#769）。
            if ($resent -or $null -ne $script:ReadyAt) { Stop-Merge "checks failed: $($summary.failed -join ', ')" }
            [Console]::Error.WriteLine("merge-pr: failed check(s) $($summary.failed -join ', ') with nothing pending; resending ready once")
            Send-Ready -Pr $Pr -Undo
            $resent = $true
            Start-Sleep -Seconds $script:PollSeconds
            $slept += $script:PollSeconds
            continue
        }
        if ($summary.done) { return $summary }
        # 待った時間。実際には時計の方が長い（眠った分に gh の往復が加わる）。眠った分も数えるのは、時計の進まない
        # 試験（tests/conformance/merge_pr_probe.ps1 は Start-Sleep を置き換える）で同じ道を通すため。
        $elapsed = [Math]::Max($started.Elapsed.TotalSeconds, $slept)
        if ($summary.count -eq 0 -and -not $resent -and $elapsed -ge $script:ResendAfterSeconds) {
            $resent = $true
            if (Test-NewSuite -Pr $Pr) {
                # CI は起きていて、ランナーの空き待ち。送り直すと走り始めた run が取り消される（#1328）。
                [Console]::Error.WriteLine("merge-pr: no checks after $([int]$elapsed)s, but a new check suite exists; waiting")
            } else {
                # ready_for_review で CI が起動しない既知の事象。1 回だけ Ready を送り直す。
                [Console]::Error.WriteLine("merge-pr: no checks after $([int]$elapsed)s; resending ready once")
                Send-Ready -Pr $Pr -Undo
            }
        }
        if ($elapsed -ge $script:WaitLimitSeconds) { Stop-Merge "checks did not finish within $($script:WaitLimitSeconds / 60) minutes" }
        Start-Sleep -Seconds $script:PollSeconds
        $slept += $script:PollSeconds
    }
}

# GitHub は mergeable を遅れて計算するので UNKNOWN の間だけ少し待つ。
function Get-MergeState {
    param([Parameter(Mandatory)][int]$Pr)
    for ($attempt = 1; ; $attempt++) {
        $state = Invoke-Gh @('pr', 'view', "$Pr", '--json', 'mergeable,mergeStateStatus') | ConvertFrom-Json
        if (($state.mergeable -ne 'UNKNOWN' -and $state.mergeStateStatus -ne 'UNKNOWN') -or $attempt -ge 6) { return $state }
        Start-Sleep -Seconds 5
    }
}

function Test-MergeState {
    param([Parameter(Mandatory)][object]$State)
    if ($State.mergeStateStatus -in @('BEHIND', 'DIRTY') -or $State.mergeable -eq 'CONFLICTING') {
        return "sync が要る（main の merge を取り込んで push する）: mergeable=$($State.mergeable) mergeStateStatus=$($State.mergeStateStatus)"
    }
    return ''
}

# (a) 字面検査
$pr = Invoke-Gh @('pr', 'view', "$Number", '--json', 'body,isDraft,headRefName,state,title,isCrossRepository') | ConvertFrom-Json
if ($pr.state -ne 'OPEN') { Stop-Merge "PR #$Number is $($pr.state), not OPEN" }
$missing = Test-PullRequestBody -Body $pr.body
if ($missing.Count -gt 0) { Stop-Merge "PR #$Number body lacks field lines: $($missing -join ' / ')" }
$closedIssues = Get-ClosedIssueNumber -Body $pr.body
$subjectProblems = Test-MergeSubject -Text $Subject -ClosedIssues $closedIssues
if ($subjectProblems.Count -gt 0) { Stop-Merge ($subjectProblems -join '; ') }

if ($WhatIf) {
    $checks = Get-CheckSummary -Checks (Get-CheckState -Pr $Number)
    $mergeState = Get-MergeState -Pr $Number
    $steps = [Collections.Generic.List[string]]::new()
    if ($pr.isDraft) { $steps.Add("gh pr ready $Number") }
    $steps.Add("wait for checks (every $($script:PollSeconds)s, up to $($script:WaitLimitSeconds / 60) min; resend ready once if none after $($script:ResendAfterSeconds)s)")
    $steps.Add('check mergeable / mergeStateStatus (stop on BEHIND / DIRTY / CONFLICTING)')
    $steps.Add("gh pr merge $Number --squash --subject `"$Subject`"")
    $steps.Add('git pull --ff-only (only when the current checkout is main)')
    $steps.Add("git worktree remove <path> for additional worktrees on $($pr.headRefName) (only when clean and at the merged head; no --force)")
    $steps.Add("gh issue view <N> --json state for #$($closedIssues -join ', #') (retry up to 30s)")
    [ordered]@{
        whatIf = $true
        pr = $Number
        title = $pr.title
        headRefName = $pr.headRefName
        isDraft = $pr.isDraft
        subject = $Subject
        missingFields = @()
        closedIssues = $closedIssues
        checks = $checks
        mergeable = $mergeState.mergeable
        mergeStateStatus = $mergeState.mergeStateStatus
        syncNeeded = (Test-MergeState -State $mergeState)
        steps = $steps.ToArray()
    } | ConvertTo-Json -Depth 5
    exit 0
}

# (b) Draft なら Ready
if ($pr.isDraft) { Send-Ready -Pr $Number }

# (c) CI 待ち
Wait-Check -Pr $Number | Out-Null

# (d) mergeable の確認
$syncProblem = Test-MergeState -State (Get-MergeState -Pr $Number)
if ($syncProblem) { Stop-Merge $syncProblem }

# (e) squash merge。local / remote の枝は削除しない。
$mergeOutput = & gh pr merge $Number --squash --subject $Subject 2>&1 | Out-String
$mergeExit = $LASTEXITCODE
$merged = Invoke-Gh @('pr', 'view', "$Number", '--json', 'state,mergeCommit,headRefOid') | ConvertFrom-Json
if ($merged.state -ne 'MERGED') { Stop-Merge "gh pr merge $Number did not merge (exit $mergeExit): $($mergeOutput.Trim())" }
if ($mergeExit -ne 0) { [Console]::Error.WriteLine("merge-pr: merged, but gh reported: $($mergeOutput.Trim())") }

# (f) 現在の checkout が main のときだけ ff
$branch = (& git rev-parse --abbrev-ref HEAD 2>&1 | Out-String).Trim()
$mainSynced = $false
if ($LASTEXITCODE -eq 0 -and $branch -eq 'main') {
    $pullOutput = & git pull --ff-only 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { Stop-Merge "merged, but git pull --ff-only failed: $($pullOutput.Trim())" }
    $mainSynced = $true
}

# (g) 統合した枝の追加の作業木を消す（#1538）。消せないときは理由を出すだけで、統合の成功は変えない。
# fork の PR は、同じ名前の手元の枝が別物でありうるので触らない。
$worktrees = @()
if (-not $pr.isCrossRepository) {
    $additional = Get-AdditionalWorktree
    if ($null -eq $additional) {
        [Console]::Error.WriteLine('merge-pr: merged, but git worktree list failed; no worktree was removed')
    } else {
        $worktrees = @($additional | Where-Object { $_.branch -eq $pr.headRefName } |
                ForEach-Object { Remove-MergedWorktree -Path $_.path -ExpectedHead "$($merged.headRefOid)" -Locked:$_.locked })
    }
}

# (h) 閉じた Issue の状態
$issues = foreach ($issue in $closedIssues) {
    $state = (Invoke-Gh @('issue', 'view', "$issue", '--json', 'state', '-q', '.state')).Trim()
    $waited = 0
    while ($state -ne 'CLOSED' -and $waited -lt $script:IssueCloseWaitSeconds) {
        Start-Sleep -Seconds 5
        $waited += 5
        $state = (Invoke-Gh @('issue', 'view', "$issue", '--json', 'state', '-q', '.state')).Trim()
    }
    [ordered]@{ number = $issue; state = $state }
}
[ordered]@{
    pr = $Number
    merged = $true
    mergeCommit = $merged.mergeCommit.oid
    mainSynced = $mainSynced
    worktrees = $worktrees
    closedIssues = @($issues)
} | ConvertTo-Json -Depth 5
