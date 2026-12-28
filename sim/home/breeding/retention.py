"""Population at 1F32D9 and the conditional distribution for a candidate pool."""
from math import comb

from sim.home.core.catalog import catalog
from sim.home.core.state import require, residents, validate


def population(s):
    """Before pairing, after room removals, feeding and consumption of bodies."""
    living = len(residents(s))
    pending = sum(bool(c.get("pending")) for c in s["cats"])
    remains = len(s["graveyard"])
    override = s["census"]
    return dict(living=living, remains=remains, pending=pending,
                away=len(s["cats"])-living-pending, override=override,
                total=living+remains if override is None else override)


def quota(house, count, b):
    t = catalog()["limits"][house]
    excess = count+b-t["threshold"]
    if excess <= 0:
        return b
    limit = max(t["min_limit"], t["max_limit"]-excess//t["step"])
    return min(b, max(t["threshold"]-count, limit))


def distribution(house, population, candidates, exempt):
    """Protected slots form a uniform sample without replacement, including exempt cats."""
    b, u = candidates, exempt
    count = population["total"]
    rules = catalog()["limits"][house]
    q = quota(house, count, b)
    excess = count + b - rules["threshold"]
    ways = comb(b, q)
    # k ordinary kittens are protected. All u exempt kittens survive the quota.
    probabilities = [dict(kept=u+k, p=comb(b-u, k)*comb(u, q-k)/ways)
                     for k in range(max(0, q-u), min(b-u, q)+1)]
    return dict(house=house, population=population, limits=dict(rules),
                candidates=b, exempt=u, quota=q, excess=max(0, excess),
                shuffle_draws=max(0, b-1) if excess > 0 else 0,
                ordinary_probability=q/b if b > u else None,
                expected_kept=u+(b-u)*q/b if b else 0.,
                distribution=probabilities)


def retention(state, candidates, exempt=0):
    """Read-only scenario. The caller supplies counts, not a forecast of litter sizes."""
    validate(state)
    require(type(candidates) is int and 0 <= candidates <= 1000,
            "候选数需要 0 到 1000 之间的整数")
    require(type(exempt) is int and 0 <= exempt <= candidates,
            "豁免数应为不超过候选数的非负整数")
    return distribution(state["house"], population(state), candidates, exempt)
