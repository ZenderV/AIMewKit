"""Run real house grids through the offline adapter after tools.prepare_sim."""

from copy import deepcopy

from sim.home import demo, apply
from sim.home.furniture.native import preview
from sim.home.furniture.layout import grid_for


def main():
    state = demo()
    roles = {"Floor1_Large": "main"}
    pairs = [("Floor1_Large", 1, 2)]
    for data in state["rooms"].values():
        data.update(items=[], anchors=[])
    item = "set_spider_candelabra"
    state["inventory"] = {item: 3}
    old = deepcopy(state)
    result = preview(state, "grow", roles, pairs)
    assert state == old and result["mode"] == "global" and result["after"] == 1
    assert len(result["steps"]) == 3
    anchors = {k: [] for k in state["rooms"]}
    actions = []
    for move in result["steps"]:
        dest = move["room"]
        assert move["op"] == "place" and move["item"] == item
        anchors[dest].append(move["at"])
        actions.append(dict(op="place", room=dest, item=item, anchors=anchors[dest].copy(), require_fit=True))
    placed = apply(state, actions)["state"]
    assert placed["inventory"].get(item, 0) == 0
    assert not preview(placed, "grow", roles, pairs)["steps"]
    for house, expected in (("House1", (18, 5)), ("House2", (35, 9))):
        state["house"] = house
        assert grid_for(state, "Attic")[1:3] == expected
        plan = preview(state, "grow", roles, pairs)
        assert plan["after"] == 1 and len(plan["steps"]) == 3
    state["inventory"] = {item: 1}
    state["rare_furniture"] = {item: 1}
    both = preview(state, "grow", roles, pairs)
    assert len(both["steps"]) == 2 and both["after"] == result["after"]
    assert sum(step.get("rare", False) for step in both["steps"]) == 1
    for step in both["steps"]:
        room = state["rooms"][step["room"]]
        state = apply(state, [dict(op="place", item=item, room=step["room"], rare=step.get("rare", False),
                                   anchors=room["anchors"] + [step["at"]], require_fit=True)])["state"]
    again = preview(state, "grow", roles, pairs)
    assert again["mode"] != "skip" and not again["steps"]
    print("pureF simulator placement, mixed quality, repeat and attic grids OK")


if __name__ == "__main__":
    main()
