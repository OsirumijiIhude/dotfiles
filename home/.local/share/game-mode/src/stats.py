#!/usr/bin/env python3
"""What safe mode has blocked (opened from the bar menu). Data: /var/lib/safe-mode/stats.json"""
import json, sys
from datetime import date, datetime, timedelta

FILE = sys.argv[1] if len(sys.argv) > 1 else "/var/lib/safe-mode/stats.json"
B, DIM, R = "\033[1m", "\033[2m", "\033[0m"
KINDS = (("ads", "Ads and trackers", "\033[38;2;153;255;221m"), ("adult", "Adult sites", "\033[38;2;255;204;102m"), ("scam", "Scam and malware", "\033[38;2;255;102;153m"))


def main():
    try:
        d = json.load(open(FILE))
    except (OSError, ValueError):
        print("\n  Nothing counted yet. Turn safe mode on first.\n"); return
    days, now = d["days"], date.today()
    zero = {"lookups": 0, "ads": 0, "adult": 0, "scam": 0}
    total = lambda ds: {k: sum(c) for k, c in zip(zero, zip(*([x[k] for k in zero] for x in ds)))} or zero
    blocked = lambda x: x["ads"] + x["adult"] + x["scam"]
    week = [now - timedelta(i) for i in range(6, -1, -1)]
    today, seven, ever = days.get(str(now), zero), total(days.get(str(x), zero) for x in week), total(days.values())
    print(f"\n  {B}Safe mode{R}  {DIM}counting since {datetime.strptime(d['since'], '%Y-%m-%d'):%-d %b %Y}{R}\n")
    print(f"  {'':20}{'Today':>10}{'7 days':>10}{'90 days':>10}")
    for k, name, col in KINDS:
        print(f"  {col}{name:20}{R}{today[k]:>10,}{seven[k]:>10,}{ever[k]:>10,}")
    print(f"  {B}{'Blocked':20}{blocked(today):>10,}{blocked(seven):>10,}{blocked(ever):>10,}{R}")
    share = lambda x: f"{100 * blocked(x) / x['lookups']:.0f}%" if x["lookups"] else "-"
    print(f"  {DIM}{'Of all lookups':20}{share(today):>10}{share(seven):>10}{share(ever):>10}{R}\n")
    top = max([blocked(days.get(str(x), zero)) for x in week] + [1])
    for x in week:
        v = days.get(str(x), zero); bar = "".join(col + "█" * round(40 * v[k] / top) for k, _, col in KINDS)
        print(f"  {x:%a %d}  {bar}{R} {DIM}{blocked(v):,}{R}")
    names = sorted(d["top"].items(), key=lambda t: -t[1][1])
    for k, title in (("ads", "Blocked most"), ("scam", "Scam and malware sites stopped")):
        rows = [(n, c) for n, (kind, c) in names if kind == k][:10]
        if rows:
            print(f"\n  {B}{title}{R}")
            for n, c in rows: print(f"  {c:>8,}  {n}")
    print(f"\n  {DIM}A page can ask for the same ad many times, and each one counts. Names of adult sites and of\n  sites you open are never kept. To unblock one: game-mode allow SITE{R}\n")


main()
if sys.stdin.isatty():
    try: input(f"  {DIM}Press Enter to close{R}")
    except (EOFError, KeyboardInterrupt): pass
