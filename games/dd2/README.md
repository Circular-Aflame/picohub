# 龙之信条 2 · 两人联机 VR

**Audit52 · 同帧双眼**　两人各安装一份，使用自己的 Steam 账号。单独安装即可，无需 PICO Studio。第一次用先看[安装](#安装)，已装好请双击安装目录里的 **PicoTogether.exe**。旧快捷方式 QuickVR.cmd、QuickVR-4K.cmd 和 PlayVR.cmd 都打开同一个中文界面。

默认每移动 6 米，镜头回到角色正后方。升级时保留已有布局。要改成 6 米，请在游戏内调整镜头跟随间隔。在每眼 2030 × 1728 的 DLSS 输入下，按双眼深度匹配画面中部的运动信息，补足右眼缺失的人物动画速度。两眼保留独立颜色和历史。遮挡或快速转头时会跳过不可靠区域，发梢仍可能有颗粒。其他输入尺寸沿用原渲染路径。

## 一起玩

1. 两边先登录 Steam，在 PICO 互联中连接各自的电脑。请退出 SteamVR 和其他 VR 游戏，确认头显已有追踪。
2. 在「当前角色」选自己的角色。首次使用点「添加角色」，可创建新角色或导入本机已有主随从的 Steam 存档。缺少主随从时点「继续游戏」，在营地创建主随从，去旅店休息保存，退出游戏后重新打开入口。
3. **房主**点「我来开房」。首次点「新建战役」，使用所选角色的旅店存档，之后选同一个战役。点「创建私人房间」，把房间码发给好友。
4. **好友**点「加入好友」，填房间码并加入。房主确认人数后点「开始战役」，好友点「进入战役」。两边核对同一个任务目标，完成短对话并存档，再由原房主重开该战役确认进度。
5. 正常保存并退出游戏，再关闭中文窗口。单独推进请用「继续单人进度」。续玩时选原角色和原战役，无需重建或重复导入。

中文入口直接使用 DD2gether Alpha 0.33.8 的核心库。启动时会核对 296 份联机文件和加载组件，先备份本机存档。创建角色期间两个联机脚本可能暂存于 autorun_dd2gether_off，启动器负责切换。请保留 Launcher 目录，不用另开 DD2gether.exe。

**任务同步范围**　房主战役提供世界和任务进度。角色档案、单人存档和共享战役各自独立。当前支持房主分发进度、客机接收任务和对话结果，完整双人战役、终局和多人 VR 舒适度尚未验证。建议固定房主，重要剧情前保留双方的备份。参见[上游联机指南](https://docs.google.com/document/d/1bRglXD36HPN4g5TYo_TlREpYwJ6zcrx6RJJ25HusMEA)和[作者的兼容说明](https://github.com/But-Frog/dd2-together-release#readme)。

## 对话与画面

- 和 NPC 普通对话时，VR 沿用交互前的第三人称机位。转头仍生效。退出时丢弃交互前的摇杆松开事件。独立导演镜头、传送、读盘会重新取景。
- 字幕的深色底板依据文字范围绘制。选项和高亮共用坐标系，游玩按键、小地图和血条保留原面板。首次绘制选项高亮和交互提示时先完成一次双眼排版，避免位置还未稳定就显示。
- 随从名牌、敌方血条和目标标记保留世界位置和深度测试，通过界面通道绘制。实际遮挡、不同地形和战斗仍需场景验证。
- 只启用同帧双眼。启动时按当前档位请求每眼 4096 × 4096 的 OpenXR 输出，受运行时限制。游戏每眼实际绘制、DLSS 输出、提交给 OpenXR 的尺寸以及串流编码分辨率各不相同。不会自动更改 PICO 的全局串流设置。
- 在 PICO 视野模拟测试里，场景每眼实际绘制 2030 × 1728，经 DLSS 输出 3044 × 2592，再按左右视野分别裁切映射到 4096 × 4096。不同电脑请看自己的记录。游戏帧率看每秒新双眼对，90 Hz 刷新也可能重复显示前一对。
- 个别进场帧出现右眼参数延迟时，整对作废并清空两眼历史。下一对必须完整才能重新使用。持续故障仍会回落到平面显示。

## 镜头和手柄

- 左杆移动，停稳后换位，持续移动按水平位移每 6 米换位，调整范围 6 到 30 米。换位和召回时按角色朝向回到正后方，只校准一次头显的水平朝向和水平位置，之后可以自由转头。已有布局保留自选的间隔，恢复相机默认值会采用 6 米。普通游玩按 LB、RB 和跳跃落地不应强制重置镜头，空中松杆不补跳。右杆左右短拨松开后转向，站定时右杆上下拨动并回中变焦，持续走动时上下拨动可召回。真实头部追踪保留。
- 第三人称实景中双杆回中、扳机松开，同时按 L3 和 R3 约 0.2 秒再松开。方向键选择镜头、小地图、技能、指令、常规 HUD、随从、敌人、对白和交互。左杆调位置，右杆上下调远近，左右调大小或镜头步距。镜头前后偏移为 −4.45 至 +2.40 米，受墙壁和原始机位限制。编辑镜头时 LB / RB 调倾角，L3 切换居中。选普通窗口时 RB 将它放到注视方向。
- X 重置当前项，A 保存，B 撤销。默认取本次校准的布局，原有 %LOCALAPPDATA%\DD2VR-Layout-v4.txt 优先。View 循环舒适、原版、清晰。Y 保存配对双眼源图和 OpenXR 提交图，View + Y 连拍。编辑中不会暂停。单机与联机共用布局。
- 调整界面按 Menu，再长按 A 1.2 秒请求退出 DD2。先自行存档，等保存图标消失。联机建议两人先确认进度再正常退出。按钮不会替你保存。
- 暂停和对话菜单优先共用画布，避免将选择高亮当成独立 HUD 移动。像素对齐、贴墙、战斗、真实双人入房和头显舒适度仍待实测。90 Hz 提交不代表每秒生成 90 张新画面。遇到重影、闪烁或不适时停止佩戴。
- PICO 右手柄单独操作时，握把加短按摇杆打开调整页。F9 回正，F6 临时切换平面。菜单和预录视频使用平面。实时剧情会根据游戏机位信号选择显示方式。

## 准备

- Windows x64、Steam 正版 Dragon's Dogma 2。验证基线为 Steam 构建 26256634、游戏 4.2.0.0。安装脚本核对 DD2.exe 的 SHA-256，不支持的版本会停下。
- 先正常启动平面游戏并创建角色，再完全退出。已有其他模组时保留独立备份。初次联机建议与朋友用独立测试角色。
- 安装 [PowerShell 7.2 或更新版](https://github.com/PowerShell/PowerShell/releases) 并确认 pwsh.exe 在 PATH 中。安装 PICO 互联，确认 PICO OpenXR 运行库存在。非默认位置可传 -Runtime 指向 picostreaming-openxr.json。
- 下载 [w64devkit x64 2.12.0](https://github.com/skeeto/w64devkit/releases/download/v2.12.0/w64devkit-x64-2.12.0.7z.exe) 并解压。SHA-256 应为 1D4842404CC394B15E49978707E8995C8BA29DA366BCD2C34561381DDD556D5E。-Toolchain 指向包含 bin\g++.exe 的文件夹。
- 安装 [.NET 9 x64 SDK](https://dotnet.microsoft.com/download/dotnet/9.0)，用于在本机编译简化启动器。
- 预留游戏所在卷和临时目录空间。安装器从作者项目获取固定版本，核对七个压缩包后在本机编译。原始下载保存在本机 PicoHub\Cache，也可通过 -Cache 指定预先核对的缓存目录。编译目录在安装日志中列出。

## 安装

**简易安装**　准备好上面的依赖后，双击 games\dd2\Setup.cmd。自动检测唯一的 Steam 游戏和存档目录。若编译工具没放在 C:\Tools\w64devkit，请粘贴解压后目录。成功后可用游戏同级的 PicoHub-DD2\PicoTogether.exe。安装器不会自动启动游戏。多账户或已有同名安装时按下方方式指定路径和新的安装位置。

### 手动安装

在仓库根目录打开 PowerShell 7。修改游戏目录、存档和工具链三个变量。存档在 Steam 客户端的 userdata 下，可能与游戏库不在同一个盘。用实际数字目录替换 ACCOUNT，多个账户时先确认所属角色。

~~~powershell
$game = 'D:\SteamLibrary\steamapps\common\Dragons Dogma 2'
$save = 'C:\Program Files (x86)\Steam\userdata\ACCOUNT\2054970\remote\win64_save'
$tool = 'C:\Tools\w64devkit'
$dest = Join-Path (Split-Path $game) 'PicoHub-DD2'
& .\games\dd2\Install.ps1 -Game $game -Save $save -Toolchain $tool -Target $dest
& "$dest\Profile.ps1" -Mode Check
& "$dest\Profile.ps1" -Mode SelfTest
~~~

安装目录必须尚不存在，与游戏在同一卷，并位于游戏、存档和仓库目录外。安装只建立独立配置，不改正在使用的单机目录。原版存档与每台机器的配置不会写回仓库。

Check 应显示 296 个联机文件、启动器、REFramework 和 VR 文件通过核对。SelfTest 在独立沙盒执行两轮切换，使用模拟存档。用户允许临时改动且 DD2 已退出时可运行下列命令，进行真实目录备份、切换和还原。此命令不启动游戏。

~~~powershell
& "$dest\Profile.ps1" -Mode VerifyInstall
~~~

## 升级与恢复

- 退出游戏和启动器，确认旧目录中没有 Hold，再备份整个旧安装。安装到同卷的另一个空目录。角色和战役不会通过 GitHub 或安装程序自动同步。
- 旧版中文入口与本版使用同一套 DD2gether 0.33.8 存档时，在**同一台电脑、同一 Steam 账号**下，可把旧目录的 **VRProfile/reframework/data/dd2gether/profiles** 完整复制到新安装的同名空目录。这是角色目录。房主的战役在同级 **owned_campaigns**，若存在也要单独备份并复制到新安装的同名空目录。已有文件时先核对，严禁直接覆盖。若旧入口提示恢复未完成，先在旧安装处理，保留完整备份。不要复制旧 DLL、Hold、临时锁或活动会话文件。普通 Steam 角色请用「管理角色」里的导入功能。
- 先检查角色、主随从和战役是否齐全，验证后再决定是否保留旧入口。回退时退出当前版本并等待还原完成，再使用旧安装。旧安装不会自动获得新版期间新增的进度。
- 遇到异常关闭，请等游戏和启动器都退出后，运行本次安装里的 **Restore.cmd**。如果仍提示文件冲突，保留 Hold 和 Backup。不要把单机文件或他人的存档直接覆盖进游戏目录。
- 完成一次会话后可查看安装目录 **VR-Status.txt** 与 **VRProfile/DD2VR/dd2vr.log**。桌面小窗口不代表头显已经收到双眼画面。追踪未就绪时先确认 PICO 已连接并有画面，再从简化入口启动。

## 验证

Audit52 已通过本地构建、联机文件检查和启动器预检。在 PC 隔离桌面用模拟头显、输入回放和存档副本验证了营地对话、逐行选项、转头和镜头归位。尚未完成真实头显和双人进房验证。详见[测试记录](TESTING.md)。

在仓库根目录运行以下检查。Build 指向安装日志里的编译目录，Toolchain 指向已解压的 w64devkit。

~~~powershell
& .\games\dd2\tests\Test.ps1 -Toolchain $tool -Build '构建日志显示的 Build directory'
& .\games\dd2\tests\Sky.ps1
& .\games\dd2\tests\Appearance.ps1
~~~

[上游来源与分发范围](../../SOURCES.md) · [修改记录](../../CHANGELOG.md)

## 自动捏脸与外观分享

[角色预设安装说明和参考图](appearance/README.md) · [Character Manager 1.3.2](https://www.nexusmods.com/dragonsdogma2/mods/1529?tab=files) · [_ScriptCore](https://www.nexusmods.com/dragonsdogma2/mods/30?tab=files)

新安装会本地编译角色面板。需要保存和加载 JSON 时，将上述原包放入用户 Downloads 或仓库 games/dd2/appearance/downloads 后安装。已有联机包直接运行仓库的 **games/dd2/SetupAppearance.cmd**，不用重建联机档。之后从安装目录 **Appearance.cmd** 打开面板。首次创建可用 F3 套用固定参数，F5 停止。已拿到外观 JSON 时直接在编辑器用 CharacterManager 加载，跳过滑杆。联机开局流程不变。

## PICO 躺卧联动（可选）

在暗处躺着使用 PICO 时，可以让系统「躺下使用」暂时关闭位置追踪，减少定位丢失引起的黑屏重定位。[下载安装包](../../tools/pico-rest/PicoRest.zip?raw=1) · [兼容固件与使用说明](../../tools/pico-rest/README.md)。可单独安装，不需要 PICO Studio。仅限原地躺卧，起身前请退出并确认定位和边界恢复。
