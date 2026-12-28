"""Home donations. Native predicate 282710, script command 90E460. See chapter 20."""
from sim.home.core.catalog import catalog
from sim.home.core.state import require, young

RECIPIENTS = {"Butch":1,"Tink":2,"Frank":3,"Jack":4,"Tracy":5,"OrganGrinder":6}


def defaults():
    # Sandbox with the contacts already open in the D11 fixture.
    return {npc:dict(unlocked=npc not in ("Jack","OrganGrinder"),accepting=npc not in ("Jack","OrganGrinder")) for npc in RECIPIENTS}


def read_access(records):
    result = {}
    for npc,i in RECIPIENTS.items():
        r = records[i]
        result[npc] = dict(unlocked=r["unlocked"],accepting=r["accepting"])
        if npc in ("Frank","Tracy"):
            result[npc]["ready"] = r["ready"]
    return result


def check_access(s):
    if "npc_access" not in s:
        return
    access = s["npc_access"]
    require(isinstance(access,dict) and RECIPIENTS.keys()-{"Butch","OrganGrinder"}<=access.keys()<=RECIPIENTS.keys(), "交猫联系人无效")
    for npc,rec in access.items():
        keys = {"unlocked","accepting"}
        require(isinstance(rec,dict) and keys<=rec.keys()<=keys|({"ready"} if npc in ("Frank","Tracy") else set())
                and all(type(v) is bool for v in rec.values()), "联系人状态无效")
    require(access["Jack"]["unlocked"]==s.get("jack_tutorial",{}).get("available",False), "杰克可用位不一致")


def access_for(s):
    if "npc_access" in s:
        return {**defaults(),**s["npc_access"]}
    result = defaults()
    result["Jack"]["unlocked"] = s.get("jack_tutorial",{}).get("available",False)
    return result


def open_counter(ctx,npc):
    require(npc in RECIPIENTS,"未知联系人")
    s = ctx.s
    row = s.setdefault("npc_access",access_for(s)).setdefault(npc,defaults()[npc])
    require(row["unlocked"],"联系人尚未解锁")
    require(not row["accepting"],"对方已开始收猫")
    row["accepting"] = True
    if npc=="OrganGrinder" and "recovery" in s:
        s["recovery"]["fresh"] = False
    if "story" in s:
        from .story import record, mark
        sequence = {"OrganGrinder":"organ_intro","Butch":"butch_begin_accepting_cats","Jack":"jack_begin_accepting_cats","Tink":"tink_begin_accepting_cats",
                    "Tracy":"tracy_introduction"}.get(npc)
        if sequence:
            record(s["story"],RECIPIENTS[npc],sequence)
        if npc=="Jack":
            mark(s["story"],"trigger_jack_begin_accepting_cats")
    ctx.assume("npc_visit")
    ctx.log("begin_accepting",npc=npc)


def target(s,npc):
    if npc in ("Beanies","Butch","Tink","Jack","OrganGrinder"):
        from .quests import tasks
        tasks_here = tasks()[npc]
        q = s.get("quests",{}).get(npc,{})
        key = q.get("task",next(iter(tasks_here)))
        rule = tasks_here[key]
        result = dict(task=key,target=rule["favor"],favor=q.get("favor",0),ready=q.get("ready",False))
        if npc=="Butch":
            result["minimum"] = [rule.get("required_"+k,0) for k in ("act","chapter","difficulty")]
        return result
    if npc=="Frank":
        stages = catalog()["frank"]
        f = s["frank"]
        if f["index"]<len(stages):
            t = stages[f["index"]]
            return dict(task=t["id"],target=t["cost"],favor=f["favor"],upgrades=t["upgrades"])
    if npc=="Tracy" and s.get("shops"):
        from .shops import tracy_index, tracy_tasks
        shop = s["shops"]
        stages = tracy_tasks()[0]
        i = tracy_index(shop)
        if i<len(stages):
            t = stages[i]
            return dict(task=t["id"],target=t["target"],favor=shop.get("favor",0),age=t["age"],reward=t["kind"])
    return {}


def status(s,npc):
    stage = target(s,npc)
    if npc=="Beanies":
        contact = s.get("story",{}).get("beanies",{})
        row = dict(unlocked=contact.get("unlocked",False),accepting=contact.get("accepting",False),**stage)
    else:
        row = {**access_for(s)[npc],**stage}
    reason = ""
    if not row["unlocked"]:
        reason = "尚未解锁"
    elif not row["accepting"]:
        reason = "需完成接收对话"
    elif row.get("ready"):
        reason = "请先领取奖励"
    elif npc=="Beanies" and len(s.get("sidequests",{}).get("active",[]))>=5:
        reason = "已有五件任务道具"
    elif npc in ("Jack","Tracy") and not s.get("shops"):
        reason = "需开启商店"
    elif not stage:
        reason = "当前已无支持的后续任务"
    return dict(**row,blocked=reason)


def rejection(npc,info,c):
    if c["away"] or c.get("pending"):
        return "需要在家且已接纳的成员"
    if info["blocked"]:
        return info["blocked"]
    if npc=="Beanies":
        from .beanies import eligible
        if not eligible(c):
            return "需要变异部位、疾病或寄生装备"
    if npc=="Butch":
        if not c["retired"]:
            return "布奇需要退休猫"
        best = c.get("best_run",[0,0,0])
        for label,actual,needed in zip(("幕","章节","难度"),best,info["minimum"]):
            if actual<needed:
                return f"{label}为 {actual}，至少需要 {needed}"
    if npc=="Tink" and not young(c):
        return "汀可只接收幼猫"
    if npc=="Jack" and sum(c["injuries"])<=0:
        return "杰克需要有伤病层数的猫"
    if npc=="Frank" and not c["retired"]:
        return "弗兰克需要退休猫"
    if npc=="Tracy" and c["age"]<info["age"]:
        return "特蕾茜要求日龄至少为 "+str(info["age"])
    return ""


def report(s):
    out = {}
    for npc in (*RECIPIENTS,"Beanies"):
        row = status(s,npc)
        if npc=="OrganGrinder":
            ids = [b["id"] for b in s["graveyard"]]
            row["eligible"] = [] if row["blocked"] else ids
            row["reasons"] = {str(i):row["blocked"] for i in ids if row["blocked"]}
            out[npc] = row
            continue
        refused = {str(c["id"]):msg for c in s["cats"] if (msg:=rejection(npc,row,c))}
        row["eligible"] = [c["id"] for c in s["cats"] if str(c["id"]) not in refused]
        row["reasons"] = refused
        out[npc] = row
    return out
