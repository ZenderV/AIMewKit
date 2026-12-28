"""Explicit outside observations and optional inheritance experiments. No combat model."""
from copy import deepcopy
from sim.home.core.catalog import catalog, SLOTS
from sim.home.genetics.inheritance import base_name, part_kind
from .conditions import write
from sim.home.core.state import require, validate, stats

PATCH = {"stats", "aggression", "food_multiplier", "frozen", "hungry", "boss_eligible",
         "lover", "rival", "bond", "hostility", "equipment", "equipped_items", "expedition_level", "job", "active", "passive", "levels", "diseases", "parts", "scars", "injuries", "bonus",
         "retired", "blocked", "sex", "pref", "libido", "orientation", "fertility"}


def grant(c, payload):
    changes = []
    # No implicit rolls. Experiment fields are additive, observations replace supplied slots.
    data = catalog()
    require(isinstance(payload, dict) and payload.keys() <= {"active", "passive", "diseases", "mutation", "defect", "levels"},
            "赋予字段不支持")
    for key, prefix, cap in (("active", "A/", 4), ("passive", "P/", 2), ("diseases", "", 2)):
        pool = ({name[2:] for (_, k), names in data["classes"].items() if k == prefix for name in names}
                if prefix else set(data["disorders"]) | set(data["diseases"]["all_disorders"]))
        values = payload.get(key, [])
        require(isinstance(values, list) and all(isinstance(v,str) for v in values), "赋予列表无效 "+key)
        for name in values:
            require(name in pool, "未知技能或疾病 "+name)
            occupied = (set(map(base_name, c[key])) if prefix == "A/" else
                        set(c["passive"]+c["diseases"]))
            require((base_name(name) if prefix == "A/" else name) not in occupied, "不允许重复写入")
            require(len(c[key]) < cap, "没有空槽 "+key)
            if key == "diseases":
                outcome = write(c,name)
                require("reason" not in outcome, "无法追加疾病")
                changes.append(dict(disease=name,**outcome))
            else:
                c[key].append(name)
    require(isinstance(payload.get("levels",{}),dict), "被动等级应为对象")
    for name, level in payload.get("levels", {}).items():
        require(name in c["passive"] and type(level) is int and level in (1, 2), "被动等级无效")
        c["levels"][name] = level
    for key, expected in (("mutation", 1), ("defect", -1)):
        require(isinstance(payload.get(key,{}),dict), "变异或缺陷应为部位到编号的映射")
        for slot, idx in payload.get(key, {}).items():
            require(slot in SLOTS and type(idx) is int and part_kind(slot, idx) == expected, "部位编号或分类错误")
            require(not part_kind(slot, c["parts"].get(slot)), "已有非普通部位，不能覆盖")
            c["parts"][slot] = idx
    return changes


