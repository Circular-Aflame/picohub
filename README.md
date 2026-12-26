# PicoHub

面向 Windows 和 PICO 互联的社区游戏适配工具。每款游戏都有自己的安装脚本、上游来源、适配说明和还原方法。使用者需自行拥有游戏。

| 游戏 | 当前版本 | 入口 |
| --- | --- | --- |
| 龙之信条 2 | main · Stereo41 · DD2gether + DD2VR | [两人开局、安装和验收](games/dd2/README.md) |

**[DD2 角色预设与 JSON 导入](games/dd2/appearance/README.md)**　新安装运行 `games/dd2/Setup.cmd`。已有安装运行 `games/dd2/SetupAppearance.cmd`。准备好作者原包后会自动识别并校验。安装后从 `PicoHub-DD2/Appearance.cmd` 打开。

Stereo41 仅保留同帧双眼，常规档申请 DLSS 质量模式，另有 4K 测试入口。包含远景地形、光斑、清晰度和植被设置更新。准备好依赖后可用 games/dd2/Setup.cmd 安装，以后只开 QuickVR.cmd。双方各自创建角色，房主维护一份共享战役。任务已有同步机制，双人完整通关仍待验证。PICO Studio 控制台和头显副屏工具仍属于本机项目。

## PICO Studio 独立工具

| 想做什么 | 下载 | 使用说明 |
| --- | --- | --- |
| 等账号网络就绪后启动互联，检查重复登录 | [StudioConnect.zip](tools/studio-connect/StudioConnect.zip?raw=1) | [启动和还原](tools/studio-connect/README.md) |
| 躺下时减少弱光下的定位重置 | [PicoRest.zip](tools/pico-rest/PicoRest.zip?raw=1) | [兼容固件与定位恢复](tools/pico-rest/README.md) |

两项工具可分别使用，无需安装游戏或总控制台。

## 安装代理须知

1. 先读游戏目录下的 README，按其中的已验证版本检查本机游戏、运行时和存档路径。不同 Steam 账户的角色不可混用。
2. 先执行安装、Check 和 SelfTest。安装阶段不会启动游戏或创建在线房间。运行 VerifyInstall 会临时切换游戏目录文件，应在用户授权且游戏完全退出后进行。
3. 只有用户明确要开始游戏时才执行 PlayVR。保存本地 Backup 和 Hold，不要自动还原角色存档。
4. 分开报告文件校验、模组加载、头显实测和好友入房。请勿提交本机配置、存档、设备标识、联机邀请、私有日志或第三方二进制包。

## 新增游戏

在 games 下建立单独目录并记录作者、许可证、下载链接、版本和 SHA-256。提供离线核验与还原命令，注明已知限制。见 [变更记录](CHANGELOG.md) 和 [上游清单](SOURCES.md)。

PicoHub 是独立社区项目，与 PICO、Capcom 以及所列模组作者没有隶属关系。
