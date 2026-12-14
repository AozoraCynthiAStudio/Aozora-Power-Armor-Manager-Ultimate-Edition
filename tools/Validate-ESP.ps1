[CmdletBinding()]
param([string]$Path=(Join-Path (Split-Path -Parent $PSScriptRoot) 'build/artifacts/AozoraPowerArmorManager.esp'))
$ErrorActionPreference='Stop'
$falloutMaster=if($env:APAM_FALLOUT_MASTER){$env:APAM_FALLOUT_MASTER}else{throw "Set APAM_FALLOUT_MASTER to Fallout4.esm"}
$bytes=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Path))
function Require([bool]$Value,[string]$Text){if(!$Value){throw $Text}}
function Signature([int]$Offset){return [Text.Encoding]::ASCII.GetString($bytes,$Offset,4)}
function Subrecords([int]$Offset,[int]$Length){
    $records=[Collections.Generic.List[object]]::new();$end=$Offset+$Length
    while($Offset -lt $end){
        Require ($Offset+6 -le $end) 'Truncated subrecord header'
        $sig=Signature $Offset;$size=[BitConverter]::ToUInt16($bytes,$Offset+4);$data=$Offset+6
        Require ($data+$size -le $end) "Truncated subrecord $sig"
        $records.Add([pscustomobject]@{sig=$sig;size=$size;offset=$data});$Offset=$data+$size
    }
    return $records.ToArray()
}
Require ((Signature 0) -eq 'TES4') 'TES4 missing'
Require ([BitConverter]::ToUInt32($bytes,8) -eq 0) 'Full ESP required, no ESL/ESM flags'
$headerSize=[BitConverter]::ToInt32($bytes,4);$header=Subrecords 24 $headerSize
$hedr=$header | Where-Object sig -EQ 'HEDR';Require ($hedr.size -eq 12) 'HEDR size'
Require ([BitConverter]::ToUInt32($bytes,$hedr.offset+4) -eq 18) 'Record count'
Require ([BitConverter]::ToUInt32($bytes,$hedr.offset+8) -eq 0x80E) 'Next form ID'
$master=$header | Where-Object sig -EQ 'MAST'
Require ([Text.Encoding]::ASCII.GetString($bytes,$master.offset,$master.size).TrimEnd([char]0) -eq 'Fallout4.esm') 'Master mismatch'
$group=24+$headerSize;Require ((Signature $group) -eq 'GRUP') 'QUST group missing'
Require ((Signature ($group+8)) -eq 'QUST') 'Wrong group type'
$groupSize=[BitConverter]::ToUInt32($bytes,$group+4)
$fxGroup=$group+$groupSize
Require ($fxGroup+24 -le $bytes.Length) 'Effect group missing'
$quest=$group+24;Require ((Signature $quest) -eq 'QUST') 'Quest record missing'
Require ([BitConverter]::ToUInt32($bytes,$quest+12) -eq 0x01000800) 'Quest ID must be file-index 01 / local 800'
$size=[BitConverter]::ToUInt32($bytes,$quest+4)
Require ($quest+24+$size -eq $fxGroup) 'Quest size mismatch'
$subs=@(Subrecords ($quest+24) $size)
$vmad=$subs | Where-Object sig -EQ 'VMAD';$p=$vmad.offset
Require ([BitConverter]::ToUInt16($bytes,$p) -eq 6) 'VMAD version'
Require ([BitConverter]::ToUInt16($bytes,$p+2) -eq 2) 'VMAD object format'
Require ([BitConverter]::ToUInt16($bytes,$p+4) -eq 1) 'Quest script count'
$scriptLength=[BitConverter]::ToUInt16($bytes,$p+6)
Require ([Text.Encoding]::ASCII.GetString($bytes,$p+8,$scriptLength) -eq 'APAMController') 'Controller script binding'
$after=$p+8+$scriptLength
Require ($bytes[$after] -eq 0 -and [BitConverter]::ToUInt16($bytes,$after+1) -eq 0) 'Unexpected script flags/properties'
Require ($bytes[$after+3] -eq 3 -and [BitConverter]::ToUInt16($bytes,$after+4) -eq 0 -and
    [BitConverter]::ToUInt16($bytes,$after+6) -eq 0 -and [BitConverter]::ToUInt16($bytes,$after+8) -eq 0) 'Quest fragment/alias-script tail invalid'
