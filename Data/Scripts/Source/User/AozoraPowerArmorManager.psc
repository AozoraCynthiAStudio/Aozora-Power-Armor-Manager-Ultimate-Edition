ScriptName AozoraPowerArmorManager Extends Quest

; Positive result means the place call ran; explosions need not return a reference.
Int Function PlayInstituteBurstByID(Int aiFrameID, Bool abDeploy) Global
    If aiFrameID == 0
        Return -1
    EndIf
    ObjectReference akFrame = Game.GetForm(aiFrameID) as ObjectReference
    If akFrame == None || akFrame.GetFormID() != aiFrameID || akFrame.IsDisabled()
        Return -2
    EndIf
    Int effectID = 0x805
    If !abDeploy
        effectID = 0x806
    EndIf
    Explosion effect = Game.GetFormFromFile(effectID, "AozoraPowerArmorManager.esp") as Explosion
    If effect == None
        Return -4
    EndIf
    akFrame.PlaceAtMe(effect, 1, false, false, true)
    Return 1
EndFunction

; Read the live primary alias on both sides of native deployment. No mutations.
; The signed form ID preserves the complete bit pattern of dynamic references.
Int Function ReadPrimaryDeployment(Int aiToken, Int aiEpoch, Int aiFrameID, Bool abPreflight) Global
    APAMController manager = Game.GetFormFromFile(0x800, "AozoraPowerArmorManager.esp") as APAMController
    If manager == None || !manager.IsRunning() || !AozoraPowerArmorNative.IsAliasCurrent(aiToken, aiEpoch)
        Return -1
    EndIf
    ReferenceAlias bay = manager.GetAlias(0) as ReferenceAlias
    ObjectReference actual = None
    If bay != None
        actual = bay.GetReference()
    EndIf
    If abPreflight
        Int result = 20
        If actual != None && actual.GetFormID() == aiFrameID
            If actual.IsFurnitureInUse()
                result = 8
            Else
                result = 0
            EndIf
        EndIf
        AozoraPowerArmorNative.ReportWarehouseMove(manager, aiToken, aiEpoch, 1, actual, bay != None, result)
    Else
        AozoraPowerArmorNative.ReportAlias(manager, aiToken, aiEpoch, 1, actual, bay != None)
    EndIf
    Return 1
EndFunction

; Non-latent VM dispatch. Native limits this to one unfinished stack.
Function PollController(Int aiDispatchEpoch = -1) Global
    Quest manager = Game.GetFormFromFile(0x800, "AozoraPowerArmorManager.esp") as Quest
    APAMController controller = manager as APAMController
    If controller != None && manager.IsRunning()
        controller.PollAliases(aiDispatchEpoch)
    EndIf
EndFunction

Function OnMenuHotkey() Global
    EnsureController()
    AozoraPowerArmorNative.RequestToggleMenu()
EndFunction

Function OnPrimaryHotkey() Global
    EnsureController()
    AozoraPowerArmorNative.RequestPrimary()
EndFunction

Function EnsureController() Global
    Quest manager = Game.GetFormFromFile(0x800, "AozoraPowerArmorManager.esp") as Quest
    If manager == None
        Debug.Notification("Aozora Power Armor: persistent-reference ESP is not loaded.")
        Return
    EndIf
    If !manager.IsRunning()
        manager.Start()
    EndIf
    APAMController controller = manager as APAMController
    If controller != None
        controller.EnsureTimer()
    Else
        Debug.Notification("Aozora Power Armor: controller Quest script is not attached.")
    EndIf
EndFunction

; Called only when the native inventory reconciliation detects a mismatch.
Function SyncInventoryLauncherSilently(Int aiLocalID, Bool abEnabled) Global
    If aiLocalID != 0x807 && aiLocalID != 0x808
        Return
    EndIf
    Form item = Game.GetFormFromFile(aiLocalID, "AozoraPowerArmorManager.esp")
    Actor player = Game.GetPlayer()
    If item == None || player == None
        Return
    EndIf
    Int count = player.GetItemCount(item)
    If abEnabled && count == 0
        player.AddItem(item, 1, true)
    ElseIf !abEnabled && count > 0
        player.RemoveItem(item, count, true)
    EndIf
EndFunction

