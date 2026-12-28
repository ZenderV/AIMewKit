"""One serializable stream per experiment. Hex words survive JSON/JavaScript round trips."""
from math import floor

MASK = 2**64-1


def clamp(p):
    return min(1., max(0., p))


def ratio(x, y):
    if x+y == 0:
        return .5
    p = x/(x+y)
    return p if 0 <= p <= 1 else .5


def initial(seed):
    # 96E300 expands an already chosen seed. Keep OS timing out of reproducible trials.
    state = []
    for _ in range(4):
        seed = (seed+0x9E3779B97F4A7C15) & MASK
        v = ((seed ^ (seed >> 30))*0xBF58476D1CE4E5B9) & MASK
        v = ((v ^ (v >> 27))*0x94D049BB133111EB) & MASK
        state.append(f"{v ^ (v >> 31):016x}")
    return {"words": state, "draws": 0}


def reseed(state, *, seed=None, aux_seed=None):
    """Replace requested streams, leaving explicit auxiliary state fixed in main-only trials."""
    s = dict(state)
    if seed is not None:
        if type(seed) is not int:
            raise ValueError("主种子必须为整数")
        s["rng"] = initial(seed)
        if s.pop("aux_derived", False):
            s.pop("rng_aux", None)
    if aux_seed is not None:
        if type(aux_seed) is not int:
            raise ValueError("次种子必须为整数")
        s["rng_aux"] = initial(aux_seed)
        s.pop("aux_derived", None)
    return s


class Stream:
    def __init__(self, state, trace=False):
        self.s = [int(v, 16) for v in state["words"]]
        if len(self.s) != 4 or not any(self.s) or not all(0 <= n <= MASK for n in self.s):
            raise ValueError("随机状态需要四个 64 位十六进制字，不能全为零")
        self.draws = state["draws"]
        self.trace = [] if trace else None
        self.phase = "start"

    def save(self):
        return {"words": [f"{n:016x}" for n in self.s], "draws": self.draws}

    def word(self):
        a, b, c, d = self.s
        out = (a+d) & MASK
        c ^= a
        d ^= b
        self.s = [a ^ d, b ^ c, c ^ ((b << 17) & MASK), ((d << 45) & MASK) | (d >> 19)]
        self.draws += 1
        if self.trace is not None:
            self.trace.append([self.draws, self.phase, f"{out:016x}"])
        return out

    def u(self):
        return (self.word() >> 11)*2**-53

    def coin(self):
        return 0 < self.word() < 2**63

    def roll(self, p):
        return p >= 1 or (p > 0 and self.u() < p)

    def pick(self, items):
        return items[floor(len(items)*self.u())]

    def shuffle(self, items):
        for end in range(len(items)-1, 0, -1):
            pos = floor((end+1)*self.u())
            items[end], items[pos] = items[pos], items[end]
        return items

    def weighted(self, pairs):
        pairs = list(pairs)
        total = sum(w for _, w in pairs)
        left = ((self.word() >> 11) * total)*2**-53
        for item, weight in pairs:
            left -= weight
            if left <= 0:
                return item
        return None
