# Copies the LarpCity and Vodka saves folders to backups\<date-time>\<runner>. Run it with the game closed.
param(
    [string]$Dest  = (Join-Path $PSScriptRoot '..\backups')
)
$ErrorActionPreference = 'Stop'
$sources = [ordered]@{
    LarpCity = "$env:LOCALAPPDATA\CNF-Larp-Community\data\7952987A\saves"
    Vodka    = "$env:APPDATA\app.skuza.vodka\data\7952987A\saves"
}
$found = @($sources.Keys | Where-Object { Test-Path $sources[$_] })
if (-not $found) { throw "No saves folder found: $($sources.Values -join ', ')" }
$target = Join-Path $Dest (Get-Date -Format 'yyyy-MM-dd_HHmmss')
foreach ($name in $found) {
    New-Item -ItemType Directory -Force (Join-Path $target $name) | Out-Null
    Copy-Item -Recurse $sources[$name] (Join-Path $target $name)
}
Write-Host "Backup done: $target"
