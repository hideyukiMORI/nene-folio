# 統合済み（PR が MERGED）なのに残っている追加の作業木を数える（Issue #1538・ワークフロー §2 の 12 番）。
# 読むだけで、何も消さない。席が区切りに流す。結果は JSON（count が 0 なら残りは無い）。
# 消すのは tools/merge-pr.ps1（統合のとき）。残った理由（未コミットの変更など）を見て、人が判断する。
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$utf8Encoding = [Text.UTF8Encoding]::new($false)
[Console]::InputEncoding = $utf8Encoding
[Console]::OutputEncoding = $utf8Encoding
$OutputEncoding = $utf8Encoding
. (Join-Path $PSScriptRoot 'worktree-state.ps1')

function Stop-List {
    param([Parameter(Mandatory)][string]$Message)
    [Console]::Error.WriteLine("list-merged-worktrees: $Message")
    exit 1
}

$additional = Get-AdditionalWorktree
if ($null -eq $additional) { Stop-List 'git worktree list failed' }
$left = foreach ($worktree in $additional) {
    # 枝の無い作業木（版の checkout など）は、統合する PR を持たない。
    if (-not $worktree.branch) { continue }
    $output = & gh pr list --head $worktree.branch --state merged --json 'number,headRefOid,isCrossRepository' 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { Stop-List "gh pr list --head $($worktree.branch) failed: $($output.Trim())" }
    $merged = @($output | ConvertFrom-Json | Where-Object { -not $_.isCrossRepository } | Sort-Object number -Descending)
    if ($merged.Count -eq 0) { continue }
    [ordered]@{
        path = $worktree.path
        branch = $worktree.branch
        pr = $merged[0].number
        # 空なら、統合の道具が消せた状態（きれいで、統合した head と同じ）。
        blocker = (Get-WorktreeBlocker -Path $worktree.path -ExpectedHead "$($merged[0].headRefOid)" -Locked:$worktree.locked)
    }
}
[ordered]@{
    count = @($left).Count
    worktrees = @($left)
} | ConvertTo-Json -Depth 5
