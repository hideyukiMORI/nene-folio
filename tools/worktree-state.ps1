# 追加の作業木の状態を読む・消す（Issue #1538・ワークフロー §2 の 12 番）。
# tools/merge-pr.ps1 と tools/list-merged-worktrees.ps1 が dot-source で読む。消す道はここの 1 つだけ。
# 消すのは git から作り直せる作業木だけで、枝とコミットは消さない。強制（--force）は使わない。

function ConvertTo-WorktreePath {
    param([Parameter(Mandatory)][string]$Path)
    return [IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

# `git worktree list --porcelain` を読んで、追加の作業木（先頭の本体を除く）を返す。読めなければ $null。
function Get-AdditionalWorktree {
    $output = & git worktree list --porcelain 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { return $null }
    $entries = [Collections.Generic.List[object]]::new()
    $current = $null
    foreach ($line in ($output -split "`r?`n")) {
        if ($line.StartsWith('worktree ')) {
            $current = [pscustomobject]@{ path = $line.Substring(9); branch = '' }
            $entries.Add($current)
        } elseif ($line.StartsWith('branch refs/heads/') -and $null -ne $current) {
            $current.branch = $line.Substring(18)
        }
    }
    # 先頭は本体の作業木（リポジトリの元のフォルダー）。対象にしない。
    return , @($entries | Select-Object -Skip 1)
}

# 作業木の中の結合点・シンボリックリンク（ディレクトリ）を返す。結合点の中へは入らない。
function Get-WorktreeLink {
    param([Parameter(Mandatory)][string]$Path)
    $links = [Collections.Generic.List[string]]::new()
    $pending = [Collections.Generic.Stack[string]]::new()
    $pending.Push($Path)
    while ($pending.Count -gt 0) {
        foreach ($directory in [IO.Directory]::EnumerateDirectories($pending.Pop())) {
            if (([IO.File]::GetAttributes($directory) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                $links.Add($directory)
            } else {
                $pending.Push($directory)
            }
        }
    }
    return , $links.ToArray()
}

# 消せない理由を返す。空の文字列なら消してよい。
# 消してよいのは: 追跡しているファイルに未コミットの変更が無い／追跡していないファイルが無い（無視されるファイルは数えない）／
# 先頭のコミットが、統合した PR の head（＝ push 済み）と同じ／いまのフォルダーがその中でない。
function Get-WorktreeBlocker {
    param([Parameter(Mandatory)][string]$Path, [Parameter(Mandatory)][string]$ExpectedHead)
    if (-not [IO.Directory]::Exists($Path)) { return 'the folder does not exist' }
    $target = ConvertTo-WorktreePath $Path
    $here = ConvertTo-WorktreePath (Get-Location).ProviderPath
    if ($here.Equals($target, [StringComparison]::OrdinalIgnoreCase) -or
        $here.StartsWith($target + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        return 'the current directory is inside it'
    }
    $status = & git -C $Path status --porcelain 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { return "git status failed: $($status.Trim())" }
    if ($status.Trim().Length -gt 0) { return 'it has uncommitted changes or untracked files' }
    $head = (& git -C $Path rev-parse HEAD 2>&1 | Out-String).Trim()
    if ($LASTEXITCODE -ne 0) { return "git rev-parse failed: $head" }
    if ($head -ne $ExpectedHead) { return "its HEAD $head is not the merged head $ExpectedHead (unpushed or different commits)" }
    return ''
}

# 作業木を消す。結合点は指す先を残して結び目だけを先に外す（git が結合点の先まで消さないように）。
# 返すのは [ordered]@{ path; removed; reason }。失敗しても例外を投げない。
function Remove-MergedWorktree {
    param([Parameter(Mandatory)][string]$Path, [Parameter(Mandatory)][string]$ExpectedHead)
    $result = [ordered]@{ path = $Path; removed = $false; reason = '' }
    try {
        $result.reason = Get-WorktreeBlocker -Path $Path -ExpectedHead $ExpectedHead
        if ($result.reason) { return $result }
        # 結び目だけを外す。再帰なしの削除は、指す先の中身に触らない。
        foreach ($link in (Get-WorktreeLink -Path $Path)) { [IO.Directory]::Delete($link, $false) }
        $output = & git worktree remove $Path 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) {
            $result.reason = "git worktree remove failed: $($output.Trim())"
            return $result
        }
        $result.removed = $true
    } catch {
        $result.reason = "failed: $($_.Exception.Message)"
    }
    return $result
}
