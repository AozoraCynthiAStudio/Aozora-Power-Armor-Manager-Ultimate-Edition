ScriptName APAMController Extends Quest

Event OnInit()
    EnsureTimer()
EndEvent

Function EnsureTimer()
    StartTimer(0.1, 1)
EndFunction

Event OnTimer(Int aiTimerID)
    If aiTimerID != 1
        Return
    EndIf
    ; Liveness fallback only. Alias mutations have one native-dispatched worker,
    ; so an expired bind cannot race a timer-driven probe/cancellation.
    Int[] burst = AozoraPowerArmorNative.TakeOGLightning()
    If burst.Length == 2
        AozoraPowerArmorManager.PlayInstituteBurstByID(burst[0], burst[1] == 1)
    EndIf
    If AozoraPowerArmorNative.UsesPapyrusTimer()
        PollAliases()
    Else
        AozoraPowerArmorNative.ControllerPulse(Self)
    EndIf
    StartTimer(0.1, 1)
EndEvent

; Native DispatchStaticCall invokes this via the manager even when StartTimer
; stops advancing in menu mode. No waits, no synthetic Alias acknowledgement.
Function PollAliases(Int aiDispatchEpoch = -1)
    AozoraPowerArmorNative.ControllerPulse(Self)
    Int token = AozoraPowerArmorNative.GetAliasRequest(Self, aiDispatchEpoch)
    If token > 0
        Int epoch = AozoraPowerArmorNative.GetAliasEpoch(token)
        Int kind = AozoraPowerArmorNative.GetAliasKind(token)
        If kind == 4
            Int number = 1
            While number <= 50 && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                ReferenceAlias bay = GetAlias(number - 1) as ReferenceAlias
                ObjectReference actual = None
                If bay != None
                    actual = bay.GetReference()
                EndIf
                AozoraPowerArmorNative.ReportAlias(Self, token, epoch, number, actual, bay != None)
                number += 1
            EndWhile
            AozoraPowerArmorNative.FinishAliasScan(Self, token, epoch)
        ElseIf kind == 5
            ReferenceAlias primary = GetAlias(0) as ReferenceAlias
            ObjectReference remaining = None
            If primary != None && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                remaining = primary.GetReference()
                If remaining != None && remaining.GetFormID() == AozoraPowerArmorNative.GetAliasTargetID(token, epoch) && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                    primary.Clear()
                    remaining = primary.GetReference()
                EndIf
            EndIf
            AozoraPowerArmorNative.ReportAlias(Self, token, epoch, 1, remaining, primary != None)
        ElseIf kind == 8
            ; Read-only preflight. C++ checks the returned identity and moves the original.
            Int number = AozoraPowerArmorNative.GetAliasSlot(token)
            ReferenceAlias bay = GetAlias(number - 1) as ReferenceAlias
            ObjectReference frame = None
            Int probeResult = 20
            If bay != None && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                frame = bay.GetReference()
                If frame != None && frame.GetFormID() == AozoraPowerArmorNative.GetAliasTargetID(token, epoch)
                    If frame.IsFurnitureInUse()
                        probeResult = 8
                    Else
                        probeResult = 0
                    EndIf
                EndIf
            EndIf
            AozoraPowerArmorNative.ReportWarehouseMove(Self, token, epoch, number, frame, bay != None, probeResult)
        ElseIf kind == 6
            Int number = AozoraPowerArmorNative.GetAliasSlot(token)
            ReferenceAlias bay = GetAlias(number - 1) as ReferenceAlias
            ObjectReference frame = None
            If bay != None
                frame = bay.GetReference()
            EndIf
            Float[] destination = AozoraPowerArmorNative.WarehouseMoveDestination(token, epoch)
            Int moveResult = 20
            If frame != None && frame.GetFormID() == AozoraPowerArmorNative.GetAliasTargetID(token, epoch) && destination.Length == 5
                If frame.IsFurnitureInUse()
                    moveResult = 8
                Else
                ObjectReference target = Game.GetPlayer()
                If destination[0] == 1.0
                    target = Game.GetFormFromFile(0x80C, "AozoraPowerArmorManager.esp") as ObjectReference
                EndIf
                If target != None && AozoraPowerArmorNative.IsAliasCurrent(token, epoch, true)
                    frame.MoveTo(target, destination[1] - target.GetPositionX(), destination[2] - target.GetPositionY(), destination[3] - target.GetPositionZ(), false)
                    If destination[0] == 0.0 && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                        frame.SetAngle(0.0, 0.0, destination[4])
                        If frame.IsDisabled()
                            frame.EnableNoWait()
                        EndIf
                    EndIf
                    moveResult = 0
                EndIf
                EndIf
            EndIf
            If bay != None
                frame = bay.GetReference()
            EndIf
            AozoraPowerArmorNative.ReportWarehouseMove(Self, token, epoch, number, frame, bay != None, moveResult)
        ElseIf (kind >= 1 && kind <= 3) || kind == 7
            Int number = AozoraPowerArmorNative.GetAliasSlot(token)
            ReferenceAlias bay = GetAlias(number - 1) as ReferenceAlias
            ; FormIDs use the full signed Int bit pattern (dynamic FF IDs are negative).
            Int targetID = AozoraPowerArmorNative.GetAliasTargetID(token, epoch)
            ObjectReference target = None
            If targetID != 0 && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                target = Game.GetForm(targetID) as ObjectReference
                If target != None
                    If target.GetFormID() != targetID
                        target = None
                    EndIf
                EndIf
            EndIf
            If target == None
                Debug.Trace("APMU Alias target resolution failed: token=" + token + " epoch=" + epoch + " formID=" + targetID)
            EndIf
            If bay != None && target != None && AozoraPowerArmorNative.IsAliasCurrent(token, epoch)
                If kind == 1
                    ; Never replace a different reference. Both Bind and GetReference are verified by native.
                    If bay.GetReference() == None
                        Bool bound = bay.ForceRefIfEmpty(target)
                        If !bound
                            Debug.Trace("APMU Alias ForceRefIfEmpty failed: token=" + token + " slot=" + number + " formID=" + targetID)
                        EndIf
                    EndIf
                ElseIf kind == 3
                    ; Clear only the exact reference requested by the current transaction.
                    If bay.GetReference() == target
                        bay.Clear()
                    EndIf
                EndIf
            EndIf
            ObjectReference actual = None
            If bay != None
                actual = bay.GetReference()
            EndIf
            AozoraPowerArmorNative.ReportAlias(Self, token, epoch, number, actual, bay != None)
        EndIf
    EndIf
