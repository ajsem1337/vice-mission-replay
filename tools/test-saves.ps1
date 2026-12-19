# The check of backup-saves.ps1 and restore-saves.ps1, in a test folder. It never touches the real saves.
$ErrorActionPreference = 'Stop'
$top = Join-Path ([IO.Path]::GetTempPath()) ('mr-tools-' + [guid]::NewGuid().ToString('N'))
$before = $env:APPDATA, $env:LOCALAPPDATA
function Set-Save($runner, $text) {
    $f = "$runner\data\7952987A\saves\1\SARC0001\v1\0"
    New-Item -ItemType Directory -Force (Split-Path $f) | Out-Null
    [IO.File]::WriteAllText($f, $text)
}
function Confirm-Save($runner, $text, $what) {
    $now = [IO.File]::ReadAllText("$runner\data\7952987A\saves\1\SARC0001\v1\0")
    if ($now -ne $text) { throw "FAIL  ${what}: $now" }
    Write-Host "ok    $what"
}
try {
    $env:APPDATA = "$top\roaming"; $env:LOCALAPPDATA = "$top\local"
    $known = "$top\roaming\app.skuza.vodka"; $new = "$top\local\NewRunner"; $portable = "$top\portable"
    Set-Save $known 'known'; Set-Save $new 'new'; Set-Save $portable 'portable'
    & "$PSScriptRoot\backup-saves.ps1" -Dest "$top\b" | Out-Null
    $b = (Get-ChildItem "$top\b").Name
    if ((Get-ChildItem "$top\b\$b").Name -join ' ' -ne 'app.skuza.vodka NewRunner') { throw 'FAIL  the backup has not the two runners' }
    Set-Save $known 'x'; Set-Save $new 'x'
    & "$PSScriptRoot\restore-saves.ps1" -Backup $b -Runner NewRunner -Root "$top\b" -Yes | Out-Null
    Confirm-Save $new 'new' 'an unknown runner gets its saves back'
    Confirm-Save $known 'x' 'the other runner does not change'
    & "$PSScriptRoot\backup-saves.ps1" -Dest "$top\p" -Saves "$portable\data\7952987A\saves\" | Out-Null
    Set-Save $portable 'x'
    & "$PSScriptRoot\restore-saves.ps1" -Backup (Get-ChildItem "$top\p").Name -Root "$top\p" -Yes | Out-Null
    Confirm-Save $portable 'portable' 'a runner in another place gets its saves back'
    New-Item -ItemType Directory "$top\b\old\Vodka" | Out-Null   # the layout of the versions before 1.6.0
    Copy-Item "$top\b\$b\app.skuza.vodka\saves" "$top\b\old\Vodka\saves" -Recurse
    & "$PSScriptRoot\restore-saves.ps1" -Backup old -Root "$top\b" -Yes | Out-Null
    Confirm-Save $known 'known' 'a backup of an older version still works'
    New-Item -ItemType Directory "$top\other" | Out-Null
    [IO.File]::WriteAllText("$top\other\file", 'stays')
    [IO.File]::WriteAllText("$top\b\$b\NewRunner\from.txt", "$top\other")
    $refused = try { & "$PSScriptRoot\restore-saves.ps1" -Backup $b -Runner NewRunner -Root "$top\b" -Yes | Out-Null; $false } catch { "$_" -like 'This is not a saves folder*' }
    if (-not $refused -or -not (Test-Path "$top\other\file")) { throw 'FAIL  a folder that is not a saves folder' }
    Write-Host 'ok    a folder that is not a saves folder is refused'
} finally {
    $env:APPDATA, $env:LOCALAPPDATA = $before
    Remove-Item $top -Recurse -Force -ErrorAction SilentlyContinue
}
