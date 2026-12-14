# Puts one backup from backup-saves.ps1 back as the live saves folder of one runner.
# It first copies the live saves to backups\<date-time>_before-restore, so nothing is lost.
#   tools\restore-saves.ps1 -Backup 2026-12-12_130336 [-Runner Vodka]
param(
    [Parameter(Mandatory)][string]$Backup,
    [ValidateSet('Vodka', 'LarpCity')][string]$Runner = 'Vodka',
    [string]$Root = (Join-Path $PSScriptRoot '..\backups'),
    [string]$Live,      # another live folder, for a test
    [switch]$Yes        # do not ask
)
$ErrorActionPreference = 'Stop'
$runners = @{
    Vodka    = @("$env:APPDATA\app.skuza.vodka\data\7952987A\saves", "$env:LOCALAPPDATA\Vodka\")
    LarpCity = @("$env:LOCALAPPDATA\CNF-Larp-Community\data\7952987A\saves", "$env:LOCALAPPDATA\CNF-Larp-Community\")
}
function Get-Listing($dir) {
    $base = (Resolve-Path -LiteralPath $dir).ProviderPath.TrimEnd('\')
    @(Get-ChildItem -LiteralPath $base -Recurse -File -Force | ForEach-Object {
        $_.FullName.Substring($base.Length) + '|' + (Get-FileHash -LiteralPath $_.FullName).Hash } | Sort-Object)
}
function Copy-Checked($from, $to) {
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    Copy-Item -LiteralPath $from -Destination $to -Recurse
    if (Compare-Object (Get-Listing $from) (Get-Listing $to)) { throw "The copy differs from the source: $to" }
}
if (-not $Live) { $Live = $runners[$Runner][0] }
$source = Join-Path (Join-Path (Join-Path $Root $Backup) $Runner) 'saves'
if (-not (Test-Path -LiteralPath $source)) { throw "No such backup: $source" }
if (-not (Get-Listing $source)) { throw "The backup is empty: $source" }
if (-not (Test-Path -LiteralPath $Live)) { throw "No live saves folder: $Live" }
$game = Get-Process | Where-Object { $_.Path -like ($runners[$Runner][1] + '*') -and $_.Name -notlike '*launcher*' }
if ($game) { throw "Close the game first: $($game.Name -join ', ') is running" }
if (-not $Yes -and (Read-Host "Replace the $Runner saves with backup $Backup? Type yes") -ne 'yes') { Write-Host 'Nothing changed.'; return }

$stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'
$safety = Join-Path $Root "${stamp}_before-restore\$Runner\saves"
Copy-Checked $Live $safety
$new = "$Live.new-$stamp"; $old = "$Live.old-$stamp"
Copy-Checked $source $new
Rename-Item -LiteralPath $Live (Split-Path $old -Leaf)
try { Rename-Item -LiteralPath $new (Split-Path $Live -Leaf) }
catch { Rename-Item -LiteralPath $old (Split-Path $Live -Leaf); throw }
Remove-Item -LiteralPath $old -Recurse -Force   # its checked copy is in $safety
Write-Host "Restored $Runner from $Backup. The saves from before are in $safety"
