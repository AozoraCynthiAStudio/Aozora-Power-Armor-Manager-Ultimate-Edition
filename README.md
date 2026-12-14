<div align="center">

# Aozora Power Armor Manager Ultimate Edition
### 青空动力甲仓库终极版

[![Release](https://img.shields.io/github/v/release/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition?style=flat-square&color=508772)](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest)
![Fallout 4](https://img.shields.io/badge/Game-Fallout%204-435c61?style=flat-square)
![UI](https://img.shields.io/badge/UI-Scaleform%20%2F%20AS3-588d78?style=flat-square)
![Input](https://img.shields.io/badge/Input-Keyboard%20%7C%20Mouse%20%7C%20Controller-8a7960?style=flat-square)

**[Download English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_EN_MO2.zip)** · [简体中文](README.zh-CN.md) · [Releases](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest) · [Report a bug](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues)

</div>

Keep your favorite suit one hotkey away. Bind it to **Bay 01**, deploy it when you need it, then step out and recall it. The other **49 bays** hold the rest of your collection, with a custom name for each bay.

![Two power armor frames in Sanctuary beside the warehouse menu, with an X-01 selected in Bay 07](docs/images/warehouse.jpg)

*Interface preview with sample bay names. The menu uses Fallout 4’s native Scaleform UI, built with SWF and ActionScript 3.*

<details>
<summary>Preview three of the six color presets</summary>

<p align="center">
  <img src="docs/images/green.png" width="30%" alt="Green">
  <img src="docs/images/amber.png" width="30%" alt="Amber">
  <img src="docs/images/lavender.png" width="30%" alt="Lavender">
</p>

</details>

## Install with Mod Organizer 2

Install [F4SE](https://f4se.silverlock.org/) and [Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327) for your game version. Use [Mod Configuration Menu](https://www.nexusmods.com/fallout4/mods/21497) to assign hotkeys and customize the interface.

| File | Who needs it | MO2 priority |
| --- | --- | --- |
| **[English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_EN_MO2.zip)** | Everyone | Install first |
| [简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_CHS_Patch_MO2.zip) | Simplified Chinese players | Place below the main file in the left pane |

Enable `AozoraPowerArmorManager.esp` once and launch the game through F4SE.

## Your first deployment

1. **Choose a frame.** Stand near an unoccupied suit and open **Aozora Power Armor - Warehouse** from the Pip-Boy’s Aid tab. If several suits are together, open **Nearby** and hover over a row to preview it. Click the row to confirm.
2. **Choose a bay.** Bind the selected frame to **01** for quick access, or store it in **02–50**. The warehouse moves the original frame with its equipped parts.
3. **Deploy on clear ground.** Ordinary bays become free when you deploy their frames. Bay 01 stays linked. Step out before recalling your primary suit, and deploy it before unbinding.

## Controls

| Warehouse action | Keyboard | Controller |
| --- | :---: | :---: |
| Select a bay | W / S or ↑ / ↓ | D-pad ↑ / ↓ |
| Change page | A / D or ← / → | D-pad ← / → |
| Store, deploy, recall or confirm | E | A |
| Browse nearby frames | T | RB |
| Inspect equipped parts | R | X |
| Bind, unbind or rename | Q | Y |
| Back or close | Esc / Tab | B |

**Prefer a hotkey?** In MCM, assign separate keys for the warehouse and your primary suit. You can also toggle the two Aid items independently, follow the HUD color or select a preset, choose a target marker, and switch between English and Chinese voices.

<details>
<summary>Compatibility, save safety and troubleshooting</summary>

The plugin declares support for Fallout 4 **1.10.162, 1.10.163, 1.10.980, 1.10.984, 1.11.137, 1.11.159, 1.11.169, 1.11.191 and 1.11.240**. Most in-game testing was on 1.10.163.

- Keep the save and its matching F4SE co-save together. If you use `PowerArmorMgr.dll`, retrieve your frames before switching. The two managers cannot run together.
- If a bay is protected, use **Check / Restore** and keep a known-good save.
- For [bug reports](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues), include the game and F4SE versions, bay number, steps and the relevant lines from `Documents/My Games/Fallout4/F4SE/AozoraPowerArmorManager.log`. Remove personal information before sharing.

</details>

---

[Build guide](docs/BUILD.md) · [Changelog](CHANGELOG.md) · [MIT license](LICENSE) · [Third-party notices](licenses/NOTICE.md)
