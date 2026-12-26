# Aozora Power Armor Manager Ultimate Edition

**One-key deployment and recall · 50 armor bays · Keyboard, mouse and controller**

[Download the English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.5/AozoraPowerArmorManagerUE_1.0.5_EN_MO2.zip) · [中文](../README.md) · [Build guide](BUILD.md) · [Releases](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest)

Bind your favorite power armor to Bay 01. Press a hotkey to deploy it, then step out and press the same key to recall it. Name the other 49 bays to organize your collection by model, paint job or purpose.

**v1.0.5** The new Voice page in MCM lets you toggle each of the six announcements and reduce repeated lines during rapid actions. Improved input handling when closing the warehouse to fix an issue that could leave your character unable to move. [See changes](../CHANGELOG.md).

![The warehouse menu in Sanctuary with Bay 07 selected](images/warehouse.jpg)

<details>
<summary>Preview Green, Amber and Lavender</summary>

<p align="center">
  <img src="images/green.png" width="31%" alt="Green">
  <img src="images/amber.png" width="31%" alt="Amber">
  <img src="images/lavender.png" width="31%" alt="Lavender">
</p>

</details>

*Interface previews use sample bay names and contents.*

## Features

- **Original frames.** Store the actual frame with its equipped parts. Inspect the parts before choosing which suit to deploy.
- **Nearby selection.** Browse the list to turn the camera toward each frame. Choose the vanilla crosshair or the Aozora mascot as your marker.
- **Pip-Boy launchers.** Open the warehouse or deploy and recall your primary suit from the Aid tab. Each launcher can be enabled separately and replenishes automatically when enabled.
- **Appearance and voice.** Follow your HUD color or pick one of six presets. Choose a male or female voice in English or Chinese, or mute announcements.

## How bays work

| Bay | First use | After deployment |
| --- | --- | --- |
| **01 · Primary** | Select an unoccupied frame and press **Q / Y** to bind it. | The frame stays linked. Step out to recall it. |
| **02–50 · Storage** | Select an empty bay and press **E / A** to store a frame. | The bay is free for another frame. |

To switch primary suits, deploy the current one, unbind it in Bay 01, then select another frame. Leave a clear, level space in front of you when deploying.

## Controls

| Action | Keyboard | Controller |
| --- | :---: | :---: |
| Select a bay | W / S or ↑ / ↓ | D-pad or left stick up / down |
| Change page | A / D or ← / → | D-pad or left stick left / right |
| Store, deploy, recall or confirm | E / Enter | A |
| Browse nearby frames | T | RB |
| Inspect parts | R | X |
| Bind, unbind or rename | Q | Y |
| Back or close | Tab / Esc | B |

When several frames are parked together, open **Nearby** with **T / RB**. Hover to preview a frame and left-click its row to select it. Check the target name at the top of the warehouse before storing.

## Installation

1. Install [F4SE](https://f4se.silverlock.org/) and [Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327) for your game version. Install the [Visual C++ x64 runtime](https://aka.ms/vs/17/release/vc_redist.x64.exe) if needed.
2. Install the **[English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.5/AozoraPowerArmorManagerUE_1.0.5_EN_MO2.zip)** in MO2 and enable `AozoraPowerArmorManager.esp`.
3. For Simplified Chinese, put the matching **[CHS patch](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.5/AozoraPowerArmorManagerUE_1.0.5_CHS_Patch_MO2.zip)** below the main file in MO2’s left pane so it wins conflicts. Use a font that supports Chinese characters.
4. Launch through F4SE. Aim at an unoccupied frame and use **Aozora Power Armor - Warehouse** in the Pip-Boy’s Aid tab.

[Mod Configuration Menu](https://www.nexusmods.com/fallout4/mods/21497) is optional. It provides separate hotkeys for the warehouse and primary suit, plus appearance and audio settings.

**The author has tested the mod in-game on both Fallout 4 OG and AE.**

<details>
<summary>Compatibility, saves and troubleshooting</summary>

The plugin declares support for 1.10.162, 1.10.163, 1.10.980, 1.10.984, 1.11.137, 1.11.159, 1.11.169, 1.11.191, 1.11.221 and 1.11.240.

- If you use `PowerArmorMgr.dll`, retrieve stored frames before disabling it. The two managers cannot run together.
- Back up the save and matching `.f4se` file together. If a bay is protected, use **Check / Restore** and keep your known-good save.
- [Report a bug](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues) with your game and F4SE versions, bay number, steps and relevant lines from `Documents/My Games/Fallout4/F4SE/AozoraPowerArmorManager.log`. Remove personal information first.

</details>

## Source and credits

The [native plugin](../src/native) uses F4SE, CommonLibF4 and CommonLibShared. The [menus](../src/as3) use ActionScript 3. See [Data](../Data) for Papyrus sources, MCM settings and audio.

[Build guide](BUILD.md) · [MIT license](../LICENSE) · [Third-party notices](../licenses/NOTICE.md) · [Changelog](../CHANGELOG.md) · [Aozora Item Extractor Ultimate Edition](https://github.com/AozoraCynthiAStudio/Aozora-Item-Extractor-Ultimate-Edition)

## [Translation Kit](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.5/AozoraPowerArmorManagerUE_1.0.5_TranslationKit.zip)

The optional Translation Kit includes an English template, 189 English–Chinese reference entries, a language file and installation guide, and an optional Node.js checker. For translators only. Do not install it as a mod. [Instructions](../tools/translation-kit/README.md) · [Language guide](../tools/translation-kit/Language-Guide.md)
