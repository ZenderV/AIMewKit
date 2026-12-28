"""Functional entry points for one night, repeatable campaigns and independent trials."""
from collections import Counter
from copy import deepcopy
from statistics import fmean

from .actions import start_day, act
from sim.home.household.conditions import report as health_report
from sim.home.household.equipment import loadout
from sim.home.household.feeding import requirement
from sim.home.breeding.retention import population
from sim.home.breeding.pairing import breed, pair_report
from .catalog import BUILD
from sim.home.genetics.inheritance import skill_pool, probabilities
from sim.home.household.settlement import forecast, provision, conflicts, aftercare, next_morning, aging_rates, calendar
from .randoms import initial, Stream, reseed
from .state import validate, effects, kinship, require, residents, stats, young, room_order

ASSUMPTIONS = {
    "ordering": "按楼层、地下室、阁楼排序，居民保留输入次序。地下室次序尚未验证",
    "morning_prefix": "只计算天气随机消耗，保留输入天气",
    "jack_dialog": "教程登记和领取分开。对话推进由调用方给定，已登记的旧档无法确定是否领过家具",
    "cargo": "普通冒险按成员与背包列表顺序处理，特殊路线、装备锁定和满仓暂存缺归队样本",
    "recovery": "按普通冒险收尾，未指定损失计数时按原因未明的失联数加失败收尾死亡数估计。回收对话、入库位置与装备状态缺实档验证",
    "locker": "布奇重复对话耗一抽。按样本排序值连续编排仓库格号，背包取出与补给暂存为模拟操作，任务物品分栏待实档确认",
    "jack_reward": "杰克任务按已接受的送猫推进，升级后的刷新、稀有等级和重复对话待实档确认",
    "tink_reward": "汀可重复领奖抽取一次对话，尚未核实对话去重方式",
    "census": "配对前按房内活猫和未清除遗体计算。出征中个体按离家处理，特殊无房间对象待实测",
    "initialization": "按简中姓名池及最近 500 条历史重抽，外部姓名和改名时的备用池按未知编号处理",
    "voice_pool": "按 207 项声音元数据和普通冒险成功次数筛选，解锁例外未全部验证",
    "fight_order": "暂按一次冲突占用双方，负权、同分和关系联动仍需逐例实测",
    "fight_fallback": "冲突目标未命中时按完整房间列表重新抽取",
    "injury": "没有定义的伤病槽暂不处理",
    "equipment": "装备倍率、套装、实例七维及伤病规则已接入。特殊复制与条件触发仍缺实档验证",
    "item_aux": "特殊物品的随机技能、疾病附加值尚未还原",
    "disease_gear": "锁槽强制卸下普通装备，按局外非出征队员处理，物品最终去向待实档确认",
    "waste_timing": "按碰撞网格抽取排便格，尚未还原所有掉落与满房处理",
    "substitutes": "家中遗体按编号归并，旧排泄物按房间和实例列表枚举，洗牌前的对象顺序待实档确认",
    "removal_candidates": "房间移除候选含遗体，列表先后次序按输入与编号近似",
    "quiet_night": "按可见事件估计消息队列是否为空，平静夜晚另抽房间和在家猫",
    "event_flags": "零胎标记后续影响未完全确定",
    "layout_timing": "归档摆放在排便后、来猫前生效。补货由输入给定，未附补货清单的布局直接替换",
    "collar": "项圈非零时的分配按原版调用顺序推算，尚缺持有空白项圈的连续归档",
    "chapter": "通关与对话由输入提供，结算职业、部分地图和对话队列。特殊触发、剧情演出、物品奖励及进度百分比未完全处理",
    "tracy_max": "满级补给按基础稀有物品池抽取，解锁池、替换和购买流程缺少实档样本",
    "shops": "商店按家园基础物品池推演，章节解锁、任务和购买后的额外事件未完全核验",
    "visitor_generation": "救济条件按结算后余粮与成年猫数计算，特殊来猫及首领日缺实档验证。默认待接纳至当晚，开启自动接纳则进入主房",
    "aux_rng": "未提供第二随机流，按当前主流首字派生。访客取向的小数部分可能不同",
    "visitor_template": "特殊来猫按模板写入部位、配色、声音编号、音高、性别和禁配，专属显示名与外观渲染未模拟",
    "weather": "使用日号 ±7 天取月份。节日锁定和剧情强制天气未覆盖",
    "boss": "按输入处理首领倒计时、已结算的胜利履历和来猫计数。战斗、双首领分支与完整奖励未覆盖",
    "bulldozer": "推土机按传入清单及支撑链选件，悬空件采用未翻转网格，等距离重排及实例次序待实测",
    "bulldozer_off": "本场景关闭了推土机，忽略已布置的拆除效果",
    "dawn_retirements": "以外部记录的次晨归队编号更新在家成员的退休状态，归队相对来猫的准确时点未核实",
    "trip": "离家、归队和离队阶段由外部输入。普通成功按队别和幼龄判定退休，普通观测返家默认退休，未归队保留谱系",
    "movement": "仅结算显式室内自主移动尝试，未模拟逐帧寻路或等待计时",
    "progress": "按 NPC 完成表计算主进度增量，其他分组及满分奖励由外部给定",
    "beanies": "博士任务按归队成员穿戴的装备判断，途中换装需补录。无原档时派生随机流。技能登记、同批领奖顺序、满仓溢出与实际发放缺实档正例",
    "npc_visit": "开始接收猫的剧情由调用者指定完成，不自动假设发生对话",
    "npc_progress": "四名联系人按交猫条件判断，记录补记与其他联系人仅按已接受处理。汀可首件礼物暂入背包。Frank 扩房在次晨落脚前解锁",
    "explicit_upgrade": "由场景直接解锁，未检查 NPC 任务与价格",
    "placement": "房效按输入清单结算。可用空间试排检查占地和支撑，未模拟镜像，掉落仅在推土机拆除时试算",
    "effects": "直接提供房效或有效属性增量时以输入为准",
    "roster": "出征实战和未列出的玩家行动不自动生成",
}


