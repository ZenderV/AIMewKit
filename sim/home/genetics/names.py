"""Only opaque IDs are kept. Never render bundled names or look up a system user."""
from functools import lru_cache
from sim.home.core.catalog import DATA


@lru_cache(maxsize=1)
def index():
    codes, groups = {}, []
    for family in ("male", "female", "neutral"):
        source = DATA / f"catnames_{family}_zh-cn.txt"
        rows = source.read_text("utf-8-sig").splitlines()
        groups.append(tuple(codes.setdefault(row, len(codes)+1) for row in rows if row.strip()))
    return codes, groups


def advance(state, r, sex, *, rename=False):
    if not rename:
        # Two calls at BC7xx before the name service.
        r.word()
        r.word()
    pool = index()[1]
    history = state.setdefault("name_history", [])
    special = False
    for attempt in range(1, 101):
        group = 2 if r.roll(.25) else sex
        if r.roll(.001):
            r.word()
            code = 0
            special = True
            break
        # 7C9E69..88 draws before testing the fifth parameter (BC792=0, AFE5E=1).
        rare = r.roll(.002) and rename
        code = r.pick(pool[group])
        if rare:
            special = True
            code = 0
            break
        if code not in history:
            break
    history.append(code)
    del history[:-500]
    return attempt, special
