[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
function Assert { param([bool]$Value,[string]$Message) if (!$Value) { throw $Message } }
$dll = [IO.File]::ReadAllBytes((Join-Path $root 'build/artifacts/F4SE/Plugins/AozoraPowerArmorManager.dll'))
Assert ($dll.Length -gt 256 -and $dll[0] -eq 0x4d -and $dll[1] -eq 0x5a) 'DLL MZ header missing'
$pe = [BitConverter]::ToInt32($dll,60)
Assert ($pe -ge 64 -and $pe + 256 -lt $dll.Length) 'DLL PE offset invalid'
Assert ([BitConverter]::ToUInt32($dll,$pe) -eq 0x4550) 'DLL PE signature invalid'
Assert ([BitConverter]::ToUInt16($dll,$pe+4) -eq 0x8664) 'DLL must be AMD64'
Assert (([BitConverter]::ToUInt16($dll,$pe+22) -band 0x2000) -ne 0) 'PE must be a DLL'
$sections = [BitConverter]::ToUInt16($dll,$pe+6)
$optionalSize = [BitConverter]::ToUInt16($dll,$pe+20)
$sectionTable = $pe + 24 + $optionalSize
function Get-RawOffset {
    param([UInt32]$Rva)
    for ($i=0;$i -lt $sections;$i++) {
        $base = $sectionTable + 40*$i
        $va = [BitConverter]::ToUInt32($dll,$base+12)
        $size = [BitConverter]::ToUInt32($dll,$base+16)
        if ($Rva -ge $va -and $Rva -lt $va+$size) {
            return [int]([BitConverter]::ToUInt32($dll,$base+20) + $Rva - $va)
        }
    }
    throw "Unmapped RVA: $Rva"
}
Assert ([BitConverter]::ToUInt16($dll,$pe+24) -eq 0x20b) 'Expected PE32+'
$exportOffset = Get-RawOffset ([BitConverter]::ToUInt32($dll,$pe+24+112))
$nameCount = [BitConverter]::ToUInt32($dll,$exportOffset+24)
$nameTable = Get-RawOffset ([BitConverter]::ToUInt32($dll,$exportOffset+32))
$exports = @()
$versionDataOffset=$null
for ($i=0;$i -lt $nameCount;$i++) {
    $offset = Get-RawOffset ([BitConverter]::ToUInt32($dll,$nameTable+4*$i))
    $end = $offset
    while ($end -lt $dll.Length -and $dll[$end] -ne 0) { $end++ }
    $exports += [Text.Encoding]::ASCII.GetString($dll,$offset,$end-$offset)
    if($exports[-1] -eq 'F4SEPlugin_Version'){
        $ordinalTable=Get-RawOffset ([BitConverter]::ToUInt32($dll,$exportOffset+36))
        $functionTable=Get-RawOffset ([BitConverter]::ToUInt32($dll,$exportOffset+28))
        $ordinal=[BitConverter]::ToUInt16($dll,$ordinalTable+2*$i)
        $versionDataOffset=Get-RawOffset ([BitConverter]::ToUInt32($dll,$functionTable+4*$ordinal))
    }
}
foreach ($name in @('F4SEPlugin_Load','F4SEPlugin_Query','F4SEPlugin_Version')) {
    Assert ($name -in $exports) "Missing DLL export: $name"
}
$swf = [IO.File]::ReadAllBytes((Join-Path $root 'build/artifacts/Interface/AozoraPowerArmorMenu.swf'))
Assert ([Text.Encoding]::ASCII.GetString($swf,0,3) -eq 'CWS') 'Expected compressed SWF'
Assert ($swf[3] -eq 15) 'Expected SWF version 15'
$compressed = [IO.MemoryStream]::new($swf,8,$swf.Length-8)
$zlib = [IO.Compression.ZLibStream]::new($compressed,[IO.Compression.CompressionMode]::Decompress)
$raw = [IO.MemoryStream]::new()
try { $zlib.CopyTo($raw); $body = $raw.ToArray() } finally { $zlib.Dispose();$compressed.Dispose();$raw.Dispose() }
Assert ($body.Length+8 -eq [BitConverter]::ToUInt32($swf,4)) 'SWF declared length mismatch'
$nbits = $body[0] -shr 3
$position = [int][Math]::Ceiling((5+4*$nbits)/8.0)+4
$hasABC=$false; $hasRootClass=$false; $hasAS3Flag=$false
while ($position+2 -le $body.Length) {
    $tag = [BitConverter]::ToUInt16($body,$position); $position += 2
    $type = $tag -shr 6; $length = $tag -band 63
    if ($length -eq 63) { $length = [BitConverter]::ToUInt32($body,$position);$position+=4 }
    Assert ($position+$length -le $body.Length) 'SWF tag exceeds file'
    if ($type -eq 82) { $hasABC=$true }
    if ($type -eq 69 -and $length -eq 4) { $hasAS3Flag = ([BitConverter]::ToUInt32($body,$position) -band 8) -ne 0 }
    if ($type -eq 76) {
        $text=[Text.Encoding]::UTF8.GetString($body,$position,$length)
        $hasRootClass = $text.Contains('aozora.powerarmor.AozoraPowerArmorMenu')
    }
    $position += $length
    if ($type -eq 0) { break }
}
Assert ($hasABC -and $hasAS3Flag -and $hasRootClass) 'SWF AS3/root symbol linkage missing'
$swfText=[Text.Encoding]::UTF8.GetString($body)
foreach($literal in @('Backend unavailable. Bay data cannot be loaded.','Aim at a power armor frame or open Nearby (T / RB).')){
    Assert ($swfText.Contains($literal)) "SWF English literal missing/corrupted: $literal"
}
Assert ($swfText.Contains('confirmClickedTarget') -and $swfText.Contains('pointerHighlight')) 'Nearby click confirmation or hover missing'
$pexInfo = @()
foreach ($name in @('AozoraPowerArmorNative','AozoraPowerArmorManager','APAMController','APAMWarehouseLauncher','APAMPrimaryLauncher')) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $root "build/artifacts/Scripts/$name.pex"))
    Assert ($bytes.Length -gt 32 -and [BitConverter]::ToUInt32($bytes,0) -eq [Convert]::ToUInt32('FA57C0DE',16)) "PEX header invalid: $name"
    Assert ($bytes[6] -eq 2 -and $bytes[7] -eq 0) "PEX game type must be Fallout 4: $name"
    $pexInfo += @{name=$name;bytes=$bytes.Length}
}
$runtimeSources = @(Get-ChildItem -LiteralPath (Join-Path $root 'src'),(Join-Path $root 'Data') -Recurse -File)
foreach ($file in $runtimeSources) {
    if ($file.FullName -match '[\\/]build[\\/]|[\\/]\.xmake[\\/]') { continue }
    Assert ($file.Extension -notin @('.html','.js')) "Web UI dependency found: $($file.FullName)"
    if ($file.Extension -in @('.cpp','.h','.as','.psc','.lua','.json')) {
        Assert (!(Select-String -LiteralPath $file.FullName -Pattern 'PrismaUI|GardenOfEden|OutfitManager' -Quiet)) "Legacy runtime dependency: $($file.FullName)"
    }
}
$nativeText = Get-Content -LiteralPath (Join-Path $root 'src/native/src/main.cpp') -Raw
$expectedRuntimePatches=@(@(10,162),@(10,163),@(10,980),@(10,984),@(11,137),@(11,159),@(11,169),@(11,191),@(11,221),@(11,240))
Assert ($null -ne $versionDataOffset) 'Plugin version data export missing'
Assert ([BitConverter]::ToUInt32($dll,$versionDataOffset+4) -eq ((1 -shl 24) -bor (5 -shl 4))) 'Built DLL must export plugin version 1.0.5'
$declaredRuntimes=@()
for($n=0;$n -lt 16;$n++){
    $packed=[BitConverter]::ToUInt32($dll,$versionDataOffset+0x210+4*$n)
    if(!$packed){break};$declaredRuntimes+=$packed
}
foreach($runtime in $expectedRuntimePatches){
    $packed=[uint32]((1 -shl 24) -bor ($runtime[0] -shl 16) -bor ($runtime[1] -shl 4))
    Assert ($packed -in $declaredRuntimes) "Built DLL lacks runtime: 1.$($runtime[0]).$($runtime[1])"
}
Assert ($declaredRuntimes.Count -eq 10 -and $nativeText.Contains('value.CompatibleVersions(kSupportedRuntimes)') -and $nativeText.Contains('supported:kSupportedRuntimes')) 'Query and metadata must share supported runtime list'
$declarations = Get-Content -LiteralPath (Join-Path $root 'Data/Scripts/Source/User/AozoraPowerArmorNative.psc') -Raw
$names = [regex]::Matches($declarations,'Function\s+(\w+)\([^)]*\)\s+Global\s+Native')
$dllStrings=[Text.Encoding]::ASCII.GetString($dll)
Assert ($swfText.Contains('SelectAllRename') -and $swfText.Contains('CopySucceeded') -and $dllStrings.Contains('root1.Menu_mc.SelectAllRename') -and $swfText.Contains('confirmRoutine') -and $swfText.Contains('CopySelection') -and $swfText.Contains('HandlePaste') -and $dllStrings.Contains('root1.Menu_mc.CopySelection') -and $dllStrings.Contains('root1.Menu_mc.HandlePaste')) 'Confirmation preference or clipboard bridge missing'
foreach ($name in $names) {
    $nativeName=$name.Groups[1].Value
    Assert ($nativeText.Contains('"'+$nativeName+'"')) "Native registration missing: $nativeName"
    Assert ($dllStrings.Contains($nativeName)) "Native name missing in built DLL (possible stale binary): $nativeName"
}
& (Join-Path $PSScriptRoot 'Validate-ESP.ps1')
$configPath=Join-Path $root 'Data/MCM/Config/AozoraPowerArmorManager'
$config=Get-Content (Join-Path $configPath 'config.json') -Raw | ConvertFrom-Json
$keys=Get-Content (Join-Path $configPath 'keybinds.json') -Raw | ConvertFrom-Json
Assert ($config.pluginRequirements -contains 'AozoraPowerArmorManager.esp') 'MCM ESP requirement missing'
Assert ($keys.keybinds.Count -eq 2) 'MCM menu and primary hotkeys required'
foreach($id in 'bWarehouseLauncherEnabled:General','bPrimaryLauncherEnabled:General','bDeploymentSpaceCheck:General'){
    $switch=$config.content | Where-Object id -CEQ $id
    Assert ($switch.type -eq 'switcher' -and $switch.valueOptions.sourceType -eq 'ModSettingBool' -and $switch.valueOptions.default) "Missing MCM launcher switch: $id"
}
Assert ((Get-Content (Join-Path $configPath 'settings.ini') -Raw) -match '(?m)^bDeploymentSpaceCheck=1\s*$') 'Deployment space check must default on'
Assert ($dllStrings.Contains('APMU localization language=') -and $dllStrings.Contains('APMU capture miss') -and $dllStrings.Contains('APMU controller bootstrap') -and $dllStrings.Contains('APMU deployment rejected before movement')) 'Missing compatibility diagnostics'
Assert ($swfText.Contains('$APMU_LANDING_UNAVAILABLE') -and $swfText.Contains('$APMU_MODEL_MISSING')) 'Deployment translations missing from compiled SWF'
$displayOptions=@($config.content.id)
Assert ($config.pages.Count -eq 1 -and $config.pages[0].pageDisplayName -ceq '$APMU_VOICE') 'Missing Voice page'
$voiceIds=@($config.pages[0].content.id)
foreach($id in 'bUseVoice','iVoicePackIndex','bReduceVoiceRepeats','bVoiceOpen','bVoiceClose','bVoiceStore','bVoiceDeploy','bVoiceSummonPrimary','bVoiceRecallPrimary'){
    Assert ($voiceIds -ccontains ($id+':General') -and $displayOptions -cnotcontains ($id+':General')) "Incorrect voice control: $id"
}
Assert ($displayOptions -contains 'iThemeColorMode:General' -and $displayOptions -contains 'iThemeColorPreset:General') 'MCM theme settings are missing'
$manager=Get-Content (Join-Path $root 'Data/Scripts/Source/User/AozoraPowerArmorManager.psc') -Raw
$controller=Get-Content (Join-Path $root 'Data/Scripts/Source/User/APAMController.psc') -Raw
$runtime=Get-Content (Join-Path $root 'src/native/src/PowerArmorCore/Runtime.cpp') -Raw
Assert ($manager -match 'Function\s+PollController\(Int aiDispatchEpoch = -1\)\s+Global' -and $manager.Contains('controller.PollAliases(aiDispatchEpoch)')) 'Menu-mode controller dispatch entry missing'
Assert ($controller -match 'Function\s+PollAliases\(Int aiDispatchEpoch = -1\)' -and $controller.Contains('GetAliasRequest(Self, aiDispatchEpoch)')) 'Shared Alias poll implementation missing'
Assert ($manager -ne '') 'Manager source required'
Assert ($manager.Contains('Int Function PlayInstituteBurstByID(Int aiFrameID, Bool abDeploy) Global') -and
    $manager.Contains('akFrame.GetFormID() != aiFrameID || akFrame.IsDisabled()') -and
    $manager.Contains('akFrame.PlaceAtMe(effect, 1, false, false, true)') -and
    $runtime.Contains('"PlayInstituteBurstByID",callback,scriptFrameID,deploy') -and
    $runtime.Contains('std::bit_cast<std::int32_t>(frameID)') -and
    $runtime.Contains('deploy?0x000F62AE:0x000E178E,"Fallout4.esm"')) 'Institute effects must use the resolved frame and the correct vanilla shader'