Require ($after+10 -eq $p+$vmad.size) 'VMAD trailing data'
$dnam=$subs | Where-Object sig -EQ 'DNAM'
Require ($dnam.size -eq 12 -and [BitConverter]::ToUInt16($bytes,$dnam.offset) -eq 0x2011) 'Quest must start enabled and keep its instance'
$anam=$subs | Where-Object sig -EQ 'ANAM'
Require ($anam.size -eq 4 -and [BitConverter]::ToUInt32($bytes,$anam.offset) -eq 50) 'Next alias ID must be 50'
$aliases=@($subs | Where-Object sig -In @('ALST','ALID','FNAM','ALFR','ALED'))
Require ($aliases.Count -eq 250) 'Exactly 50 aliases required'
for($i=0;$i -lt 50;$i++){
    $part=$aliases[($i*5)..($i*5+4)]
    Require (($part.sig -join ',') -eq 'ALST,ALID,FNAM,ALFR,ALED') "Alias $i field order"
    Require ($part[0].size -eq 4 -and [BitConverter]::ToUInt32($bytes,$part[0].offset) -eq $i) "Alias $i ID"
    Require ([Text.Encoding]::ASCII.GetString($bytes,$part[1].offset,$part[1].size).TrimEnd([char]0) -eq ('APAM_Bay{0:D2}' -f ($i+1))) "Alias $i name"
    Require ([BitConverter]::ToUInt32($bytes,$part[2].offset) -eq 0x82) "Alias ${i}: only Optional/AllowDisabled permitted"
    Require ([BitConverter]::ToUInt32($bytes,$part[3].offset) -eq 0) "Alias $i must not initially claim a world reference"
    Require ($part[4].size -eq 0) "Alias $i terminator"
}
Require ((Signature $fxGroup) -eq 'GRUP' -and (Signature ($fxGroup+8)) -eq 'EFSH') 'EFSH group missing'
$riftGroup=$fxGroup+[BitConverter]::ToUInt32($bytes,$fxGroup+4)
Require ($riftGroup+48 -le $bytes.Length) 'Spatial rift group missing'
$effectOffset=$fxGroup+24
foreach($id in 0x01000801,0x01000802) {
    Require ((Signature $effectOffset) -eq 'EFSH') 'Effect shader record missing'
    Require ([BitConverter]::ToUInt32($bytes,$effectOffset+12) -eq $id) 'Effect shader ID mismatch'
    $effectLength=[BitConverter]::ToUInt32($bytes,$effectOffset+4)
    $effectSubs=@(Subrecords ($effectOffset+24) $effectLength)
    $shader=$effectSubs | Where-Object sig -EQ 'DNAM'
    Require ($shader.size -eq 157) 'Effect shader DNAM layout'
    $texture=$effectSubs | Where-Object sig -EQ 'ICON'
    Require ([Text.Encoding]::ASCII.GetString($bytes,$texture.offset,$texture.size).TrimEnd([char]0) -eq 'Effects\ShockTile02_d.DDS') 'Transfer texture path'
    Require ([BitConverter]::ToUInt32($bytes,$shader.offset+108) -eq 0x002491AB) 'Transfer sound reference'
    $duration=[BitConverter]::ToSingle($bytes,$shader.offset+16)+[BitConverter]::ToSingle($bytes,$shader.offset+20)+[BitConverter]::ToSingle($bytes,$shader.offset+24)
    Require ([Math]::Abs($duration-1.0) -lt 0.001) 'Transfer pulse must last one second'
    $model=$effectSubs | Where-Object sig -EQ 'MODL'
    Require ([Text.Encoding]::ASCII.GetString($bytes,$model.offset,$model.size).TrimEnd([char]0) -eq 'Effects\TeleportSparks01MPS.nif') 'Vanilla sparks model'
    Require ([BitConverter]::ToUInt32($bytes,$shader.offset+145) -eq 0x00038008) 'Vanilla model effect flags'
    Require ([BitConverter]::ToSingle($bytes,$shader.offset+100) -eq 255 -and [BitConverter]::ToSingle($bytes,$shader.offset+104) -eq 255) 'Pulse must preserve base geometry visibility'
    if($id -eq 0x01000802){
        $incoming=[byte[]]::new(24+$effectLength)
        [Array]::Copy($bytes,$effectOffset,$incoming,0,$incoming.Length)
        $incomingHash=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($incoming)).ToLowerInvariant()
        Require ($incomingHash -eq 'd2b83fd67838fdc3236cb53d745b5527dbd39814dc6ed92e4fd5b51831ee4b06') 'Deploy shader must match the user-approved 0.2.47 record'
    }
    $effectOffset+=24+$effectLength
}
Require ($effectOffset -eq $riftGroup) 'Unexpected records after transfer shaders'
Require ((Signature $riftGroup) -eq 'GRUP' -and (Signature ($riftGroup+8)) -eq 'EXPL') 'Missing Institute explosion group'
& node (Join-Path $PSScriptRoot 'institute-explosions.cjs') $falloutMaster verify $Path
Require ($LASTEXITCODE -eq 0) 'Vanilla Institute explosion comparison failed'
$group=$riftGroup+[BitConverter]::ToInt32($bytes,$riftGroup+4)
foreach($sig in 'MGEF','ALCH') {
    Require ((Signature $group) -eq 'GRUP' -and (Signature ($group+8)) -eq $sig) "Missing launcher group: $sig"
    $end=$group+[BitConverter]::ToInt32($bytes,$group+4)
    $record=$group+24
    for($i=0;$i -lt 2;$i++){
        $id=if($sig -eq 'MGEF'){0x01000809+$i}else{0x01000807+$i}
        Require ((Signature $record) -eq $sig -and [BitConverter]::ToUInt32($bytes,$record+12) -eq $id) "Launcher $sig FormID mismatch"
        $size=[BitConverter]::ToInt32($bytes,$record+4)
        $subs=Subrecords ($record+24) $size
        if($sig -eq 'MGEF'){
            $script=('APAMWarehouseLauncher','APAMPrimaryLauncher')[$i]
            $attach=$subs | Where-Object sig -EQ 'VMAD'
            Require ($attach.size -eq ($script.Length+11) -and
                [Text.Encoding]::ASCII.GetString($bytes,$attach.offset+8,$script.Length) -ceq $script) "Wrong launcher script: $script"
        }else{
            $link=$subs | Where-Object sig -EQ 'EFID'
            $weight=$subs | Where-Object sig -EQ 'DATA'
            Require ($link.size -eq 4 -and [BitConverter]::ToUInt32($bytes,$link.offset) -eq (0x01000809+$i)) 'Launcher effect link mismatch'
            Require ($weight.size -eq 4 -and [BitConverter]::ToSingle($bytes,$weight.offset) -eq 0) 'Launcher must be weightless'
        }
        $record+=24+$size
    }
    Require ($record -eq $end) "Unexpected data in launcher $sig group"
    $group=$end
}
Require ((Signature $group) -eq 'GRUP' -and (Signature ($group+8)) -eq 'IMAD' -and
    (Signature ($group+24)) -eq 'IMAD' -and [BitConverter]::ToUInt32($bytes,$group+36) -eq 0x0100080D) 'Deployment pulse record'
