# 1.0.5 · Language files / 语言文件对照

**Match the active game setting.** Check [General] sLanguage in the active Fallout4.ini, including the MO2 profile if applicable. Confirm the effective value in the plugin log under APMU localization language=. A translated game can still report en. No separate language INI is required.

**以实际生效的游戏语言为准。** 查看当前 Fallout4.ini 的 [General] 下的 sLanguage，使用 MO2 独立配置时看对应配置文件。以插件日志 APMU localization language= 为准。系统语言和屏幕上的文字都不能替代此值。无需修改游戏语言。

## Which file should I ship? / 译者应提供哪个文件？

Install loose files under `Data/Interface/Translations/`. In a MO2 archive, start at `Interface/`. These are examples of effective settings, not a list of bundled languages.
以下是配置示例，不代表主包内置了所有翻译。MO2 压缩包从 Interface 文件夹开始，译文在左侧覆盖主包。

| Game setting / 生效值 | Desired text / 目标 | File to provide / 文件名 | Menu & HUD merge order / 合并顺序 |
| --- | --- | --- | --- |
| en | English / 英语 | AozoraPowerArmorManager_en.txt | en |
| en | 简体中文 | AozoraPowerArmorManager_en.txt | en（汉化覆盖） |
| en | Русский / 俄语 | AozoraPowerArmorManager_en.txt | en（俄化覆盖） |
| cn | 简体中文 | AozoraPowerArmorManager_cn.txt | en → cn |
| ru | Русский | AozoraPowerArmorManager_ru.txt | en → ru |
| de | Deutsch | AozoraPowerArmorManager_de.txt | en → de |
| fr | Français | AozoraPowerArmorManager_fr.txt | en → fr |
| es | Español | AozoraPowerArmorManager_es.txt | en → es |
| it | Italiano | AozoraPowerArmorManager_it.txt | en → it |
| ja | 日本語 | AozoraPowerArmorManager_ja.txt | en → ja |
| pl | Polski | AozoraPowerArmorManager_pl.txt | en → pl |
| ptbr | Português do Brasil | AozoraPowerArmorManager_ptbr.txt | en → ptbr |
| zh_cn | 简体中文 | AozoraPowerArmorManager_zh_cn.txt | en → cn → zh_cn |
| zh-hans | 简体中文 | AozoraPowerArmorManager_zh-hans.txt | en → cn → zh-hans |
| de_DE | Deutsch | AozoraPowerArmorManager_de_de.txt | en → de → de_de |

**Russian example / 俄语示例**  
For sLanguage=ru, ship _ru.txt only. For sLanguage=en with a Russian overhaul, offer a separate, complete _en.txt override. The plugin does not detect a Russian overhaul by looking for _ru.txt.  
游戏设置为 ru 时只提供俄文 _ru.txt 即可。英文本体加俄化且仍为 en 时，提供完整的俄文 _en.txt 覆盖版。官方中文补丁同时放置 _en.txt 和 _cn.txt，适配两类环境。不要混装多个覆盖 _en.txt 的语言包。

## What gets translated? / 翻译范围

| Surface / 内容 | Source / 来源 | Notes / 注意事项 |
| --- | --- | --- |
| Warehouse SWF and HUD / 仓库与提示 | $APMU_ keys | Later nonblank values win per key. 缺词沿用前一层有效值，英文表被覆盖时以覆盖后的内容为准。 |
| MCM | Same keys, game or framework loader / 同一套键，独立加载 | Ship a complete UTF-16 LE BOM file matching the game suffix. 不保证第三方框架支持同样的回退。 |
| Pip-Boy launcher and effect names / 背包启动器与效果 | AozoraPowerArmorManager.esp | Translate four FULL fields with xTranslator or FO4Edit. 见 README.md 中的四个本地编号。 |
| Item names, custom bay names, artwork and voice / 物品名、自定义仓位名、标题图和语音 | Separate sources / 各自的数据与素材 | Outside the text table. 不在翻译表内。 |

## Format and checks / 格式与检查

Use **UTF-16 LE with BOM** and one TAB per entry. Only the custom menu and HUD reader additionally accepts UTF-8 with or without BOM. Restart Fallout 4 after changing files.  
发布时推荐完整 189 条 UTF-16 LE BOM 表。每行保留原键、一个 Tab 和译文。CSV 只作对照，不要直接放进游戏。改完彻底重启。

    node check.cjs ru translated.txt
    node check.cjs ru translated.txt MyPatch
    node check.cjs en translated.txt MyEnglishOverride

The last command targets a game still set to en. Translate all keys in a base override.  
最后一条生成英文环境的覆盖文件。生成器用英文模板补齐缺词，请核对检查报告。