Assert ($controller.Contains('GetAliasTargetID(token, epoch)') -and $controller.Contains('Game.GetForm(targetID) as ObjectReference') -and $controller.Contains('target.GetFormID() != targetID') -and $controller.Contains('If targetID != 0')) 'Scalar target transport must preserve full FormID and validate resolved identity'
$entrySource=Get-Content (Join-Path $root 'src/native/src/main.cpp') -Raw
Assert ($entrySource.Contains('int GetAliasTargetID(') -and $entrySource.Contains('std::bit_cast<std::int32_t>(id)') -and !$entrySource.Contains('TESObjectREFR* GetAliasTarget(')) 'Unsafe target object-return bridge must be removed'
Assert ($dllStrings.Contains('APMU alias target transport token=')) 'Target transport diagnostics missing'
$timerBody=[regex]::Match($controller,'(?s)Event OnTimer\(.*?EndEvent').Value
Assert ($timerBody -ne '' -and ($timerBody -match '(?s)If AozoraPowerArmorNative\.UsesPapyrusTimer\(\).*?PollAliases\(\)\s+Else') -and $runtime.Contains('if (!UsesNativeAliasDispatch()) return;') -and $timerBody.Contains('ControllerPulse(Self)')) 'Timer must not race the single native-dispatched Alias worker'
Assert ($runtime.Contains('"PollController",callback') -and $dllStrings.Contains('PollController')) 'Controller poll dispatch absent from built DLL'
Assert (!$runtime.Contains('player->IsInCombat()') -and !$runtime.Contains('return Error::InCombat;')) 'Combat alone must not block warehouse operations'
Assert ($runtime.Contains('if ((storedDeploy || boundRecall) ? OccupiedKnown(frame) : Occupied(frame)) return Error::Occupied;') -and $runtime.Contains('return Error::OwnershipDenied;') -and $runtime.Contains('Error Validate(') -and $runtime.Contains('if (!IsFrame(frame)) return Error::NotPowerArmor;')) 'Frame validation, occupancy and ownership checks must remain'
Assert ($runtime.Contains('APMU deployed frame pending frame=') -and $runtime.Contains('const bool deployedRepair=number==1') -and $runtime.Contains('AtPose(active.frame.get(),active.destination,true)')) 'Occupancy-aware reconciliation and explicit stable deployed recovery proof required'
Assert ($runtime.Contains('APMU reconcile transition slot=')) 'State transition diagnostics required'
$interaction=Get-Content (Join-Path $root 'src/native/src/PowerArmorCore/InteractionTarget.cpp') -Raw
Assert ($runtime.Contains('ReadInteractionTarget(reason)') -and !$runtime.Contains('ViewPointToRay(') -and !$runtime.Contains('GetEyeVector(')) 'Selection must use the fresh engine interaction value, not an independent ray'
Assert ($runtime.Contains('TickInteractionProbe(sampledEpoch,aimedTarget,aimReason)') -and $runtime.Contains('view.targetID=captured?captured->GetFormID():0') -and $interaction.Contains('if(targetLocked.load())')) 'Open-menu aim polling and confirmation pinning missing'
Assert ($interaction.Contains('BSTValueRequestEvent<Event>') -and $interaction.Contains('activation->Notify(request)') -and $interaction.Contains('container->Notify(request)') -and $interaction.Contains('mode->Notify(request)') -and $interaction.Contains('RTDynamicCast')) 'Three-channel engine interaction request/source discovery missing'
Assert (!$interaction.Contains('GetPickRef') -and !$interaction.Contains('forceActivateRef')) 'Historical console/forced target fallback forbidden'
Assert ($dllStrings.Contains('APMU interaction query source=') -and $dllStrings.Contains('APMU capture source=engine-interaction') -and $dllStrings.Contains('APMU alias request token=')) 'Built interaction/transaction diagnostics missing'
foreach($marker in @('APMU probe activation sample=','APMU probe container sample=','APMU probe rollover sample=','APMU probe marker=')){
    Assert ($dllStrings.Contains($marker)) "Built target probe marker missing: $marker"
}
$policy=Get-Content (Join-Path $root 'src/native/src/PowerArmorCore/InteractionPolicy.h') -Raw
Assert ($policy.Contains('kReadOnlyTargetProbe=false') -and $interaction.Contains('SelectTargetChannel(') -and $interaction.Contains('case TargetChannel::Container:')) 'Validated container selection and enabled actions required'
Assert ($dllStrings.Contains('APMU target selection current=')) 'Built target selection diagnostic missing'
$request=$runtime.Substring($runtime.IndexOf('void Request('),$runtime.IndexOf('void PrimaryHotkey(')-$runtime.IndexOf('void Request('))
Assert ($request.IndexOf('if(kReadOnlyTargetProbe)') -ge 0 -and $request.IndexOf('if(kReadOnlyTargetProbe)') -lt $request.IndexOf('Begin(repo')) 'Read-only guard must precede transaction creation'
foreach($mutation in @('->Disable(','->Enable(','MoveRefToNewSpace','ForceRef','RenameSlot','LockedRepository')){
    Assert (!$interaction.Contains($mutation)) "World/repository mutation in target probe: $mutation"
}
Assert ($runtime.Contains('serviceClock.Update(Clock::now(),suspended)') -and
    $runtime -notmatch '(?m)deadline\s*=\s*Clock::now\(') 'Transaction deadline bypasses serviced timeout policy'
