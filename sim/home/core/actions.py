"""Explicit, serializable player actions. No live save or combat integration."""
from copy import deepcopy
from .catalog import catalog
from .state import add_cat, require, upgrade, young, validate
from sim.home.genetics.inheritance import visitor
from sim.home.household.trips import receive
from sim.home.campaign.progress import advance, task_group
from sim.home.campaign.gifts import RECIPIENTS, open_counter, rejection, status
from sim.home.campaign.quests import award, dialogue, donate, register, steven_credit

def gear_change(s, cat, command):
    gear = cat.setdefault("equipment", {})
    worn = cat.setdefault("equipped_items", {})
    bag = s.setdefault("supply_items", [])
    stock = s.setdefault("supplies", {})
    if command["op"] == "equip":
        i = command["index"]
        require(type(i) is int and 0 <= i < len(bag), "补给实例编号无效")
        item = bag.pop(i)
        slot = catalog()["equipment"][item["name"]]["kind"]
        from sim.home.household.conditions import locked_slots
        require(slot not in locked_slots(cat), "疾病锁定了装备槽 "+slot)
        stock[item["name"]] -= 1
    else:
        slot, item = command["slot"], None
        require(slot in gear, "此槽位没有装备")
    if slot in gear:
        name = gear.pop(slot)
        bag.append(worn.pop(slot, {"name":name}))
        stock[name] = stock.get(name, 0)+1
    if item:
        gear[slot], worn[slot] = item["name"], item


def frank_favor(ctx):
    f = ctx.s["frank"]
    stages = catalog()["frank"]
    require(f["index"] < len(stages), "没有可推进的扩房任务")
    task = stages[f["index"]]
    f["favor"] += 1
    if f["favor"] >= task["cost"]:
        advance(ctx, task=task["id"])
        f.update(index=f["index"]+1, favor=0)
        f["pending"].extend(task["upgrades"])


