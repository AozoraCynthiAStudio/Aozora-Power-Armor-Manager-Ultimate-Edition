[CmdletBinding()]
param([string]$OutputPath=(Join-Path (Split-Path -Parent $PSScriptRoot) 'build/artifacts/AozoraPowerArmorManager.esp'))
$ErrorActionPreference='Stop'
$falloutMaster=if($env:APAM_FALLOUT_MASTER){$env:APAM_FALLOUT_MASTER}else{throw "Set APAM_FALLOUT_MASTER to Fallout4.esm"}
$paletteName=if($env:APAM_RECALL_PALETTE){$env:APAM_RECALL_PALETTE}else{'Violet'}
$palettes=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'recall-palettes.json') -Raw | ConvertFrom-Json -AsHashtable
if($paletteName -cnotin $palettes.Keys){throw "Unknown recall palette: $paletteName"}

function Join-Bytes([byte[][]]$Parts) {
    $stream=[IO.MemoryStream]::new()
    try { foreach($part in $Parts){$stream.Write($part,0,$part.Length)}; return ,$stream.ToArray() } finally {$stream.Dispose()}
}
function U16([UInt16]$Value){return ,[BitConverter]::GetBytes($Value)}
function U32([UInt32]$Value){return ,[BitConverter]::GetBytes($Value)}
function Z([string]$Value){return ,[Text.Encoding]::UTF8.GetBytes($Value+[char]0)}
function Sub([string]$Sig,[byte[]]$Bytes){return ,(Join-Bytes @([Text.Encoding]::ASCII.GetBytes($Sig),(U16 $Bytes.Length),$Bytes))}
function Record([string]$Sig,[UInt32]$ID,[byte[]]$Data){
    return ,(Join-Bytes @([Text.Encoding]::ASCII.GetBytes($Sig),(U32 $Data.Length),(U32 0),(U32 $ID),(U32 0),(U16 131),(U16 0),$Data))
}
function TransferShader([UInt32]$ID,[string]$Name,[bool]$Deploy,[uint32]$RecallPulse=0) {
    # EFSH DNAM, form version 106+: packed 157-byte schema in wbDefinitionsFO4.
    $data=[byte[]]::new(157)
    function Set-ShaderUInt([int]$Offset,[uint32]$Value){[BitConverter]::GetBytes($Value).CopyTo($data,$Offset)}
    function Set-ShaderFloat([int]$Offset,[single]$Value){[BitConverter]::GetBytes($Value).CopyTo($data,$Offset)}
    Set-ShaderUInt 0 5 # Source alpha
    Set-ShaderUInt 4 1 # Add blend operation
    Set-ShaderUInt 8 3 # Depth-test against scene geometry
    $pulseColor=if($Deploy){[uint32]0x00FFFFFF}else{$recallPulse}
    Set-ShaderUInt 12 $pulseColor
    $fadeIn=if($Deploy){0.05}else{0.42}
    $full=if($Deploy){0.20}else{0.29}
    $fadeOut=if($Deploy){0.75}else{0.29}
    Set-ShaderFloat 16 $fadeIn
    Set-ShaderFloat 20 $full
    Set-ShaderFloat 24 $fadeOut
    Set-ShaderFloat 32 $(if($Deploy){0}else{0.22})
    Set-ShaderFloat 36 $(if($Deploy){1}else{3.5})
    Set-ShaderFloat 40 $(if($Deploy){0.30}else{0.62})
    Set-ShaderFloat 44 $(if($Deploy){0.65}else{-1.1})
    Set-ShaderFloat 48 1.8
    Set-ShaderUInt 52 $pulseColor
    Set-ShaderFloat 56 $fadeIn
    Set-ShaderFloat 60 $full
    Set-ShaderFloat 64 $fadeOut
    Set-ShaderFloat 76 1
    Set-ShaderFloat 80 0.45
    Set-ShaderFloat 84 0.9
    Set-ShaderUInt 88 2 # Additive destination
    Set-ShaderFloat 96 1
    Set-ShaderFloat 100 255
    Set-ShaderFloat 104 255 # Keep holes mask fully open
    Set-ShaderUInt 108 0x002491AB # Vanilla ShockDamageFXS ambient sound
    Set-ShaderUInt 112 $pulseColor
    Set-ShaderUInt 116 $pulseColor
    $data[120]=4
    Set-ShaderFloat 121 1
    Set-ShaderFloat 125 1
    Set-ShaderFloat 129 1
    Set-ShaderFloat 137 0.5
    Set-ShaderFloat 141 1
    # Same particle flags as vanilla ShockDamageFXS. The NIF supplies the
    # electrical burst. Keep the separate legacy particle emitter disabled.
    Set-ShaderUInt 145 0x00038008
    Set-ShaderFloat 149 1
    Set-ShaderFloat 153 1
    return ,(Record 'EFSH' $ID (Join-Bytes @(
        (Sub 'EDID' (Z $Name)),
        (Sub 'ICON' (Z 'Effects\ShockTile02_d.DDS')),
        (Sub 'NAM7' (Z '')),
        (Sub 'NAM8' (Z '')),
        (Sub 'DATA' ([byte[]]::new(0))),
        (Sub 'DNAM' $data)
        (Sub 'MODL' (Z 'Effects\TeleportSparks01MPS.nif'))
    )))
}
# Full ESP: fixed form and alias IDs, no ESL flag or compaction.
$header=Join-Bytes @(
    (Sub 'HEDR' (Join-Bytes @([BitConverter]::GetBytes([single]1.0),(U32 18),(U32 0x80E)))),
    (Sub 'CNAM' (Z 'Aozora')),
    (Sub 'SNAM' (Z 'Aozora Power Armor Manager Ultimate Edition 1.0.0')),
    (Sub 'MAST' (Z 'Fallout4.esm')),(Sub 'DATA' ([byte[]]::new(8)))
)
$script='APAMController'
$vmad=Join-Bytes @((U16 6),(U16 2),(U16 1),(U16 $script.Length),[Text.Encoding]::ASCII.GetBytes($script),[byte[]](0),(U16 0),[byte[]](3),(U16 0),(U16 0),(U16 0))
$parts=[Collections.Generic.List[byte[]]]::new()
$parts.Add((Sub 'EDID' (Z 'APAM_PersistentManager')))
$parts.Add((Sub 'VMAD' $vmad))
# DNAM: U16 flags, U8 priority, unused, float delay, U8 type, 3 unused.
$parts.Add((Sub 'DNAM' (Join-Bytes @((U16 0x2011),[byte[]](50,0),[BitConverter]::GetBytes([single]0),[byte[]](0,0,0,0)))))
$parts.Add((Sub 'NEXT' ([byte[]]::new(0))))
$parts.Add((Sub 'ANAM' (U32 50)))
for($id=0;$id -lt 50;$id++){
    $parts.Add((Sub 'ALST' (U32 $id)))
    $parts.Add((Sub 'ALID' (Z ('APAM_Bay{0:D2}' -f ($id+1)))))
    $parts.Add((Sub 'FNAM' (U32 0x82))) # Optional + AllowDisabled only
    $parts.Add((Sub 'ALFR' (U32 0))) # forced NONE; filled explicitly by controller
    $parts.Add((Sub 'ALED' ([byte[]]::new(0))))
}
$quest=Record 'QUST' 0x01000800 (Join-Bytes $parts.ToArray())
$group=Join-Bytes @([Text.Encoding]::ASCII.GetBytes('GRUP'),(U32 ($quest.Length+24)),[Text.Encoding]::ASCII.GetBytes('QUST'),(U32 0),(U16 0),(U16 0),(U32 0),$quest)
$fx=Join-Bytes @((TransferShader 0x01000801 'APAM_TransferOutPulse' $false $palettes.Violet.pulse),(TransferShader 0x01000802 'APAM_TransferInPulse' $true))
$fxGroup=Join-Bytes @([Text.Encoding]::ASCII.GetBytes('GRUP'),(U32 ($fx.Length+24)),[Text.Encoding]::ASCII.GetBytes('EFSH'),(U32 0),(U16 0),(U16 0),(U32 0),$fx)
$encoded=& node (Join-Path $PSScriptRoot 'institute-explosions.cjs') $falloutMaster
if($LASTEXITCODE -ne 0){throw 'Could not copy vanilla Institute explosions'}
$gate=[Convert]::FromBase64String($encoded)
$gateGroup=Join-Bytes @([Text.Encoding]::ASCII.GetBytes('GRUP'),(U32 ($gate.Length+24)),[Text.Encoding]::ASCII.GetBytes('EXPL'),(U32 0),(U16 0),(U16 0),(U32 0),$gate)
# Instant, self-targeted script effect, as used by the extractor launcher.
$launcherEffectSettings=[Convert]::FromHexString('008E000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001000000FFFFFFFF0000000000000000010000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000200000000000000000000000000000000000000')
function LauncherEffect([uint32]$id,[string]$script,[string]$title) {
    $vmad=Join-Bytes @((U16 6),(U16 2),(U16 1),(U16 $script.Length),
        [Text.Encoding]::ASCII.GetBytes($script),[byte[]](0),(U16 0))
    return ,(Record 'MGEF' $id (Join-Bytes @((Sub 'EDID' (Z $script)),(Sub 'VMAD' $vmad),
        (Sub 'FULL' (Z $title)),(Sub 'DATA' $launcherEffectSettings))))
}
function LauncherItem([uint32]$id,[uint32]$effectID,[string]$name,[string]$title) {
    return ,(Record 'ALCH' $id (Join-Bytes @((Sub 'EDID' (Z $name)),(Sub 'OBND' ([byte[]]::new(12))),
        (Sub 'FULL' (Z $title)),(Sub 'DATA' ([byte[]]::new(4))),(Sub 'ENIT' ([byte[]]::new(20))),
        (Sub 'EFID' (U32 $effectID)),(Sub 'EFIT' ([byte[]](0,0,0,0,0,0,0,0,1,0,0,0))))))
}
function LauncherGroup([string]$sig,[byte[]]$records) {
    return ,(Join-Bytes @([Text.Encoding]::ASCII.GetBytes('GRUP'),(U32 ($records.Length+24)),
        [Text.Encoding]::ASCII.GetBytes($sig),(U32 0),(U16 0),(U16 0),(U32 0),$records))
}
$launcherEffects=Join-Bytes @(
    (LauncherEffect 0x01000809 'APAMWarehouseLauncher' 'Open Power Armor Warehouse'),
    (LauncherEffect 0x0100080A 'APAMPrimaryLauncher' 'Deploy or Recall Primary Power Armor')
)
$launcherItems=Join-Bytes @(
    (LauncherItem 0x01000807 0x01000809 'APAM_WarehouseLauncherItem' 'Aozora Power Armor - Warehouse'),
    (LauncherItem 0x01000808 0x0100080A 'APAM_PrimaryLauncherItem' 'Aozora Power Armor - Deploy / Recall Primary')
)
$bytes=Join-Bytes @((Record 'TES4' 0 $header),$group,$fxGroup,$gateGroup,
    (LauncherGroup 'MGEF' $launcherEffects),(LauncherGroup 'ALCH' $launcherItems))