class Context:
    def __init__(self, state, trace):
        self.s = state
        self.r = Stream(state["rng"], trace)
        self.phi = kinship(state)
        self.starters = skill_pool(state)
        by_id = {c["id"]:c for c in state["cats"]}
        self.donors = [by_id[i] for i in state.get("stray_donors",[]) if i in by_id]
        self.missing_donors = [i for i in state.get("stray_donors",[]) if i not in by_id]
        self.waste = Counter()
        self.events, self.phases = [], []
        self.assumptions = {"ordering", "roster", "placement"}
        self.refresh()

    def refresh(self):
        self.z = {k: effects(self.s, k)[0] for k in room_order(self.s)}

    def total(self):
        out = Counter()
        for z in self.z.values():
            out.update(z)
        return out

    def auxiliary(self):
        if "rng_aux" not in self.s:
            self.assume("aux_rng")
            self.s["rng_aux"] = initial(self.r.s[0])
            self.s["aux_derived"] = True
        if self.s.get("aux_derived"):
            self.assume("aux_rng")
        other = Stream(self.s["rng_aux"])
        u = other.u()
        self.s["rng_aux"] = other.save()
        self.log("aux_draw", index=other.draws, value=u)
        return u

    def phase(self, name):
        self.r.phase = name
        self.phases.append({"name": name, "draw": self.r.draws, "event": len(self.events)})

    def log(self, event, **values):
        self.events.append(dict(type=event, phase=self.r.phase, draw=self.r.draws, **values))

    def assume(self, key):
        self.assumptions.add(key)

    def death(self, c, cause):
        self.s["cats"].remove(c)
        self.s["graveyard"].append({"id": c["id"], "room": c["room"], "cause": cause,
                                    "day": c.get("frozen_day", self.s["day"])})
        self.log("death", id=c["id"], room=c["room"], cause=cause,
                 day=self.s["day"], cutoff=self.s["graveyard"][-1]["day"])


