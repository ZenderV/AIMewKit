"""Power-of-two roots of the 53-bit uniform draws used by disposition and pitch.

Build 27561992 uses a split log/exp calculation at D8C9C1. Generate the
tables from their mathematical definitions, independent of any game binary.
"""
from decimal import Decimal, localcontext
from functools import lru_cache
from math import floor, frexp, ldexp, nextafter

try:
    from math import fma
except ImportError:  # Python 3.11–3.12
    def fma(a, b, c):
        with localcontext() as ctx:
            ctx.prec = 180
            return float(Decimal(a).fma(Decimal(b), Decimal(c)))


def high(x, bits):
    y, e = frexp(x)
    return ldexp(floor(ldexp(y, bits+1)), e-bits-1)


def split(value, bits=24, truncate=True):
    a = high(float(value), bits)
    residue = value - Decimal(a)
    b = float(residue)
    if truncate and Decimal(b) > residue:
        b = nextafter(b, 0.)
    return a, b


@lru_cache(maxsize=1)
def tables():
    with localcontext() as ctx:
        ctx.prec = 72
        inv = [split(Decimal(512)/(256+i), 8, False) for i in range(257)]
        logs = [split((Decimal(1)+Decimal(i)/256).ln()) for i in range(257)]
        logs[256] = split(Decimal(2).ln(), 23)
        exps = [split(Decimal(2)**(Decimal(i)/64)) for i in range(64)]
    return inv, logs, exps


def uniform_root(x, exponent):
    """Domain x in [0, 1], exponent 1/4 or 1/2. Preserve binary64 evaluation order."""
    if x == 0. or x == 1.:
        return x
    inv, logs, exps = tables()
    m, e = frexp(x)
    e -= 1
    i = floor((m-.5)*512+.5)
    a, b = inv[i]
    diff = (.5+i/512)-m
    left, right = diff*a, diff*b
    r = left+right
    tail = (left-r)+right
    p = .1428571428571429
    for c in (1/6, 1/5, 1/4, 1/3, .5):
        p = fma(p, r, c)
    poly = fma(p, r*r, tail)

    # Combine the log of the grid point, exponent and local correction.
    h, l = logs[i]
    log2_hi, log2_lo = logs[256]
    l += fma(e, log2_lo, -poly)
    t = l-r
    h = fma(e, log2_hi, h)
    full = h+t
    lead = high(full, 25) if full >= 0 else -high(-full, 25)
    rest = (((h-full)+t)+(l-(r+t)))+(full-lead)
    y, z = lead*exponent, rest*exponent
    w = y+z
    err = (y-w)+z

    # Reduce to a 1/64 octave and rebuild exp with a degree-six polynomial.
    n = round(w*92.33248261689366)
    u = fma(-n, float.fromhex("0x1.62e42f0000000p-7"), w)
    u = (u+n*float.fromhex("-0x1.df473de6af278p-32"))+err
    p = 1/720
    for c in (1/120, 1/24, 1/6, .5, 1.):
        p = fma(p, u, c)
    p *= u
    h, l = exps[n%64]
    return ldexp(((p*h)+(p*l+l))+h, n//64)
