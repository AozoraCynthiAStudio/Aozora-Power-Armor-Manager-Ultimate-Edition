ScriptName AozoraPowerArmorNative Hidden

Function RequestToggleMenu() Global Native
Function RequestCloseMenu() Global Native
Function RequestPrimary() Global Native
Bool Function ControllerPulse(Quest akQuest) Global Native
Int Function GetAliasRequest(Quest akQuest, Int aiDispatchEpoch = -1) Global Native
Int Function GetAliasKind(Int aiToken) Global Native
Int Function GetAliasSlot(Int aiToken) Global Native
Int Function GetAliasEpoch(Int aiToken) Global Native
Bool Function IsAliasCurrent(Int aiToken, Int aiEpoch, Bool abBeginMove = false) Global Native
Int Function GetAliasTargetID(Int aiToken, Int aiEpoch) Global Native
Function ReportAlias(Quest akQuest, Int aiToken, Int aiEpoch, Int aiSlot, ObjectReference akRef, Bool abAliasExists) Global Native
Function FinishAliasScan(Quest akQuest, Int aiToken, Int aiEpoch) Global Native

Function RequestInventoryLauncher(Bool abPrimary) Global Native

Bool Function PrototypeFrameAllowed(ObjectReference akFrame) Global Native
Function PrototypeLog(String asMessage) Global Native

Int Function RequestPrototypeLanding() Global Native
Float[] Function ReadPrototypeLanding(Int aiTicket) Global Native

Float[] Function WarehouseMoveDestination(Int aiToken, Int aiEpoch) Global Native

Bool Function UsesPapyrusTimer() Global Native

Int[] Function TakeOGLightning() Global Native

Function ReportWarehouseMove(Quest akQuest, Int aiToken, Int aiEpoch, Int aiSlot, ObjectReference akRef, Bool abExists, Int aiResult) Global Native
