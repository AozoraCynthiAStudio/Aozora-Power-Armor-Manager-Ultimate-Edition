# v1.0.5 · 语音设置与移动修复 / Voice settings and movement fix

- MCM 新增独立的「语音」页面，六项语音提示均可单独开关，并可减少连续操作时的重复播报。  
  The new Voice page in MCM lets you toggle each of the six announcements and reduce repeated lines during rapid actions.

- 优化装甲库关闭时的输入处理，修复了偶尔无法移动的问题。  
  Improved input handling when closing the warehouse to fix an issue that could leave your character unable to move.

# v1.0.2 · 操作确认与仓位改名 / Action confirmations and bay names

- 在 MCM 中新增 **常规操作确认** 开关，默认开启。关闭后，在仓库中存储、部署或召回动力甲无需再次确认。<br>
  Added **Confirm routine actions** to MCM. It’s on by default. Turn it off to store, deploy or recall power armor from the warehouse without a second prompt.

- 仓位改名时，支持 **Ctrl+A** 全选、**Ctrl+C** 复制和 **Ctrl+V** 粘贴多语言文本。也可以用鼠标拖选部分文字，再复制或粘贴替换。<br>
  When renaming a bay, use **Ctrl+A** to select all, **Ctrl+C** to copy and **Ctrl+V** to paste multilingual text. You can also drag to select part of the name, then copy it or paste over it.

# v1.0.1 · 部署与召回改进 / Deployment and recall

- 修复切换地图后，主动力甲可能被误判为有人使用、无法召回仓库的问题。
  Fixed an issue where the primary suit could be flagged as occupied after changing areas, preventing recall.
- 放宽室内落点限制。小房间里，脚边的杂物和低栏杆不再轻易挡住部署。
  Improved deployment in tight interiors. Small objects near the feet and low railings are less likely to block placement.
- 根据地图自动选择部署方式。如果首次尝试结束后确认机甲仍在仓库原位，会换一种方式重试一次。
  Deployment now adapts to the current area. If the first attempt ends with the frame confirmed at its original warehouse position, the other method is tried once.
- MCM 新增“部署空间检测”开关，默认开启。关闭后可在特殊地形尝试部署，但机甲可能卡进墙里或悬空。
  Added a Deployment Space Check option in MCM, enabled by default. Turning it off allows placement on difficult terrain but may leave the frame stuck in a wall or floating.
- 仓库界面和 HUD 提示会按游戏语言加载翻译，缺失的条目沿用基础语言文件中的文本。
  The warehouse menu and HUD now use the game language and use the base language file for missing entries.

- [Translation Kit](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.1/AozoraPowerArmorManagerUE_1.0.1_TranslationKit.zip) · 新增可选的译者工具包，包含英文模板、172 条中英文对照、语言文件命名与安装说明，以及可选的 Node.js 校验脚本。普通玩家无需下载，请勿作为模组安装。
  Added an optional Translation Kit with an English template, 172 English–Chinese reference entries, a language file and installation guide, and an optional Node.js checker. For translators only. Do not install it as a mod.

# v1.0.0

First official release of **Aozora Power Armor Manager Ultimate Edition**, built with Fallout 4’s native Scaleform UI (SWF / ActionScript 3).

**[English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_EN_MO2.zip)** · [简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.0/AozoraPowerArmorManagerUE_1.0.0_CHS_Patch_MO2.zip)

中文玩家请先安装英文主包，再将简体中文补丁放在 MO2 左侧主包下方，覆盖同名文件。
