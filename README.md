# AIMewKit · 养猫助手

《喵喵的结合》（Mewgenics）的社区家园 Mod。进入家园直接点「一键布置」，助手就会安排繁育房和家具。想保留特定的猫时，可单独锁定。出征时可让助手选猫。是否送走活猫，默认由你逐只确认。

> **安装前请先备份存档。** 首次安装或升级前，请完全退出游戏，按 Win + R 打开 %APPDATA%\Glaiel Games\Mewgenics，将对应账号下的整个 saves 文件夹复制到其他位置。安装器备份的旧 DLL 不能恢复游戏存档。

**v0.2.0 不稳定预发布版**　·　Windows 64 位　·　Steam 构建 **27561992**

[下载 v0.2.0 玩家包](https://github.com/ZenderV/AIMewKit/releases/download/v0.2.0/AIMewKit-v0.2.0.zip) · [发布页和校验值](https://github.com/ZenderV/AIMewKit/releases/tag/v0.2.0) · [上一稳定版 v0.1.12](https://github.com/ZenderV/AIMewKit/releases/tag/v0.1.12)

本版加入 pureX 2.0 多变异繁育和原生 pureF 家具调度。建议先用存档副本试用，保留「投送前逐只确认」。同日调房或入箱后直接退出，重读时请核对位置，已经完成的投送可能已单独保存。

[更新说明与实测范围](docs/CHANGELOG.md) · [玩家手册](docs/PLAYER.md) · [家园模拟器](sim/README.md) · [从源码构建](docs/BUILD.md)

> **旧档初始化可选。** 已在一份三房旧档副本上实测收纳、重摆、调房和过夜。新旧存档都可以直接点「一键布置」，无需手动锁猫。

## 这一版可以怎样养猫

1. **开荒养全 7**。照常点击「一键布置」。有了合格全 7 配对记录、至少四间房、总容量至少 36 后，助手自动接管多变异繁育。
2. **指定变异**。打开猫舍设置，在「繁育目标」选择家中已经出现的变异。十个部位可逐项添加、替换或取消。选满后仍能继续探索，也能关闭探索，保留现有组合。
3. **按需出征**。满配提示表示推荐队伍已达目标。想出发时再点击「选猫出征」，也可以留家过夜。助手不会自动发队。

## 安装、升级与卸载

先备份存档，正常启动一次游戏后完全退出。在 Steam 库中右键游戏，选择 **管理 → 浏览本地文件**，找到含有 `Mewgenics.exe` 和 `resources.gpak` 的目录。其他游戏构建尚未验证。

1. 从 [v0.2.0 发布页](https://github.com/ZenderV/AIMewKit/releases/tag/v0.2.0) 的 **Assets** 下载 `AIMewKit-v0.2.0.zip`。GitHub 的 **Source code** 和 **Code → Download ZIP** 只包含源码。
2. 将整个 ZIP 解压到游戏目录外，保留 `files` 目录。Windows 需要安装简体中文字体。若已有其他加载器，请先备份，遇到同名文件冲突时停止安装。
3. 选择下列一种方式安装，然后从 Steam 启动游戏。

| 方式 | 操作 |
| --- | --- |
| [安装器与升级说明](distribution/installer/安装说明.txt) | 运行 `安装养猫助手.exe`，选择游戏目录中的 `Mewgenics.exe`。可从 v0.1.12 直接升级。安装器使用 .NET Framework 4.8。 |
| [首次手动安装](distribution/installer/手动安装指南.txt) | 无需运行包内两个 EXE。用 Edge 或 Chrome 打开 `手动安装/生成侧栏.html`，按提示选择游戏文件，保存 `house.swf` 到解压目录的 `files/mods/RoomCatList/swfs/`，再按指南复制文件。 |

手动安装网页可断网使用，只在本机读取游戏文件。**直接复制刚解压的 `files` 会缺少家园侧栏。** 两种方式都会在游戏启动时加载插件 DLL。

**可选的全屋初始化**　请先确认已备份存档。任何存档都能直接使用「一键布置」。如需收起家具重新布置，可在「分房 / 锁猫 → 旧档初始化」查看家中变异，按部位选择想保留的变异，也可不选。点「下一步」可返回修改。只有点「确认收起并布置」才会保存选择并启动一键布置。

本次会收起全屋可移动家具，按分房需求重新摆放，用不上的家具留在抽屉。即使平时关闭自动摆家具，本次也会重摆，之后仍按原设置执行。原布局不会自动恢复。富余猫按原投送设置处理，关闭确认时会直接送走。本版不支持指定技能遗传。

> **投送或丢弃活猫会永久移除它们。** 关闭投送确认后，一键布置可以直接送走符合条件的猫，包括刚接纳的新猫和特殊来猫。丢弃活猫仍需单独确认。

**卸载时**，先退出游戏，再运行 `卸载养猫助手.exe`，或按[手动卸载步骤](distribution/installer/手动安装指南.txt)和随包的文件清单移走本次新增的文件。请保留个人设置、备份和其他 Mod 共用的加载器。卸载无法撤销已保存的游戏操作。

## 家园里能做什么

| 操作 | 作用 | 需要留意 |
| --- | --- | --- |
| 分房 / 锁猫 | 多选猫咪后调房，单独锁定要保留的猫 | 锁定只保护活猫。锁猫仍可参与繁育，助手会排除它们的自动投送、丢弃和出征 |
| 一键布置 | 清理、处理遗体（包括生前上锁的猫）、接纳新猫，按设置摆家具、分房和处理富余猫 | 遗体处理不会逐只询问。停止只会取消后续步骤 |
| 选猫出征 | 选择 1～4 只猫放入出征箱 | 先清空箱子。借用亲本时会提示，出发由玩家决定 |
| 自动补粮 | 在家园按 F8 开关，开启后补足家园食物 | 默认关闭，不改变仓库容量 |

「最低留猫」按点击时在家的活猫数量判断。例如下限为 12、当前有 12 只猫，仍可以选择 4 只入箱。想保住具体的猫，请使用锁定。更多例子见[玩家手册](docs/PLAYER.md)。

## 版本与实现

当前玩家版源码使用 [pureX 2.0](docs/PUREX2.md) 和原生 pureF。开发者可单独编译[只读预览](docs/BUILD.md#开发预览)和[实际分房开发版](docs/BUILD.md#实际分房开发版)。开发 DLL 不随玩家包分发。

## 模拟器与算法

[家园推演 1.0](sim/README.md) · [pureX 与 pureF 算法实现](docs/ALGORITHMS.md) · [1.2.1 的 200 轮研究结果](docs/RESULTS.md)

仅用 Python 3.13 即可复算公开数据。使用自己的 Build 27561992 游戏目录，可以运行模拟器和本机网页，无需启动游戏。

~~~powershell
python -B -m tools.research_results
python -B -X utf8 -m tools.prepare_sim --game "D:\Games\Mewgenics"
python -B -X utf8 -m sim.home serve --open
~~~

## 源码导航

参与开发请先看[提交规范与检查步骤](CONTRIBUTING.md)。

| 目录 | 内容 |
| --- | --- |
| [rooms/player](rooms/player/) · [rooms/ui](rooms/ui/) | 玩家操作、锁猫、家具执行和界面 |
| [rooms/decision](rooms/decision/) · [rooms/breeding](rooms/breeding/) | 共享繁育核心、亲缘计算、配对和出征规则 |
| [rooms/core](rooms/core/) · [rooms/house](rooms/house/) · [rooms/night](rooms/night/) | 家园状态、日常流程、房间与过夜逻辑 |
| [rooms/generators](rooms/generators/) · [shared](shared/) | 从本机游戏数据生成构建所需的表 |
| [pantry](pantry/) · [distribution](distribution/) | 补粮插件、版本适配、玩家构建与安装器 |
| [tests](tests/) · [tools](tools/) | 离线测试与提交前检查 |
| [sim](sim/) · [研究数据](docs/evidence/px121.csv) | 家园模拟器、实验界面、匿名逐轮结果 |

## 从源码构建玩家版

在 Windows x64 上安装 Git、Python 3.13，确认系统有 .NET Framework 4.x 编译器。克隆仓库后，在根目录执行以下命令，将示例路径换成本机 Steam Build 27561992 的目录。

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-build.txt
.\.venv\Scripts\python.exe -B -X utf8 -m tools.build --game "D:\Games\Mewgenics" --test
~~~

首次构建自动获取固定版本的依赖，只读取本机的 `Mewgenics.exe` 和 `resources.gpak`。输出 `releases/AIMewKit-v0.2.0.zip`。`--test` 会在临时目录执行安装与卸载，不启动游戏。详见[完整构建、离线重建与开发预览](docs/BUILD.md)。

## 问题反馈

请在 [Issues](https://github.com/ZenderV/AIMewKit/issues) 提供游戏构建号、助手版本、复现步骤和预期结果。日志保存在本机，可能记录家园名单、亲缘与操作。公开反馈时只附必要片段，遮盖猫名、账号、路径和存档标识。请勿上传完整日志、存档、游戏文件或崩溃转储。

## 许可与致谢

AIMewKit 的原创代码和文档采用 [MIT](LICENSE) 许可。感谢以下项目，分发相关组件时请保留各自的版权和许可声明。

| 上游 | 随附声明 |
| --- | --- |
| [RoomCatList](https://github.com/ether-zhang/Mewgenics-RoomCatList) | [ether-zhang](licenses/RoomCatList.txt) |
| [MewUI API](https://github.com/Pseudonym-Tim/mewgenics-ui-api) | [Pseudonym_Tim](licenses/MewUI-API.txt) |
| [Mewjector](https://github.com/githubuser508/mewjector) | [Mewjector Contributors](licenses/Mewjector.txt) |
| [Dear ImGui](https://github.com/ocornut/imgui) | [Omar Cornut](licenses/Dear-ImGui.txt) |
| [HiGHS](https://github.com/ERGO-Code/HiGHS/tree/222cce79a2bca866dbfbcd91b55da11336ae88f4) | 静态链接到猫舍插件，许可声明见包内的 `HiGHS-notices.txt` |

Mewgenics 的名称、游戏程序、原始素材和游戏提取内容归各自权利人所有，不在本项目 MIT 授权范围内。
