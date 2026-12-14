# Run in Windows PowerShell 5.1. No elevation or API key needed for setup.
[CmdletBinding()]
param(
    [ValidateSet('Install','Test','Uninstall')]
    [string]$Action = 'Install',
    [string]$CubasePath = "$env:ProgramW6432\Steinberg\Cubase 12\Cubase12.exe"
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function New-AstraLauncher([string]$Output, [string]$HostPath, [string]$Stage) {
    $compiler = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
    if (!(Test-Path -LiteralPath $compiler)) { throw 'Install the 64-bit .NET Framework 4.x compiler.' }
    $source = Join-Path $PSScriptRoot 'AstraLauncher.cs'
    $config = Join-Path $Stage 'Installation.cs'
    $literal = $HostPath.Replace('"','""')
    Set-Content -LiteralPath $config -Encoding UTF8 -Value "internal static class Installation { public const string Cubase = @`"$literal`"; }"
    & $compiler /nologo /target:winexe /platform:x64 /reference:System.Security.dll /reference:System.Windows.Forms.dll /reference:System.Drawing.dll "/out:$Output" $config $source
    if ($LASTEXITCODE -ne 0) { throw 'Launcher compilation failed.' }
    $test = Start-Process -FilePath $Output -ArgumentList '--test' -Wait -PassThru
    if ($test.ExitCode -ne 0) { throw "Launcher self-test failed ($($test.ExitCode))." }
}

function Set-AstraShortcuts([string]$Exe, [string]$Desktop, [string]$Programs, [string]$HostPath, [bool]$Remove) {
    $shell = New-Object -ComObject WScript.Shell
    $title = 'Cubase ' + ([IO.Path]::GetFileNameWithoutExtension($HostPath) -replace '^Cubase','') + ' with Astra'
    $links = @{}
    $links[(Join-Path $Desktop "$title.lnk")] = ''
    $links[(Join-Path $Programs "$title.lnk")] = ''
    $links[(Join-Path $Programs 'Manage Astra API Key.lnk')] = '--manage'
    # Never claim a third-party shortcut with the same name.
    if (!$Remove) {
        foreach ($path in $links.Keys) {
            if ((Test-Path -LiteralPath $path) -and $shell.CreateShortcut($path).TargetPath -ne $Exe) {
                throw "Unrelated shortcut already exists at $path"
            }
        }
    }
    foreach ($dir in @($Desktop,$Programs)) {
        foreach ($file in Get-ChildItem -LiteralPath $dir -Filter '*.lnk' -File) {
            if ($file.Name -notmatch '^(Cubase [0-9.]+ with Astra|Manage Astra API Key)\.lnk$') { continue }
            if (($Remove -or !$links.ContainsKey($file.FullName)) -and $shell.CreateShortcut($file.FullName).TargetPath -eq $Exe) {
                Remove-Item -LiteralPath $file.FullName
            }
        }
    }
    if ($Remove) { return }
    foreach ($path in $links.Keys) {
        $link = $shell.CreateShortcut($path)
        $link.TargetPath = $Exe
        $link.Arguments = $links[$path]
        $link.WorkingDirectory = Split-Path -Parent $Exe
        $link.IconLocation = "$HostPath,0"
        $link.Save()
        $check = $shell.CreateShortcut($path)
        if ($check.TargetPath -ne $Exe -or $check.Arguments -ne $links[$path]) { throw "Shortcut verification failed at $path" }
    }
}


function Install-AstraLauncher($Build, $Folder, $Desktop, $Programs, $HostPath) {
    New-Item -ItemType Directory -Force -Path $Folder | Out-Null
    $exe = Join-Path $Folder 'AstraLauncher.exe'
    Copy-Item -LiteralPath $Build -Destination $exe -Force
    Set-AstraShortcuts $exe $Desktop $Programs $HostPath $false
}

function Remove-AstraLauncher($Folder, $Desktop, $Programs) {
    $exe = Join-Path $Folder 'AstraLauncher.exe'
    Set-AstraShortcuts $exe $Desktop $Programs '' $true
    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe }
}

function Test-AstraLauncher($Build, $Stage) {
    $desktop = Join-Path $Stage 'Desktop'
    $programs = Join-Path $Stage 'Programs'
    $folder = Join-Path $Stage 'Local AppData'
    New-Item -ItemType Directory -Path $desktop,$programs,$folder | Out-Null
    $keyFile = Join-Path $folder 'openai.dpapi'
    Set-Content -LiteralPath $keyFile -Value 'test marker'
    foreach ($version in 12,12,14) {
        $path = Join-Path $Stage "Cubase$version.exe"
        Install-AstraLauncher $Build $folder $desktop $programs $path
        if (@(Get-ChildItem -LiteralPath $Stage -Recurse -Filter '*.lnk').Count -ne 3) {
            throw 'Unexpected shortcut count after installation.'
        }
    }
    Remove-AstraLauncher $folder $desktop $programs
    if (Get-ChildItem -LiteralPath $Stage -Recurse -Filter '*.lnk') { throw 'Shortcut cleanup failed.' }
    if (Test-Path -LiteralPath (Join-Path $folder 'AstraLauncher.exe')) { throw 'Executable cleanup failed.' }
    if ((Get-Content -LiteralPath $keyFile) -ne 'test marker') { throw 'Saved key changed.' }
    Write-Output 'PASS: encryption, child environment, install, upgrade, shortcut cleanup and key preservation.'
}

if ($Action -eq 'Uninstall') {
    Remove-AstraLauncher (Join-Path $env:LOCALAPPDATA 'AstraListener') ([Environment]::GetFolderPath('Desktop')) ([Environment]::GetFolderPath('Programs'))
    Write-Output 'Launcher removed. Any saved key remains in %LOCALAPPDATA%\AstraListener\openai.dpapi.'
    return
}

$stage = Join-Path ([IO.Path]::GetTempPath()) ("Astra-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    $build = Join-Path $stage 'AstraLauncher.exe'
    if ($Action -eq 'Test') {
        New-AstraLauncher $build (Join-Path $stage 'Cubase12.exe') $stage
        Test-AstraLauncher $build $stage
        return
    }
    $file = Get-Item -LiteralPath $CubasePath
    if ($file.PSIsContainer -or $file.Name -notmatch '^Cubase[0-9]+(\.[0-9]+)?\.exe$') {
        throw 'Select the installed Cubase executable, for example Cubase12.exe.'
    }
    New-AstraLauncher $build $file.FullName $stage
    $folder = Join-Path $env:LOCALAPPDATA 'AstraListener'
    Install-AstraLauncher $build $folder ([Environment]::GetFolderPath('Desktop')) ([Environment]::GetFolderPath('Programs')) $file.FullName
    Write-Output "Installed launcher for $($file.FullName). Use the new desktop shortcut after closing Cubase."
} finally {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
