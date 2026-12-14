# Only accepts the unprivileged test build generated with --sandbox.
param([Parameter(Mandatory=$true)][string]$SandboxDirectory,
      [Parameter(Mandatory=$true)][string]$Build)
$ErrorActionPreference = 'Stop'
$setup = Join-Path $SandboxDirectory 'TestSetup.exe'
$folder = Join-Path $SandboxDirectory 'test-root'
$reg = 'HKCU:\Software\AstraListenerSetupTest'
if ((Test-Path $folder) -or (Test-Path $reg)) { throw 'Use an empty test location.' }
$app = "$folder\Astra Listener"
$menu = "$folder\Programs\Astra Listener"
$bundle = 'Astra Listener.vst3\Contents'
$vst = "$folder\Common Files\VST3"
$shell = New-Object -ComObject WScript.Shell
foreach ($pass in 1,2) {
    $p = Start-Process -FilePath $setup -ArgumentList '/S' -Wait -PassThru
    if ($p.ExitCode -ne 0) { throw "Setup failed ($($p.ExitCode))" }
    foreach ($file in 'x86_64-win\Astra Listener.vst3','Resources\moduleinfo.json') {
        $ref = Get-FileHash "$Build\Listener_artefacts\Release\VST3\$bundle\$file"
        if ((Get-FileHash "$vst\$bundle\$file").Hash -ne $ref.Hash) { throw "Mismatch in $file" }
    }
    if (!(Test-Path $reg) -or !(Test-Path "$app\Uninstall.exe")) { throw 'Uninstaller missing' }
    if ($shell.CreateShortcut("$menu\Cubase 12 with Astra.lnk").TargetPath -ne "$app\AstraLauncher.exe" -or
        $shell.CreateShortcut("$menu\Manage Astra API Key.lnk").Arguments -ne '--manage') { throw 'Shortcut check failed' }
    $p = Start-Process -FilePath "$app\AstraLauncher.exe" -ArgumentList '--test' -Wait -PassThru
    if ($p.ExitCode -ne 0) { throw 'Launcher test failed' }
    & "$Build\Release\BusCheck.exe" "$vst\$bundle\x86_64-win\Astra Listener.vst3"
    if ($LASTEXITCODE -ne 0) { throw 'Installed VST3 test failed' }
}
Set-Content "$app\unrelated.txt" 'keep'
$p = Start-Process -FilePath "$app\Uninstall.exe" -ArgumentList "/S _?=$app" -Wait -PassThru
if ($p.ExitCode -ne 0 -or (Test-Path "$vst\Astra Listener.vst3") -or (Test-Path $menu) -or
    (Test-Path $reg) -or (Test-Path "$app\AstraLauncher.exe") -or !(Test-Path "$app\unrelated.txt")) {
    throw 'Uninstall check failed'
}
Write-Output 'PASS: install, reinstall, VST3, launcher, shortcuts, uninstall and unrelated file preservation.'