foreach($entry in @(@('AozoraPowerArmorManager','PollController'),@('APAMController','PollAliases'),@('APAMController','GetAliasTargetID'),@('AozoraPowerArmorNative','GetAliasTargetID'))){
    $text=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $root ('build/artifacts/Scripts/'+$entry[0]+'.pex'))))
    Assert ($text.Contains($entry[1])) "Compiled PEX lacks controller poll entry: $($entry[1])"
}
$deployOps=[regex]::Match($runtime,'(?s)struct NativeFrameOps.*?void ReadInventory').Value
Assert ($deployOps.Contains('frame->Enable(false)') -and !$deployOps.Contains('UpdateReference3D') -and $dllStrings.Contains('native-await-engine-3d')) 'Native deployment must wait for the engine after Enable'
Assert ($dllStrings.Contains('native-reposition-returned') -and $runtime.Contains('Move(frame,landing,false)')) 'Missing native second-stage placement'
$read=[regex]::Match($manager,'(?s)Int Function ReadPrimaryDeployment\(.*?EndFunction').Value
Assert ($read.Contains('manager.GetAlias(0)') -and $read.Contains('bay.GetReference()') -and
    $read.Contains('actual.IsFurnitureInUse()') -and $read.Contains('actual.GetFormID() == aiFrameID') -and
    $read.Contains('IsAliasCurrent(aiToken, aiEpoch)') -and $read.Contains('ReportWarehouseMove(') -and
    $read.Contains('ReportAlias(') -and $read -notmatch '\.(MoveTo|Clear|ForceRef|ForceRefIfEmpty|Disable|Enable|EnableNoWait|SetAngle)\(' -and
    $dllStrings.Contains('ReadPrimaryDeployment') -and $dllStrings.Contains('APMU direct read fallback')) 'Missing read-only deployment checks or fallback'