def apply(state, actions):
    """Apply immediate commands without advancing a day or scheduled actions."""
    s = validate(deepcopy(state))
    ctx = Context(s, False)
    ctx.phase("actions")
    for command in actions:
        require(command.get("day", s["day"]) == s["day"], "请将其他日期的行动放在预定表")
        act(ctx, command)
    s["rng"] = ctx.r.save()
    return {"state": validate(s), "events": ctx.events,
            "assumptions": {k: ASSUMPTIONS[k] for k in sorted(ctx.assumptions)}}


def inspect(state):
    s = validate(state)
    rooms, metrics = {}, {}
    for k in s["rooms"]:
        z, entries = effects(s, k)
        metrics[k] = z
        rooms[k] = {"movement_allowed": not z["PreventMovement"], "effects": dict(z), "sources": entries, "inheritance": probabilities(z),
                    "aging": aging_rates(z["Health"])}
    cats = []
    for c in s["cats"]:
        gear = loadout(c)
        cats.append(dict(id=c["id"], effective=stats(c,gear=gear), young=young(c),
                         health=health_report(c,metrics[c["room"]]), loadout=gear, food_need=requirement(c)))
    from sim.home.campaign.recovery import rates
    from sim.home.campaign.storage import summary as locker_summary
    from sim.home.campaign.beanies import report as sidequest_report
    from sim.home.campaign.gifts import report
    from sim.home.campaign.collars import report as collar_report
    from sim.home.household.morning import invitation_odds
    merged = Counter()
    for z in metrics.values():
        merged.update(z)
    return {"population":population(s), "invitations":invitation_odds(s,merged,preview=True),
            "recovery":rates(s.get("recovery",{}).get("level",0)), "locker":locker_summary(s), "collars":collar_report(s), "gifts":report(s), "sidequests":sidequest_report(s), "date": calendar(s["day"]), "rooms": rooms, "cats": cats}


def _step(s, actions=(), trace=False):
    ctx = Context(s, trace)
    start_day(ctx, actions)
    from sim.home.campaign.storage import close_drawer
    close_drawer(ctx)
    ctx.initial_ids = {c["id"] for c in s["cats"]}
    if any(room["effects"] for room in s["rooms"].values()) or any(
            c["effects"] or any(c["bonus"]) for c in s["cats"]):
        ctx.assume("effects")
    if any(c.get("equipment") for c in s["cats"]):
        ctx.assume("equipment")
    start = s["day"]
    forecast(ctx)
    provision(ctx)
    snapshot = {k: dict(v) for k, v in ctx.z.items()}
    breed(ctx)
    conflicts(ctx)
    aftercare(ctx)
    next_morning(ctx)
    ctx.phase("end")
    counts = Counter(e["type"] for e in ctx.events)
    quota = next(e for e in ctx.events if e["type"] == "quota")
    summary = dict(day=start, morning=s["day"], residents=len(residents(s)), food=s["food"],
                   consumed=sum(e["paid"] for e in ctx.events if e["type"] == "feed"),
                   hungry=sum(e["hungry"] for e in ctx.events if e["type"] == "feed"),
                   ate_waste=sum(e.get("substitute") == "waste" for e in ctx.events),
                   ate_remains=sum(e.get("substitute") == "corpse" for e in ctx.events),
                   starved=sum(bool(e.get("starved")) for e in ctx.events),
                   attempts=counts["pair"], pairs=counts["litter"], born=counts["birth"],
                   census=quota["residents"], exempt=quota["exempt"],
                   quota=quota["quota"], kept=quota["kept"], discarded=len(quota["discarded"]),
                   perfect=sum(e["kept"] and min(e["cat"]["stats"]) == 7
                               for e in ctx.events if e["type"] == "candidate"),
                   deaths=counts["death"], fights=counts["fight"], arrivals=counts["visitor"],
                   mutations=sum(bool(e["result"]) for e in ctx.events if e["type"] == "mutation"),
                   draws=ctx.r.draws-s["rng"]["draws"])
    s["rng"] = ctx.r.save()
    record = dict(summary=summary, date=calendar(s["day"]), phases=ctx.phases, events=ctx.events, rooms=snapshot,
                  assumptions=sorted(ctx.assumptions), rng_end=s["rng"])
    if trace:
        record["draws"] = ctx.r.trace
    return record


