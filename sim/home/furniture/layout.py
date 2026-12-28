"""Unflipped placement witnesses, support graphs and the room-local collision rules."""
from collections import defaultdict, deque
from functools import lru_cache
from sim.home.core.catalog import catalog, fields
from sim.home.core.state import require, validate


@lru_cache(maxsize=1)
def attic_cells():
    grids = {"SmallAttic": {}, "LargeAttic": {}}
    for f in fields("house.gon"):
        p = f.path
        if len(p) == 5 and p[2] == "built_in_collision":
            h = catalog()["rooms"][p[1]]["height"]
            grids[p[1]][p[4], h+1-p[3]] = int(f.value)
    return grids


@lru_cache(maxsize=None)
def shape(item):
    points = catalog()["shapes"][item]
    cells = [(x,y,t) for x,y,t in points if t in (1,2,4,5)]
    if not cells:
        return (), ()
    left, bottom = min(x for x,y,t in cells), min(y for x,y,t in cells)
    return (tuple((x-left,y-bottom,t) for x,y,t in cells),
            tuple((x-left,y-bottom) for x,y,t in points if t == 3))


def layout(state, room="Floor1_Large", anchors=None):
    """Coordinates are the lower left of the bounding box, excluding support markers."""
    validate(state)
    require(room in state["rooms"], "房间未解锁")
    result = current_layout(state,room) if anchors is None else plan_layout(state,room,anchors,new_placement=True)
    if anchors is None:
        from sim.home.household.morning import spawn_plan
        result["spawn_cells"], result["spawn_mode"] = spawn_plan(state, room)
    result.setdefault("overlays",[])
    _,live = surface(state,room,result["anchors"])
    result["collision_grid"] = [[live[x,y] for x in range(1,result["width"]+1)]
                                for y in range(result["height"],0,-1)]
    result["waste_cells"] = [p.copy() for p in state["rooms"][room].get("waste_cells",[])]
    graph = dependents(result)
    result["dependents"] = {str(i):sorted(ids) for i,ids in enumerate(graph) if ids}
    result["bulldozer_candidates"] = candidates(state["rooms"][room]["items"],graph)
    return result


def grid_for(state, room):
    model = room if room != "Attic" else ("SmallAttic" if state["house"] == "House1" else "LargeAttic")
    dims = catalog()["rooms"][model]
    w,h = dims["width"],dims["height"]
    area = dict(attic_cells()[model]) if room == "Attic" else {
        (x,y): 2 if x in (0,w+1) or y in (0,h+1) else 0
        for y in range(h+2) for x in range(w+2)}
    require(len(area) == (w+2)*(h+2), "房间网格不完整")
    return model, w, h, area


@lru_cache(maxsize=None)
def origin(name):
    points = [(x,y) for x,y,t in catalog()["shapes"][name] if t in (1,2,4,5)]
    return min(x for x,y in points),min(y for x,y in points)


def recorded_anchors(state, room):
    records = state.get("placements",state.get("source",{}).get("placements_at_import",[]))
    coords = defaultdict(deque)
    for _,name,k,x,y,_ in records:
        if k == room:
            a,b = origin(name)
            coords[name].append([x+a,y+b])
    out = []
    for name in state["rooms"][room]["items"]:
        if not coords[name]:
            return None
        out.append(coords[name].popleft())
    if out and not any(v for k,v in coords.items() if k!="poop"):
        return out


def current_layout(state, room):
    anchors = state["rooms"][room].get("anchors")
    if anchors is None:
        observed = recorded_anchors(state,room)
        if observed is not None:
            result = plan_layout(state,room,observed)
            return observed_layout(state,room,observed,result)
    return plan_layout(state,room,anchors)


def surface(state,room,anchors,*,details=None):
    """Rebuild the live grid, separately from a fresh drag test (2F763C, 2FD4C0)."""
    _,w,h,base = grid_for(state,room)
    items = state["rooms"][room]["items"]
    live = base.copy()
    owners,top = {},{}
    issues,stacked = [],[]
    # Saved instances first, followed by waste. The runtime object-list order is not serialized.
    for i in sorted(range(len(items)),key=lambda j:items[j]=="poop"):
        if anchors[i] is None:
            continue
        x,y = anchors[i]
        for a,b,t in shape(items[i])[0]:
            pos = x+a,y+b
            cell = live.get(pos)
            if details is not None:
                reason = None
                if cell is None:
                    reason = "outside"
                elif cell in (6,7,8):
                    reason = "clearance" if t==4 else "waste_boundary" if t==5 else "reserved"
                elif t in (1,2) and cell in (1,2,5):
                    reason = "occupied"
                elif t==5 and cell in (2,5):
                    reason = "waste_overlap"
                if reason:
                    issues.append(dict(index=i,cell=list(pos),code=reason,mask=t,previous=cell))
            if cell is None or t==4:
                continue
            if details is not None:
                if pos in owners:
                    stacked.append(dict(cell=list(pos),lower=owners[pos],upper=i))
                owners[pos] = i
                if t==2:
                    top[pos] = i
            live[pos] = t
    for point in state["rooms"][room].get("waste_cells",[]):
        if tuple(point) in live:
            live[tuple(point)] = 5
    if details is not None:
        supports = {}
        for i,(x,y) in enumerate(anchors):
            parents = set()
            for a,b in shape(items[i])[1]:
                pos = x+a,y+b
                if base.get(pos)!=2 and pos not in top:
                    code = "waste_support" if items[i]=="poop" else "support"
                    issues.append(dict(index=i,cell=list(pos),code=code,mask=3,previous=base.get(pos)))
                if pos in top and top[pos]!=i:
                    parents.add(top[pos])
            if items[i]!="poop":
                supports[str(i)] = sorted(parents)
        for (x,y),i in owners.items():
            if 1<=x<=w and 1<=y<=h:
                details["grid"][h-y][x-1] = i+1
        details.update(supports=supports,used=len(owners),overlays=stacked,issues=issues)
    return base,live