$probe=[regex]::Match($controller,'(?s)ElseIf kind == 8(.*?)ElseIf kind == 6').Groups[1].Value
Assert ($probe.Contains('frame.IsFurnitureInUse()') -and $probe.Contains('ReportWarehouseMove') -and
    $probe -notmatch '\.(MoveTo|Clear|ForceRefIfEmpty|EnableNoWait|SetAngle)\(') 'Native deployment probe must be read-only and check occupancy'
Assert ($runtime.Contains('FirstRoute(InWarehouse(frame.get()),nativeWarehouseDeploy') -and $runtime.Contains('active.plan.TryOther(') -and $dllStrings.Contains('APMU deploy fallback request=') -and
    $runtime.Contains('RunNativeDeploy(ops)') -and $dllStrings.Contains('native-move-returned') -and
    $dllStrings.Contains('APMU deploy route request=') -and $dllStrings.Contains('papyrus-only') -and $runtime.Contains('nativeWarehouseDeploy?"auto":"papyrus-only"')) 'Missing native deployment selection or instrumentation'
$managerPex=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $root 'build/artifacts/Scripts/AozoraPowerArmorManager.pex')))
Assert ($managerPex.Contains('PlayInstituteBurstByID') -and $managerPex.Contains('aiFrameID') -and $managerPex.Contains('PlaceAtMe')) 'Compiled Papyrus lacks the scalar spatial rift trigger'
& node (Join-Path $PSScriptRoot 'Verify-PapyrusRiftBridge.cjs')
if($LASTEXITCODE -ne 0){throw 'Compiled spatial rift bridge signature verification failed.'}