EndFunction

; Console-only probe. Holds a single original frame without modifying any bay.
ObjectReference prototypeFrame

Function PrototypeStore(Int aiFrameID)
    ObjectReference frame = Game.GetForm(aiFrameID) as ObjectReference
    ObjectReference marker = Game.GetFormFromFile(0x80C, "AozoraPowerArmorManager.esp") as ObjectReference
    If !AozoraPowerArmorNative.PrototypeFrameAllowed(frame) || marker == None
        PrototypeReport("Invalid frame or storage marker unavailable.")
        Return
    EndIf
    If frame.IsDisabled() || frame.GetParentCell() != Game.GetPlayer().GetParentCell() || frame.GetDistance(Game.GetPlayer()) > 512 || frame.IsFurnitureInUse()
        PrototypeReport("Use an empty, enabled test frame nearby.")
        Return
    EndIf
    If prototypeFrame != None && (prototypeFrame != frame || !PrototypeHasArrived(frame, Game.GetPlayer(), marker, 512.0))
        PrototypeReport("A prototype frame is already tracked. Use PrototypeRecall.")
        Return
    EndIf
    Int i = 0
    While i < 50
        ReferenceAlias bay = GetAlias(i) as ReferenceAlias
        If bay != None && bay.GetReference() == frame
            PrototypeReport("Select a frame outside the warehouse.")
            Return
        EndIf
        i += 1
    EndWhile
    prototypeFrame = frame
    frame.MoveTo(marker)
    PrototypeStatus()
EndFunction

