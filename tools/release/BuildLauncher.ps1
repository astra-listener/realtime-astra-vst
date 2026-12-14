# Run in 64-bit Windows PowerShell. No user settings or credentials are packaged.
param([Parameter(Mandatory=$true)][string]$OutputDirectory)
$ErrorActionPreference = 'Stop'
$root = (New-Item -Type Directory -Force -Path $OutputDirectory).FullName
$config = Join-Path $root 'Installation.cs'
$exe = Join-Path $root 'AstraLauncher.exe'
@'
internal static class Installation {
    public static readonly string Cubase = System.IO.Path.Combine(
        System.Environment.GetFolderPath(System.Environment.SpecialFolder.ProgramFiles),
        @"Steinberg\Cubase 12\Cubase12.exe");
}
'@ | Set-Content -LiteralPath $config -Encoding UTF8
$source = Join-Path $PSScriptRoot '..\windows\AstraLauncher.cs'
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /reference:System.Security.dll /reference:System.Windows.Forms.dll /reference:System.Drawing.dll "/out:$exe" $config $source
if ($LASTEXITCODE -ne 0) { throw 'Launcher build failed' }
$test = Start-Process -FilePath $exe -ArgumentList '--test' -PassThru -Wait
if ($test.ExitCode -ne 0) { throw 'Launcher self-test failed' }
Write-Output 'Release launcher built and self-test passed.'
