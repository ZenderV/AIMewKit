# AIMewKit 构建与测试

[项目首页](../README.md) · [玩家手册](PLAYER.md)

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

## 游戏插件 DLL 的本地构建依赖

**仅克隆仓库无法直接生成 DLL。** 这里记录的是 Windows x64 上已验证的构建方式。宿主、生成文件、工具链和旧版校验输入须在本机另行准备。缺少旧版参考数据时，可以阅读源码并运行上面的检查，插件 DLL 构建会停止。请保留版本校验。

| 输入 | 位置及要求 |
| --- | --- |
| 编译工具 | Git、Python 3.13、Pillow、Zig C/C++ 编译器 `build/dev/zigcompiler/ziglang/zig.exe`，Capstone 可安装在 `build/dev/port-tools/`。安装器另需 .NET Framework 4.8、简体中文字体 |
| 宿主 | [RoomCatList 固定提交](https://github.com/ether-zhang/Mewgenics-RoomCatList/tree/66292cf741f69efed7a7c9a1f694b21981cbff67) 及其递归子模块，放在 `build/dev/RoomCatList/`。使用独立工作副本，构建会生成宿主中间文件 |
| 初始版本 | 仓库上一级 `本体文件/` 内的 Build 25143593 游戏程序及资源。数值输入来自该版本的 `local/data/` |
| 版本校验 | `local/backups/beta-27388741/original-engine/Mewgenics.exe`、`build/beta-27388741/rewrite/addresses.json`，以及 `build/beta-27388741/catalog/data/` 和 `build/beta-27557204/catalog/data/`。历史映射和两版数据表均有内容校验，未随源码提供 |
| 目标版本 | 环境变量 `AIMEWKIT_GAME` 指向单独准备的 Build 27561992 游戏副本。目录中应含 `Mewgenics.exe` 和 `resources.gpak`。默认从仓库上两级的 `MewKit-Dev-27561992` 读取 |

宿主锁定版本早于根许可文件的加入。该版本的 `src` 和 `tools` 与[声明 MIT 的上游版本](https://github.com/ether-zhang/Mewgenics-RoomCatList/tree/ad7a2c1ffb9a1611a13dbcb2053a83555610b011)对应目录的 Git 树一致。保留[上游声明](../licenses/RoomCatList.txt)。

## 编译游戏插件

使用自己有权使用的游戏副本。构建脚本不会启动游戏。开发副本可能读写日常游戏存档，不要用日常进度测试投送、丢弃等操作。不要用 Python 的 `-O` 模式运行校验脚本。

~~~powershell
# 已有宿主副本时，核对版本及子模块即可
git clone https://github.com/ether-zhang/Mewgenics-RoomCatList.git build/dev/RoomCatList
git -C build/dev/RoomCatList checkout --detach 66292cf741f69efed7a7c9a1f694b21981cbff67
git -C build/dev/RoomCatList submodule update --init --recursive

# 首次准备。shared.gpak 需要新的输出目录，已有 local/data 时跳过该命令
python -B -X utf8 -m shared.gpak
python -B -X utf8 -m rooms.generators.assets
python -B -X utf8 -m rooms.compile prep

# 将示例路径改为本机的目标游戏副本
$env:AIMEWKIT_GAME = 'D:\Games\MewKit-Dev-27561992'
$env:MEWKIT_BUILD = '27561992'
python -B -X utf8 -m distribution.audit
python -B -X utf8 -m distribution.port --compile
~~~

`distribution.audit` 输出第一轮版本匹配结果，个别字段还需 [兼容性检查](../distribution/compat/patch_27557204.py) 和 [构建脚本](../distribution/port.py) 复核。任一步报错时停止。成功后在 `build/beta-27561992/player-0.1.11/` 查看 `RoomCatList.dll` 和 `MewKitPantry.dll`。

### 游戏内只读预览

~~~powershell
python -B -X utf8 -m distribution.port --shared-preview --compile
python -B -X utf8 -m tests.preview
~~~

输出目录是 `build/beta-27561992/player-0.2.0-dev.1/`。合成家园测试检查阶段切换、资料缺失、锁猫、日期回退和切档。预览在家园快照稳定时比较方案，阶段记忆限于本次会话。共享核心不会下发操作，原玩家版按钮仍然能执行实际操作。

## 打包和安装测试

打包只读取 v0.1.11 构建。目标游戏副本中还需已有校验通过的加载器、配置、配套补粮插件和侧栏，具体文件见[打包脚本](../distribution/package_portable.py)。打包使用该副本的已核验补粮 DLL。请先确认组件和游戏衍生内容的再分发范围。

~~~powershell
python -B -X utf8 -m distribution.package_portable
python -B -X utf8 -m tests.installer
~~~

输出 `releases/MewKit-v0.1.11.zip`。同名包存在时请先移到其他位置。测试在临时目录中运行安装器和卸载器，验证文件冲突、许可声明、重复安装、失败回滚及共享加载器保留。它不会对实际游戏目录执行安装。

请将构建目录、编译产物、游戏原始文件、提取表、历史校验数据、日志和存档留在本机。
