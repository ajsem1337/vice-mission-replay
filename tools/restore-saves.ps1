# Puts one backup of the mod or of backup-saves.ps1 back as the live saves folder of one runner.
# It first copies the live saves to backups\<date-time>_before-restore, so nothing is lost.
#   tools\restore-saves.ps1 -Backup 2026-12-12_130336 [-Runner NAME] [-Live FOLDER]
param(
    [Parameter(Mandatory)][string]$Backup,
    [string]$Runner,    # the folder in the backup, if it has more than one
    [string]$Root = (Join-Path $PSScriptRoot '..\backups'),
    [string]$Live,      # another live folder, for a backup without from.txt or for a test
    [switch]$Yes        # do not ask
)
$ErrorActionPreference = 'Stop'
# Backups from before version 1.6.0 have no from.txt. They are from one of these two folders.
$old = @{
    Vodka    = "$env:APPDATA\app.skuza.vodka\data\7952987A\saves"
    LarpCity = "$env:LOCALAPPDATA\CNF-Larp-Community\data\7952987A\saves"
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
$folder = Join-Path $Root $Backup
if (-not $Runner) {
    $names = @(Get-ChildItem -LiteralPath $folder -Directory | Select-Object -ExpandProperty Name)
    if ($names.Count -ne 1) { throw "Choose one with -Runner: $($names -join ', ')" }
    $Runner = $names[0]
}
$source = Join-Path (Join-Path $folder $Runner) 'saves'
if (-not (Test-Path -LiteralPath $source)) { throw "No such backup: $source" }
if (-not (Get-Listing $source)) { throw "The backup is empty: $source" }
$from = Join-Path (Join-Path $folder $Runner) 'from.txt'
$given = [bool]$Live
if (-not $Live) { $Live = if (Test-Path -LiteralPath $from) { [IO.File]::ReadAllText($from).Trim() } else { $old[$Runner] } }
# A changed from.txt must not lead to another folder: this script replaces the folder.
if ($Live -and -not $given -and $Live -notlike '[A-Z]:\*\7952987A\saves') { throw "This is not a saves folder: $Live" }
if (-not $Live) { throw 'The backup does not tell where it is from. Give your saves folder with -Live' }
if (-not (Test-Path -LiteralPath $Live)) { throw "No live saves folder: $Live" }
$Live = (Resolve-Path -LiteralPath $Live).ProviderPath.TrimEnd('\')
# The game is the big program that has ViceHook loaded. The name of the program can be anything.
$game = Get-Process | Where-Object { $_.PrivateMemorySize64 -gt 500MB -and $(try { $_.Modules.ModuleName -contains 'ViceHook.dll' } catch { $false }) }
if ($game) { throw "Close the game first: $($game.Name -join ', ') is running" }
if (-not $Yes -and (Read-Host "Is the game closed? This replaces the saves in $Live with backup $Backup. Type yes") -ne 'yes') { Write-Host 'Nothing changed.'; return }

$stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'
$safety = Join-Path $Root "${stamp}_before-restore\$Runner\saves"
Copy-Checked $Live $safety
[IO.File]::WriteAllText((Join-Path (Split-Path $safety) 'from.txt'), "$Live`n")
$new = "$Live.new-$stamp"; $away = "$Live.old-$stamp"
Copy-Checked $source $new
Rename-Item -LiteralPath $Live (Split-Path $away -Leaf)
try { Rename-Item -LiteralPath $new (Split-Path $Live -Leaf) }
catch { Rename-Item -LiteralPath $away (Split-Path $Live -Leaf); throw }
Remove-Item -LiteralPath $away -Recurse -Force   # its checked copy is in $safety
Write-Host "Restored $Runner from $Backup. The saves from before are in $safety"