Function PrototypeRecall()
    ObjectReference frame = prototypeFrame
    ObjectReference playerRef = Game.GetPlayer()
    ObjectReference marker = Game.GetFormFromFile(0x80C, "AozoraPowerArmorManager.esp") as ObjectReference
    If frame == None || marker == None
        PrototypeReport("No tracked frame or marker unavailable.")
        Return
    EndIf
    Bool moved = False
    Float[] landing
    ; A retry after successful arrival only checks the existing result.
    If frame.GetParentCell() == marker.GetParentCell() || frame.GetParentCell() == None
        Cell sourceCell = playerRef.GetParentCell()
        Int ticket = AozoraPowerArmorNative.RequestPrototypeLanding()
        landing = AozoraPowerArmorNative.ReadPrototypeLanding(ticket)
        Int attempts = 0
        While landing.Length == 0 && attempts < 20
            Utility.Wait(0.1)
            landing = AozoraPowerArmorNative.ReadPrototypeLanding(ticket)
            attempts += 1
        EndWhile
        If landing.Length != 7 || landing[0] != 1.0
            PrototypeReport("No safe landing. Armor is still stored.")
            Return
        EndIf
        If playerRef.GetParentCell() != sourceCell || Math.Abs(playerRef.GetPositionX() - landing[4]) > 16.0 || Math.Abs(playerRef.GetPositionY() - landing[5]) > 16.0 || Math.Abs(playerRef.GetPositionZ() - landing[6]) > 12.0 || prototypeFrame != frame || frame.GetParentCell() != marker.GetParentCell()
            PrototypeReport("Player or frame moved during the landing check. Retry recall.")
            Return
        EndIf
        PrototypeReport("Landing selected: x=" + landing[1] + " y=" + landing[2] + " z=" + landing[3])
        moved = True
        frame.MoveTo(playerRef, landing[1] - playerRef.GetPositionX(), landing[2] - playerRef.GetPositionY(), landing[3] - playerRef.GetPositionZ(), false)
    EndIf
    Int settle = 0
    While prototypeFrame == frame && !PrototypeHasArrived(frame, playerRef, marker, 400.0) && settle < 20
        Utility.Wait(0.1)
        settle += 1
    EndWhile
    If prototypeFrame == frame && PrototypeHasArrived(frame, playerRef, marker, 400.0)
        If moved
            Float x = frame.GetPositionX()
            Float y = frame.GetPositionY()
            Float z = frame.GetPositionZ()
            PrototypeReport("Arrival position: x=" + x + " y=" + y + " z=" + z)
            If Math.Abs(x - landing[1]) > 48.0 || Math.Abs(y - landing[2]) > 48.0 || Math.Abs(z - landing[3]) > 48.0
                If !frame.IsFurnitureInUse()
                    frame.MoveTo(marker)
                    If frame.GetParentCell() == marker.GetParentCell()
                        PrototypeReport("Arrival missed the landing. Armor returned to storage.")
                        Return
                    EndIf
                EndIf
                PrototypeReport("Arrival missed the landing. Frame remains tracked.")
                PrototypeStatus()
                Return
            EndIf
        EndIf
        frame.SetAngle(0.0, 0.0, playerRef.GetAngleZ())
        PrototypeReport("Rotation after recall: x=" + frame.GetAngleX() + " y=" + frame.GetAngleY() + " z=" + frame.GetAngleZ())
        PrototypeStatus()
        prototypeFrame = None
        PrototypeReport("Arrived. Check that the same armor can be entered.")
    Else
        PrototypeStatus()
    EndIf
EndFunction

Bool Function PrototypeHasArrived(ObjectReference frame, ObjectReference playerRef, ObjectReference marker, Float distance)
    Cell frameCell = frame.GetParentCell()
    If frameCell == None || frameCell == marker.GetParentCell() || frame.IsDisabled() || !frame.Is3DLoaded()
        Return False
    EndIf
    If frameCell != playerRef.GetParentCell()
        WorldSpace world = playerRef.GetWorldSpace()
        If world == None || frame.GetWorldSpace() != world
            Return False
        EndIf
    EndIf
    Return frame.GetDistance(playerRef) <= distance
EndFunction

Function PrototypeStatus()
    If prototypeFrame == None
        PrototypeReport("No prototype frame tracked.")
        Return
    EndIf
    PrototypeReport("frame=" + prototypeFrame.GetFormID() + " cell=" + prototypeFrame.GetParentCell() + " disabled=" + prototypeFrame.IsDisabled() + " loaded3D=" + prototypeFrame.Is3DLoaded())
EndFunction

Function PrototypeReport(String asMessage)
    AozoraPowerArmorNative.PrototypeLog(asMessage)
    Debug.Notification(asMessage)
EndFunction