def receive(ctx, c, command):
    observed = command.get("observed", {})
    require(isinstance(observed,dict) and observed.keys() <= PATCH, "返回观测包含不支持的字段")
    for key in ("active","passive","diseases"):
        if key in observed:
            require(isinstance(observed[key],list) and all(isinstance(k,str) for k in observed[key]),
                    "观测技能和疾病应为数组")
    for key in ("stats","bonus","injuries"):
        require(key not in observed or isinstance(observed[key],list), "观测数值应为数组 "+key)
    for key in ("parts","equipment","equipped_items","scars","levels"):
        require(key not in observed or isinstance(observed[key],dict), "观测字段应为对象 "+key)
    if "equipment" in observed:
        # Preserve instance data only for the slots still wearing the same item.
        c["equipped_items"] = {k:v for k,v in c.get("equipped_items",{}).items()
                               if observed["equipment"].get(k) == v["name"]}
    if "passive" in observed and "levels" not in observed:
        c["levels"] = {key:c["levels"].get(key,1) for key in observed["passive"]}
    if "diseases" in observed:
        c.pop("disease_gap",None)
    # Keep the original birth date when an observed return clears the age cutoff.
    if observed.get("frozen") is False and "frozen_day" in c:
        c["age"] += ctx.s["day"] - c.pop("frozen_day")
    if observed.get("frozen") is True:
        c.setdefault("frozen_day", ctx.s["day"])
    c.update(deepcopy(observed))
    if "levels" in observed:
        require(isinstance(c["levels"],dict) and all(k in c["passive"] and type(v) is int and v in (1,2)
                for k,v in c["levels"].items()), "观测等级需要对应已装备的被动技能")
    patch = command.get("parts_delta", {})
    require(isinstance(patch,dict) and not ("parts" in observed and patch), "全量和增量部位不能同时指定")
    c["parts"].update(deepcopy(patch))
    if "grant" in command:
        require(isinstance(command["grant"], dict), "实验赋予应为对象")
    if command.get("grant"):
        require(ctx.s["options"]["grant_on_return"], "回家前实验赋予默认关闭，请显式启用")
        changes = grant(c, command["grant"])
        if any("unequipped" in v or "protected" in v for v in changes):
            ctx.assume("disease_gear")
        ctx.log("grant", id=c["id"], fields=deepcopy(command["grant"]), diseases=changes)
    ctx.assume("trip")
    c["room"] = command.get("room", c["room"])
    c["away"] = False
    if "journey" in command:
        from sim.home.campaign.storage import journey
        journey(ctx,c,command["journey"])
    team = command.get("success_team")
    require(team in (None,"primary","reserve"), "归队分组无效")
    retire = True
    if team:
        from sim.home.core.state import young
        # D7F60 reads the current age and PermanentKitten after the observed patch.
        validate(ctx.s)
        retire = c["retired"] or (not young(c) and (team=="primary" or c.get("expedition_level",0)>0))
    c["retired"] = observed.get("retired", retire)
    ctx.log("homecoming", id=c["id"], room=c["room"], retired=c["retired"],
            observed=sorted(observed), parts_delta=sorted(patch), experiment=bool(command.get("grant")))


