"""Only adapt simulator observations: no pureF scoring, solver or geometry decisions."""

from collections import Counter
from functools import lru_cache
from itertools import permutations

from sim.home.core.state import catalog, effects, kinship, residents, young
from sim.home.breeding.pairing import eligible, weight
from sim.home.household.settlement import fight_weight
from sim.home.genetics.inheritance import part_kind
from sim.home.furniture.layout import grid_for, shape, plan_layout
from sim.home.furniture.space import FIELDS, fixed_effect


@lru_cache(None)
def definition(key):
    item = key.removesuffix("#rare")
    factor = 2 if item != key else 1
    desc = catalog()["furniture"][item]
    e = desc["effects"]
    body, feet = shape(item)
    return " ".join(
        map(
            str,
            [
                key,
                int(fixed_effect(item, desc.get("special"), e)),
                *(factor * e.get(k, 0) for k in FIELDS),
                len(body),
                *(n for cell in body for n in cell),
                len(feet),
                *(n for cell in feet for n in cell),
            ],
        )
    )


def packet(view, stage, roles, pairs, batch):
    cats = {c["id"]: c for c in residents(view)}
    twins = sum(c["parts"].get("head") == 759 for c in cats.values())
    stock = dict(view["inventory"])
    stock.update({k + "#rare": n for k, n in view.get("rare_furniture", {}).items()})
    placed = {
        r: [k + "#rare" if i in room.get("rare_indices", ()) else k for i, k in enumerate(room["items"])]
        for r, room in view["rooms"].items()
    }
    names = sorted({k for k, n in stock.items() if n} | {k for items in placed.values() for k in items})
    index = {k: i for i, k in enumerate(names)}
    new = Counter(batch)
    rows = [f"PF2 {stage} {twins} {len(names)} {len(view['rooms'])}"]
    for item in names:
        rows.append(f"{definition(item)} {stock.get(item, 0)} {new[item]}")
    phi = kinship(view)
    for r, room in view["rooms"].items():
        z = effects(view, r)[0]
        group = residents(view, r)
        adults = [c for c in group if not young(c)]
        w, h, grid = grid_for(view, r)[1:]
        base = "".join(str(grid[x, y]) for y in range(h + 2) for x in range(w + 2))
        bad = bool(room.get("waste") or room.get("waste_cells"))
        anchors = room.get("anchors")
        if anchors is None:
            current = plan_layout(view, r)
            anchors = current["anchors"]
            bad |= not current["fits"]
        info = [r, w, h, base, 1 if bad else 2 if "anchors" not in room else 0, len(room["items"])]
        for item, anchor in zip(placed[r], anchors, strict=True):
            info.extend((index[item], *(anchor or (0, 0))))
        info.extend(
            (
                *(z[k] for k in FIELDS),
                z["H-"],
                z["count"],
                len(group),
                int(roles.get(r) == "main"),
                int(any(c["stage"] > 0 for c in group)),
                int(any(sum(c["injuries"]) for c in group)),
                int(any(c["diseases"] for c in group)),
                len(adults) * (len(adults) - 1),
            )
        )
        for a, b in permutations(adults, 2):
            info.extend((fight_weight(a, b), int(a["rival"] == b["id"])))
        selection = next(
            ((p, cats.get(i), cats.get(j)) for p, (key, i, j) in enumerate(pairs) if key == r), None
        )
        if selection:
            rank, x, y = selection
            if (
                x
                and y
                and x["room"] == y["room"] == r
                and not z["BreedSuppression"]
                and eligible(x, y, z)
                and not young(x)
                and not young(y)
                and min(x["fertility"], y["fertility"]) > 0
            ):
                f = phi(x["id"], y["id"])
                info.extend((rank, f))
                for a, b in ((x, y), (y, x)):
                    head = a["parts"].get("head", 0)
                    info.extend(
                        (weight(a, b, f, z["PreventIncest"]), head, part_kind("head", head), *a["stats"])
                    )
                    info.append(len(a["parts"]))
                    for slot, value in a["parts"].items():
                        info.extend((part_kind(slot, value), part_kind(slot, b["parts"].get(slot, 0))))
            else:
                info.append(-1)
        else:
            info.append(-1)
        rows.append(" ".join(map(str, info)))
    return "\n".join(rows) + "\n"
