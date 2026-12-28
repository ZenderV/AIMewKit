"""Recompute public metrics from anonymous paired runs. No game installation."""

import csv
from pathlib import Path
from statistics import median, mean

TABLE = Path(__file__).resolve().parents[1] / "docs/evidence/px121.csv"


def metrics():
    with TABLE.open(encoding="utf8", newline="") as source:
        rows = [{k: int(v) for k, v in r.items() if v} for r in csv.DictReader(source)]
    openings = {r["opening"] for r in rows}
    if (
        len(rows) != 200
        or len(openings) != 20
        or {(r["opening"], r["seed"]) for r in rows} != {(i, j) for i in openings for j in range(1, 11)}
    ):
        raise ValueError("Expected 20 complete openings")
    for r in rows:
        if not (
            r["nights"] == 1000
            and 0 < r["first"] <= r["stable"] <= 1000
            and 0 <= r["twin"] <= r["high"] <= 500
            and r["inherited"] in (0, 1)
            and (not r["loss"] or r["stable"] <= r["loss"] <= 1000)
        ):
            raise ValueError("Invalid observation")
    paired = [r for r in rows if "ab_stable" in r]
    if len(paired) != 100 or len({r["opening"] for r in paired}) != 10:
        raise ValueError("Expected 10 matched openings")
    for k in ("first", "stable"):
        print(k, median(r[k] for r in rows))
    print("inherited", sum(r["inherited"] for r in rows), "lost", sum(bool(r["loss"]) for r in rows))
    for k in ("high", "twin"):
        print(k, f"{sum(r[k] for r in rows) / (500 * len(rows)):.3%}")
    for p in ("ab_", ""):

        def total(k):
            return sum(r[p + k] for r in paired)

        print(
            "AB" if p else "AB+CD",
            "median",
            median(r[p + "stable"] for r in paired),
            "late",
            sum(r[p + "stable"] > 250 for r in paired),
            "high",
            f"{total('high') / 50000:.2%}",
            "twin",
            f"{total('twin') / 50000:.2%}",
            "five nights",
            f"{total('recovered') / total('misses'):.2%}",
        )
    gains = [r["ab_stable"] - r["stable"] for r in paired]
    print(
        "earlier/tied/later",
        sum(x > 0 for x in gains),
        gains.count(0),
        sum(x < 0 for x in gains),
        "mean gain",
        mean(gains),
    )


if __name__ == "__main__":
    metrics()
