param(
    [string]$Repo = 'plusbwbj-web/mhp2g-psv-ge-audit',
    [string]$Branch = 'main',
    [string]$Message = 'Update GE graphics-chain audit package'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$gh = 'gh'
$utf8 = New-Object System.Text.UTF8Encoding($false)

function Invoke-Gh {
    param([string[]]$Arguments)
    $out = & $gh @Arguments 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("gh failed ({0}): {1}" -f $LASTEXITCODE, ($out -join "`n")) }
    return ($out -join "`n")
}

$ref = Invoke-Gh @('api', "repos/$Repo/git/ref/heads/$Branch") | ConvertFrom-Json
$head = $ref.object.sha
$commit = Invoke-Gh @('api', "repos/$Repo/git/commits/$head") | ConvertFrom-Json
$baseTree = $commit.tree.sha
$user = Invoke-Gh @('api', 'user') | ConvertFrom-Json
$name = $user.login
$email = "$name@users.noreply.github.com"
$date = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')

Write-Host "base commit $head tree $baseTree"
$treeResp = Invoke-Gh @('api', "repos/$Repo/git/trees/$baseTree`?recursive=1") | ConvertFrom-Json
$baseMap = @{}
foreach ($e in $treeResp.tree) { if ($e.type -eq 'blob') { $baseMap[$e.path] = $e.sha } }
Write-Host "base blobs $($baseMap.Count)"
$files = Get-ChildItem -LiteralPath $root -Recurse -File -Force | Where-Object {
    $_.FullName -notmatch '\\\.git(\\|$)'
} | Sort-Object FullName
$entries = @()
$i = 0
foreach ($f in $files) {
    $i++
    $rel = $f.FullName.Substring($root.Length).TrimStart('\', '/') -replace '\\', '/'
    $sha = (& git hash-object $f.FullName).Trim()
    if ($baseMap.ContainsKey($rel) -and $baseMap[$rel] -eq $sha) { continue }
    $b64 = [Convert]::ToBase64String([System.IO.File]::ReadAllBytes($f.FullName))
    $json = @{ content = $b64; encoding = 'base64' } | ConvertTo-Json -Compress
    $tmp = [System.IO.Path]::GetTempFileName()
    [System.IO.File]::WriteAllText($tmp, $json, $utf8)
    $blob = Invoke-Gh @('api', '--method', 'POST', "repos/$Repo/git/blobs", '--input', $tmp) | ConvertFrom-Json
    Remove-Item -LiteralPath $tmp -Force
    $entries += @{ path = $rel; mode = '100644'; type = 'blob'; sha = $blob.sha }
    if ($i % 10 -eq 0) { Write-Host "blobs $i/$($files.Count)" }
}
$treeBody = @{ base_tree = $baseTree; tree = $entries } | ConvertTo-Json -Depth 8 -Compress
$tmp = [System.IO.Path]::GetTempFileName()
[System.IO.File]::WriteAllText($tmp, $treeBody, $utf8)
$tree = Invoke-Gh @('api', '--method', 'POST', "repos/$Repo/git/trees", '--input', $tmp) | ConvertFrom-Json
Remove-Item -LiteralPath $tmp -Force
$commitBody = @{
    message = $Message
    tree = $tree.sha
    parents = @($head)
    author = @{ name = $name; email = $email; date = $date }
    committer = @{ name = $name; email = $email; date = $date }
} | ConvertTo-Json -Depth 8 -Compress
$tmp = [System.IO.Path]::GetTempFileName()
[System.IO.File]::WriteAllText($tmp, $commitBody, $utf8)
$newCommit = Invoke-Gh @('api', '--method', 'POST', "repos/$Repo/git/commits", '--input', $tmp) | ConvertFrom-Json
Remove-Item -LiteralPath $tmp -Force
$refBody = @{ sha = $newCommit.sha; force = $false } | ConvertTo-Json -Compress
$tmp = [System.IO.Path]::GetTempFileName()
[System.IO.File]::WriteAllText($tmp, $refBody, $utf8)
Invoke-Gh @('api', '--method', 'PATCH', "repos/$Repo/git/refs/heads/$Branch", '--input', $tmp) | Out-Null
Remove-Item -LiteralPath $tmp -Force
Write-Host "https://github.com/$Repo/commit/$($newCommit.sha)"
