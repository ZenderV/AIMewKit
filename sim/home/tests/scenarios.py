from sim.home import add_cat, blank, step


def two(seed=1):
    s = blank(seed)
    for sex in (0, 1):
        add_cat(s, sex=sex, orientation=0, libido=1, fertility=1, stats=[7]*7)
    return s


def summary(s):
    return step(s)["nights"][0]["summary"]
