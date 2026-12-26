# 来源与分发范围

| 作者或组织 | 上游 | 用途 |
| --- | --- | --- |
| BerZerker96 | [Dragon's Dogma 2 VR](https://github.com/BerZerker96/Dragons-Dogma-2-VR) · [v1.2 发布页](https://github.com/BerZerker96/Dragons-Dogma-2-VR/releases/tag/v1.2) | 1.0.0-beta70 源码、OpenXR 加载器及 REFramework 就绪插件 |
| But-Frog | [DD2gether](https://github.com/But-Frog/dd2-together-release) · [Alpha 发布页](https://github.com/But-Frog/dd2-together-release/releases/tag/alpha) | Windows Alpha 0.33.8 联机启动器、角色管理、Lua 脚本及随附依赖 |
| praydog | [REFramework](https://github.com/praydog/REFramework) | 联机 VR 单独使用 [Nightly 01480 · d8f215ac](https://github.com/praydog/REFramework-nightly/releases/tag/nightly-01480-d8f215acbb7c69edfe959a8c60730f6910b12e52) 的 REFramework.zip 内的 dinput8.dll，不叠装原生 VR 组件 |
| TsudaKageyu | [MinHook](https://github.com/TsudaKageyu/minhook/tree/c3fcafdc10146beb5919319d0683e44e3c30d537) | DD2VR 的构建依赖 |
| Khronos Group | [OpenXR SDK 1.1.65](https://github.com/KhronosGroup/OpenXR-SDK/tree/release-1.1.65) | 编译所需的 OpenXR 头文件 |
| Omar Cornut 及贡献者 | [Dear ImGui](https://github.com/ocornut/imgui) | 使用 DD2VR 源码包附带的版本 |
| Chris Wellons | [w64devkit 2.12.0](https://github.com/skeeto/w64devkit/releases/tag/v2.12.0) | Windows 本地编译工具链，需单独安装 |

## DD2 联机入口

PicoTogether 是本仓库的中文界面。安装时在玩家自己的电脑编译，链接 But-Frog 发布包内的 DD2CoopLauncher.Core、Riftkeeper.Core 和 Steamworks.NET，继续使用原联机协议、存档和战役服务。游戏文件、上游二进制包和玩家档案不随源码分发。有关改动见[修改记录](CHANGELOG.md)，下载地址和校验值见 [Build.ps1](games/dd2/Build.ps1)。

## DD2 角色预设

| 来源 | 版本和用途 |
| --- | --- |
| [DeathTheReaper9](https://www.nexusmods.com/dragonsdogma2/mods/1529?tab=files) · 原作 [yajin](https://www.nexusmods.com/dragonsdogma2/mods/584) | Character Manager 1.3.2 TU4.1，包括 reframework-io-extend.dll。原包 SHA-256 为 `DEFA2B8AB44045A5ECC7C522C3186EF300EAB5918F352BBA3FFD3B97B7E67725` |
| [alphaZomega / SilverEzredes](https://www.nexusmods.com/dragonsdogma2/mods/30?tab=files) | _ScriptCore 的 Hotkeys.lua v1.3.4。只从玩家的压缩包、独立文件或已有安装读取 |
| [Mx772](https://github.com/Mx772/dragons-dogma-2-auto-character-creator/tree/v0.0.14) | DD2 Auto Slider 默认女性模板及步进逻辑。自定义参数与固定按键序列见[说明](games/dd2/appearance/README.md)，附 [Apache-2.0](games/dd2/appearance/LICENSE-AutoSlider.txt) |
| [社区分享](https://www.reddit.com/r/fashiondogma/comments/1bgn2jo/) | 参考红色虹膜的颜色编号。造型参考图由 AI 生成 |

[Character Manager](https://www.nexusmods.com/dragonsdogma2/mods/1529) 与 [_ScriptCore](https://www.nexusmods.com/dragonsdogma2/mods/30) 的作者均禁止异站上传。项目提供下载入口和本地安装逻辑，不镜像其文件。校验值见 [Tools.ps1](games/dd2/appearance/Tools.ps1)。

## 基础包

菜单选框修正参考 [TLin-Y 的 DD2_ARFix](https://github.com/TLin-Y/SteamAnyAspectRatioMods/blob/main/Dragons%20Dogma%202/DD2_ARFix.cpp#L449-L473) 中的菜单位置计算。PicoHub 适配实际 XR 画布并校验游戏返回的缩放因子，不加载桌面宽屏补丁。构建时从 [SafetyHook 0.8.0](https://github.com/cursey/safetyhook/releases/tag/v0.8.0) 下载含 [Zydis](https://github.com/zyantific/zydis) 的合并源码，二者均为 MIT 许可。请保留各项目版权和许可声明。

基础包下载 URL 和 SHA-256 在 [Build.ps1](games/dd2/Build.ps1) 内。上游文件变化时停止安装，避免把未经验证的新版套进旧版补丁。保留解压目录及其中的第三方声明，运行时文件也保留加载器 NOTICE。上游各自的许可条款适用。

操作流程参考 [DD2gether 作者图文教程](https://docs.google.com/document/d/1bRglXD36HPN4g5TYo_TlREpYwJ6zcrx6RJJ25HusMEA)。核对对话相机及 UI 类名时参考 [alphazolam 的 RE_RSZ](https://github.com/alphazolam/RE_RSZ/blob/main/rszdd2.json)，仓库中不含其数据文件。

本仓库只发布安装、切换、诊断逻辑、角色面板、参数、参考图和增量改动。未打包游戏、联机启动器、上游完整源码、修改后 DLL、Steam 组件或用户数据。未确认两款模组允许重新分发整包。请自行从上游获取并遵守其使用和分发条款。
