"""One kitten before culling. Average conditional distributions over the two role orders."""
from collections import Counter, defaultdict
from math import fsum, prod

from sim.home.core.catalog import catalog
from .inheritance import (base_name, extra_disorder, maternal, passive_pool, probabilities,
                       shared_passive, skill_pool, source_ratio)
from sim.home.core.randoms import clamp


def samples(pool,p):
    if not pool:
        yield None,1.
        return
    if p<1:
        yield None,1-p
    if p:
        for key in pool:
            yield key,p/len(pool)


def sources(m,d,z,rates,slot):
    """One parental draw. Mass missing from the result is an empty eligible pool."""
    favor = rates["class_"+slot]
    pm = (1-favor)*source_ratio(m,d,z,slot,False)+favor*source_ratio(m,d,z,slot,True)
    values = Counter()
    for parent,p in ((m,pm),(d,1-pm)):
        pool = ([base_name(k) for k in parent["active"]] if slot=="active"
                else passive_pool(parent))
        for key in pool:
            values[key,parent["id"]] += p/len(pool)
    return values


def passive_states(m,d,z,rates):
    chosen = sources(m,d,z,rates,"passive")
    outcomes = Counter({(k,i,"roll"):v*rates["passive"] for (k,i),v in chosen.items()})
    fallback = (None,None,None)
    for parent in (m,d):
        if key := shared_passive(parent):
            fallback = key,parent["id"],"share"
    outcomes[fallback] += clamp(1-fsum(outcomes.values()))
    return outcomes


def disease_states(m,d,z,f,p,passive):
    """Keep ordered writes. Duplicate rejection leaves a slot for the extra draw."""
    choices = [list(samples(parent["diseases"],p)) for parent in (m,d)]
    pool = catalog()["diseases"]["birth_defects"]
    for a,pa in choices[0]:
        for b,pb in choices[1]:
            cells = []
            occupied = {None,"NONE",passive}
            for key,parent in ((a,m),(b,d)):
                if key not in occupied:
                    cells.append((key,parent["id"]))
                    occupied.add(key)
            chance = extra_disorder(len(cells),z,f)
            extra = [k for k in pool if k not in {x for x,_ in cells}] if chance else []
            for key,px in samples(extra,chance):
                result = cells if key in occupied else cells+[(key,None)]
                yield result,pa*pb*px


def rows_by_name():
    return defaultdict(Counter)


def finish(rows,ids,slot):
    labels = catalog()["trait_labels"][slot]
    result = []
    for key,row in rows.items():
        inherited = fsum(row[i] for i in ids)
        present = inherited + row["starter"]+row["granted"]+row["extra"]
        result.append(dict(name=key,label=labels.get(key,key),present=clamp(present),inherited=clamp(inherited),
                           parents={str(i):clamp(row[i]) for i in ids},
                           starter=row["starter"],granted=row["granted"],extra=row["extra"],
                           share=row["share"]))
    return sorted(result,key=lambda v:(-v["inherited"],-v["present"],v["name"]))


def outcomes(s,roles,z,f):
    rates = probabilities(z)
    first,second = rates["active"],rates["second"]
    pool = Counter(map(base_name,skill_pool(s)))
    size = sum(pool.values())
    arows,prows,drows = rows_by_name(),rows_by_name(),rows_by_name()
    totals,counts = Counter(),Counter()
    rules = catalog()["condition_rules"]
    ids = sorted(c["id"] for c in roles[0])
    cases = {m["id"]:(m,d) for m,d in roles}
    w = 1/len(cases)
    seven,mean = [0.]*7,[0.]*7
    role_rows = []
    perfect = 0.
    for _,(m,d) in sorted(cases.items()):
        conditional = []
        for j,(x,y) in enumerate(zip(m["stats"],d["stats"])):
            q = maternal(x,y,z)
            chance = q*(x==7)+(1-q)*(y==7)
            conditional.append(chance)
            seven[j] += w*chance
            mean[j] += w*(q*x+(1-q)*y)
        perfect += w*prod(conditional)
        role_rows.append(dict(mother=m["id"],father=d["id"],probability=w,perfect=prod(conditional)))

        grants = Counter()
        for (key,source,mode),pp in passive_states(m,d,z,rates).items():
            if key:
                prows[key][source] += w*pp
                if mode=="share":
                    prows[key]["share"] += w*pp
            if not pp:
                continue
            for cells,pc in disease_states(m,d,z,f,rates["disease"],key):
                mass = pp*pc
                counts[len(cells)] += w*mass
                given = set()
                for disease,who in cells:
                    drows[disease][who if who is not None else "extra"] += w*mass
                    if gift := rules.get(disease,{}).get("grant"):
                        given.add(gift)
                for gift in given:
                    grants[gift] += mass

        chosen = sources(m,d,z,rates,"active")
        family = Counter()
        for (key,i),r in chosen.items():
            family[key] += r
        for key in sorted(set(pool)|set(family)|set(grants)):
            starter = (1-first)*pool[key]/size
            retained = first*family[key]+starter
            open_slot = clamp(1-retained)
            for i in ids:
                arows[key][i] += w*(first+open_slot*second)*chosen[key,i]
            arows[key]["starter"] += w*starter
            arows[key]["granted"] += w*open_slot*(1-second*family[key])*grants[key]
        available = fsum(family.values())
        both = first*second*fsum(v*(available-v) for v in family.values())
        expected = fsum((first+second*clamp(1-first*r-(1-first)*pool[k]/size))*r
                        for k,r in family.items())
        totals["two"] += w*both
        totals["one"] += w*(expected-2*both)
        totals["none"] += w*(1-expected+both)
    return dict(roles=role_rows,seven=seven,mean=mean,perfect=perfect,
                active=finish(arows,ids,"active"),passive=finish(prows,ids,"passive"),
                diseases=finish(drows,ids,"diseases"),
                inherited_active_count=[clamp(totals[k]) for k in ("none","one","two")],
                disease_count=[clamp(counts[i]) for i in range(3)])
