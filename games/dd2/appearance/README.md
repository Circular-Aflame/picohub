# DD2 角色预设 · Megumin

在 Windows 上用本机的联机 VR 安装运行。自带一套自动调滑杆的外观参数、面板源码和造型参考图，支持从 Character Manager 保存和加载 JSON。**没有附带角色存档或已实机导出的 Megumin.json。** 首次开荒仍要自己选职业、姓名、创建主随从并存档。

![造型参考，AI 生成，游戏内模型待确认](Megumin-concept.png)

## 好友第一次安装

1. 下载并解压[完整仓库](https://github.com/Circular-Aflame/picohub/archive/refs/heads/main.zip)，或执行 `git pull --ff-only` 更新已有的仓库。关闭 DD2、DD2gether 和预设面板。需要 Windows x64、PowerShell 7.2+ 和系统 .NET Framework 4.8。
2. 只要自动调滑杆可跳过这一步。需要外观 JSON 时，登录 Nexus，在 [Character Manager](https://www.nexusmods.com/dragonsdogma2/mods/1529?tab=files) 下载 **1.3.2 TU4.1 主文件 ZIP**，在 [_ScriptCore](https://www.nexusmods.com/dragonsdogma2/mods/30?tab=files) 下载带 **Hotkeys.lua v1.3.4** 的包。保留原文件名，放到 Windows 用户目录下的 Downloads 或仓库 `games/dd2/appearance/downloads`。两个作者均限制转载，安装器从使用者自己的文件中提取已校验的组件。游戏已有匹配的 Hotkeys.lua 时会自动复用。
3. **新安装**按[联机 VR 准备步骤](https://github.com/Circular-Aflame/picohub/tree/main/games/dd2#准备)备好游戏和依赖，双击 `games\dd2\Setup.cmd`。会编译面板，有匹配的依赖时自动装入 VRProfile。**已有 PicoHub-DD2 安装**直接双击仓库的 `games\dd2\SetupAppearance.cmd`，无需重装基础包。找不到安装位置时输入包含 PlayVR.cmd 和 install.json 的目录。没有匹配的下载文件时可按提示打开作者页面、手动选文件或取消。
4. 打开安装目录的 **Appearance.cmd**，点击「打开联机 VR」。这一步才会启动联机入口。面板直接使用本机 install.json，好友不需要安装 PICO Studio 总控制台。

## 第一次套用与保存

- 通过 Save Management → Create New Character 新建角色，或继续未完成的角色。选择默认人类女性，按 [Mx772 的起点示意图](https://github.com/Mx772/dragons-dogma-2-auto-character-creator#readme) 核对身高 160、基础头型 17、发型 3。不同就先别运行。
- 使用默认键鼠绑定、英文输入法，关闭覆盖菜单。点「准备套用预设」，切回 DD2 的详细编辑，选中最左列「身体」分类，停在分类上，不要进入身高滑杆。轻按 **F8** 并松开，约 2 分半内别动鼠标和手柄。**F9 或切换窗口停止**。工具检查进程、版本和前台窗口，无法识别当前菜单。发生错位时放弃部分改动，恢复默认后再试。
- 核对结果。目标为身高 162、基础头型 26、发型 31、虹膜 21 / 21 / 1。职业可选法师。衣帽取决于装备。
- 需要保存时，退回有「完成」按钮的页面，先别点完成。按 **Insert → Script Generated UI → CharacterManager**，在保存框输入 `Megumin`，点 **Save**。这一步只导出外观。回到游戏确认角色，继续完成首次存档。

## 直接加载或分享

已有真实外观 JSON 就不用按 F8。点面板「打开 JSON 目录」，放入自己或朋友的 Character Manager 外观文件，保留已有文件的备份。进入详细编辑，按 Insert 展开 CharacterManager，点 **Refresh → 选择预设 → Load**，核对效果再确认。面板检测到 Megumin.json 的五组数据时改为显示直接加载步骤。其余文件名也可在游戏里手动加载。不要把 INI 改名为 JSON，或用 DD2gether 的完整存档导入功能加载外观。

默认忽略装备，预设列表缩放 150%。数字小键盘 0 切换列表，1 到 9 加载当前页预设。只分享自愿公开的外观 JSON，不要发送完整存档、Steam 用户目录、角色战役文件或联机密钥。

## 手动安装和离线测试

在仓库根目录执行，按实际文件位置修改变量。可指定 .zip、.7z、.rar 或解压的 Hotkeys.lua。压缩工具读不到文件时请手动解压并选择 Hotkeys.lua。

~~~powershell
$dest = 'D:\SteamLibrary\steamapps\common\PicoHub-DD2'
$zip = Read-Host 'Character Manager ZIP 完整路径'
$hk = Read-Host '_ScriptCore 包或 Hotkeys.lua 完整路径'
& .\games\dd2\appearance\Install.ps1 -Target $dest -ManagerZip $zip -Hotkeys $hk
# 只编译面板可改用 -Target $dest -PanelOnly
& .\games\dd2\tests\Appearance.ps1 -ManagerZip $zip -Hotkeys $hk
~~~

测试在临时目录使用模拟游戏文件，不启动游戏。省略两个压缩包参数时只做基础面板和保护检查。安装后还可用 Check.cmd 核对原联机组件。DD2 4.2.0.0 的实际捏脸效果、JSON 往返、头显和双机联机仍待实测。

## 更新和还原

安装器不写入单机目录或 Steam 存档。重复安装保留 CharacterManager.json 及用户预设。如发现不同版本的插件则停止写入该模组。旧面板备份到安装目录 Backup 下的 Appearance-*。退出游戏和启动器并确认 Hold 已还原后再手动回退。

- 面板可移走安装目录的 Appearance 和 Appearance.cmd，按需从备份还原。
- 模组只涉及 `VRProfile\reframework` 下的 `autorun\CharacterManager.lua`、`plugins\reframework-io-extend.dll`、`autorun\Hotkeys\Hotkeys.lua` 和 `data\CharacterManager.json`。只移走本次新增且无其它模组依赖的文件，保留 `data\CharacterManager\` 下的个人 JSON。启动器运行时目录会临时切到游戏目录。

## 来源与改动

- [DeathTheReaper9 的更新版](https://www.nexusmods.com/dragonsdogma2/mods/1529)，原作 [yajin](https://www.nexusmods.com/dragonsdogma2/mods/584)，以及 [alphaZomega / SilverEzredes 的 _ScriptCore](https://www.nexusmods.com/dragonsdogma2/mods/30)。作者脚本和 DLL 保持原样，校验值见 Tools.ps1。只安装所需文件。
- [Mx772 的 DD2 Auto Slider v0.0.14](https://github.com/Mx772/dragons-dogma-2-auto-character-creator/releases/tag/v0.0.14)，[Apache 2.0](LICENSE-AutoSlider.txt)。基于默认人类女性模板修改 69 个值，按该版本步进逻辑生成固定序列，截断到最后一个需要变更的化妆子页。红瞳色号参考[社区分享](https://www.reddit.com/r/fashiondogma/comments/1bgn2jo/)。面板和中断逻辑由本项目实现，不运行上游 EXE。
- Megumin.ini 与 plan.txt 经过配对校验，前者记录参数，后者是 1,748 次输入的固定计划。仅修改 INI 不会重新生成序列。概念图由 AI 生成。