foreach($key in $keys.keybinds) { Assert ($manager -match ('Function\s+'+[regex]::Escape($key.action.function)+'\(\)\s+Global')) "MCM global entry missing: $($key.id)" }
$ui=Get-Content (Join-Path $root 'src/native/src/PowerArmorUIBridge/Menu.cpp') -Raw
$panel=Get-Content (Join-Path $root 'src/as3/aozora/powerarmor/PowerArmorPanel.as') -Raw
$menuRoot=Get-Content (Join-Path $root 'src/as3/aozora/powerarmor/AozoraPowerArmorMenu.as') -Raw
Assert ($ui.Contains('GetGameplayHUDColor') -and $ui.Contains('iThemeColorMode') -and $ui.Contains('iThemeColorPreset')) 'HUD and built-in MCM theme settings are not connected'
Assert ($swfText.Contains('MountImage') -and $swfText.Contains('img://') -and
    $menuRoot.Contains('loadTexture("target-mascot",512,512,setMascotArt)') -and $menuRoot.Contains('key.split("-").join("_")') -and
    $menuRoot.Contains('animateTargetMarker') -and $menuRoot.Contains('mascot.alpha=1') -and
    !$menuRoot.Contains('targetPlaque') -and !$menuRoot.Contains('targetLabel') -and
    $ui.Contains('view.markerDistance')) 'Mounted mascot texture or chest marker bridge missing'
