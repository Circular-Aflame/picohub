# 龙之信条 2 · DD2gether + PICO VR

**0.1.0-rc.1，实验版。** 安装完成后用 PlayVR.cmd 启动，先在 DD2gether 选择联机角色，再建房或加入。直接启动 DD2 缺少联机角色档案，会触发存档保护。

## 准备

- Windows x64、Steam 正版 Dragon's Dogma 2。验证基线为 Steam 构建 26256634、游戏 4.2.0.0。安装脚本核对 DD2.exe 的 SHA-256，不支持的版本会停下。
- 先正常启动平面游戏并创建角色，再完全退出。已有其他模组时保留独立备份。初次联机建议与朋友用独立测试角色。
- 安装 [PowerShell 7.2 或更新版](https://github.com/PowerShell/PowerShell/releases) 并确认 pwsh.exe 在 PATH 中。安装 PICO 互联，确认 PICO OpenXR 运行库存在。非默认位置可传 -Runtime 指向 picostreaming-openxr.json。
- 下载 [w64devkit x64 2.12.0](https://github.com/skeeto/w64devkit/releases/download/v2.12.0/w64devkit-x64-2.12.0.7z.exe) 并解压。SHA-256 应为 1D4842404CC394B15E49978707E8995C8BA29DA366BCD2C34561381DDD556D5E。-Toolchain 指向包含 bin\g++.exe 的文件夹。
- 预留游戏所在卷和临时目录空间。安装器从作者项目获取固定版本，核对五个压缩包后在本机编译。原始下载保存在本机 PicoHub\Cache，也可通过 -Cache 指定预先核对的缓存目录。编译目录在安装日志中列出。

## 安装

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

## 每次联机

1. 登录 Steam，关闭 SteamVR，连接 PICO 互联。退出其他 VR 游戏。双击安装目录的 **PlayVR.cmd**，保留脚本窗口。
2. 第一次在 DD2gether 的 Save Management 中选 Import characters 或 Add Character Profile。需要导入时只选择此次 Backup 下的 win64_save 备份副本。保留已有联机角色。
3. 双方使用兼容的同版联机包。在 Play 选角色和战役，房主建房，加入方选 Join a Game。不要点 Fix all 或禁用所有其他模组。参见 [作者指南](https://github.com/But-Frog/dd2-together-release#readme)。
4. 先退出游戏再关启动器，等到显示单机还原完成。出现异常时关闭游戏和启动器，双击 **Restore.cmd**。保留 Hold 和 Backup，遇到冲突先核对文件。还原处理游戏目录的模组与配置，不回滚角色进度。
5. 查看 VR-Status.txt。分别核对 PICO、VR 就绪插件、AER、联机脚本初始化和联机世界。中继连通不能证明好友已加入。两台客户端互相看到角色并完成同场景移动和菜单操作后才算联机验收。

## 手柄

左杆移动角色，停稳后视点换位，持续移动默认约每 4.5 米换位。右杆松开后切换到游戏最终方向，转角取决于输入时长。头部转动保持连续。

在第三人称实景中让双杆回中，短按 L3 + R3 后松开。上下左右循环选择镜头、小地图、技能、命令、血条、随从标签、敌人血条、对话。左杆调位置，右杆调距离和大小或步距。人物标签保留角色深度。X 重置当前项，A 保存，B 取消，Y 将配对双眼原图保存到游戏目录。编辑时游戏不会暂停。布局文件为 %LOCALAPPDATA%\DD2VR-Layout-v2.txt。

## 已知限制

模拟器只验证到双眼输出和两套模组同进程加载。真实好友入房、随从头衔、战斗与连续移动舒适度需要另测。AER 分时更新左右眼，90 Hz 提交频率不代表每眼每秒 90 张新画面。遇到重影、剧烈闪动或不适应立即停止佩戴。保留原始文件，记录发生阶段和运行时版本，分享日志前先删除个人路径与会话信息。

来源、具体改动和分发范围见仓库根目录的 SOURCES.md 与 CHANGELOG.md。