$flash=Subrecords ($group+48) ([BitConverter]::ToUInt32($bytes,$group+28))
$fade=$flash | Where-Object sig -EQ 'NAM3'
$data=$flash | Where-Object sig -EQ 'DNAM'
Require ($flash.Count -eq 3 -and $fade.size -eq 80 -and $data.size -eq 252 -and
    [BitConverter]::ToSingle($bytes,$data.offset+4) -eq [single]0.2 -and
    [BitConverter]::ToUInt32($bytes,$data.offset+0xEC) -eq 4) 'Deployment pulse duration and fade keys'
$group+=[BitConverter]::ToUInt32($bytes,$group+4)
$end=$bytes.Length
foreach($type in 0,2,3){
    Require ((Signature $group) -eq 'GRUP' -and [BitConverter]::ToUInt32($bytes,$group+12) -eq $type -and ($group+[BitConverter]::ToUInt32($bytes,$group+4)) -eq $end) 'Prototype CELL hierarchy'
    $group+=24
}
Require ((Signature $group) -eq 'CELL' -and [BitConverter]::ToUInt32($bytes,$group+12) -eq 0x0100080B) 'Prototype interior cell'
$group+=24+[BitConverter]::ToUInt32($bytes,$group+4)
foreach($type in 6,8){
    Require ((Signature $group) -eq 'GRUP' -and [BitConverter]::ToUInt32($bytes,$group+12) -eq $type -and ($group+[BitConverter]::ToUInt32($bytes,$group+4)) -eq $end) 'Prototype marker hierarchy'
    $group+=24
}
Require ((Signature $group) -eq 'REFR' -and [BitConverter]::ToUInt32($bytes,$group+12) -eq 0x0100080C -and ([BitConverter]::ToUInt32($bytes,$group+8) -band 0x400) -ne 0) 'Persistent prototype marker'
Require (($group+24+[BitConverter]::ToUInt32($bytes,$group+4)) -eq $end) 'Unexpected data after prototype marker'
$root=Split-Path -Parent $PSScriptRoot
@{questLocalID='00000800';aliases=50;aliasIDs='0..49';transferShaders=@('00000801','00000802');spatialRifts=@('00000805','00000806');spatialRiftModels=@{deploy='Effects\TeleportInFX.nif';recall='Effects\TeleportInFX.nif'};spatialRiftDamage=0;pulseSeconds=1;flags='Optional|AllowDisabled';fullESP=$true;questFlags='2011';vmadVersion=6;explosionsValidated=$true;gameLoaded=$false} |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $root 'build/esp-validation.json') -Encoding UTF8
Write-Output 'PASS: full ESP, Quest VMAD, 50 fixed aliases, two transfer shaders, two vanilla Institute bursts with zero damage.'