def plan_trip(state, day, members, *, loot=None, adventures=None, chapters=None, victory=False, failure=None, casualties=None, final_chapter=None):
    """Check changes on a scratch copy and return a scheduled state without advancing time."""
    from sim.home.core.engine import apply
    s = validate(deepcopy(state))
    require(type(day) is int and day >= s["day"], "返家日期无效")
    require(isinstance(members,list) and 0 < len(members) <= len(s["cats"]), "需要返家成员列表")
    cats = {c["id"]:c for c in s["cats"]}
    busy = {a.get("id") for a in s["actions"] if a["op"] in ("depart","return","lost","remove","trash","give","retire")
            and a["day"] <= day}
    departure, arrival, seen = [], [], set()
    roster, party, reserve, exits, remove = [], [], [], [], []
    settled = victory or failure is not None
    for member in members:
        require(isinstance(member,dict) and member.keys() <= {"id","room","observed","parts_delta","grant","lost","journey","exit","reserve"},
                "成员字段无效")
        i = member.get("id")
        require(type(i) is int and i in cats and i not in seen and not cats[i].get("pending"), "成员无效或重复")
        require(i not in busy, "该成员已有离家、返家、移除或退休安排")
        seen.add(i)
        if not cats[i]["away"]:
            departure.append(dict(op="depart",id=i))
        require(type(member.get("lost",False)) is bool, "失联标记必须为布尔值")
        require(type(member.get("reserve",False)) is bool,"后备队标记必须为布尔值")
        if member.get("lost"):
            require(member.keys() <= {"id","lost"}, "未归队成员不能附带返家内容")
            arrival.append(dict(op="lost",id=i))
            continue
        reason = member.get("exit")
        require("exit" not in member or reason in ("fled","temporary","fled_final","dead_final"),"离队原因无效")
        require(settled or not (reason or member.get("reserve")), "离队阶段与后备队仅用于整队结算")
        if reason in ("fled","temporary"):
            require(member.keys()<={"id","exit"},"提前逃离和仍在临时离队名单的猫不再参与队伍结算")
            arrival.append(dict(op="lost",id=i,reason=reason))
            continue
        roster.append(i)
        if member.get("reserve"):
            reserve.append(i)
        if reason:
            require(member.keys()<={"id","exit","reserve","observed"},"收尾离队不能设置返家行为")
            exits.append(dict(id=i,exit=reason,observed=deepcopy(member.get("observed",{}))))
            remove.append(dict(op="lost",id=i,reason=reason))
        else:
            party.append(i)
            cmd = dict(op="return",**deepcopy({k:v for k,v in member.items() if k not in ("lost","reserve")}))
            if victory:
                cmd["success_team"] = "reserve" if member.get("reserve") else "primary"
            arrival.append(cmd)
    cargo = {}
    if loot is not None:
        require(isinstance(loot,dict) and loot.keys() <= {"food","coins","items","rare_items","backpack","random_furniture"}
                and all(type(loot.get(k,0)) is int and loot.get(k,0) >= 0 for k in ("food","coins")), "返家物资无效")
        for field in ("items","rare_items"):
            require(isinstance(loot.get(field,{}),dict) and all(item in catalog()["furniture"]
                    and not catalog()["furniture"][item].get("removed") for item in loot.get(field,{})),
                    "带回的家具清单无效")
        cargo = {k:deepcopy(loot[k]) for k in ("backpack","random_furniture") if k in loot}
        require(not cargo or victory,"背包结算与随机家具需登记整队成功")
        fixed = {k:deepcopy(v) for k,v in loot.items() if k not in cargo}
        if fixed:
            arrival.append(dict(op="supply",**fixed))
    if adventures is not None and not victory:
        arrival.append(dict(op="adventures",count=adventures))
    if chapters is not None:
        from sim.home.campaign.story import destinations as rules
        require(isinstance(chapters,list) and all(type(k) is str and k in rules() for k in chapters)
                and len(set(chapters))==len(chapters),"通关章节应为不重复的章节编号数组")
        arrival.extend(dict(op="chapter",chapter=k,members=party) for k in chapters)
    require(type(victory) is bool,"整次冒险成功标记必须为布尔值")
    require(failure is None or not victory and loot is None,"出征失败不能同时登记成功或整队带回物资")
    require(casualties is None or victory or failure is not None,"仅对成功或失败的冒险指定损失计数")
    require(final_chapter is None or victory or failure is not None,"仅对整队结算指定最终章节")
    if victory or failure is not None:
        if final_chapter is None:
            from sim.home.campaign.storage import check_record
            journeys = [m["journey"] for m in members if "journey" in m]
            for record in journeys:
                check_record(record)
            final_chapter = max((v[1] for v in journeys),default=0)
        n = casualties
        if n is None:
            n = sum(m.get("lost",False) for m in members)
            if failure is not None:
                n += sum(row["exit"]=="dead_final" for row in exits)
        result = dict(op="adventure_complete" if victory else "adventure_failed",casualties=n,
                      final_chapter=final_chapter,members=roster,**cargo)
        if reserve:
            result["reserve"] = reserve
        if exits:
            result["exits"] = exits
        if victory and adventures is not None:
            result["adventures"] = adventures
        if failure is not None:
            result["failure"] = deepcopy(failure)
        arrival.append(result)
        arrival.extend(remove)
    checked = apply(s, departure+arrival)
    after = {c["id"]:c for c in checked["state"]["cats"]}
    preview = []
    for m in members:
        i = m["id"]
        a,b = cats[i],after.get(i)
        changes = {k:dict(before=a.get(k),after=v) for k,v in b.items() if a.get(k)!=v} if b else {}
        preview.append(dict(id=i,lost=not b,exit=m.get("exit"),reserve=m.get("reserve",False),
                            retired=b["retired"] if b else None,changes=changes,before=stats(a),after=stats(b) if b else None))
    schedule = [dict(day=s["day"],**a) for a in departure]+[dict(day=day,**a) for a in arrival]
    s["actions"].extend(deepcopy(schedule))
    return dict(state=validate(s),schedule=schedule,preview=deepcopy(preview),
                casualties=n if settled else None,
                cargo_events=[e for e in checked["events"] if e["type"].startswith("cargo_")],
                mission_events=[e for e in checked["events"] if e["type"]=="sidequest_marked"],
                recovery_events=[e for e in checked["events"] if e["type"] in ("adventure_failed","recovery_pick")],
                unlock_events=[e for e in checked["events"] if e["type"]=="story_unlock"],
                class_events=[e for e in checked["events"] if e["type"]=="class_chapter"])
