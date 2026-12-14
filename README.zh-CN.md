<div align="center">

# Aozora Power Armor Manager Ultimate Edition
### 青空动力甲仓库终极版

[![Release](https://img.shields.io/github/v/release/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition?style=flat-square&color=508772)](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest)
![Fallout 4](https://img.shields.io/badge/Game-Fallout%204-435c61?style=flat-square)
![UI](https://img.shields.io/badge/UI-Scaleform%20%2F%20AS3-588d78?style=flat-square)
![Input](https://img.shields.io/badge/Input-Keyboard%20%7C%20Mouse%20%7C%20Controller-8a7960?style=flat-square)

**[下载英文主包](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_EN_MO2.zip)** · **[下载简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_CHS_Patch_MO2.zip)** · [English](README.md) · [反馈问题](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues)

</div>

把最常穿的动力甲绑定到 **01 号主仓位**，出发前一键部署，离开机甲后再按一次就能召回。剩下的 **49 个普通仓位** 可以分别命名，方便按型号、涂装或用途整理收藏。

![庇护山庄的两台机甲与仓库面板，当前选中 07 号仓位的 X-01](docs/images/warehouse.jpg)

*界面预览使用示例仓位。菜单基于《辐射 4》原生 Scaleform 界面系统，以 SWF 和 ActionScript 3 构建。*

<details>
<summary>展开查看荒原绿、琥珀和薰衣草三种配色</summary>

<p align="center">
  <img src="docs/images/green.png" width="30%" alt="Green">
  <img src="docs/images/amber.png" width="30%" alt="Amber">
  <img src="docs/images/lavender.png" width="30%" alt="Lavender">
</p>

</details>

## 安装与汉化

准备与游戏版本匹配的 [F4SE](https://f4se.silverlock.org/) 和 [Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327)。使用 [MCM](https://www.nexusmods.com/fallout4/mods/21497) 设置热键和界面选项。

| MO2 左侧顺序 | 下载 | 用途 |
| :---: | --- | --- |
| 上 | **[英文主包](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_EN_MO2.zip)** | 所有玩家都要安装 |
| 下 | **[简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_CHS_Patch_MO2.zip)** | 覆盖主包同名文件，不能单独使用 |

右侧只启用一个 `AozoraPowerArmorManager.esp`，通过 F4SE 启动游戏。汉化包含仓库界面、MCM 和背包启动器，需要游戏字体支持简体中文。

## 第一次使用

1. **选机甲。** 对准无人使用的机甲，从哔哔小子消耗品栏使用「青空动力甲 · 仓库」。多台机甲停在一起时，打开「附近」，悬停预览，左键单击确认。
2. **选仓位。** 常用机甲绑定到 **01 号**，其余机甲存入 **02–50 号**。仓库移动原机架，保留已安装的装甲部件。
3. **找开阔地部署。** 普通仓位在部署后腾空，主仓位持续绑定。离开机甲后可以召回主甲。要换绑，请先部署主甲，再解除绑定。

## 操作速查

| 仓库操作 | 键盘 | 手柄 |
| --- | :---: | :---: |
| 选择仓位 | W / S 或 ↑ / ↓ | 十字键 ↑ / ↓ |
| 翻页 | A / D 或 ← / → | 十字键 ← / → |
| 入库、部署、召回或确认 | E | A |
| 选择附近机甲 | T | RB |
| 查看装甲部件 | R | X |
| 绑定、解绑或改名 | Q | Y |
| 返回或关闭 | Esc / Tab | B |

**不想每次打开背包？** 在 MCM 中分别设置仓库热键和主甲热键。两个消耗品启动器可独立开关。界面可以跟随 HUD 颜色，也可以使用六种预设配色。附近标记、语音语言及声音也可以单独调整。

<details>
<summary>兼容性、存档与问题反馈</summary>

插件声明支持 **1.10.162、1.10.163、1.10.980、1.10.984、1.11.137、1.11.159、1.11.169、1.11.191、1.11.221 和 1.11.240**。主要实测版本为 1.10.163。

- 备份存档时保留同名的 F4SE 存档。如果正在使用 `PowerArmorMgr.dll`，请先取回机甲再切换，两套管理器不能同时使用。
- 仓位进入保护状态时，保留正常存档，使用「检查／恢复」。
- [反馈问题](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues)时，请附上游戏及 F4SE 版本、仓位号、复现步骤，以及「文档/My Games/Fallout4/F4SE/AozoraPowerArmorManager.log」中的相关片段。公开前请移除个人信息。

</details>

---

[构建说明](docs/BUILD.md) · [更新记录](CHANGELOG.md) · [MIT 许可](LICENSE) · [第三方声明](licenses/NOTICE.md)
