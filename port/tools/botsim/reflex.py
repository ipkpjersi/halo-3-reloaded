#!/usr/bin/env python3
"""Bots' pace and reactions (mp_bots_pace.inl, mp_bots_moment.inl), from a simulation or playtest log.

    python port/tools/botsim/reflex.py <game.log>...

A bot has one reaction time, its pace, and plays on the match as it was that long ago. First each bot's pace: its
usual, how far it wandered in the match, and how big its steps were (small ones: a steady rhythm). People's own medians
run from 270 to 500 ms.

Then how old the news was that bots acted on: from the thing happening to the bot doing something about it, whichever
way it came to know. The quickest matters most. Nothing here should be a tick or two: no person is that quick. Bots
with the experiment (`--ab 4194304`, odd-numbered bots) have no reaction time.
"""
import collections
import re
import sys

KINDS = ["sight", "hurt", "hazard", "melee", "prompt", "board", "dry gun", "turn", "gone", "news"]
LATE = ["turns to someone in view", "breaks off after a hit", "sees his shield is gone", "sees he is out of sight",
        "answers a teammate's call", "takes up a new job", "scopes in", "first shot at someone new"]
EV = re.compile(r"^botsim E t=(\d+) p=(\d+) ev=(\w+) a=(-?\d+) b=(-?\d+)")


def quart(v):
    if not v:
        return "-"
    v = sorted(v)
    return "%d / %d / %d" % (v[len(v) // 4], v[len(v) // 2], v[(len(v) * 3) // 4])


for path in sys.argv[1:]:
    reflex = {}
    pace = collections.defaultdict(list)
    reacts = collections.defaultdict(lambda: collections.defaultdict(list))
    events = collections.Counter()
    late = collections.defaultdict(list)
    for line in open(path, encoding="utf-8", errors="replace"):
        m = EV.match(line)
        if not m:
            continue
        t, p, ev, a, b = int(m.group(1)), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
        if ev == "reflex":
            reflex[p] = (a, b)
        elif ev == "pace":
            pace[p].append((t, b * 1000 // 30))
        elif ev == "react":
            reacts[p][a].append(b * 1000 // 30)
        elif ev == "late":
            late[(p, a)].append(b * 1000 // 30)
        elif ev in ("vboard", "take", "venter", "equip"):
            events[(p, ev)] += 1
    print("==", path)
    print(" bot  usual  ping | pace, ms: lowest / middle / highest | biggest step within a second")
    for p in sorted(reflex):
        v = [ms for _, ms in pace[p]]
        step = max((abs(b[1] - a[1]) for a, b in zip(pace[p], pace[p][1:]) if b[0] - a[0] <= 30), default=0)
        usual = 270 + 230 * reflex[p][0] // 100
        print(" %2d   %4d   %4d | %s | %d" % (p, usual, reflex[p][1],
              "%d / %d / %d" % (min(v), sorted(v)[len(v) // 2], max(v)) if v else "none (experiment)", step))
    allk = collections.defaultdict(list)
    for p in reacts:
        for k, v in reacts[p].items():
            allk[k] += v
    print(" all bots: " + "; ".join("%s %s ms (n=%d)" % (KINDS[k], quart(v), len(v)) for k, v in sorted(allk.items())))
    slow = sum(1 for k in allk for x in allk[k] if k == 0 and x >= 500)
    if allk.get(0):
        print(" sightings answered in half a second or more: %d of %d" % (slow, len(allk[0])))
    bots = sorted({p for p, _ in late})
    groups = [("reacting", [p for p in bots if pace[p]]), ("with no reaction time", [p for p in bots if not pace[p]])]
    for title, who in groups:
        if not who:
            continue
        print(" how long after it happened, bots %s: quickest | 1 in 20 | quartiles, ms (n)" % title)
        for k, name in enumerate(LATE):
            v = sorted(x for p in who for x in late.get((p, k), []))
            if v:
                print("   %-28s %5d | %5d | %s (%d)" % (name, v[0], v[len(v) // 20], quart(v), len(v)))