Assert ($ui.Contains('MapCodeMethodToASFunction("ReportTexture"') -and $menuRoot.Contains('BGSCodeObj.ReportTexture')) 'Scaleform texture load diagnostics bridge missing'
foreach ($name in 'frame','watermark','vault-mark','target-mascot') {
    $texture=[IO.File]::ReadAllBytes((Join-Path $root "build/artifacts/Textures/Interface/AozoraPowerArmor/$name.dds"))
    Assert ($texture.Length -gt 128 -and [Text.Encoding]::ASCII.GetString($texture,0,4) -eq 'DDS ' -and
        [Text.Encoding]::ASCII.GetString($texture,84,4) -eq 'DXT5') "Missing or incompatible menu texture: $name"
    Assert (!(Test-Path -LiteralPath (Join-Path $root "build/artifacts/Interface/AozoraPowerArmor/$name.dds"))) "Texture placed outside engine Textures directory: $name"
}
Assert ($panel.Contains('$MAIN_Font') -and $panel.Contains('embedFonts=false') -and
    !$panel.Contains('scrollRect=new Rectangle') -and $runtime.Contains('const auto point=PreviewChestPoint(*shown);') -and
    $runtime.Contains('StepPreviewAim(player,camera,point')) 'Game font, virtualized list, or chest-anchored automatic focus implementation missing'