def observed_layout(state,room,observed,result):
    # "fits" and "unplaced" always retain the strict result for a fresh arrangement.
    surface(state,room,observed,details=result)
    recoverable = {"clearance","waste_boundary","waste_overlap","waste_support"}
    clean = all(row["code"] in recoverable for row in result["issues"])
    mode = "archive" if result["fits"] else "archive_restored" if clean and result["issues"] else "archive_unverified"
    result.update(mode=mode,anchors=observed)
    if result["overlays"]:
        result["assumptions"].append("waste_last")
    return result


def can_place(area, body, feet, x, y):
    # 2FD2F0..2FD380. 4 performs only the bounds and reserved-cell checks.
    for a,b,t in body:
        cell = area.get((x+a,y+b))
        if cell is None or cell in (6,7,8):
            return False
        if t in (1,2) and cell in (1,2,5) or t==5 and cell in (2,5):
            return False
    return all(area.get((x+a,y+b)) == 2 for a,b in feet)


def dependents(plan):
    """Indices of all pieces that would lose support, counted once per base."""
    graph = [set() for _ in plan["anchors"]]
    for child,parents in plan["supports"].items():
        for parent in parents:
            graph[parent].add(int(child))
    result = []
    for links in graph:
        found, stack = set(), list(links)
        while stack:
            i = stack.pop()
            if i not in found:
                found.add(i)
                stack.extend(graph[i])
        result.append(found)
    return result


def candidates(items, graph):
    defs = catalog()["furniture"]
    return [i for i,k in enumerate(items) if not defs[k].get("special")
            and all(items[j]!="special_bulldozer" for j in graph[i])]


def plan_layout(state, room, anchors=None, *, diagnostic_ignore_four=False, new_placement=False,
                diagnostic_legacy_order=False):
    model, w, h, area = grid_for(state, room)
    items = state["rooms"][room]["items"]
    if anchors is not None:
        require(isinstance(anchors, list) and len(anchors) == len(items), "需要每一件家具的坐标")
        require(all(isinstance(p,list) and len(p)==2 and all(type(v) is int for v in p)
                    for p in anchors), "坐标为 [x,y] 整数对")
    grid = [[0 if area[x,y] == 0 else -1 for x in range(1,w+1)] for y in range(h,0,-1)]
    capacity = sum(row.count(0) for row in grid)
    if new_placement:
        for point in state["rooms"][room].get("waste_cells",[]):
            if tuple(point) in area:
                area[tuple(point)] = 5
    spots = [None]*len(items)
    owners = {}
    supports = {}
    pending = list(range(len(items)))
    def priority(i):
        body, feet = shape(items[i])
        return (items[i] == "poop", not any(t == 2 for _,_,t in body), not feet, -len(body), i)
    pending.sort(key=priority)
    while pending:
        count = len(pending)
        for i in pending[:]:
            # Repeat support passes before committing waste over type-1 furniture.
            # Type 5 never provides support, and is legal on top of 1 only in this order.
            if (anchors is not None and not diagnostic_legacy_order and items[i]=="poop"
                    and len(pending)<count and any(items[j]!="poop" for j in pending)):
                break
            body, feet = shape(items[i])
            if diagnostic_ignore_four:
                body = tuple(point for point in body if point[2] != 4)
            if not body:
                continue
            options = [anchors[i]] if anchors is not None else (
                (x,y) for y in range(1,h+1) for x in range(1,w+1))
            for x,y in options:
                if not can_place(area,body,feet,x,y):
                    continue
                if any(not (1<=x+a<=w and 1<=y+b<=h) for a,b,t in body if t!=4):
                    continue
                supports[str(i)] = [] if items[i]=="poop" else sorted(
                    {owners[x+a,y+b] for a,b in feet if (x+a,y+b) in owners})
                for a,b,t in body:
                    if t == 4:
                        continue
                    area[x+a,y+b] = t
                    owners[x+a,y+b] = i
                    grid[h-y-b][x+a-1] = i+1
                spots[i] = [x,y]
                pending.remove(i)
                break
        if count == len(pending):
            break
    issues = []
    if pending and anchors is not None:
        for i in pending:
            x,y = anchors[i]
            body,feet = shape(items[i])
            for a,b,t in (*body,*((a,b,3) for a,b in feet)):
                pos = x+a,y+b
                v = area.get(pos)
                if v is None:
                    reason = "outside"
                elif t==3:
                    if v==2:
                        continue
                    reason = "support"
                elif v in (6,7,8):
                    reason = "clearance" if t==4 else "reserved"
                elif t in (1,2) and v in (1,2,5) or t==5 and v in (2,5):
                    reason = "waste_overlap" if v==5 or t==5 else "occupied"
                else:
                    continue
                issues.append(dict(index=i,cell=list(pos),code=reason,mask=t,previous=v))
    return dict(room=room, model=model,issues=issues, width=w, height=h, capacity=capacity, used=len(owners),
                grid=grid, anchors=spots, supports=supports, unplaced=sorted(pending),
                fits=not pending, mode="check" if anchors is not None else "greedy",
                assumptions=["unflipped", "explicit_items_only"])
