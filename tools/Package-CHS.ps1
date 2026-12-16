[CmdletBinding()]
param([string]$Version='1.0.1')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$release=Join-Path $root 'build/releases'
$enPackage=Join-Path $release "AozoraPowerArmorManagerUE_${Version}_EN_MO2.zip"
if(!(Test-Path -LiteralPath $enPackage)){throw 'Build the matching English package first.'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$staged=Join-Path $root 'build/chs/AozoraPowerArmorManager.esp'
New-Item -ItemType Directory -Force (Split-Path -Parent $staged) | Out-Null
$en=Join-Path $root 'translations/AozoraPowerArmorManager_en.txt'
$cn=Join-Path $root 'translations/AozoraPowerArmorManager_cn.txt'
$keys={param($p) @(Get-Content -LiteralPath $p -Encoding Unicode | ForEach-Object {($_ -split "`t",2)[0]})}
$enKeys=& $keys $en
$cnKeys=& $keys $cn
if(!$enKeys.Count -or @(Compare-Object $enKeys $cnKeys -CaseSensitive).Count -or
    @($enKeys|Select-Object -Unique).Count -ne $enKeys.Count){throw 'Translation key sets differ or contain duplicates.'}
$sources=@(
    (Join-Path $root 'src/as3/aozora/powerarmor/PowerArmorPanel.as'),
    (Join-Path $root 'Data/MCM/Config/AozoraPowerArmorManager/config.json'),
    (Join-Path $root 'Data/MCM/Config/AozoraPowerArmorManager/keybinds.json')
)
foreach($source in $sources){
    foreach($match in [regex]::Matches((Get-Content -LiteralPath $source -Raw),'\$APMU_[A-Z0-9][A-Z0-9_]*')){
        if($match.Value -cnotin $enKeys){throw "Missing translation key $($match.Value)"}
    }
}
$core=[IO.Compression.ZipFile]::OpenRead($enPackage)
try{
    $base=Join-Path (Split-Path -Parent $staged) 'base.esp'
    [IO.Compression.ZipFileExtensions]::ExtractToFile($core.GetEntry('AozoraPowerArmorManager.esp'),$base,$true)
    & node (Join-Path $PSScriptRoot 'localize-launchers.cjs') $base $staged
    if($LASTEXITCODE -ne 0){throw 'CHS ESP generation failed.'}
}finally{$core.Dispose()}
$patch=Join-Path $release "AozoraPowerArmorManagerUE_${Version}_CHS_Patch_MO2.zip"
$files=[ordered]@{
    'AozoraPowerArmorManager.esp'=$staged
    'Interface/Translations/AozoraPowerArmorManager_en.txt'=$cn
    'Interface/Translations/AozoraPowerArmorManager_cn.txt'=$cn
    'README_汉化补丁.txt'=(Join-Path $root 'translations/README_汉化补丁.txt')
}
$stream=[IO.File]::Open($patch,[IO.FileMode]::Create)
$zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Create)
try{
    foreach($name in $files.Keys){[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$files[$name],$name)}
}finally{$zip.Dispose();$stream.Dispose()}
$zip=[IO.Compression.ZipFile]::OpenRead($patch)
try {
    if($zip.Entries.Count -ne $files.Count){throw 'Unexpected files in CHS ZIP'}
    foreach($entry in $zip.Entries){
        $input=$entry.Open()
        try{$hash=(Get-FileHash -InputStream $input).Hash}finally{$input.Dispose()}
        if($hash -ne (Get-FileHash -LiteralPath $files[$entry.FullName]).Hash){throw "CHS ZIP hash mismatch: $($entry.FullName)"}
    }
}finally{$zip.Dispose()}
Write-Output "PASS: $($enKeys.Count) shared EN/CHS keys, $($files.Count) patch entries hash-verified."
Get-Item -LiteralPath $patch | Select-Object Name,Length