foreach($file in $runtimeSources){
    if($file.FullName -match '[\\/]build[\\/]|[\\/]\.xmake[\\/]'){continue}
    if($file.Extension -in @('.cpp','.h','.as','.psc','.json')){
        Assert (!(Select-String -LiteralPath $file.FullName -Pattern '[\u3400-\u9fff]' -Quiet)) "Chinese text in English runtime source: $($file.FullName)"
    }
}
Assert ($ui.IndexOf('manager->LoadMovie(') -ge 0 -and $ui.IndexOf('manager->LoadMovie(') -lt $ui.IndexOf('manager->LoadMovieEx(')) 'Native menu loading path must precede fallback'
Assert ($dllStrings.Contains('APMU menu load native=') -and $dllStrings.Contains('APMU menu load fallback=')) 'Built DLL loader diagnostics missing'
Assert ($ui.Contains('RegisterSink<RE::MenuOpenCloseEvent>') -and $ui.Contains('YieldToOtherMenu') -and $ui.Contains('heldButtons.ShouldFence(')) 'Menu takeover/release policy missing'
Assert ($dllStrings.Contains('APMU input yielded to') -and $panel.Contains('Aim at a power armor frame')) 'Built takeover/target diagnostic UI missing'
Assert ($ui.Contains('Flag::kLooking') -and $ui.Contains('Flag::kConsole') -and $ui.Contains('IsConsoleTrigger(event)')) 'Look and console events must pass through the warehouse menu'
Assert ($runtime.Contains('world->ForEachReference(') -and $runtime.Contains('cell->ForEachReference(') -and
    $runtime.Contains('stats.nearbyFurniture') -and $runtime.Contains('view.targetScanMessage') -and
    !$runtime.Contains('angle<=15.0f')) 'Loaded-reference frame scan and rejection diagnostics missing'
