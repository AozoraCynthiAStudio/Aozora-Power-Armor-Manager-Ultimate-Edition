ScriptName APAMWarehouseLauncher Extends ActiveMagicEffect

Event OnEffectStart(Actor akTarget, Actor akCaster)
    If akTarget != Game.GetPlayer()
        Return
    EndIf
    AozoraPowerArmorNative.RequestInventoryLauncher(False)
    If UI.IsMenuOpen("PipboyMenu")
        UI.CloseMenu("PipboyMenu")
    EndIf
EndEvent
