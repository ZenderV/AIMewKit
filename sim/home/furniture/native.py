from pathlib import Path
from functools import lru_cache
import ctypes as ct

ROOT = Path(__file__).resolve().parents[3] / "build/puref"


@lru_cache(None)
def entry(binary):
    dll = ct.CDLL(str(binary))
    call = dll.aimewkit_puref
    call.argtypes = [ct.c_char_p]
    call.restype = ct.c_char_p
    return call


def decide(packet, binary=ROOT / "puref.dll"):
    raw = entry(Path(binary).resolve())(packet.encode()).decode()
    if raw.startswith("error"):
        raise ValueError(raw)
    lines = raw.splitlines()
    mode, *rates = lines[0].split()
    return (
        mode,
        tuple(map(float, rates)),
        list(map(float, lines[1].split())),
        list(map(float, lines[2].split())),
        lines[3:],
    )


def unpack(lines):
    after, summary, *moves = lines
    comparison = None
    if summary != "-":
        status, attempts, local, whole, used, local_ops, whole_ops = summary.split()
        comparison = dict(
            status=status,
            attempts=int(attempts),
            local=float(local),
            whole=float(whole),
            used=bool(int(used)),
            local_ops=int(local_ops),
            whole_ops=int(whole_ops),
        )
    actions = []
    for line in moves:
        room, key, *args = line.split()
        item = key.removesuffix("#rare")
        if len(args) == 1:
            actions.append(dict(op="store", room=room, item=item, index=int(args[0])))
        else:
            actions.append(dict(op="place", room=room, item=item, at=list(map(int, args))))
        if key != item:
            actions[-1]["rare"] = True
    return float(after), comparison, actions


def preview(view, stage, roles, pairs, batch=(), *, binary=ROOT / "puref.dll"):
    """Plan on the projected stay-at-home cats. Inventory already includes batch."""
    from .observations import packet

    mode, rates, current, targets, lines = decide(packet(view, stage, roles, pairs, batch), binary)
    after, comparison, steps = unpack(lines)
    return dict(
        mode=mode,
        before=rates[0],
        upper=rates[1],
        usage=rates[2],
        current=current,
        targets=targets,
        after=after,
        comparison=comparison,
        steps=steps,
    )
