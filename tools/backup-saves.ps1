# Copies the saves folders of all game runners on this PC to backups\<date-time>\<runner>\saves. Run it with the game closed.
# It looks in each folder of %APPDATA% and %LOCALAPPDATA%. For a runner in another place, give its saves folder with -Saves.
param(
    [string]$Dest  = (Join-Path $PSScriptRoot '..\backups'),
    [string[]]$Saves
)
$ErrorActionPreference = 'Stop'
if (-not $Saves) {
    $Saves = @(Get-ChildItem $env:APPDATA, $env:LOCALAPPDATA -Directory -Force -ErrorAction SilentlyContinue |
        ForEach-Object { Join-Path $_.FullName 'data\7952987A\saves' } | Where-Object { Test-Path -LiteralPath $_ })
}
if (-not $Saves) { throw 'No saves folder found. Give yours with -Saves' }
$target = Join-Path $Dest (Get-Date -Format 'yyyy-MM-dd_HHmmss')
foreach ($from in $Saves) {
    $from = (Resolve-Path -LiteralPath $from).ProviderPath.TrimEnd('\')
    $data = Split-Path (Split-Path $from)
    $name = Split-Path $(if ((Split-Path $data -Leaf) -eq 'data') { Split-Path $data } else { $data }) -Leaf
    if (-not $name -or $name -match '[:\\]') { $name = 'Game' }
    $to = Join-Path $target $name
    for ($i = 2; Test-Path -LiteralPath $to; $i++) { $to = Join-Path $target "$name-$i" }
    New-Item -ItemType Directory -Force $to | Out-Null
    [IO.File]::WriteAllText((Join-Path $to 'from.txt'), "$from`n")   # restore-saves.ps1 reads it
    Copy-Item -LiteralPath $from -Destination (Join-Path $to 'saves') -Recurse
}
Write-Host "Backup done: $target"
