# AIMewKit

《喵喵的结合》（Mewgenics）的非官方家园助手。你可以锁定想留下的猫，让助手安排繁育房、摆放家具、筛选出征队伍，再决定哪些猫可以送走。

**Windows x64 · Steam Build 27561992 · 玩家版 v0.1.11**

[安装与卸载](distribution/installer/安装说明.txt) · [玩家手册](docs/PLAYER.md) · [构建与测试](docs/BUILD.md) · [MIT 许可证](LICENSE)

## 第一次使用

1. **先备份存档。** 核对 Steam 构建号，正常启动过一次游戏后完全退出。其他构建尚未验证。
2. 准备玩家安装包 `MewKit-v0.1.11.zip`，解压到游戏目录外，保留 `files` 文件夹。GitHub 的 **Code → Download ZIP** 只包含源码。安装包沿用 MewKit 文件名。
3. 运行 `安装养猫助手.exe`，选择游戏目录中的 `Mewgenics.exe`。遇到加载器冲突时先停止安装，保留原来的文件和设置。
4. 从 Steam 启动游戏。进入家园，先打开「分房 / 锁猫」核对名单，再到「设置」确认留猫下限和投送选项。

> **投送和丢弃活猫会永久移除它们。** 默认逐只确认活猫投送。关闭这个选项后，一键布置可以直接送走符合条件的猫。丢弃活猫仍需单独确认。卸载无法撤销已经保存的操作。

## 家园里能做什么

| 操作 | 作用 | 需要留意 |
| --- | --- | --- |
| 分房 / 锁猫 | 多选猫咪后调房，单独锁定要保留的猫 | 锁猫仍可参与繁育，助手会排除它们的自动投送、丢弃和出征 |
| 一键布置 | 清理、处理未锁定的遗体、接纳新猫，按设置摆家具、分房和处理富余猫 | 遗体处理不会逐只询问。停止只会取消后续步骤 |
| 选猫出征 | 选择 1～4 只猫放入出征箱 | 先清空箱子。借用亲本时会提示，出发由玩家决定 |
| 自动补粮 | 在家园按 F8 开关，开启后补足家园食物 | 默认关闭，不改变仓库容量 |

「最低留猫」按点击时在家的活猫数量判断。例如下限为 12、当前有 12 只猫，仍可以选择 4 只入箱。想保住具体的猫，请使用锁定。更多例子见[玩家手册](docs/PLAYER.md)。

## 当前版本

| 版本 | 用途 |
| --- | --- |
| **v0.1.11** | 玩家版。安装、升级和卸载说明均对应此版本 |
| **0.2.0-dev.1** | 开发预览。可在相同家园快照上比较 pureX 1.2.1 与现有方案。共享核心只记录差异，实际操作仍由 v0.1.11 执行 |

## 模拟器与算法

[家园推演 1.0](sim/README.md) · [pureX 与 pureF 算法实现](docs/ALGORITHMS.md) · [200 轮研究结果](docs/RESULTS.md)

仅用 Python 3.13 即可复算公开数据。使用自己的 Build 27561992 游戏目录，可以运行模拟器和本机网页，无需启动游戏。

~~~powershell
python -B -m tools.research_results
python -B -X utf8 -m tools.prepare_sim --game "D:\Games\Mewgenics"
python -B -X utf8 -m sim.home serve --open
~~~

## 源码导航

| 目录 | 内容 |
| --- | --- |
| [rooms/player](rooms/player/) · [rooms/ui](rooms/ui/) | 玩家操作、锁猫、家具执行和界面 |
| [rooms/decision](rooms/decision/) · [rooms/breeding](rooms/breeding/) | 共享繁育核心、亲缘计算、配对和出征规则 |
| [rooms/core](rooms/core/) · [rooms/house](rooms/house/) · [rooms/night](rooms/night/) | 家园状态、日常流程、房间与过夜逻辑 |
| [rooms/generators](rooms/generators/) · [shared](shared/) | 从本机游戏数据生成构建所需的表 |
| [pantry](pantry/) · [distribution](distribution/) | 补粮插件、版本适配、玩家构建与安装器 |
| [tests](tests/) · [tools](tools/) | 离线测试与提交前检查 |
| [sim](sim/) · [研究数据](docs/evidence/px121.csv) | 家园模拟器、实验界面、匿名逐轮结果 |

[离线编译](docs/BUILD.md#离线构建)支持无游戏的规则测试，以及仅需当前版本游戏数据的共享繁育核心预览。生成可安装的插件 DLL 还需要 Windows 宿主和历史兼容校验输入。仓库不分发游戏资源、可执行文件、存档或私人回放。

## 问题反馈

请提供游戏构建号、助手版本、复现步骤和预期结果。日志保存在本机，可能记录家园名单、亲缘与操作。公开反馈时只附必要片段，遮盖猫名、账号、路径和存档标识。请勿上传完整日志、存档、游戏文件或崩溃转储。

## 许可与致谢

AIMewKit 的原创代码和文档采用 [MIT](LICENSE) 许可。感谢以下项目，分发相关组件时请保留各自的版权和许可声明。

| 上游 | 随附声明 |
| --- | --- |
| [RoomCatList](https://github.com/ether-zhang/Mewgenics-RoomCatList) | [ether-zhang](licenses/RoomCatList.txt) |
| [MewUI API](https://github.com/Pseudonym-Tim/mewgenics-ui-api) | [Pseudonym_Tim](licenses/MewUI-API.txt) |
| [Mewjector](https://github.com/githubuser508/mewjector) | [Mewjector Contributors](licenses/Mewjector.txt) |
| [Dear ImGui](https://github.com/ocornut/imgui) | [Omar Cornut](licenses/Dear-ImGui.txt) |

Mewgenics 的名称、游戏程序、原始素材和游戏提取内容归各自权利人所有，不在本项目 MIT 授权范围内。