function CellGroup([byte[]]$label,[uint32]$type,[byte[]]$body) {
    return ,(Join-Bytes @([Text.Encoding]::ASCII.GetBytes('GRUP'),(U32 ($body.Length+24)),
        $label,(U32 $type),(U32 0),(U32 0),$body))
}
# Animated image-space fade color only. No tint, blur or depth of field.
$flashData=[byte[]]::new(252)
(U32 1).CopyTo($flashData,0)
[BitConverter]::GetBytes([single]0.20).CopyTo($flashData,4)
(U32 4).CopyTo($flashData,0xEC)
$flashKeys=Join-Bytes @(
    foreach($key in @(@(0,0),@(0.035,0.105),@(0.11,0.045),@(0.20,0))){
        foreach($value in @($key[0],1,1,1,$key[1])){ ,[BitConverter]::GetBytes([single]$value) }
    }
)
$flash=Record 'IMAD' 0x0100080D (Join-Bytes @((Sub 'EDID' (Z 'APAM_DeployStartFlash')),(Sub 'DNAM' $flashData),(Sub 'NAM3' $flashKeys)))
$bytes=Join-Bytes @($bytes,(LauncherGroup 'IMAD' $flash))
$cellID=0x0100080B
$cell=Record 'CELL' $cellID (Join-Bytes @((Sub 'EDID' (Z 'APAMPrototypeStorage')),
    (Sub 'FULL' (Z 'APAM Prototype Storage')),(Sub 'DATA' (U16 1))))
$marker=Record 'REFR' 0x0100080C (Join-Bytes @((Sub 'EDID' (Z 'APAMPrototypeStorageMarker')),
    (Sub 'NAME' (U32 0x34)),(Sub 'DATA' ([byte[]]::new(24)))))
[BitConverter]::GetBytes([uint32]0x400).CopyTo($marker,8)
$persist=CellGroup (U32 $cellID) 8 $marker
$children=CellGroup (U32 $cellID) 6 $persist
$subBlock=CellGroup (U32 5) 3 (Join-Bytes @($cell,$children))
$block=CellGroup (U32 9) 2 $subBlock
$bytes=Join-Bytes @($bytes,(CellGroup ([Text.Encoding]::ASCII.GetBytes('CELL')) 0 $block))
New-Item -ItemType Directory -Force -Path (Split-Path $OutputPath) | Out-Null
[IO.File]::WriteAllBytes($OutputPath,$bytes)
Write-Output "ESP generated: $($bytes.Length) bytes; persistent Quest 0x800; alias IDs 0..49; transfer shaders 0x801/0x802; original Institute bursts with zero damage 0x805/0x806; no ESL."

