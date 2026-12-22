#!/usr/bin/env python3
"""Simulate one fight many times and sweep one number. No engine, no packages.

    python3 fight_sim.py                          # the base fight, three kinds of player
    python3 fight_sim.py --sweep gap 0 0.4 0.85 1.5
    python3 fight_sim.py --sweep windup 0.35 0.5 0.65 0.8 --set enemies=3 rounds=12
    python3 fight_sim.py --sweep damage 25 34 45 50 --csv

It answers "which way does this number push, and where is the cliff". It does not say what is fun.
The player numbers below are guesses until you replace them with numbers from your own logs.
"""
import argparse, random, statistics as st

# The fight. Replace with your game's values (metres, seconds, health points).
FIGHT = dict(
    enemies=3, hp=100, speed=3.8, start=10.0, spacing=3.0,   # they arrive one after the other
    windup=0.5, reach=1.6, hit=25, cooldown=1.1, gap=0.85,   # gap: shortest time between two strikes by anybody
    attackers=2,                                             # how many may stand in reach at once
    stagger=0.55, stagger_every=1.2,                         # a hit stops him, but not again within this time
    damage=45, head=2.5, shot=0.35, mag=7, rounds=19, reload=1.6,
    melee=12, swing=0.75, melee_stagger=0.2, player_hp=100, grace=0.6,          # grace: no second hit on the player within this time
    latency=0.13, dodge_time=0.20,                           # input to picture, and how long stepping aside takes
)
# share of shots that hit at 8 m, share of hits in the head, reaction to a tell (mean, spread), share of tells noticed
PLAYERS = {
    "new":  dict(acc=0.45, headshot=0.05, react=0.45, spread=0.12, notice=0.6),
    "okay": dict(acc=0.65, headshot=0.15, react=0.35, spread=0.10, notice=0.8),
    "good": dict(acc=0.82, headshot=0.35, react=0.28, spread=0.07, notice=0.95),
}
DT = 1 / 30


def fight(f, p, rng):
    foes = [dict(hp=f["hp"], d=f["start"] + i * f["spacing"], windup=-1.0, cool=0.0, stun=0.0, proof=0.0, dodge=False)
            for i in range(int(f["enemies"]))]
    hp, rounds, mag, t = f["player_hp"], int(f["rounds"]) - int(f["mag"]), int(f["mag"]), 0.0
    if rounds < 0:
        mag, rounds = int(f["rounds"]), 0
    ready, last_strike, hurt, fired, kills = p["react"], -9.0, -9.0, 0, []
    while hp > 0 and foes and t < 180:
        t += DT
        foes.sort(key=lambda e: e["d"])
        for i, e in enumerate(foes):
            e["cool"] -= DT; e["proof"] -= DT
            if e["stun"] > 0:
                e["stun"] -= DT; e["windup"] = -1.0
                continue
            if e["windup"] >= 0:
                e["windup"] += DT
                if e["windup"] >= f["windup"]:
                    e["windup"], e["cool"] = -1.0, f["cooldown"]
                    if e["dodge"]:
                        e["d"] += 0.8
                    elif t - hurt >= f["grace"]:
                        hp -= f["hit"]; hurt = t
                        ready = max(ready, t + 0.35)         # being hit costs the player time
                continue
            if e["d"] > f["reach"]:
                if i < f["attackers"] or e["d"] > f["reach"] + 2.0:
                    e["d"] = max(f["reach"], e["d"] - f["speed"] * DT)
            elif e["cool"] <= 0 and t - last_strike >= f["gap"]:
                e["windup"], last_strike = 0.0, t
                need = rng.gauss(p["react"], p["spread"]) + f["latency"] + f["dodge_time"]
                e["dodge"] = rng.random() < p["notice"] and need <= f["windup"]
                if e["dodge"]:
                    ready = max(ready, t + f["windup"])      # he can't shoot while he steps aside
        if t < ready:
            continue
        e, stop = foes[0], f["stagger"]
        if mag > 0:
            mag -= 1; fired += 1; ready = t + f["shot"]
            near = max(0.5, min(1.0, 1.25 - e["d"] / 32))    # easier close by
            if rng.random() > p["acc"] * near:
                continue
            e["hp"] -= f["damage"] * (f["head"] if rng.random() < p["headshot"] else 1)
        elif rounds > 0:
            take = min(int(f["mag"]), rounds); mag, rounds, ready = take, rounds - take, t + f["reload"]
            continue
        elif e["d"] <= f["reach"] + 0.4:
            ready = t + f["swing"]
            if rng.random() > 0.4 + p["acc"] / 2:
                continue
            e["hp"] -= f["melee"]; stop = f["melee_stagger"]
        else:
            continue
        if e["hp"] <= 0:
            foes.remove(e); kills.append(t)
        elif e["proof"] <= 0:
            e["stun"], e["proof"] = stop, f["stagger_every"]
    return hp > 0 and not foes, max(hp, 0), fired, t


def run(f, n, seed):
    rows = {}
    for name, p in PLAYERS.items():
        rng = random.Random(seed)
        r = [fight(f, p, rng) for _ in range(n)]
        won = [x for x in r if x[0]]
        rows[name] = (100 * len(won) / n, st.mean(x[1] for x in won) if won else 0,
                      st.mean(x[2] for x in r), st.mean(x[3] for x in r))
    return rows


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--set", nargs="*", default=[], metavar="NAME=VALUE")
    a.add_argument("--sweep", nargs="+", metavar=("NAME", "VALUE"))
    a.add_argument("-n", type=int, default=2000)
    a.add_argument("--seed", type=int, default=1)
    a.add_argument("--csv", action="store_true")
    o = a.parse_args()
    base = dict(FIGHT)
    for s in o.set:
        k, v = s.split("=")
        if k not in base:
            a.error(f"unknown name {k}; known: {', '.join(base)}")
        base[k] = float(v)
    key, values = (o.sweep[0], [float(v) for v in o.sweep[1:]]) if o.sweep else ("enemies", [base["enemies"]])
    if key not in base:
        a.error(f"unknown name {key}; known: {', '.join(base)}")
    print(f"{key},player,won_percent,health_left,rounds_fired,seconds" if o.csv
          else f"{key:>10} {'player':>7} {'won %':>6} {'health':>7} {'rounds':>7} {'seconds':>8}")
    for v in values:
        for name, (w, h, r, t) in run({**base, key: v}, o.n, o.seed).items():
            print(f"{v:g},{name},{w:.1f},{h:.0f},{r:.1f},{t:.1f}" if o.csv
                  else f"{v:>10g} {name:>7} {w:>6.0f} {h:>7.0f} {r:>7.1f} {t:>8.1f}")
