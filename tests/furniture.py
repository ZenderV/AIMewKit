"""Synthetic host packets only. Never load a game DLL in the test process."""

import ctypes
from pathlib import Path


def room(width=3, height=2, *, now=0, health=0, main=0, residents=None, invalid=0, pieces="0", blocked=False, name="Attic"):
    grid = "".join(
        "2" if blocked or x in (0, width + 1) or y in (0, height + 1) else "0"
        for y in range(height + 2)
        for x in range(width + 2)
    )
    n = main if residents is None else residents
    return f"{name} {width} {height} {grid} {invalid} {pieces} 0 0 {health} {now} 0 {n} {n} {main} 0 0 0 0 -1"


def item(name="chair", *, special=0, comfort=0, health=0, appeal=1, stock=1, batch=1, support=-1):
    return f"{name} {special} {comfort} 0 {health} {appeal} 1 0 0 1 1 0 {support} {stock} {batch}"


def verify(path):
    lib = ctypes.CDLL(str(path))
    call = lib.aimewkit_puref
    call.argtypes = [ctypes.c_char_p]
    call.restype = ctypes.c_char_p

    def plan(data, *items, mode):
        packet = "\n".join([f"PF2 grow 0 {len(items)} 1", *items, data]).encode()
        answer = call(packet)
        assert answer == call(packet), "Non-deterministic plan"
        rows = answer.decode().splitlines()
        assert rows[0].split()[0] == mode, rows
        return rows[5:]

    # One shared appeal target (10). An existing stock item must stay put at 90%.
    assert not plan(room(now=9), item(batch=0), mode="new")
    assert plan(room(now=9), item(), mode="new") == ["Attic chair 1 1"]
    assert plan(room(now=8), item(stock=2, batch=0), mode="global") == ["Attic chair 1 1", "Attic chair 2 1"]
    assert not plan(room(now=10), item(stock=0, batch=0), mode="new")
    assert not plan(room(), item(special=1), mode="new")
    assert plan(room(), item(), mode="global") == ["Attic chair 1 1"]
    # One free tile after pickup. Appeal cannot displace the fifth resident.
    seat = item(comfort=1, appeal=0)
    lamp = item("lamp", appeal=5)
    assert plan(room(1, 1, residents=5), seat, lamp, mode="global") == ["Attic chair 1 1"]
    assert not plan(room(1, 1, residents=6), seat, lamp, mode="global")
    assert not plan(room(blocked=True), item(), mode="global")
    assert not plan(room(1, 1), item(support=0), mode="global")
    assert not plan(room(invalid=1), item(), mode="skip")
    # Net room effects: a health debit needs existing surplus or a real helper.
    debit = item("debit", health=-1)
    helper = item("helper", health=1, appeal=0)
    surplus = room(health=5)
    assert plan(surplus, debit, mode="global") == ["Attic debit 1 1"]
    assert not plan(room(), debit, mode="new")
    assert len(plan(room(), debit, helper, mode="global")) == 2
    assert len(plan(room(now=9), debit, helper, mode="new")) == 2
    assert not plan(room(1, 1), debit, helper, mode="global")
    # A live resident needs health more than the last point of house appeal.
    live = room(now=10, main=1)
    assert plan(live, item("aid", health=1, appeal=-1), mode="new") == ["Attic aid 1 1"]
    # A whole-house replan cannot lift an already placed cabinet.
    placed = room(pieces="1 0 1 1")
    cabinet = item("box", special=1, appeal=0, stock=0, batch=0)
    assert plan(placed, cabinet, item(), mode="global") == ["Attic chair 2 1"]
    # Ambiguous special anchors, duplicate occupancy and suspended furniture.
    assert not plan(room(invalid=2, pieces="1 1 1 1"), item(), item("statue", special=1), mode="skip")
    assert not plan(room(pieces="2 0 1 1 0 1 1", now=2), item(), mode="skip")
    assert not plan(room(pieces="1 0 1 2", now=1), item(), mode="skip")
    for size in [(18, 5), (35, 9)]:
        assert plan(room(*size), item(), item("statue", special=1, appeal=100), mode="global") == [
            "Attic chair 1 1"
        ]
    assert call(None).startswith(b"error ")
    assert call(b"PF2 unstable 0 0 1").startswith(b"error ")
    assert call(b"PF2 grow 0 1 1").startswith(b"error ")
    print("pureF native boundary, inventory, geometry and deterministic replay passed")


if __name__ == "__main__":
    verify(Path(__file__).resolve().parents[1] / "build/puref/puref.dll")
