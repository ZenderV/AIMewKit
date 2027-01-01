# AIMewKit 构建与测试

[项目首页](../README.md) · [玩家手册](PLAYER.md)

## 从克隆到玩家安装包

默认构建 v0.2.0 玩家包，启用 pureX 2.0 和 pureF。使用 `--test` 运行安装器测试前请完全退出游戏。游戏运行期间可以编译打包，设置环境变量 `AIMEWKIT_GAME` 指向游戏目录，运行 `python -B -X utf8 -m tests.installer --manual-only` 核对默认输出包的手动安装与移除。还可单独运行 `python -B -X utf8 -m tests.preview --release` 核对玩家构建的合成家园。

在 Windows x64 上安装 Git 和 64 位 Python，以下命令使用 Python 3.13。打包调用 Windows 的 .NET Framework 4.x 编译器 `%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe`。无需 Visual Studio。首次构建需访问 PyPI 和 GitHub。

克隆后在仓库根目录打开 PowerShell。把示例路径换成本机 Steam Build 27561992 的游戏目录。只需其中的 `Mewgenics.exe` 和 `resources.gpak`，无需旧版游戏、开发目录、预装 Mod 或存档。

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-build.txt
.\.venv\Scripts\python.exe -B -X utf8 -m tools.build --game "D:\Games\Mewgenics" --test
~~~

成功后得到 `releases/AIMewKit-v0.2.0.zip`。解压后可按[安装说明](../distribution/installer/安装说明.txt)使用，也可以按[手动安装指南](../distribution/installer/手动安装指南.txt)生成侧栏后自行复制。两份 DLL、生成表、编译日志及安装器中间文件位于 `build/beta-27561992/player-0.2.0/`。构建不启动游戏，不向游戏安装目录写入插件。

- `--test` 先运行玩家版繁育和家具合成家园测试，再解压刚生成的 ZIP，在临时目录中运行真正的安装器和卸载器。测试使用复制的 EXE，并为只读资源包创建硬链接，跨盘时改为复制。检查错误版本、损坏的安装包、文件冲突、重复安装、卸载中途失败回滚、卸载后文件清单、共享加载器及个人设置保留。测试还会独立复算离线网页内嵌的侧栏差分，核对手动安装和安装器的文件清单及哈希。此测试不涵盖游戏内实际加载或图形交互。
- 省略 `--test` 可只编译并打包。已有同名 ZIP 时用 `--output ".\releases\local-2.zip"` 指定新文件，避免覆盖已有包。
- 首次成功获取依赖后，加 `--offline` 复用本机 `build/dependencies/`。仍需已装好的 Python 环境和这两个原版文件。缓存缺损时停止，重新获取前先移走损坏项。
- 使用普通用户可写的工作目录，保持 Python 断言开启。编译和缓存需要额外空间，建议预留数 GB。升级游戏后若哈希不匹配，请使用受支持的版本，勿跳过校验。

### 输入和兼容性

[依赖清单](../distribution/dependencies.py)固定 RoomCatList、MewUI API 和 Dear ImGui 的 Git 提交。构建在临时目录展开源码，执行固定版本的宿主资源生成脚本。两个插件及安装、卸载程序均从源码编译。外部加载器使用 Mewjector 3.5 发布包，先后检查压缩包和 `version.dll` 的 SHA-256。

[版本校验](../distribution/audit.py)检查游戏 EXE、资源包和数据缓存。[适配表](../distribution/compat/build_27561992.py)只用于这个版本，保留运行时检查。侧栏由本机资源生成，安装包只携带差异，安装时从目标游戏重建并校验。仓库中没有原版 EXE、资源包、游戏提取表或第三方二进制。

玩家版按当前游戏构建生成全部 761 项变异，包括嘴部 #329，并同步 #328 的魅力加成。其他表沿用原有基准。名称和描述来自当前资源，部分文字和字形会与历史包不同。[输入回归检查](../tests/player_tables.py)在编译前核对 20 份生成表的基准摘要，忽略指定的本地化显示字段。这项检查不代表 DLL 字节完全相同。模拟器和单独编译的共享核心仍使用当前版本的数据口径。

