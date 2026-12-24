[CmdletBinding()]
param([string]$Version='1.0.2')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Version -notmatch '^\d+\.\d+\.\d+$'){throw 'Invalid version'}
& (Join-Path $PSScriptRoot 'Verify-Foundation.ps1')
$verification=Get-Content (Join-Path $root 'build/verification.json') -Raw | ConvertFrom-Json
if(!$verification.espBuilt -or $verification.nativeDeclarationCount -ne 21){throw 'Implementation verification incomplete'}
if($verification.readOnlyTargetProbe){throw 'Functional package must enable native actions'}
& (Join-Path $PSScriptRoot 'Write-BuildManifest.ps1')
$release=Join-Path $root 'build/releases'
New-Item -ItemType Directory -Force -Path $release | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
$files=[ordered]@{}
$artifact=Join-Path $root 'build/artifacts'
Get-ChildItem -LiteralPath $artifact -Recurse -File | Where-Object {
    $_.FullName -notmatch '[\\/](?:Portal(?:Rim|Distortion)|Recall(?:Singularity|Warp(?:_n)?))\.(?:nif|bgem|dds)$'
} | ForEach-Object {
    $files[$_.FullName.Substring($artifact.Length+1).Replace('\','/')]=$_.FullName
}
$dataRoot=Join-Path $root 'Data'
Get-ChildItem -LiteralPath $dataRoot -Recurse -File | Where-Object Name -NE 'DeployImpact.wav' | ForEach-Object {
    $files[$_.FullName.Substring($dataRoot.Length+1).Replace('\','/')]=$_.FullName
}
$files['Interface/Translations/AozoraPowerArmorManager_en.txt']=Join-Path $root 'translations/AozoraPowerArmorManager_en.txt'
$files['Docs/AozoraPowerArmorManagerUE/README.md']=Join-Path $root 'README.md'
$files['Docs/AozoraPowerArmorManagerUE/README.zh-CN.md']=Join-Path $root 'README.zh-CN.md'
$files['Docs/AozoraPowerArmorManagerUE/CHANGELOG.md']=Join-Path $root 'CHANGELOG.md'
$files['Docs/AozoraPowerArmorManagerUE/LICENSE']=Join-Path $root 'LICENSE'
Get-ChildItem -LiteralPath (Join-Path $root 'licenses') -File | ForEach-Object {
    $files['Docs/AozoraPowerArmorManagerUE/licenses/'+$_.Name]=$_.FullName
}
function Write-Zip([string]$Path,[System.Collections.IDictionary]$Entries){
    $stream=[IO.File]::Open($Path,[IO.FileMode]::Create,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Create,$false)
    try {
        foreach($name in $Entries.Keys){
            if($name.StartsWith('/') -or $name.Contains('../')){throw 'Unsafe archive entry'}
            $entry=$zip.CreateEntry($name,[IO.Compression.CompressionLevel]::Optimal)
            $input=[IO.File]::OpenRead($Entries[$name]);$output=$entry.Open()
            try{$input.CopyTo($output)}finally{$input.Dispose();$output.Dispose()}
        }
    }finally{$zip.Dispose();$stream.Dispose()}
}
$install=Join-Path $release "AozoraPowerArmorManagerUE_${Version}_EN_MO2.zip"
Write-Zip $install $files
$zip=[IO.Compression.ZipFile]::OpenRead($install)
try{
    $names=@($zip.Entries | ForEach-Object FullName)
    foreach($name in @('AozoraPowerArmorManager.esp','F4SE/Plugins/AozoraPowerArmorManager.dll','Interface/AozoraPowerArmorMenu.swf',
        'Textures/Interface/AozoraPowerArmor/frame.dds','Textures/Interface/AozoraPowerArmor/watermark.dds',
        'Textures/Interface/AozoraPowerArmor/vault-mark.dds','Textures/Interface/AozoraPowerArmor/target-mascot.dds',
        'Scripts/APAMWarehouseLauncher.pex','Scripts/APAMPrimaryLauncher.pex','Scripts/APAMController.pex','Scripts/AozoraPowerArmorNative.pex','Scripts/AozoraPowerArmorManager.pex',
        'MCM/Config/AozoraPowerArmorManager/config.json','MCM/Config/AozoraPowerArmorManager/keybinds.json')){
        if($name -notin $names){throw "Missing required install entry: $name"}
    }
    if($names | Where-Object {$_ -match '^(Meshes|Materials|Textures)/AozoraPowerArmor/Portal(?:Rim|Distortion)\.'}){throw 'Obsolete planar portal assets must not be installed.'}
    foreach($entry in $zip.Entries){
        if($entry.FullName -like 'Interface/AozoraPowerArmor/*.dds'){throw "Texture installed outside Textures directory: $($entry.FullName)"}
        if($entry.FullName -match 'Prisma|GardenOfEden|\.html$|\.js$'){throw "Legacy runtime content in install ZIP: $($entry.FullName)"}
        $sha=[Security.Cryptography.SHA256]::Create();$input=$entry.Open()
        try{$hash=[BitConverter]::ToString($sha.ComputeHash($input)).Replace('-','')}finally{$input.Dispose();$sha.Dispose()}
        if($hash -ne (Get-FileHash -LiteralPath $files[$entry.FullName]).Hash){throw "Archive hash mismatch: $($entry.FullName)"}
    }
}finally{$zip.Dispose()}
$reviewEntries=[ordered]@{}
foreach($folder in @('docs','translations','licenses','tests','tools','Data','src/as3','src/native/src')){
    Get-ChildItem -LiteralPath (Join-Path $root $folder) -Recurse -File | ForEach-Object {
        $reviewEntries[$_.FullName.Substring($root.Length+1).Replace('\','/')]=$_.FullName
    }
}
foreach($name in @('README.md','README.zh-CN.md','CHANGELOG.md','LICENSE','.gitignore','src/native/xmake.lua','src/native/commonlibf4-plugin.cpp.in')){
    $reviewEntries[$name]=Join-Path $root $name
}
Get-ChildItem -LiteralPath (Join-Path $root 'build/logs'),$artifact -Recurse -File | Where-Object Name -NE 'package.log' | ForEach-Object {
    $reviewEntries[$_.FullName.Substring($root.Length+1).Replace('\','/')]=$_.FullName
}
Get-ChildItem -LiteralPath (Join-Path $root 'build') -File -Filter '*.json' | Where-Object Name -NE 'package-report.json' |
    ForEach-Object {$reviewEntries['build/'+$_.Name]=$_.FullName}
$sourceHashes=@($reviewEntries.Keys | Where-Object {$_ -notlike 'build/*'} | ForEach-Object {
    @{path=$_;sha256=(Get-FileHash -LiteralPath $reviewEntries[$_]).Hash.ToLowerInvariant()}
})
$sourceHashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $root 'build/source-manifest.json') -Encoding UTF8
$reviewEntries['build/source-manifest.json']=Join-Path $root 'build/source-manifest.json'
$review=Join-Path $release "AozoraPowerArmorManagerUE_${Version}_Review.zip"
Write-Zip $review $reviewEntries
$report=[ordered]@{
    version=$Version;language='EN';readOnlyTargetProbe=$false;milestone='1.0.2';installZIP=$install;reviewZIP=$review
    installSHA256=(Get-FileHash -LiteralPath $install).Hash.ToLowerInvariant()
    reviewSHA256=(Get-FileHash -LiteralPath $review).Hash.ToLowerInvariant()
    installEntries=$files.Count;reviewEntries=$reviewEntries.Count;entryHashesVerified=$true
    installed=$false;gameTested=$false;requiresSourceReview=$true
}
$report | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root 'build/package-report.json') -Encoding UTF8
Write-Output "PASS: install ZIP $($files.Count) entries, hash-verified; review ZIP $($reviewEntries.Count) entries."
Get-Item -LiteralPath $install,$review | Select-Object Name,Length
