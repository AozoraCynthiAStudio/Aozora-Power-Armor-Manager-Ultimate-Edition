[CmdletBinding()]
param([string]$CapricaRoot = $env:CAPRICA_ROOT)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root 'Data/Scripts/Source/User'
$output = Join-Path $root 'build/artifacts/Scripts'
New-Item -ItemType Directory -Force -Path $output | Out-Null
Push-Location -LiteralPath $root
try {
    & (Join-Path $CapricaRoot 'Caprica.exe') 'Data/Scripts/Source/User' '-r' '-i' 'Data/Scripts/Source/User' '-i' (Join-Path $CapricaRoot 'FO4_Source') '-f' (Join-Path $CapricaRoot 'FO4_Papyrus_Flags.flg') '-o' 'build/artifacts/Scripts'
    if ($LASTEXITCODE -ne 0) { throw "Caprica failed: $LASTEXITCODE" }
} finally { Pop-Location }
foreach ($name in @('AozoraPowerArmorNative.pex','AozoraPowerArmorManager.pex','APAMController.pex','APAMWarehouseLauncher.pex','APAMPrimaryLauncher.pex')) {
    if (!(Test-Path -LiteralPath (Join-Path $output $name))) { throw "Missing $name" }
}
