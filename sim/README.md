# 家园推演 1.0

[项目首页](../README.md) · [算法实现](../docs/ALGORITHMS.md) · [研究结果](../docs/RESULTS.md)

这个离线模拟器用于观察 Mewgenics 家园中的配对、遗传、幼猫留存、出征和家具布局。版本对应 Steam Build 27561992，场景格式为 `mewkit.home/1`。演示场景有 8 只猫。修改场景只影响模拟器。

## 启动

在仓库根目录运行。需要 Python 3.13 和本人持有的游戏资源。准备脚本使用标准库，只读游戏目录下的 `resources.gpak`，不要求运行游戏。把示例路径替换为自己的游戏目录。

~~~powershell
python -B -X utf8 -m tools.prepare_sim --game "D:\Games\Mewgenics"
python -B -X utf8 -m sim.home serve --open
~~~

脚本会先核对资源包哈希，再向本机 `build/sim-native/27561992/catalog/` 写入数值表和声音属性。它读取声音配置中的四个标志，不读取音频。后续启动只使用已验证的缓存。切换副本或需要重建时，先把旧的 `catalog` 目录移到仓库外。禁止提交或分享生成的数据目录。

页面只监听 [127.0.0.1:8786](http://127.0.0.1:8786/)。用 `--port 8790` 可以换端口。使用 Ctrl+C 停止服务。

## 第一个实验

1. 在家园总览选择两个亲本。记录双向接受权重，以及选中这对亲本的概率。
2. 在「房间与家具」增加刺激度。回到总览，检查变化发生在配对机会、单只幼猫的属性继承还是两者兼有。
3. 在「家园布局」切换二房至五房，比较阁楼扩容前后的格子。点家具查看占地、支撑点与依赖物。试放和复摆只更新预览。
4. 从同一初态比较多组种子。「批量实验」不会推进当前场景。过夜前后如需保留记录，请导出 JSON。刷新页面会清空本页状态。

## 可重复的命令行实验

~~~powershell
python -B -X utf8 -m sim.home demo --seed 42 -o build/demo.json
python -B -X utf8 -m sim.home pair -i build/demo.json --ids 1 2
python -B -X utf8 -m sim.home run -i build/demo.json -n 7 --trace -o build/week.json
python -B -X utf8 -m sim.home batch -i build/demo.json --seed 42 --count 10 -n 7 -o build/batch.json
python -B -X utf8 -m unittest discover -s sim/home/tests -t .
~~~

也可以从 Python 调用 `from sim.home import demo, run` 和 `run(demo(42), 7, trace=True)`。比较两轮时，保留初始家园、主随机流、次随机流和行动列表。只复制猫的属性不能还原后续轨迹。

## 原生 pureF 离线预览

准备好模拟器数据和[构建依赖](../docs/BUILD.md#单独构建家具规划器)后，可单独验证家具规划，无需启动游戏。

~~~powershell
python -B -X utf8 -m tools.build_furniture --test
python -B -X utf8 -m tests.furniture_sim
~~~

[预览接口](home/furniture/native.py)接收预计留家的猫群、阶段、房间用途、配对和新增家具。返回当前得分、理论上界、利用率、目标值、候选比较和操作清单，不会修改输入场景。可参考[摆放、重复布置和阁楼扩容示例](../tests/furniture_sim.py)。

该接口使用 [PF2 输入](home/furniture/observations.py)。玩家版还会传入组合目标和探索房信息，执行储藏柜调度并核对游戏回执。旧档初始化的实测范围见[更新说明](../docs/CHANGELOG.md)。

## 模块与边界

| 模块 | 负责内容 |
| --- | --- |
| [core](home/core/) · [api](home/api/) · [web](home/web/) | 状态、随机流、结算入口、本机服务与页面 |
| [breeding](home/breeding/) · [genetics](home/genetics/) | 配对、窝数、留存和属性遗传 |
| [household](home/household/) · [campaign](home/campaign/) | 喂食、状态、装备、出征、NPC 和任务 |
| [furniture](home/furniture/) · [布局样例](home/examples/blueprint_examples.json) | 合法落点、支撑和空间复摆 |
| [tests](home/tests/) | 不依赖玩家存档的回归测试 |

公开版保留家园模型和合成样例，移除了私人归档读取、真实存档回放、旧实机校准工具及其页面入口。模拟器执行输入的行动，不会自动运行完整 pureX 千晚实验。商店、任务和战后回收等部分机制仍使用推定规则，可在「模拟设置」和[模型假设](home/core/engine.py)中查看范围。
