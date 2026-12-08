# 一键提交并推送
# 用法：
#   .\commit.ps1 "主菜单占位帧换成第 0 帧"      提交通并推送到 GitHub
#   .\commit.ps1 "改 shader" -NoPush            只提交，不推送
#   .\commit.ps1 "加素材" -Force                跳过 20MB 大文件确认
#   .\commit.ps1                                没给说明时自动用时间戳当说明

param(
    [Parameter(Position = 0)]
    [string]$Message,
    [switch]$NoPush,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot

function Fail($text) {
    Write-Host $text -ForegroundColor Red
    exit 1
}

# 0) 确认在仓库根
& git rev-parse --show-toplevel *> $null
if ($LASTEXITCODE -ne 0) { Fail "当前目录不是 git 仓库：$PSScriptRoot" }

if (-not $Message) { $Message = "更新 $(Get-Date -Format 'yyyy-MM-dd HH:mm')" }

# 1) 看改动
$status = & git status --porcelain
if (-not $status) {
    Write-Host "没有改动，无需提交。" -ForegroundColor Yellow
    exit 0
}

$files = $status | ForEach-Object {
    $p = $_.Substring(3)
    if ($p -match '->') { $p = ($p -split '->')[-1] }
    $p.Trim().Trim('"')
}

Write-Host "本次改动 $($files.Count) 个文件：" -ForegroundColor Cyan
$files | Select-Object -First 20 | ForEach-Object { Write-Host "  $_" }
if ($files.Count -gt 20) { Write-Host "  ...（其余 $($files.Count - 20) 个）" }

# 2) 大文件检查（GitHub 单文件上限 100MB，超 50MB 会警告）
$big = @()
foreach ($f in $files) {
    if (Test-Path -LiteralPath $f -PathType Leaf) {
        $size = (Get-Item -LiteralPath $f).Length
        if ($size -gt 20MB) { $big += [pscustomobject]@{ Path = $f; MB = [math]::Round($size / 1MB, 1) } }
    }
}
if ($big) {
    Write-Host "`n警告：以下文件超过 20 MB，推上去会很慢，GitHub 单文件上限 100 MB：" -ForegroundColor Yellow
    $big | ForEach-Object { Write-Host ("  {0}  ({1} MB)" -f $_.Path, $_.MB) }
    $over = $big | Where-Object { $_.MB -ge 100 }
    if ($over) { Fail "有文件超过 100 MB，GitHub 会直接拒绝。请加进 .gitignore 或改用 Git LFS。" }
    if (-not $Force) {
        $answer = Read-Host "仍然提交？(y/N)"
        if ($answer -notmatch '^(y|Y|yes|YES)$') { Fail "已取消，没有提交。" }
    }
}

# 3) 提交
& git add -A
if ($LASTEXITCODE -ne 0) { Fail "git add 失败" }

& git commit -q -m $Message
if ($LASTEXITCODE -ne 0) { Fail "git commit 失败（可能是没有实际内容变化）" }

$hash = (& git rev-parse --short HEAD).Trim()
$branch = (& git rev-parse --abbrev-ref HEAD).Trim()
Write-Host "`n已提交 $hash  「$Message」" -ForegroundColor Green

# 4) 推送
if ($NoPush) {
    Write-Host "已跳过推送（-NoPush）。之后手动执行 git push 即可。" -ForegroundColor Yellow
    exit 0
}

$null = & git remote get-url origin 2>$null
if ($LASTEXITCODE -ne 0) {
    Write-Host "没有配置 origin 远端，跳过推送。" -ForegroundColor Yellow
    exit 0
}

$pushOut = & git push 2>&1
if ($LASTEXITCODE -eq 0) {
    Write-Host "已推送到 $(& git remote get-url origin)  ($branch)" -ForegroundColor Green
} else {
    Write-Host "推送失败，尝试先拉取再推……" -ForegroundColor Yellow
    & git pull --rebase --autostash 2>&1 | Out-Host
    $pushOut = & git push 2>&1
    if ($LASTEXITCODE -eq 0) {
        Write-Host "已推送（先 rebase 了远端改动）" -ForegroundColor Green
    } else {
        Write-Host $pushOut -ForegroundColor Red
        Fail "推送失败：检查网络或 GitHub 凭据（git credential-manager github logout 后重试）"
    }
}

# 5) 最近三条历史
Write-Host "`n最近提交：" -ForegroundColor Cyan
& git log --oneline -3 | ForEach-Object { Write-Host "  $_" }
