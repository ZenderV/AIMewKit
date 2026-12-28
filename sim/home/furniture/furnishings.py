"""Furniture instance quality, drawer transfers and room lists."""
from sim.home.core.state import require


def bag(s, rare):
    return s.setdefault("rare_furniture", {}) if rare else s["inventory"]


def detach(room, index, keep_anchors=False):
    """Remove one instance. All parallel room indices refer to the remaining list."""
    item = room["items"].pop(index)
    rare = room.get("rare_indices", [])
    if rare:
        room["rare_indices"] = [i-(i>index) for i in rare if i != index]
        if not room["rare_indices"]:
            del room["rare_indices"]
    if keep_anchors and "anchors" in room:
        room["anchors"].pop(index)
    else:
        room.pop("anchors", None)
    return item, index in rare


def clean(room):
    room.pop("waste_cells", None)
    room["waste"] = 0
    for index in reversed(range(len(room["items"]))):
        if room["items"][index] == "poop":
            detach(room, index, keep_anchors=True)


def transfer(s, command):
    item = command["item"]
    room = s["rooms"][command["room"]]
    items = room["items"]
    if command["op"] == "place":
        rare = command.get("rare",False)
        require(type(rare) is bool, "家具品质参数无效")
        inventory = bag(s, rare)
        require(inventory.get(item,0)>0, "家具库存不足")
        inventory[item] -= 1
        if rare:
            room.setdefault("rare_indices",[]).append(len(items))
        items.append(item)
        room.pop("anchors",None)
        if command.get("require_fit"):
            from .layout import plan_layout
            plan = plan_layout(s,command["room"],command.get("anchors"),new_placement=True)
            require(plan["fits"], "未找到满足占地和支撑条件的方案")
            room["anchors"] = plan["anchors"]
    else:
        require(item in items, "未布置该家具")
        index = command.get("index", items.index(item))
        require(type(index) is int and 0 <= index < len(items) and items[index] == item, "家具序号与名称不符")
        _, rare = detach(room, index, keep_anchors=True)
        if "anchors" in room:
            from .layout import plan_layout
            if not items or not plan_layout(s, command["room"], room["anchors"])["fits"]:
                room.pop("anchors")
        inventory = bag(s, rare)
        inventory[item] = inventory.get(item, 0)+1


def rare_ids(s):
    """Map archived furniture IDs to their quality when replacing a recorded layout."""
    source = s.get("source", {})
    placements = s.get("placements", source.get("placements_at_import", []))
    ids = set(source.get("rare_ids", []))
    for key, room in s["rooms"].items():
        placed = [p for p in placements if p[2] == key and p[1] != "poop"]
        if not room.get("rare_indices"):
            continue
        require([p[1] for p in placed] == [k for k in room["items"] if k != "poop"],
                "无法匹配稀有家具编号，请逐件收入库存后放置")
        for i in room["rare_indices"]:
            ids.add(placed[i-room["items"][:i].count("poop")][0])
    return ids