def run(state, nights=1, *, actions=(), trace=False, detail=True, snapshots=False, observer=None):
    """Return a new state. An optional observer receives an isolated nightly record before log reduction."""
    require(type(nights) is int and 1 <= nights <= 3650, "模拟时长须为 1–3650 晚")
    require(type(trace) is bool and type(detail) is bool, "日志参数必须是布尔值")
    s = validate(deepcopy(state))
    timeline, notes = [], set()
    for i in range(nights):
        entry = _step(s, actions if i == 0 else (), trace)
        notes.update(entry["assumptions"])
        if snapshots and detail:
            entry["after"] = deepcopy(s)
        if observer is not None:
            observer(deepcopy(entry))
        timeline.append(entry if detail else {"summary": entry["summary"]})
    return {"build": BUILD, "state": validate(s), "nights": timeline,
            "assumptions": {k: ASSUMPTIONS[k] for k in sorted(notes)}}


def step(state, actions=(), *, trace=False):
    return run(state, actions=actions, trace=trace)


def compare_streams(record, reference, report, baseline):
    day = record["summary"]["day"]
    events = record["events"]
    for e in events:
        if e["type"] == "donor":
            report["orientations"].append({"day":day, "id":e["id"], "low":e["low"],
                                           "value":e["orientation"], "index":e["auxiliary_index"]})
    values = {
        "pair": [(e["ids"], e["first"], e["accepted"]) for e in events if e["type"] == "pair"],
        "birth": [(e["ids"], e["count"]) for e in events if e["type"] == "litter" and e["count"]],
        "kept": [(e["cat"]["birth_key"], e["cat"]["stats"])
                 for e in events if e["type"] == "candidate" and e["kept"]],
        "main": record["rng_end"]["words"],
    }
    if baseline:
        reference[day] = values
    else:
        for k,v in values.items():
            if v != reference[day][k]:
                report["first_difference"].setdefault(k,day)


def batch(state, seeds, nights=1, *, stream="main"):
    require(stream in ("main","aux"), "随机流须为 main 或 aux")
    rows = []
    reference, comparisons = {}, []
    flags = set()
    for seed in seeds:
        require(type(seed) is int, "种子必须是整数")
        start = reseed(state, seed=seed) if stream == "main" else reseed(state, aux_seed=seed)
        observer = None
        if stream == "aux":
            report = {"seed":seed, "orientations":[], "first_difference":{}}
            comparisons.append(report)
            def observer(record):
                compare_streams(record, reference, report, not rows)
        out = run(start, nights, detail=False, observer=observer)
        flags.update(out["assumptions"])
        row = Counter()
        for n in out["nights"]:
            row.update(n["summary"])
        for k in ("day", "morning", "residents", "census", "food"):
            row[k] = out["nights"][-1]["summary"][k]
        rows.append({"seed": seed, **row})
    require(rows, "请至少提供一个种子")
    means = {k: fmean(r[k] for r in rows) for k in rows[0] if k != "seed"}
    return {"build": BUILD, "stream": stream, "rows": rows, "means": means, "comparisons": comparisons,
            "assumptions": {k: ASSUMPTIONS[k] for k in sorted(flags)}}
