<div align="center">

# Aozora Power Armor Manager Ultimate Edition
### 青空动力甲仓库终极版

**主甲一键部署与召回 · 50 个独立仓位 · 键鼠与手柄**

[![Release](https://img.shields.io/github/v/release/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition?style=flat-square)](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest)
![Fallout 4](https://img.shields.io/badge/Game-Fallout%204-435c61?style=flat-square)
![Scaleform](https://img.shields.io/badge/UI-Scaleform%20%2F%20AS3-588d78?style=flat-square)
![Input](https://img.shields.io/badge/Input-Keyboard%20%7C%20Mouse%20%7C%20Controller-8a7960?style=flat-square)

[下载 / Downloads](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/latest) · [English](docs/README_EN.md) · [构建说明](docs/BUILD.md) · [许可](LICENSE)

</div>

## 这是什么？

《辐射 4》的动力甲管理模组。把常穿的那套绑定到 **01 号主仓位**，出发时按一下热键部署，离开机甲后再按一次召回。其余 **49 个普通仓位** 可以分别命名，按型号、涂装或用途整理收藏。

**English** · Store up to 50 power armor frames and deploy or recall your primary suit with one hotkey. [English guide](docs/README_EN.md) · **[Download the English main file](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_EN_MO2.zip)**

**v1.0.2**  可在 MCM 关闭“常规操作确认”，跳过存储、部署和召回的二次确认。仓位改名支持鼠标拖选、Ctrl+A 全选、Ctrl+C 复制和 Ctrl+V 多语言粘贴。[查看更新内容](CHANGELOG.md)。中文玩家请先安装[英文主包](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_EN_MO2.zip)，再用[简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_CHS_Patch_MO2.zip)覆盖。

## 界面预览

![庇护山庄的两台机甲与仓库主界面，当前选中 07 号仓位的 X-01](docs/images/warehouse.jpg)

<details>
<summary>展开查看三种主题配色 · 荒原绿、琥珀、薰衣草</summary>

<p align="center">
  <img src="docs/images/green.png" width="31%" alt="荒原绿">
  <img src="docs/images/amber.png" width="31%" alt="琥珀">
  <img src="docs/images/lavender.png" width="31%" alt="薰衣草">
</p>

</details>

*以上为界面预览，仓位名称和内容使用示例数据。*

## 功能

| 功能 | 实际行为 |
| --- | --- |
| 主甲快捷操作 | 在 MCM 绑定主甲热键，或使用背包里的「青空动力甲 · 部署／收回主甲」 |
| 仓位管理 | 存放原机架及已安装的装甲部件，查看详情，给普通仓位改名 |
| 附近机甲 | 在列表中切换目标，镜头随之转向对应机架，支持原版准星和辐射娘标记 |
| 背包启动器 | 仓库和主甲各有一个消耗品启动器，可独立开关，开启后自动补发 |
| 界面与语音 | 跟随 HUD 颜色或选择六种预设配色，提供中英文男女声和静音选项 |

## 主仓位和普通仓位有什么区别？

| 仓位 | 首次使用 | 部署后 |
| --- | --- | --- |
| **01 主仓位** | 选中机架，按 **Q / Y** 绑定 | 继续绑定这台机甲，离开机甲后可一键召回 |
| **02–50 普通仓位** | 选择空仓位，按 **E / A** 入库 | 仓位腾空，可以存入另一台机甲 |

想换主甲时，先部署当前主甲，在 01 号仓位解除绑定，再选择新的机架。部署前请在身前留出平坦的空地。

## 操作

| 操作 | 键盘 | 手柄 |
| --- | :---: | :---: |
| 上下选择 | W / S 或 ↑ / ↓ | 方向键上下或左摇杆 |
| 左右翻页 | A / D 或 ← / → | 方向键左右或左摇杆 |
| 入库、部署、召回或确认 | E / Enter | A |
| 选择附近机甲 | T | RB |
| 查看部件 | R | X |
| 绑定、解绑或改名 | Q | Y |
| 返回或关闭 | Tab / Esc | B |

多台动力甲停在一起时，按 **T / RB** 打开「附近」。鼠标悬停可预览机架，左键单击确认选择，返回仓库后再核对顶部的目标名称。

## 安装

1. 安装与游戏版本匹配的 [F4SE](https://f4se.silverlock.org/)、[Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327) 和 [VC++ x64 运行库](https://aka.ms/vs/17/release/vc_redist.x64.exe)。
2. 在 MO2 安装 **[英文主包](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_EN_MO2.zip)**，启用 `AozoraPowerArmorManager.esp`。
3. 如需中文，将 **[简体中文补丁](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_CHS_Patch_MO2.zip)** 放在 MO2 左侧主包下方，覆盖同名文件。右侧仍只启用一个 ESP，游戏字体需支持简体中文。
4. 通过 F4SE 启动游戏，对准无人使用的机架，在哔哔小子消耗品栏使用「青空动力甲 · 仓库」。

[MCM](https://www.nexusmods.com/fallout4/mods/21497) 可选。安装后可分别设置仓库热键和主甲热键，并调整界面与语音。

**OG 和 AE 均已通过作者实机验证。**

<details>
<summary>版本兼容、存档保护与问题反馈</summary>

- 插件声明支持 1.10.162、1.10.163、1.10.980、1.10.984、1.11.137、1.11.159、1.11.169、1.11.191、1.11.221 和 1.11.240。
- 若正在使用 `PowerArmorMgr.dll`，请先在原环境取回机甲，再停用旧管理器。两套管理器不能同时使用。
- 备份时保留游戏存档和同名的 `.f4se` 文件。仓位进入保护状态时，请保留正常存档并使用「检查／恢复」。
- [反馈问题](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/issues)时，请附游戏及 F4SE 版本、仓位号、复现步骤和日志片段。日志通常位于「文档/My Games/Fallout4/F4SE/AozoraPowerArmorManager.log」，公开前请移除个人信息。

</details>

## 源码与致谢

```text
src/as3/        Scaleform 菜单、目标标记与输入
src/native/     F4SE 插件、仓位管理与部署逻辑
Data/           Papyrus 源码、MCM 配置与音效
translations/   英文与简体中文翻译表
tools/          构建、校验与打包工具
tests/          核心逻辑测试
vendor/         CommonLibF4 与 CommonLibShared 源码
```

感谢 F4SE、CommonLibF4 和 CommonLibShared 项目。原创代码、文档及素材采用 [MIT 许可](LICENSE)，第三方组件保留各自许可。

[构建说明](docs/BUILD.md) · [第三方声明](licenses/NOTICE.md) · [更新记录](CHANGELOG.md) · [同系列作品：青空物品提取器终极版](https://github.com/AozoraCynthiAStudio/Aozora-Item-Extractor-Ultimate-Edition)

## [翻译工具包 / Translation Kit](https://github.com/AozoraCynthiAStudio/Aozora-Power-Armor-Manager-Ultimate-Edition/releases/download/v1.0.2/AozoraPowerArmorManagerUE_1.0.2_TranslationKit.zip)

可选的译者工具包，包含英文模板、178 条中英文对照、语言文件命名与安装说明，以及可选的 Node.js 校验脚本。普通玩家无需下载，请勿作为模组安装。 [使用说明](tools/translation-kit/README.md) · [语言文件对照](tools/translation-kit/Language-Guide.md)
