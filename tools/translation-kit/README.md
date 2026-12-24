# Aozora Power Armor Manager Ultimate Edition · Translation Kit 1.0.2

[Language and filename guide / 语言与文件名对照](Language-Guide.md) · [178 keys / 中英文对照](Key-Reference.csv)

The six new entries cover the confirmation switch and its help text in MCM, plus four clipboard messages. Filter the Change column by NEW to find them. Test the prompts in a regular bay with a selection, with no selection and with a long paste.

本版新增 MCM 开关及帮助文字各一条、剪贴板提示四条。在对照表的 Change 列筛选 NEW 即可查看。请在普通仓位改名时分别测试选中复制、未选中复制和超长粘贴。

## English

Copy AozoraPowerArmorManager_en.txt and translate the text after the single tab on each line. Preserve the keys, punctuation in format placeholders and line boundaries. Use UTF-16 LE with BOM for distribution. Put the complete file in Interface/Translations/AozoraPowerArmorManager_ru.txt for sLanguage=ru or use the actual game suffix (de, fr, etc.). Use loose files, restart the game and check the APMU localization log. The game setting, not the system locale, determines the suffix. For a game running with sLanguage=en a translation can still override _en.txt.

The plugin reads the installed English file first, then the game language file. The custom menu and HUD accept strict UTF-8 with or without BOM and UTF-16LE with BOM. Missing or blank entries fall back to the installed base. MCM and other consumers may read the file independently. Use the complete UTF-16LE BOM table for them. A translated English override changes the fallback. Do not stack unrelated language packs.

No extra tools are required for manual translation. Optional Node.js checks from the kit directory:

    node check.cjs ru translated.txt
    node check.cjs ru translated.txt MyPatch

The first command reports missing, invalid, duplicate or unknown keys. The second writes a complete loose file and fills missing entries from the included template. It will not overwrite an existing file. For a 1.0.1 translation, add the six new lines marked NEW in the reference.

For localized Pip-Boy names, open a copy of the matching English ESP in xTranslator or FO4Edit. Translate only the FULL values below. Preserve FormIDs and scripts. Use the same filename, AozoraPowerArmorManager.esp, as an optional override. No new plugin is needed.

    ALCH 000807   Aozora Power Armor - Warehouse
    ALCH 000808   Aozora Power Armor - Deploy / Recall Primary
    MGEF 000809   Open Power Armor Warehouse
    MGEF 00080A   Deploy or Recall Primary Power Armor

IDs are local. Check your font supports the chosen language. Test MCM before first opening the warehouse, both hotkeys, HUD text, rename prompts, and the two Aid items. Voice files and the artwork title are separate from the translation table.

## 简体中文

复制英文模板，只翻译每行制表符右侧文字。按游戏 sLanguage 的实际后缀命名，俄语为 _ru.txt，德语为 _de.txt。将完整散装文件放到 Interface/Translations 下。建议统一交付带 BOM 的 UTF-16 LE 文件，彻底重启游戏。仓库 SWF 和 HUD 额外支持 UTF-8，其他框架可能独立读取，不能保证支持 UTF-8。游戏语言为 en 时仍可覆盖 _en.txt。不要混装多个覆盖英文的补丁。

上面的第一条命令用于检查，第二条用于生成补全缺词的 UTF-16 LE BOM 文件。命令需 Node.js，已有文件不会被覆盖。主包与工具包版本应一致。从 1.0.1 升级时请补齐对照表中标为 NEW 的六行。

上述四条记录是背包物品及效果名称，使用 xTranslator 或 FO4Edit 修改同版本英文 ESP 副本中的 FULL 字段即可。保留原文件名、表单编号和脚本。不要将本工具包作为模组安装。