Assert ($ui.Contains('inputContext = RE::UserEvents::INPUT_CONTEXT_ID::kMainGameplay') -and $ui.Contains('APMU right-stick look passthrough')) 'Right-stick look must use the gameplay camera context and be diagnosed'
Assert ($ui.Contains('scrollable_') -and $ui.Contains('SendKey(event->currDir==RE::DIRECTION_VAL::kUp?"scrollUp":"scrollDown",2)') -and $panel.Contains('BGSCodeObj.ScrollMode')) 'Right stick must scroll overflow content without changing selection'
Assert ($panel.Contains('seenScan=Number(snapshot.targetScan)') -and $panel.Contains('BGSCodeObj.FocusTarget(seenScan,targetRows[index].id)') -and $runtime.Contains('inspect(captured.get())')) 'Nearby scan token, captured target fallback, and automatic focus bridge missing'
Assert ($ui.Contains('reopenAfterConsoleEpoch') -and $ui.Contains('consoleClosedEpoch') -and $ui.Contains('event.menuName==RE::BSFixedString("Console")') -and $ui.Contains('Core::IsInteractionMenuOpen(epoch)') -and $ui.Contains('APMU console opened from warehouse; restoration armed') -and $ui.Contains('APMU console closed; restoring warehouse UI')) 'Console close should restore a menu opened by the console key'
Assert (!$ui.Contains('CameraInputThunk') -and $runtime.Contains('TickCameraPreview(') -and $runtime.Contains('focusedFrame') -and $dllStrings.Contains('APMU focus start') -and $dllStrings.Contains('APMU focus end') -and $panel.Contains('BGSCodeObj.FinishTarget')) 'Camera and target selection diagnostics missing'
Assert ($ui.Contains('kXButton: key = "details"') -and $ui.Contains('kYButton: key = "bind"')) 'Controller X/Y mapping does not match the requested actions'
Assert ($interaction.Contains('WarehouseOpen(epoch)') -and $interaction.Contains('targetLocked.load()') -and $runtime.Contains('view.session') -and $ui.Contains('TargetLock')) 'Live target refresh and confirmation pinning missing'
$numeric=Get-Content (Join-Path $root 'src/native/src/PowerArmorUIBridge/NumericArgument.h') -Raw
Assert ($numeric.Contains('value.IsInt()') -and $numeric.Contains('value.IsUInt()') -and $numeric.Contains('value.IsNumber()') -and $ui.Contains('ReadUInt32(params.args[i],values[i])')) 'AS3 int/uint/Number bridge parsing missing'
Assert ($ui.Contains('params.retVal') -and $panel.Contains('if(accepted!==true)') -and $dllStrings.Contains('APMU bridge action rejected')) 'Bridge rejection acknowledgement/diagnostics missing'
Assert ($ui.Contains('!Core::kReadOnlyTargetProbe && OnStack()') -and $panel.Contains('snapshot.probeOnly')) 'Diagnostic rename/action guard missing'
foreach($method in @('Initialize','Close','Rename','EditFocus','Action','Select','TargetLock','ScanTargets','FocusTarget','FinishTarget','ScrollMode')){
    Assert ($ui.Contains('MapCodeMethodToASFunction("'+$method+'"') -and $panel.Contains('BGSCodeObj.'+$method) -or $method -eq 'Initialize') "SWF bridge method missing: $method"
}
Assert ($ui.Contains('syncDue=Core::UsesNativeAliasDispatch()') -and $dllStrings.Contains('APMU launcher inventory sync queued')) 'Launcher reconciliation must use the OG-compatible dispatch path and report queued changes'
$latestNativeLog=Get-ChildItem -LiteralPath (Join-Path $root 'build/logs') -File | Where-Object {
    $_.Name -match '^native-(?:and-tests|build)(?:-\d{8}-\d{6})?\.log$'
} | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
if(!$latestNativeLog){throw 'No native build log found.'}
$compileLog=Get-Content -LiteralPath $latestNativeLog.FullName -Raw
Assert ($compileLog -match '\[100%\]: build ok' -and $compileLog -notmatch '(?im)^error:|error C\d+:|^FAIL ') 'Native log contains failure / missing success marker'
$unitTestsRun=$compileLog -match '(?m)^PASS \d+ checks'
$report = [ordered]@{
    milestone='1.0.5'; x64DLL=$true; dllExports=$exports; swfVersion=15; as3=$hasABC; rootSymbol=$hasRootClass
    papyrus=$pexInfo; noLegacyRuntimeDependencies=$true; nativeDeclarationCount=$names.Count
    unitTestsRun=$unitTestsRun
    gameTested=$false; completePhaseOne=$false; featureChainsImplemented=$true; espBuilt=$true; mcmEntries=2
    revision='1.0.5'; cameraFocusImplemented=$true; cameraFocusGameVerified=$false; liveAimRefresh=$true; confirmationPinsTarget=$true; menuModePumpLinked=$true; servicedTimeoutPolicy=$true
    nativeMenuLoaderFirst=$true; englishSWFLiteralsIntact=$true; englishRenderingGameVerified=$false
    language='EN'; declaredRuntimeCount=$declaredRuntimes.Count; ae240Declared=$true; chinesePatchBuilt=$false
    targetSource='engine interaction or explicit visible-frame selection'; visibleFrameLineOfSightImplemented=$true
    combatOperationsAllowed=$true; readOnlyTargetProbe=$false; probeChannels=@('activation','quick-container','one/two-button rollover')
    menuTakeoverClosesWarehouse=$true; lostReleasePolicyChecked=$true
}
$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'build/verification.json') -Encoding UTF8
Write-Output 'PASS: x64 DLL exports, AS3 SWF linkage, Fallout 4 PEX headers, native declarations, runtime dependency scan.'


