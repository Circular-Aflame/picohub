# 龙之信条 2 · 两人联机 VR

## 快速开始

两人都按[安装步骤](#安装)准备好游戏和 PICO 互联，双击安装目录的 **QuickVR.cmd**。不需要 PICO Studio。快捷页使用中文，底层调用 DD2gether Alpha 0.33.8 的英文窗口。退出游戏后关闭 DD2gether，等待原文件恢复。

1. 没有角色就点「创建或导入角色」。已有角色直接选择，唯一角色自动选中。
2. 缺少主随从时点「继续游戏 · 创建主随从」，进游戏选继续，前往营地完成创建并保存。两个人都需要完成。
3. 点「进入联机大厅」。在原版 Play 页再次核对角色，房主选战役，好友输入房间码。这里不自动建房、不覆盖个人档。要单独推进时点「继续单人进度」。

角色名只保存在本机 QuickVR.local.json。重名或页面识别失败时使用原窗口。保留 PlayVR.cmd 作为完整入口。旧版快捷入口、配置切换脚本和渲染器需要一并升级。升级渲染器请另选空目录安装，先在原启动器备份角色和战役，确认导入成功后再考虑停用旧目录。

## Combat39 · 当前发布版

| 安装目录中的入口 | 渲染 | 适用场景 |
| --- | --- | --- |
| **QuickVR.cmd** | 同帧双眼，PICO 默认每眼 2592 × 2592 | 日常联机 |
| **QuickVR-4K.cmd** | 同帧双眼，申请每眼 4096 × 4096 | 画质对照 |

两个入口共用角色、战役和设置。切换入口前退出 DD2 并关闭 DD2gether。普通入口会清除上一次启动留下的 4K 请求。安装脚本沿用 PICO 运行时的推荐尺寸作为普通档，4K 档在运行时尺寸上限不足时也使用推荐值。OpenXR 提交尺寸与 PICO 串流实际编码尺寸需要分别读回。

- 联机 VR 的草密度、植被质量调到高，模型精细度调到最高。
- 保留第二只眼的地形准备修复，处理远景一眼独有的暗块。保留色差修复，同时在 VR 场景关闭运行时的镜头光斑。
- 同帧双眼的最终 FXAA 改成半强度，减少细纹理的损失。深度重建仍可在游戏内切换。
- 电脑隔离测试确认 4K 档每眼从 2048 × 2048 渲染，再经 DLSS 提交 4096 × 4096。峡谷走动和转头约 23–24 对新画面/秒。4K 头显串流与双人联机仍须实机复核。

## Combat38 · 地形修复测试记录

修复同帧双眼下远山一眼多出暗块的问题。DD2 TDB 83 的地形准备在 WaitRendering 之前开始，在 WaitRendering 之后结束。旧版重走右眼渲染时重复了结束步骤，漏了对应的开始步骤。新版确认两个入口及其顺序后，只补右眼缺少的地形准备。游戏模拟和镜头、HUD、深度重建及原来的锐度设置沿用上一版。

同一峡谷、相同机位的源眼图对照中，暗块区域的双眼差异从约 30.5 降至 3.1/255，撤回修复后回升到 27.7/255。正常眼距下的后台复测同一取样约 3.2/255，切到深度重建并等待完整同帧双眼恢复后约 3.5/255。验证走动、转头、暂停、切换和退出。典型区间约 35–40 对新画面/秒，仍未达到稳定 45。测试在电脑上的隔离 OpenXR 环境完成，真实头显观感和双人联机仍待现场验证。启动后的菜单可暂时使用平面输出，画面稳定后通过日志的完整双眼对计数区分实际同帧双眼与切换过程。

- 两种立体模式均保留。双杆回中，松开扳机，同时按下 L3 和 R3 再松开，进入调整页后单按 R3 切换同帧双眼与深度重建。前者分别绘制两眼，后者从单张画面和深度估算遮挡区域。切换时短暂停顿属预期。
- 两种模式共用定点镜头和界面。美杜莎血条固定在视野上方，实时剧情隐藏已确认的侧边遮罩。平面菜单与视频默认距离均为 4 米。调整页按 Y 截图，View + Y 连拍。
- 同帧双眼采用独立 DLSS 历史，深度不连续处不借用对眼的亮度。两种立体模式都直接关闭引擎运行时色差，离开立体画面时恢复本次修改前的值。未使用事后去色滤镜。未提高默认渲染负载。
- 本机用模拟器和独立存档副本验证了美杜莎剧情、血条、攀附时召回镜头和战斗中双向切换。战斗测试在关闭引擎色差前完成，80 秒平均约 41 对新画面/秒。另测矿场同机位色差开关，原始左眼左侧高反差边缘的红蓝偏移估计依次为 +0.39、−0.02、+0.40 像素。此项只针对彩色细边，深度空洞和时间残影需独立验证。没有验证异机通关、长时间残影或全部剧情。不要把头显刷新率当成双眼帧率。
- 新增 [NVIDIA Streamline 2.12.0 头文件](https://github.com/NVIDIA-RTX/Streamline/tree/v2.12.0/include)，保留各文件 MIT 声明。只附构建所需接口，游戏提供 DLSS 运行库。

## 固定镜头与轮廓修正

- 普通移动期间固定机位和朝向，保留真实头部追踪。停步和达到距离阈值时，按角色位置与校准的镜头偏移重新放置。右杆松开后应用本次转角，避免把游戏自动回正带到下一段。留意贴墙或洞穴中的遮挡，必要时主动转向。
- 在深度重建模式下可使用宽视野。补图时限制前景与背景串色，传送时丢弃旧视点历史。单视点里被遮住的区域仍需估算。默认画质以支持 DLSS 的 RTX 显卡为基线。
- 旧版升级请从主分支下载完整源码，按下方手动安装到新目录，保留旧安装和战役备份。仅运行 UpdateSky.ps1 不会更新渲染和镜头。RC.4 标签保留原内容。
- 本次验证覆盖模拟移动、连续换位、转向和 D3D12 合成轮廓。游戏内移动、贴墙、实际双眼观感仍需在头显确认。仓库继续使用 DD2gether 原包的 REFramework，开发机另测了 d8f215ac。

## 天空暗环修正

主分支新装默认关闭游戏暗角。RC.4 压缩包和已安装的玩家可以下载主分支的 [UpdateSky.ps1](UpdateSky.ps1)，退出 DD2 和 DD2gether，等启动器完成还原后，在脚本所在目录运行以下命令。将示例路径改为包含 Profile.ps1 的安装目录。

```powershell
pwsh -NoProfile -File .\UpdateSky.ps1 -Target "D:\Games\PicoHub-DD2"
```

脚本只在联机 VR 配置中启用 Camera_Enabled 和 Camera_DisableVignette，保留自定义 FOV、HUD 和存档。重复执行不会重复备份。要撤销，请在游戏和启动器退出后，将脚本输出的 Backup 下的备份文件复制回 VRProfile\re2_fw_config.txt。

[REFramework 相机代码](https://github.com/praydog/REFramework/blob/d1461375/src/mods/Camera.cpp#L99-L132)要求同时启用这两个开关。此调整针对游戏暗角，头显中环纹的改善程度仍待实测。

## 自动捏脸与外观分享

[角色预设安装说明和参考图](https://github.com/Circular-Aflame/picohub/tree/main/games/dd2/appearance) · [Character Manager 1.3.2](https://www.nexusmods.com/dragonsdogma2/mods/1529?tab=files) · [_ScriptCore](https://www.nexusmods.com/dragonsdogma2/mods/30?tab=files)

新安装会本地编译角色面板。需要保存和加载 JSON 时，将上述原包放入用户 Downloads 或仓库 games/dd2/appearance/downloads 后安装。已有联机包直接运行仓库的 **games/dd2/SetupAppearance.cmd**，不用重建联机档。之后从安装目录 **Appearance.cmd** 打开面板。首次创建可用 F3 套用固定参数，F5 停止。已拿到外观 JSON 时直接在编辑器用 CharacterManager 加载，跳过滑杆。联机开局流程不变。

## 建角后打不开窗口或只看见小屏

- 建新角色时，DD2gether 会暂时把两个联机脚本放进 autorun_dd2gether_off。RC.4 会校验原文件并让启动器管理开关。看到 Co-op OFF 可以继续选角色和战役。不要手动复制脚本。只有角色没有战役时，房主需创建战役，加入方选 Join a game。
- 暂停和部分菜单会显示为平面。先回到游戏场景，确认头显显示的是 PC VR 串流。桌面镜像的小窗口不代表头显当前在 VR 模式。F9 回正，F6 切换临时平面模式，F8 循环切换渲染方式。仅在确认当前是 screen 时，才按三次 F8 回到 aer，每次等切换完成。可在游戏目录的 DD2VR/dd2vr.log 查看最新的 hotkey 和 xrhost 记录。
- 高亮验证请检查暂停、对话、捏人确认页的首行、中间、末行。日志中的 MenuAlign: applied 表示已执行坐标修正，还需确认双眼实际选框和文字对齐。

## 第一次一起开新档

两台电脑都要安装同一版联机包。双方各用自己的 Steam 账号并设为在线，连接 PICO 互联，退出 SteamVR 和其他 VR 游戏。不要互传存档。每人有一个角色，房主另有一份战役，负责世界和任务进度。

1. **两人分别建角色**　进入 Save Management → Create New Character。各自完成开场，玩到营地并创建主随从，确认已保存，再正常退出游戏回到启动器。初始角色和主随从需要自己创建。联机不会在建房时自动生成两份新角色。已有单机进度可保留，不用覆盖旧档。首次安装仍须具备有效的本地存档，见下面的准备步骤。
2. **房主建一次战役**　Campaigns → Create a Campaign，选刚才的角色，起名后点 Create Campaign。好友无需建战役。
3. **开私人房**　房主在 Play 选角色和战役，选 Host a Game。不要勾选 List the lobby publicly。点 Create Lobby，把 Lobby ID 私发给好友，然后点 Start Hosting。等 Preparing Campaign 变成 Continue DD2gether 再进游戏。
4. **好友加入**　Play → Join a Game，选自己的角色，粘贴 Lobby ID，点 Join Game。房主加载完世界后，等待 Continue DD2gether。也可以用 Steam 邀请，显示 Spacewar 是作者描述的正常行为。
5. **第一次先验进度**　相互看见后，一起完成一段简短任务。两边核对目标、与 NPC 对话后的结果以及存档。正常退出再由同一个房主选原战役、双方选原角色，重连确认进度。无需再导入或创建战役。

想沿用旧角色时，在 Save Management 选 Import characters 或 Add Character Profile，选择启动脚本显示的本次 Backup 下的 win64_save 副本。不要覆盖原始存档或拿朋友的 Steam 存档替换自己的。升级前备份原安装目录，包括 Launcher、VRProfile、Backup 和角色战役目录。旧版有 Hold 时，先用原版 Restore.cmd 完成恢复。请保留旧安装，勿让两个版本同时工作。

## 任务同步到什么程度

当前版本含房主任务进度分发、客机接收和任务及对话结果处理。世界进度由房主战役提供。角色档案、单机进度和共享战役是三件事。作者仍将任务和部分终局内容（包括无神佑的世界）列为未充分测试，叠加 VR 的双人全程通关尚未验证。建议固定房主，重大剧情前备份，先用不重要的档测试。见 [作者图文指南](https://docs.google.com/document/d/1bRglXD36HPN4g5TYo_TlREpYwJ6zcrx6RJJ25HusMEA)、[作者限制与兼容说明](https://github.com/But-Frog/dd2-together-release#readme) 和 [版本说明](https://github.com/But-Frog/dd2-together-release/releases/tag/alpha)。

**退出与恢复**　先正常存档并退出 DD2，再关 DD2gether，等脚本显示单机还原完成。发生异常时关闭游戏及启动器后再运行 Restore.cmd，保留 Hold 和 Backup。还原负责模组和配置，不会自动回滚游戏进度。

**检查结果**　正常退出后查看同目录的 VR-Status.txt，区分房主有发送记录、好友收到任务包、好友已应用任务或对话结果。日志没有相应记录时显示未确认，未出现新任务时也可能如此。中继应答不能证明好友已进房。


## 准备

- Windows x64、Steam 正版 Dragon's Dogma 2。验证基线为 Steam 构建 26256634、游戏 4.2.0.0。安装脚本核对 DD2.exe 的 SHA-256，不支持的版本会停下。
- 先正常启动平面游戏并创建角色，再完全退出。已有其他模组时保留独立备份。初次联机建议与朋友用独立测试角色。
- 安装 [PowerShell 7.2 或更新版](https://github.com/PowerShell/PowerShell/releases) 并确认 pwsh.exe 在 PATH 中。安装 PICO 互联，确认 PICO OpenXR 运行库存在。非默认位置可传 -Runtime 指向 picostreaming-openxr.json。
- 下载 [w64devkit x64 2.12.0](https://github.com/skeeto/w64devkit/releases/download/v2.12.0/w64devkit-x64-2.12.0.7z.exe) 并解压。SHA-256 应为 1D4842404CC394B15E49978707E8995C8BA29DA366BCD2C34561381DDD556D5E。-Toolchain 指向包含 bin\g++.exe 的文件夹。
- 预留游戏所在卷和临时目录空间。安装器从作者项目获取固定版本，核对六个压缩包后在本机编译。原始下载保存在本机 PicoHub\Cache，也可通过 -Cache 指定预先核对的缓存目录。编译目录在安装日志中列出。

## 安装

**简易安装**　准备好上面的依赖后，双击 games\dd2\Setup.cmd。自动检测唯一的 Steam 游戏和存档目录。若编译工具没放在 C:\Tools\w64devkit，请粘贴解压后目录。成功后可用游戏同级的 PicoHub-DD2\QuickVR.cmd。安装器不会自动启动游戏。多账户或已有同名安装时按下方方式指定路径和新的安装位置。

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

## 镜头和手柄

- 左杆移动，停稳后换位，持续移动默认每 15 米换位，可调 15 到 30 米。普通游玩按 LB、RB 和跳跃落地不应强制重置镜头，空中松杆不补跳。右杆左右短拨松开后转向，右杆上下拨动并回中变焦。真实头部追踪保留。
- 第三人称实景中双杆回中、扳机松开，同时按 L3 和 R3 约 0.2 秒再松开。方向键选择镜头、小地图、技能、指令、常规 HUD、随从、敌人、对白和交互。左杆调位置，右杆上下调远近，左右调大小或镜头步距。镜头前后偏移为 −4.45 至 +2.40 米，受墙壁和原始机位限制。编辑镜头时 LB / RB 调倾角，L3 切换居中。选普通窗口时 RB 将它放到注视方向。
- X 重置当前项，A 保存，B 撤销。默认取本次校准的布局，原有 %LOCALAPPDATA%\DD2VR-Layout-v4.txt 优先。View 循环舒适、原版、清晰。Y 保存配对双眼源图。编辑中不会暂停。单机与联机共用布局。
- 调整界面按 Menu，再长按 A 1.2 秒请求退出 DD2。先自行存档，等保存图标消失。联机建议两人先确认进度再正常退出。按钮不会替你保存。
- 暂停和对话菜单优先共用画布，避免将选择高亮当成独立 HUD 移动。像素对齐、贴墙、战斗、真实双人入房和头显舒适度仍待实测。深度重建使用同一帧生成两眼。90 Hz 提交不代表每秒生成 90 张新画面。遇到重影、闪烁或不适时停止佩戴。

## 验证与来源

RC.2 在本机验证了增量编译、模拟输入、双轮沙盒切换、实际目录备份切换和还原。旧版曾在模拟器中验证两套模组同进程加载，不能作为本版运行时验收。构建保留 Work 目录时可在仓库根目录运行以下离线测试。

可选的 Edges.ps1 需要 D3D12、Python 和 NumPy。它在临时目录生成合成前景与背景，并检查两眼移动轮廓，运行后可删除输出的测试目录。

~~~powershell
& .\games\dd2\tests\Sky.ps1
& .\games\dd2\tests\Edges.ps1 -Toolchain $tool -Build '构建日志显示的 Build directory'
& .\games\dd2\tests\Test.ps1 -Toolchain $tool -Build '构建日志显示的 Build directory'
~~~

来源、分发范围和修改详见仓库根目录的 SOURCES.md 与 CHANGELOG.md。