### 开发预览

~~~powershell
.\.venv\Scripts\python.exe -B -X utf8 -m tools.build --game "D:\Games\Mewgenics" --shared-preview --test
~~~

输出在 `build/beta-27561992/player-0.2.0-dev.3.1/`，不会打包进玩家版。开发版在猫舍设置页显示繁育预览。目标只影响共享核心的只读对照，原玩家版按钮仍然可以执行实际操作。开发预览会在插件设置目录保存独立的 `breeding-<存档标识>.txt`，不修改游戏存档。该文件含本地存档和猫咪标识，请勿随日志公开。

合成家园用例见[进度与目标测试](../tests/test_px_state.inl)和[原有预览测试](../tests/test_px_preview.inl)。测试使用临时目录，不读取个人存档。

### 实际分房开发版

~~~powershell
.\.venv\Scripts\python.exe -B -X utf8 -m tools.build --game "D:\Games\Mewgenics" --shared-player --test
~~~

输出目录为 `build/beta-27561992/player-0.2.0-dev.9/`。两个开发构建选项互斥，都不会生成发布包。构建和专项测试不启动游戏。

在家园查看步骤和已确认数量，猫舍设置页可查看本次会话最近一次操作。中断后先核对游戏中的猫咪、出征箱和家具，等正在执行的操作结束，再重新点击。详见[工作流与操作提示](ALGORITHMS.md#dev35-工作流与操作提示)。

**装入游戏后会执行实际操作。** 建议使用隔离的游戏目录和测试存档。先检查锁猫、最低留猫和投送确认设置。选定目标后，点击「一键布置」会按[分阶段繁育规则](PUREX2.md)分房和保护留种猫。关闭 NPC 投送确认时，符合条件的猫可直接送走。永久丢弃活猫仍须明确确认。出征需单独点击「选猫出征」，可以直接选猫。未凑齐指定人数时不提交部分队伍。开启「允许借用亲本」后，借用方案仍须确认。玩家自行决定何时出发。

**开启自动摆家具会移动现有家具。** 清便、接纳新猫和锁定亲本后，pureF 可能先收纳再摆放。中途停止时已经完成的动作会保留。设置目录下的 `furniture-<存档标识>.txt` 记录上次核实的家具清单，含本地标识，请勿公开。

`--test` 会用合成家园检查[多目标接管与换标](../tests/test_px2.inl)、[探索房放置和回收](../tests/test_pf_exploration.inl)及[家具规划与执行](../tests/pf_live.cpp)。已按[模拟器说明](../sim/README.md)准备本机数据的开发者还可以运行 `python -B -X utf8 -m tests.player_pf --sim`，逐项核对家具定义并比较同一家园的原生输入与输出。

[适配层与执行边界](ALGORITHMS.md#实际分房和留种) · [分房专项](../tests/test_px_live.inl) · [出征专项](../tests/test_px_dispatch.inl)

### 单独构建家具规划器

安装前述构建依赖后运行第一条命令即可编译并测试原生模块。第二、三条命令用本人持有的游戏资源验证模拟器的实际占格、支撑、阁楼扩容与重复布置。

~~~powershell
.\.venv\Scripts\python.exe -B -m tools.build_furniture --test
.\.venv\Scripts\python.exe -B -m tools.prepare_sim --game "D:\Games\Mewgenics"
.\.venv\Scripts\python.exe -B -m tests.furniture_sim
~~~

首次构建取回[固定的 HiGHS 源码](https://github.com/ERGO-Code/HiGHS/tree/222cce79a2bca866dbfbcd91b55da11336ae88f4)。后续可加 `--offline` 使用本地检出。求解器静态链接，运行原生规划无需 Python 或 SciPy。保留输出目录下的 `HiGHS-notices.txt`。玩家包、开发构建和独立测试均需要此依赖。

单独构建输出 `build/puref/puref.dll`。预览构建把同一个原生对象链接进 `RoomCatList.dll`，并在预览目录输出独立测试用 `puref.dll`。测试仅加载独立库。v0.2.0 玩家版和实际分房开发版会调用原生规划器。只读预览沿用旧执行流程。不要将独立测试库安装到游戏。

## Windows x64 兼容性

v0.1.12 起插件、ImGui 和编译器运行库的编译及链接均显式使用 `-target x86_64-windows-gnu -mcpu=baseline`。不得依赖构建电脑的 CPU 特性。链接后和打包前独立扫描自编译 DLL 的可执行节，遇到未知或越过基线的指令即中止。外部 Mewjector 加载器维持固定哈希，单独验证来源。测试不会启动游戏。

~~~powershell
.\.venv\Scripts\python.exe -B -m tests.cpu
.\.venv\Scripts\python.exe -B -m tools.check_cpu releases/AIMewKit-v0.2.0.zip
~~~

### 从旧玩家包升级的回归测试

将官方 v0.1.11、v0.1.12 两份原始 ZIP 和新构建的玩家包放在 `releases/`，设置 `AIMEWKIT_GAME` 指向游戏目录，完全退出游戏后运行 `python -B -X utf8 -m tests.upgrade_cpu`。测试先核对旧包摘要，再在临时目录检查升级、重复安装、旧插件备份、卸载和设置保留。测试目录和游戏资源需位于同一卷。

## 源码检查

只需 Git 和 Python 3.13。以下 PowerShell 命令都在仓库根目录运行。

~~~powershell
git config --local core.hooksPath .githooks
python -B -X utf8 -m unittest tests.test_privacy
python -B -X utf8 tools/check_public.py --worktree
git diff --cached --check
python -B -X utf8 tools/check_public.py
~~~

`--worktree` 检查已跟踪文件与可提交的新文件。默认模式读取 Git 暂存对象，即使强制添加了忽略文件，提交钩子也会检查它。克隆后需为每份副本单独启用钩子。提交前另行检查作者姓名和邮箱、变更内容及新增文件的来源。扫描规则无法识别所有隐私信息。

## 离线构建

从克隆后的仓库根目录执行。已在 Windows x64、Python 3.13、Zig 0.14.1 验证。运行 Python 脚本时保持断言开启。

| 目标 | 额外输入 | 输出 |
| --- | --- | --- |
| 复算研究结果 | 无 | 控制台汇总 |
| 编译留种和出征规则测试 | Zig | `build/core/rules.exe` |
| [运行模拟器](../sim/README.md) | 本机 Build 27561992 的资源包 | `build/sim-native/` 内的本机缓存 |
| 编译共享核心预览 | Git、Zig、当前游戏资源、首次获取上游头文件所需的网络 | `build/core/preview.exe` |

~~~powershell
python -B -m tools.research_results
python -m pip install ziglang==0.14.1
python -B -m tools.build_core --rules-only
python -B -X utf8 -m tools.build_core --game "D:\Games\Mewgenics"
python -B -X utf8 -m unittest discover -s sim/home/tests -t .
~~~

已有 Zig 可省略安装，使用 `--zig` 指定可执行文件。未指定时先找 PATH 上的 Zig，再尝试 Python 包。完整核心第一次编译会从上游固定提交取得 4 份头文件，不执行上游脚本。离线时用 `--host` 指向已有该提交的 Git 仓库。源码缓存和编译产物都保存在被忽略的 build 下。

[离线构建脚本](../tools/build_core.py)使用当前版数值表，与模拟器核对 761 个变异键，并运行合成家园测试。它不加载游戏或写入玩家存档。早期验证采用旧宿主表，因此本次编译成功不能证明两版生成表及全部轨迹相同。
