[CmdletBinding()]
param([string]$FlexSdk = $env:AOZORA_FLEX_SDK)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($FlexSdk)) { throw 'Specify -FlexSdk or AOZORA_FLEX_SDK.' }
$FlexSdk = (Resolve-Path -LiteralPath $FlexSdk).Path
$compiler = Join-Path $FlexSdk 'bin/mxmlc.bat'
$player = Join-Path $FlexSdk 'frameworks/libs/player'
if (!(Test-Path -LiteralPath (Join-Path $player '11.2/playerglobal.swc'))) { throw 'Missing playerglobal 11.2.' }
$output = Join-Path $root 'build/artifacts/Interface/AozoraPowerArmorMenu.swf'
New-Item -ItemType Directory -Force -Path (Split-Path $output) | Out-Null
$oldPlayerGlobal = $env:PLAYERGLOBAL_HOME
$oldJavaOptions = $env:JAVA_TOOL_OPTIONS
try {
    $env:PLAYERGLOBAL_HOME = $player
    $env:JAVA_TOOL_OPTIONS = ($oldJavaOptions + ' -Dfile.encoding=UTF-8').Trim()
    & $compiler "-compiler.source-path=$root/src/as3" "-output=$output" '-default-size=1280,720' '-default-frame-rate=60' '-target-player=11.2' '-swf-version=15' '-static-link-runtime-shared-libraries=true' '--' "$root/src/as3/aozora/powerarmor/AozoraPowerArmorMenu.as"
    if ($LASTEXITCODE -ne 0) { throw "mxmlc failed: $LASTEXITCODE" }
    & $compiler "-compiler.source-path=$root/src/as3" "-output=$root/build/artifacts/Interface/AozoraDeployPulse.swf" '-default-size=1280,720' '-default-frame-rate=30' '-target-player=11.2' '-swf-version=15' '-static-link-runtime-shared-libraries=true' '--' "$root/src/as3/aozora/powerarmor/AozoraDeployPulse.as"
    if ($LASTEXITCODE -ne 0) { throw 'Deployment FX movie compile failed.' }
} finally { $env:PLAYERGLOBAL_HOME = $oldPlayerGlobal; $env:JAVA_TOOL_OPTIONS = $oldJavaOptions }
& (Join-Path $PSScriptRoot 'Build-UITextures.ps1')
Get-FileHash -LiteralPath $output -Algorithm SHA256
