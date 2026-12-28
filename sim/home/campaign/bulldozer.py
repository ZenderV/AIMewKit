"""Morning demolition. See 1F89F0, 2F8710, 2F84D0, 2FDBE0 and chapter 14."""
from math import ceil

from sim.home.furniture.furnishings import bag, detach
from sim.home.furniture.layout import candidates, can_place, current_layout, dependents, grid_for, origin, plan_layout, shape


def drop_position(r, area, w, h, key, old):
    """Shuffle the square of the grid area before testing positions by distance.

    Preserve only indices of the nearest valid ties. A full shuffle of that large
    temporary array is unnecessary. Native equal-distance ordering is unverified.
    """
    body, feet = shape(key)
    ox, oy = origin(key)
    n = (w+2)*(h+2)
    closest, ties = None, {}
    for y in range(1,h+1):
        for x in range(1,w+1):
            if not can_place(area,body,feet,x,y):
                continue
            if any(not (1<=x+a<=w and 1<=y+b<=h) for a,b,t in body if t!=4):
                continue
            dx,dy = x+12-ox,y+12-oy
            if not (0 <= dx < n and 0 <= dy < n):
                continue
            distance = (x-old[0])**2+(y-old[1])**2
            if closest is None or distance < closest:
                closest = distance
                ties.clear()
            if distance == closest:
                ties[dy*n+dx] = [x,y]
    # Fisher-Yates descending. Keep only entries which could be the result.
    for end in range(n*n-1,0,-1):
        pos = int((end+1)*r.u())
        if pos != end and (pos in ties or end in ties):
            a,b = ties.pop(pos,None),ties.pop(end,None)
            if a is not None:
                ties[end] = a
            if b is not None:
                ties[pos] = b
    return ties[min(ties)] if ties else None


def paint(area, item, point):
    for a,b,t in shape(item)[0]:
        if t in (1,2,5):
            area[point[0]+a,point[1]+b] = t


def destroy(ctx, key):
    s, r = ctx.s, ctx.r
    room = s["rooms"][key]
    items = room["items"]
    plan = current_layout(s,key)
    graph = dependents(plan)
    eligible = candidates(items,graph)
    start = r.draws
    if not eligible:
        ctx.log("bulldozer_empty", room=key)
        return False
    # Stable sort after shuffle. Ties are settled by the order in the shuffled list.
    r.shuffle(eligible)
    selected = min(eligible, key=lambda i:len(graph[i]))
    falling = graph[selected]
    anchors = plan["anchors"]
    _, w, h, area = grid_for(s,key)
    for i,point in enumerate(anchors):
        if point and i not in falling and i != selected and items[i] != "poop":
            paint(area,items[i],point)
    # Support calculation skips waste, but demolition can still dislodge it.
    removed = {selected}
    lost = []
    def supported(x,y):
        return area.get((x,y-1)) == 2
    def on_destroyed_stack(x,y):
        return any(anchors[j] and any(t==2 and anchors[j][0]+a==x and anchors[j][1]+b==y-1
                   for a,b,t in shape(items[j])[0]) for j in removed | falling)
    for i,point in enumerate(anchors):
        if items[i] == "poop" and point:
            if not supported(*point) and on_destroyed_stack(*point):
                removed.add(i)
                lost.append(point)
            else:
                paint(area,"poop",point)
    for point in list(room.get("waste_cells",[])):
        if not supported(*point) and on_destroyed_stack(*point):
            room["waste_cells"].remove(point)
            room["waste"] -= 1
            lost.append(point)
        else:
            area[tuple(point)] = 5
    restored, stored = [], []
    for i in sorted(falling, key=lambda i:(anchors[i][1],i)):
        point = drop_position(r,area,w,h,items[i],anchors[i])
        if point is not None:
            paint(area,items[i],point)
            restored.append({"item":items[i],"before":anchors[i],"after":point})
            anchors[i] = point
        else:
            inventory = bag(s,i in room.get("rare_indices",[]))
            inventory[items[i]] = inventory.get(items[i],0)+1
            removed.add(i)
            stored.append(items[i])
    ctx.log("bulldozer", room=key, item=items[selected], index=selected, candidates=eligible,
            rare=selected in room.get("rare_indices",[]), dependents=sorted(falling),
            restored=restored, stored=stored, lost_waste=lost, appeal=100,
            mode=plan["mode"], draws=r.draws-start)
    for i in sorted(removed,reverse=True):
        detach(room,i)
        anchors.pop(i)
    if all(anchors) and plan_layout(s,key,anchors)["fits"]:
        room["anchors"] = anchors
    return True


def demolish(ctx, total):
    # 1F8921..1F8B2F works on a copy of pre-demolition room effects.
    for key, effects in ctx.z.items():
        count = ceil(effects["Bulldozer"])
        if count <= 0:
            continue
        if not ctx.s["options"]["bulldozer"]:
            ctx.assume("bulldozer_off")
            continue
        ctx.phase("bulldozer")
        ctx.assume("bulldozer")
        for _ in range(count):
            if destroy(ctx,key):
                total["Appeal"] += 100
            else:
                break
    ctx.refresh()
