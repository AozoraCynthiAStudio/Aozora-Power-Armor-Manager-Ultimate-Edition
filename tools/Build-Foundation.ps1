[CmdletBinding()]
param(
    [string]$CommonLibF4 = (Join-Path (Split-Path -Parent $PSScriptRoot) 'vendor/CommonLibF4'),
    [string]$FlexSdk = $env:AOZORA_FLEX_SDK,
    [string]$CapricaRoot = $env:CAPRICA_ROOT,
    [string]$VisualStudio = $env:VSINSTALLDIR,
    [string]$FalloutData = $env:FALLOUT4_DATA,
    [switch]$Rebuild,
    [switch]$SkipNativeTests
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$logs = Join-Path $root 'build/logs'
New-Item -ItemType Directory -Force -Path $logs,(Join-Path $root 'build/tests') | Out-Null
$dev = Join-Path $VisualStudio 'Common7/Tools/VsDevCmd.bat'
foreach ($path in @($dev,(Join-Path $CommonLibF4 'xmake.lua'),(Join-Path $FlexSdk 'bin/mxmlc.bat'),(Join-Path $CapricaRoot 'Caprica.exe'))) {
    if (!(Test-Path -LiteralPath $path)) { throw "Missing toolchain component: $path" }
}
Get-Command xmake,java -ErrorAction Stop | Select-Object Name,Source | ConvertTo-Json | Set-Content (Join-Path $logs 'toolchain.json') -Encoding UTF8
if ($FalloutData) { $env:APAM_FALLOUT_MASTER=Join-Path $FalloutData "Fallout4.esm" }
$nativeScript = Join-Path $PSScriptRoot 'Build-Native.cmd'
foreach ($path in @($nativeScript,$dev,$CommonLibF4,$root)) {
    if ($path -match '["%!\r\n]') { throw 'Unsupported CMD path characters.' }
}
$start = [Diagnostics.ProcessStartInfo]::new()
$start.FileName = $env:ComSpec
$buildMode=if($Rebuild){'rebuild'}else{'incremental'}
$testMode=if($SkipNativeTests){'skip-tests'}else{''}
$start.Arguments = '/d /s /c ""' + $nativeScript + '" "' + $dev + '" "' + $CommonLibF4 + '" "' + $root + '" "' + $buildMode + '" "' + $testMode + '""'
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.RedirectStandardOutput = $true
$start.RedirectStandardError = $true
$start.StandardOutputEncoding = [Text.Encoding]::UTF8
$start.StandardErrorEncoding = [Text.Encoding]::UTF8
$process = [Diagnostics.Process]::new()
$process.StartInfo = $start
try {
    $null = $process.Start()
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    $process.WaitForExit()
    $result = [regex]::Replace(($stdout.Result + $stderr.Result),([char]27 + '\[[0-?]*[ -/]*[@-~]'),'')
    $logName=if($SkipNativeTests){'native-build'}else{'native-and-tests'}
    $result | Set-Content -LiteralPath (Join-Path $logs ($logName + '-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')) -Encoding UTF8
    $result | Set-Content -LiteralPath (Join-Path $logs ($logName + '.log')) -Encoding UTF8
    Write-Output $result
    $testFailed=!$SkipNativeTests -and ($result -notmatch '(?m)^PASS \d+ checks')
    if ($process.ExitCode -ne 0 -or $result -match '(?im)^error:|error C\d+:|^FAIL ' -or
        $testFailed -or $result -notmatch '\[100%\]: build ok') {
        throw "Native build did not pass (exit=$($process.ExitCode)); no artifacts promoted. See build/logs."
    }
} finally { $process.Dispose() }
$dll = Get-ChildItem -LiteralPath (Join-Path $root 'src/native/build') -Recurse -File -Filter 'AozoraPowerArmorManager.dll' | Select-Object -First 1
if (!$dll) { throw 'Native DLL missing after successful build.' }
$latestSource = Get-ChildItem -LiteralPath (Join-Path $root 'src/native/src') -Recurse -File | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
if ($dll.LastWriteTimeUtc -lt $latestSource.LastWriteTimeUtc) { throw 'Native DLL is older than implementation source.' }
$dllOutput = Join-Path $root 'build/artifacts/F4SE/Plugins'
New-Item -ItemType Directory -Force -Path $dllOutput | Out-Null
Copy-Item -LiteralPath $dll.FullName -Destination $dllOutput -Force
& (Join-Path $PSScriptRoot 'build-swf.ps1') -FlexSdk $FlexSdk *>&1 | Tee-Object -FilePath (Join-Path $logs 'swf.log')
& (Join-Path $PSScriptRoot 'Compile-Papyrus.ps1') -CapricaRoot $CapricaRoot *>&1 | Tee-Object -FilePath (Join-Path $logs 'papyrus.log')
& (Join-Path $PSScriptRoot 'Build-ESP.ps1') *>&1 | Tee-Object -FilePath (Join-Path $logs 'esp.log')
& (Join-Path $PSScriptRoot 'Verify-Foundation.ps1') *>&1 | Tee-Object -FilePath (Join-Path $logs 'verification.log')
& (Join-Path $PSScriptRoot 'Write-BuildManifest.ps1')
Write-Output 'Foundation build completed. No game/MO2 installation or runtime test performed.'
