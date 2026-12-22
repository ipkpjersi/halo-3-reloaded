#!/usr/bin/env python3
"""Bots' reaction times and ping (mp_bots_reflex.inl), from a simulation or playtest log.

    python port/tools/botsim/reflex.py <game.log>...

For each bot: its own usual reaction time and ping, and the reactions it actually took, by what they were to
(someone new in view, a hit from out of view, a grenade, a melee, an action prompt, boarding, a dry gun), as
quartiles in milliseconds. A bot with the experiment off (`--ab 4194304`, odd-numbered bots) logs no reactions.

Then how old the news was that bots acted on: from the thing happening to the bot doing something about it, whichever
way it came to know. The quickest matters most. Nothing here should be a tick or two: no person is that quick.
"""
import collections
import re
import sys

KINDS = ["sight", "hurt", "grenade", "melee", "prompt", "board", "dry gun", "again", "gone", "news", "call"]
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
    reacts = collections.defaultdict(lambda: collections.defaultdict(list))
    events = collections.Counter()
    late = collections.defaultdict(list)
    for line in open(path, encoding="utf-8", errors="replace"):
        m = EV.match(line)
        if not m:
            continue
        t, p, ev, a, b = int(m.group(1)), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
        if ev == "reflex":
            reflex[p] = (a - 1000, b // 1000, (b % 1000) / 1000.0)
        elif ev == "react":
            reacts[p][a].append(b * 1000 // 30)
        elif ev == "late":
            late[(p, a)].append(b * 1000 // 30)
        elif ev in ("vboard", "take", "venter", "equip"):
            events[(p, ev)] += 1
    print("==", path)
    print(" bot  own +ms  ping  spread | " + " | ".join("%-17s" % k for k in KINDS))
    for p in sorted(set(reflex) | set(reacts)):
        r = reflex.get(p, (0, 0, 0))
        cells = []
        for k in range(len(KINDS)):
            v = reacts[p].get(k, [])
            cells.append("%-17s" % ((quart(v) + " (%d)" % len(v)) if v else "-"))
        print(" %2d   %+5d   %4d  %.2f   | %s" % (p, r[0], r[1], r[2], " | ".join(cells)))
    allk = collections.defaultdict(list)
    for p in reacts:
        for k, v in reacts[p].items():
            allk[k] += v
    print(" all bots: " + "; ".join("%s %s ms (n=%d)" % (KINDS[k], quart(v), len(v)) for k, v in sorted(allk.items())))
    slow = sum(1 for k in allk for x in allk[k] if k == 0 and x >= 500)
    if allk.get(0):
        print(" sightings answered in half a second or more: %d of %d" % (slow, len(allk[0])))
    bots = sorted({p for p, _ in late})
    groups = [("reacting", [p for p in bots if reacts[p]]), ("experiment off", [p for p in bots if not reacts[p]])]
    for title, who in groups:
        if not who:
            continue
        print(" how long after it happened, bots %s: quickest | 1 in 20 | quartiles, ms (n)" % title)
        for k, name in enumerate(LATE):
            v = sorted(x for p in who for x in late.get((p, k), []))
            if v:
                print("   %-28s %5d | %5d | %s (%d)" % (name, v[0], v[len(v) // 20], quart(v), len(v)))