def act(ctx, command):
    s = ctx.s
    data = catalog()
    op = command["op"]
    if op in ("accept", "dismiss"):
        guest = next((c for c in s["cats"] if c["id"] == command["id"] and c.get("pending")), None)
        require(guest is not None, "找不到待接纳的访客")
        if op == "accept":
            guest.update(away=False, pending=False, room=command.get("room", guest["room"]))
        else:
            s["cats"].remove(guest)
        ctx.log("action", action=deepcopy(command))
        return
    if op=="give" and command.get("npc")=="OrganGrinder":
        body = next((v for v in s["graveyard"] if v["id"]==command["id"]),None)
        require(body is not None,"回收处仅接收家中遗体")
        reason = status(s,"OrganGrinder")["blocked"]
        require(not reason,reason)
        donate(ctx,"OrganGrinder",command.get("claim",True))
        s["graveyard"].remove(body)
        s["npc"]["OrganGrinder"] = s["npc"].get("OrganGrinder",0)+1
        ctx.log("action",action=deepcopy(command))
        ctx.assume("recovery")
        return
    if op in ("move", "walk", "depart", "return", "lost", "give", "trash", "remove", "retire", "equip", "unequip"):
        c = next((c for c in s["cats"] if c["id"] == command["id"]), None)
        require(c is not None, "找不到猫 "+str(command["id"]))
        require(not c.get("pending") and c["away"] == (op in ("return","lost")), "在家或出征状态不匹配")
    if op in ("equip", "unequip"):
        gear_change(s, c, command)
        ctx.assume("equipment")
    elif op in ("discard_item","restore_item"):
        from sim.home.campaign.storage import discard
        discard(ctx,command)
    elif op=="sidequest_claim":
        from sim.home.campaign.beanies import claim_next
        claim_next(ctx,command)
    elif op == "sidequest_result":
        from sim.home.campaign.beanies import settle
        settle(ctx,command)
    elif op in ("stash","withdraw","unpack","withdraw_quest"):
        from sim.home.campaign.storage import transfer
        transfer(ctx,command)
    elif op == "walk":
        from sim.home.household.morning import spawn_plan
        from .state import effects
        key = c["room"]
        point = command["cell"]
        require(isinstance(point,list) and len(point)==2 and all(type(x) is int for x in point),
                "目标位置须为整数格坐标")
        ctx.assume("movement")
        blocked = bool(effects(s,key)[0]["PreventMovement"])
        if not blocked:
            require(tuple(point) in spawn_plan(s,key)[0], "目标不是可用落脚格")
            if "cell" in c and c["cell"][0] != point[0]:
                c["facing"] = 1 if point[0] > c["cell"][0] else -1
            c["cell"] = point.copy()
        ctx.log("walk", id=c["id"], room=key, cell=point, blocked=blocked)
    elif op == "move":
        c.pop("cell",None)
        c.pop("facing",None)
        c["room"] = command["room"]
    elif op == "depart":
        ctx.assume("trip")
        c.pop("cell",None)
        c.pop("facing",None)
        require(not young(c) and not c["retired"], "幼猫或退休猫不能出征")
        c["away"] = True
    elif op == "return":
        receive(ctx, c, command)
    elif op == "lost":
        ctx.assume("trip")
        s["cats"].remove(c)
        ctx.log("lost", id=c["id"], reason=command.get("reason","unknown"))
    elif op == "adventures":
        ctx.assume("trip")
        n = command["count"]
        require(type(n) is int and s["adventures"] <= n <= 10**6, "累计冒险次数无效")
        s["adventures"] = n
    elif op == "retire":
        c["retired"] = True
    elif op == "trash" or (op == "give" and command.get("npc") == "Steven"):
        steven_credit(ctx,c["id"],"living")
        s["cats"].remove(c)
    elif op in ("give", "remove"):
        if op == "give":
            npc = command["npc"]
            require(npc in RECIPIENTS or npc=="Beanies","未知交猫对象")
            reason = rejection(npc,status(s,npc),c)
            require(not reason,reason)
            if npc=="Beanies":
                from sim.home.campaign.beanies import remember
                remember(ctx,c)
            if npc in ("Beanies","Butch","Tink","Jack"):
                donate(ctx,npc,command.get("claim",True))
            if npc == "Tracy" and s.get("shops"):
                from sim.home.campaign.shops import reward
                reward(ctx, c)
            if npc == "Frank":
                frank_favor(ctx)
            s["npc"][npc] = s["npc"].get(npc, 0)+1
            ctx.assume("npc_progress")
        s["cats"].remove(c)
    elif op == "clear_remains":
        corpse = next((c for c in s["graveyard"] if c["id"] == command["id"]), None)
        require(corpse is not None, "未找到遗体")
        steven_credit(ctx,corpse["id"],"remains")
        s["graveyard"].remove(corpse)
    elif op == "upgrade":
        upgrade(s, command["key"])
        ctx.assume("explicit_upgrade")
    elif op == "milestone":
        require(s.get("progress") and command["task"] in task_group()[1], "未知进度任务或未启用完成度")
        advance(ctx, task=command["task"])
    elif op == "completion":
        advance(ctx, percent=command["percent"])
    elif op == "favor":
        # For recorded gifts where the cat was already removed from the roster.
        if command["npc"] == "Steven":
            steven_credit(ctx, command.get("id"), "recorded")
        elif command["npc"] in ("Butch","Tink","Jack","OrganGrinder"):
            donate(ctx,command["npc"],command.get("claim",True))
        elif command["npc"] == "Frank":
            frank_favor(ctx)
        else:
            require(command["npc"] == "Tracy", "未知好感目标")
            from sim.home.campaign.shops import reward
            reward(ctx, recorded=True)
        ctx.assume("npc_progress")
    elif op=="adventure_complete":
        from sim.home.campaign.story import victory
        from sim.home.campaign.recovery import victory as settle_victory
        from sim.home.campaign.cargo import settle
        settle(ctx,command,True)
        settle_victory(ctx,command)
        victory(ctx)
    elif op=="adventure_failed":
        from sim.home.campaign.recovery import failure
        from sim.home.campaign.cargo import settle
        failure(ctx,settle(ctx,command,False))
    elif op=="recovery_visit":
        from sim.home.campaign.recovery import visit
        visit(ctx)
    elif op=="recover":
        from sim.home.campaign.recovery import collect
        collect(ctx,command["index"])
    elif op=="chapter":
        from sim.home.campaign.story import chapter
        chapter(ctx,command["chapter"])
        if "members" in command:
            from sim.home.campaign.beanies import complete_chapter
            complete_chapter(ctx,command["chapter"],command["members"])
    elif op in ("dialog_finish","dismiss_popup"):
        from sim.home.campaign.story import finish
        finish(ctx,command)
    elif op in ("class_chapter","class_unlock"):
        from sim.home.campaign.collars import complete, unlock
        (complete if op=="class_chapter" else unlock)(ctx,command["chapter"])
    elif op == "begin_accepting":
        open_counter(ctx,command["npc"])
    elif op == "claim_task":
        require(command["npc"] in s.get("quests",{}), "任务对象无效")
        award(ctx,command["npc"])
        ctx.assume("npc_progress")
    elif op == "jack_dialog":
        dialogue(ctx,command)
    elif op == "tracy_reward":
        from sim.home.campaign.shops import reward
        reward(ctx)
        ctx.assume("npc_progress")
    elif op in ("tink_reward", "jack_intro"):
        from sim.home.campaign.progress import claim
        task = "jack_introduction" if op == "jack_intro" else command.get("task", "tink_max_repeating")
        require(op == "jack_intro" or task != "jack_introduction", "汀可领奖任务无效")
        claim(ctx, task)
    elif op == "buy":
        from sim.home.campaign.shops import buy
        buy(ctx,command)
        ctx.assume("shops")
    elif op == "supply":
        for key in ("food", "coins"):
            delta = command.get(key, 0)
            require(type(delta) is int, "补给数量必须为整数")
            s[key] += delta
        from sim.home.furniture.furnishings import bag
        for field in ("items", "rare_items"):
            for item, count in command.get(field, {}).items():
                require(type(count) is int and count > 0, "家具增量必须为正整数")
                stock = bag(s, field == "rare_items")
                stock[item] = stock.get(item, 0)+count
    elif op == "arrange":
        from sim.home.furniture.layout import plan_layout
        key, anchors = command["room"], command["anchors"]
        require(anchors is not None and plan_layout(s,key,anchors,new_placement=True)["fits"], "请检查占地和支撑条件")
        s["rooms"][key]["anchors"] = deepcopy(anchors)
    elif op in ("place", "store"):
        from sim.home.furniture.furnishings import transfer
        transfer(s,command)
    elif op == "clean":
        from sim.home.furniture.furnishings import clean
        clean(s["rooms"][command["room"]])
    elif op == "admit":
        add_cat(s, **deepcopy(command["cat"]))
    elif op == "visitor":
        ctx.refresh()
        c = visitor(ctx, ctx.total(), command.get("template"))
        c["room"] = command.get("room", c["room"])
    elif op == "weather":
        s["weather"] = command["value"]
    elif op == "boss_victory":
        from sim.home.household.morning import boss_victory
        boss_victory(ctx,command)
    elif op == "boss":
        s["boss_days"] = command["days"]
        if command.get("boss") is not None:
            require(command["boss"] in catalog()["house_bosses"],"未知首领")
            s["house_boss"] = command["boss"]
            s["boss_difficulty"] = command.get("difficulty",-1)
        if s["boss_days"] is None:
            s.pop("house_boss",None)
            s.pop("boss_difficulty",None)
    else:
        raise ValueError("未知行动 "+op)
    ctx.log("action", action=deepcopy(command))


def start_day(ctx, actions):
    s = ctx.s
    ctx.phase("actions")
    register(ctx)
    require(all(cmd["day"] >= s["day"] for cmd in s["actions"]), "存在已过期行动")
    today = [cmd for cmd in s["actions"] if cmd["day"] == s["day"]]
    s["actions"] = [cmd for cmd in s["actions"] if cmd["day"] != s["day"]]
    for cmd in [*today, *actions]:
        require(cmd.get("day", s["day"]) == s["day"], "当日行动日期不符")
        act(ctx, cmd)
    for guest in [c for c in s["cats"] if c.get("pending")]:
        s["cats"].remove(guest)
        ctx.log("departure", id=guest["id"])
    validate(s)
    ctx.refresh()
