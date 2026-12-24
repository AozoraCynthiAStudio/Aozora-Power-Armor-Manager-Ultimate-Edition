$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$verificationPath = Join-Path $root 'build/verification.json'
if (!(Test-Path -LiteralPath $verificationPath)) { throw 'Run Verify-Foundation.ps1 before writing the manifest.' }
$verification=Get-Content -LiteralPath $verificationPath -Raw | ConvertFrom-Json
$probe=$verification.readOnlyTargetProbe -eq $true
$files = Get-ChildItem -LiteralPath (Join-Path $root 'build/artifacts') -Recurse -File | ForEach-Object {
    [ordered]@{path=$_.FullName.Substring($root.Length + 1);bytes=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant()}
}
[ordered]@{
    milestone=if($probe){'S2 read-only target diagnostic; game observation pending'}else{'1.0.2 release build'}
    revision=$verification.revision;language=$verification.language;readOnlyTargetProbe=$probe
    artifacts=@($files)
    verificationSHA256=(Get-FileHash -LiteralPath $verificationPath).Hash.ToLowerInvariant()
    gameTested=$false;installed=$false
} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'build/build-manifest.json') -Encoding UTF8
