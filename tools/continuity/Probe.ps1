# Windows PowerShell 5.1. Offline unless explicitly invoked with -Live.
[CmdletBinding()]
param([switch]$Live, [switch]$LauncherKey, [switch]$Capacity)
$ErrorActionPreference = 'Stop'
if ($LauncherKey -and !$Live) { throw 'LauncherKey requires Live' }
$dir = Join-Path ([IO.Path]::GetTempPath()) ("AstraProbe-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
try {
    $exe = Join-Path $dir 'Probe.exe'
    & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /platform:x64 /reference:System.Security.dll /reference:System.Web.Extensions.dll "/out:$exe" "$PSScriptRoot\Probe.cs"
    if ($LASTEXITCODE) { throw 'Compilation failed' }
    if ($Capacity -and $LauncherKey) { & $exe --launcher-live --capacity }
    elseif ($Capacity -and $Live) { & $exe --live --capacity }
    elseif ($LauncherKey) { & $exe --launcher-live }
    elseif ($Live) { & $exe --live }
    else { & $exe }
    if ($LASTEXITCODE) { throw "Experiment stopped ($LASTEXITCODE)" }
} finally {
    Remove-Item -LiteralPath $dir -Recurse -Force
}
