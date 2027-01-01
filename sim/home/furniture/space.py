"""Deterministic room packing. Never changes simulator state or placement rules."""
from functools import lru_cache
from random import Random

from sim.home.core.catalog import catalog
from sim.home.furniture.layout import grid_for, plan_layout, shape


FIELDS = ("Comfort", "Stimulation", "Health", "Appeal")
NUMERIC_IDOLS = {"special_" + k.lower() + "idol" for k in FIELDS}


def fixed_effect(item, special, keys):
    # Evolution has its own placement and withdrawal ledger.
    return bool(set(keys).difference(FIELDS) or (special and item not in NUMERIC_IDOLS))


@lru_cache(None)
def movable(item):
    f = catalog()['furniture'][item]
    e = f['effects']
    return not fixed_effect(item, f.get('special'), e) and max(e.values(), default=0) > 0


@lru_cache(None)
def geometry(model):
    attic = model in ('SmallAttic','LargeAttic')
    _,w,h,base = grid_for({'house':'House1' if model=='SmallAttic' else 'House2'},
                          'Attic' if attic else model)
    stride = w+2
    def mask(kind):
        return sum(1<<(x+stride*y) for (x,y),v in base.items() if v==kind)
    return w,h,base,mask(0),mask(2)


@lru_cache(4096)
def pattern(model,form):
    """Bit i denotes an anchor. Intersections test every position simultaneously."""
    w,h,base,free,_ = geometry(model)
    stride = w+2
    body,feet = form
    solid = tuple(x+y*stride for x,y,t in body if t!=4)
    tops = sum(1<<(x+y*stride) for x,y,t in body if t==2)
    support = tuple(x+y*stride for x,y in feet)
    allowed = 0
    if solid:
        for v in range(1,h+1):
            for u in range(1,w+1):
                if (all(base.get((x+u,y+v)) in ((0,2) if t==4 else (0,)) for x,y,t in body)
                        and all((x+u,y+v) in base for x,y in feet)):
                    allowed |= 1<<(u+v*stride)
    return allowed,solid,support,sum(1<<n for n in solid),tops


def candidates(pattern,free,tops):
    valid,solid,support,_,_ = pattern
    for n in solid:
        valid &= free>>n
    for n in support:
        valid &= tops>>n if n>=0 else tops<<-n
    return valid


@lru_cache(4096)
def priority(form):
    body,feet = form
    width = max(x for x,y,t in body)+1
    height = max(y for x,y,t in body)+1
    shelf = any(t==2 for x,y,t in body)
    # Leave single-cell decorations to fill remaining gaps.
    return (not shelf,not feet,-width,-height,-len(body))


@lru_cache(32)
def columns(stride,rows):
    first = ((1<<(stride*rows))-1)//((1<<stride)-1)
    return tuple(first<<x for x in range(1,stride-1))


def choose(valid,pat,free,tops,stride,mode,rng):
    if mode in (1,3,5,7) or mode>=48:
        # Column-major order fills narrow side niches before the centre.
        for col in columns(stride,valid.bit_length()//stride+1):
            hits = valid & col
            if hits:
                return (hits&-hits).bit_length()-1
    if mode==0:
        return (valid&-valid).bit_length()-1
    best = None
    while valid:
        bit = valid & -valid
        valid ^= bit
        n = bit.bit_length()-1
        y,x = divmod(n,stride)
        cells = pat[3]<<n
        after = free ^ cells
        # Penalise spending a free supported site and creating an unusable shelf.
        old = free & (tops<<stride)
        new = after & ((tops|(pat[4]<<n))<<stride)
        loss = old.bit_count()-new.bit_count()
        outside = (cells<<1)|(cells>>1)|(cells<<stride)|(cells>>stride)
        exposed = (outside & after).bit_count()
        edge = x if mode%2 else stride-x
        depth = y if pat[2] or pat[4] else -y
        costs = 16*loss+exposed*2+depth
        if mode>=4:
            costs += rng.randrange(3+mode%8)
        key = (costs,depth,edge,n)
        if best is None or key<best:
            best = key
    return best[-1]


@lru_cache(4096)
def search(model,forms,attempts,fixed=()):
    w,h,_,empty,base = geometry(model)
    for form,x,y in fixed:
        p = pattern(model,form)
        n = x+(w+2)*y
        empty &= ~(p[3]<<n)
        base |= p[4]<<n
    pats = [pattern(model,f) for f in forms]
    # Distinct supported body cells need distinct free sites above a shelf.
    required = sum(sum(d+w+2 in p[1] for d in p[2]) for p in pats)
    if required > (empty & (base<<(w+2))).bit_count()+sum(p[4].bit_count() for p in pats):
        return None
    if sum(len(p[1]) for p in pats)>empty.bit_count():
        return None
    keys = [priority(f) for f in forms]
    rng = Random(591)
    for mode in range(attempts):
        free,tops = empty,base
        if mode in (1,2):
            pending = list(range(len(forms)))
        elif mode>=48:
            pending = list(range(len(forms)))
            if mode%3==0:
                pending.sort(key=lambda i:(keys[i][0],keys[i][-1]))
            elif mode%3==1:
                pending.sort(key=keys.__getitem__)
            # Perturb insertion order while retaining most support precedences.
            for _ in range(1+mode%11 if mode<144 else mode%4):
                pending.insert(rng.randrange(len(forms)),pending.pop(rng.randrange(len(forms))))
        elif mode==5:
            pending = sorted(range(len(forms)),key=lambda i:(keys[i][0],keys[i][-1]))
        elif mode==7:
            pending = sorted(range(len(forms)),key=lambda i:keys[i][0])
        elif mode<4:
            pending = sorted(range(len(forms)),key=keys.__getitem__)
        else:
            def rank(i):
                a,b,width,height,size = keys[i]
                return a,3*b+2*width+height+size+rng.randrange(3+mode%9)
            pending = sorted(range(len(forms)),key=rank)
        anchors = [None]*len(forms)
        while pending:
            later = []
            for i in pending:
                p = pats[i]
                valid = candidates(p,free,tops)
                if not valid:
                    later.append(i)
                    continue
                n = choose(valid,p,free,tops,w+2,mode,rng)
                if mode>=144 and valid&(valid-1) and rng.randrange(15)==0:
                    n = choose(valid^(1<<n),p,free,tops,w+2,mode,rng)
                free ^= p[3]<<n
                tops |= p[4]<<n
                anchors[i] = (n%(w+2),n//(w+2))
            if len(later)==len(pending):
                break
            pending = later
        if not pending:
            return tuple(anchors)
    return None


def pack(s,k,attempts=512):
    """Search only the room list, with no access to old coordinates."""
    z = s['rooms'][k]
    if (z['waste'] or z.get('waste_cells') or z.get('rare_indices')
            or not all(movable(i) for i in z['items'])):
        return None
    model = grid_for(s,k)[0]
    forms = tuple(shape(i) for i in z['items'])
    anchors = search(model,forms,attempts)
    if anchors is None:
        return None
    plan = plan_layout(s,k,[list(p) for p in anchors],new_placement=True)
    assert plan['fits']
    return plan
