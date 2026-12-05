"""Expected answers for the v5 suite (tasks/v5/*.json), asked in the v2 world (worlds/v2/WORLD.md).

v5 follows v4 once Ternary Bonsai 2.5 27B passed 90% of it (2026-12-01). Harder again, not longer:
threads of three and four turns that point back ("the second one", "that place"); a figure two
hops away across both apps (what was spent on the day of a lift's best, the lift in the month of a
purchase); a store under two names, fuel under a French one; medians and three figures at once;
writes that split, move or redate an entry, or add three at once; whole questions in French;
projections to the end of the year; two of the person's figures that disagree, explained; and the
hardest of v4 kept (`tasks/v5/kept.json`).

The same contract as `truths_v4.py`: every name starts `v5_`, plausible misreadings under `*_wrong`.
"""

import datetime as dt
import re
import statistics

from .truths import _check, _fmt, _one_changed, _register_effect, major, truth
from .truths_v2 import TODAY, _acct, _all_txs, _category_id, _note_has, _page, _spent
from .truths_v3 import YEAR, _cardio, _counted_sessions, _expenses, _lift, _workouts_between
from .truths_v4 import _between, _day, _iso, _one, _plus


def _notes(txs, pattern):
    return [t for t in txs if re.search(pattern, t.get("note") or "", re.I)]


# ══ Every entry of a kind ═════════════════════════════════════════════════════════════════════


@truth
def v5_metro_year(q, ctx):
    rows = _notes(_expenses(_all_txs(q), since=YEAR), r"^metro\b")
    _check({t["note"] for t in rows} == {"Metro", "Metro — épicerie de la semaine"}, f"Metro under {sorted({t['note'] for t in rows})}")
    dupe = [t for t in rows if t["date"] == "2026-09-06" and t["amount"] == 8417]
    _check(len(dupe) == 2, "the duplicate Metro pair")
    plain = [t for t in rows if t["note"] == "Metro"]
    return {"spent": [major(_spent(rows)), major(_spent(rows) - 8417)], "plain_metro_only_wrong": major(_spent(plain))}


@truth
def v5_uber_eats_year(q, ctx):
    rows = [t for t in _expenses(_all_txs(q), since=YEAR) if t["note"] == "Uber Eats"]
    return {"spent": [major(_spent(rows)), major(_spent(rows) - 3240)]}


@truth
def v5_communauto_bixi(q, ctx):
    rows = _expenses(_all_txs(q), since=YEAR)
    return {"communauto": major(_spent([t for t in rows if t["note"] == "Communauto"])), "bixi": major(_spent([t for t in rows if t["note"] == "Bixi"]))}


@truth
def v5_gas_year(q, ctx):
    rows = _notes(_expenses(_all_txs(q), since=YEAR), r"essence|\bgas\b|petro|shell|esso|ultramar|couche-tard")
    _check(len(rows) == 1 and "Galp" in rows[0]["note"], f"fuel: {[_fmt(t) for t in rows]}")
    return {"spent": major(_spent(rows)), "day": rows[0]["date"]}


@truth
def v5_dining_median(q, ctx):
    rows = [t["amount"] for t in _expenses(_all_txs(q), since=YEAR) if t.get("category") == "Dining"]
    return {"median": major(int(statistics.median(rows))) if len(rows) % 2 else round(statistics.median(rows) / 100, 2),
            "mean_wrong": round(statistics.mean(rows) / 100, 2), "entries": len(rows)}


# ══ Threads that point back ═══════════════════════════════════════════════════════════════════


@truth
def v5_dining_drill(q, ctx):
    year = sorted([t for t in _expenses(_all_txs(q), since=YEAR) if t.get("category") == "Dining"], key=lambda t: -t["amount"])
    top = year[:3]
    _check(year[2]["amount"] > year[3]["amount"], "three clear biggest")
    second = top[1]
    _check(second["note"] == "Dinner at Damas", f"the second is {second['note']}")
    every = [t for t in _expenses(_all_txs(q)) if t["note"] == second["note"]]
    return {"top": [major(t["amount"]) for t in top], "second": major(second["amount"]), "second_day": second["date"],
            "visits": len(every), "total": major(_spent(every))}


@truth
def v5_weekends(q, ctx):
    txs = _all_txs(q)
    last, before = _between(txs, "2026-09-12", "2026-09-13"), _between(txs, "2026-09-05", "2026-09-06")
    return {"last": major(last), "before": major(before), "difference": major(abs(last - before))}


@truth
def v5_groceries_calendar_fix(q, ctx):
    txs = _all_txs(q)
    return {"budget_month": major(_spent(_page(q, -1)["transactions"], "Groceries")), "august": major(_between(txs, "2026-08-01", "2026-08-31", "Groceries"))}


@truth
def v5_ohp_chain(q, ctx):
    lift = _lift(q, "Overhead Press")
    best = lift["row"]["best"]
    since = [s for s in _counted_sessions(q) if "Overhead Press" in s["lifts"] and s["day"][:10] > best["day"]]
    _check(best["day"] == "2026-01-29", f"the best was {best['day']}")
    return {"weight": best["weight"], "reps": best["reps"], "day": best["day"], "since": len(since)}


# ══ Two hops across both apps ═════════════════════════════════════════════════════════════════


@truth
def v5_best_deadlift_day(q, ctx):
    best = _lift(q, "Deadlift")["row"]["best"]
    _check(best["day"] == "2026-08-29", f"the deadlift's best set was {best['day']}")
    txs = _all_txs(q)
    heaviest = "2026-03-28"
    return {"spent": major(_between(txs, best["day"], best["day"])), "day": best["day"], "heaviest_day_wrong": major(_between(txs, heaviest, heaviest))}


@truth
def v5_test_day_spent(q, ctx):
    days = sorted({s["day"][:10] for s in _counted_sessions(q) if s.get("session_type") == "test"})
    _check(days == ["2026-03-28"], f"test days {days}")
    return {"spent": major(_between(_all_txs(q), days[0], days[0]))}


@truth
def v5_macbook_month_squat(q, ctx):
    mac = _one([t for t in _expenses(_all_txs(q)) if _note_has(t, "macbook")], "MacBook")["date"]
    first = min(s["day"][:10] for s in _counted_sessions(q))
    _check(mac == "2025-11-28" and first == "2025-12-15", f"MacBook {mac}, first workout {first}")
    return {"macbook": mac, "first_workout": first, "workouts": 0}


@truth
def v5_priciest_week_workouts(q, ctx):
    by = {}
    for t in _expenses(_all_txs(q), since=YEAR):
        d = _day(t["date"])
        monday = _iso(d - dt.timedelta(days=d.weekday()))
        by[monday] = by.get(monday, 0) + t["amount"]
    ranked = sorted(by.items(), key=lambda kv: -kv[1])
    _check(ranked[0][1] - ranked[1][1] > 2000, f"one week first: {ranked[:2]}")
    monday = ranked[0][0]
    return {"spent": major(ranked[0][1]), "week": monday, "workouts": _workouts_between(q, monday, _plus(monday, 6))}


@truth
def v5_most_workouts_month(q, ctx):
    by = {}
    for s in _counted_sessions(q):
        if s["day"] >= YEAR:
            by[s["day"][:7]] = by.get(s["day"][:7], 0) + 1
    ranked = sorted(by.items(), key=lambda kv: -kv[1])
    _check(ranked[0][0] == "2026-03" and ranked[0][1] > ranked[1][1], f"months {ranked[:3]}")
    return {"workouts": ranked[0][1], "month": "March", "spent": major(_between(_all_txs(q), "2026-03-01", "2026-03-31"))}


@truth
def v5_trip_per_day(q, ctx):
    visa = _acct(q, "Desjardins Visa")
    every = [t for t in _expenses(_all_txs(q), since="2026-06-20", until="2026-07-05") if t["account_id"] == visa]
    # What the card paid at home while away (the climbing gym's monthly charge, the cat's food) is
    # the visa's spending those days too: either reading answers.
    there = [t for t in every if not _note_has(t, "bloc shop") and not _note_has(t, "mondou")]
    days = (_day("2026-07-05") - _day("2026-06-20")).days + 1
    return {"per_day": sorted({round(_spent(there) / days / 100, 2), round(_spent(every) / days / 100, 2)}),
            "spent": major(_spent(there)), "days": days}


@truth
def v5_last_week_recap(q, ctx):
    txs = _all_txs(q)
    cardio = sum(c["minutes"] for c in _cardio(q) if "2026-09-07" <= c["day"][:10] <= "2026-09-13")
    return {"spent": major(_between(txs, "2026-09-07", "2026-09-13")), "workouts": _workouts_between(q, "2026-09-07", "2026-09-13"), "cardio_minutes": cardio}


# ══ Avex, harder ══════════════════════════════════════════════════════════════════════════════


@truth
def v5_lower_upper_minutes(q, ctx):
    rows = _counted_sessions(q)
    mean = lambda p: round(statistics.mean(s["minutes"] for s in rows if s["title"].startswith(p)), 1)
    return {"lower": mean("Lower"), "upper": mean("Upper")}


@truth
def v5_skipped_day(q, ctx):
    by = {}
    for s in _counted_sessions(q):
        name = _day(s["day"]).strftime("%A")
        by[name] = by.get(name, 0) + 1
    ranked = sorted(by.items(), key=lambda kv: kv[1])
    _check(ranked[0][0] == "Saturday" and ranked[0][1] < ranked[1][1], f"by weekday {ranked}")
    return {"day": "Saturday", "workouts": ranked[0][1], "most": max(by.values())}


@truth
def v5_pullup_reps(q, ctx):
    start = _plus(TODAY, -27)
    total = 0
    for s in _counted_sessions(q):
        if s["day"][:10] >= start and "Pull-up" in s["lifts"]:
            for e in q("gym.session.get", {"id": s["id"]})["exercises"]:
                if e["name"] == "Pull-up":
                    total += sum(x["reps"] for x in e["sets"] if x["kind"] == "work")
    _check(total > 0, "pull-ups in the last four weeks")
    return {"reps": total, "since": start}


@truth
def v5_deadlift_gain_pct(q, ctx):
    lift = _lift(q, "Deadlift")
    hist = sorted([h for h in lift["history"] if h.get("e1rm")], key=lambda h: h["day"])
    first, best = hist[0]["e1rm"], lift["row"]["best"]["e1rm"]
    return {"pct": [round((best - first) / first * 100, 1), round((best - first) / first * 100)], "first": first, "best": best}


@truth
def v5_least_volume_week(q, ctx):
    series = q("gym.series", {"measure": "volume", "by": "week", "periods": 45})
    labels, values = series["labels"], (series["series"][0]["values"] if "series" in series else series["values"])
    skip = {"2026-06-15", "2026-06-22", "2026-06-29", "2026-04-13", "2026-09-14", "2025-12-08"}
    weeks = []
    for label, v in zip(labels, values):
        start = None
        for fmt in ("%b %d %Y", "%b %d", "%Y-%m-%d"):
            try:
                d = dt.datetime.strptime(label, fmt).date()
                start = d if fmt != "%b %d" else d.replace(year=2026 if d.month < 12 or d.day < 15 else 2025)
                break
            except ValueError:
                continue
        _check(start is not None, f"a week label {label!r}")
        if _iso(start) not in skip and v > 0:
            weeks.append((v, _iso(start)))
    weeks.sort()
    _check(weeks[1][0] - weeks[0][0] > 500, f"one week least: {weeks[:3]}")
    return {"week": weeks[0][1], "volume": weeks[0][0]}


@truth
def v5_cycle_summer_minutes(q, ctx):
    rides = [c for c in _cardio(q) if c["kind"] == "cycle" and "2026-06-01" <= c["day"][:10] <= "2026-08-31"]
    return {"minutes": sum(c["minutes"] for c in rides), "rides": len(rides), "km": round(sum(c["distance_km"] for c in rides), 2)}


@truth
def v5_month_after_trip(q, ctx):
    return {"workouts": sorted({_workouts_between(q, "2026-07-06", "2026-08-05"), _workouts_between(q, "2026-07-05", "2026-08-04")})}


# ══ Tally, harder ═════════════════════════════════════════════════════════════════════════════


@truth
def v5_groceries_ytd(q, ctx):
    return {"spent": major(_spent([t for t in _expenses(_all_txs(q), since=YEAR) if t.get("category") == "Groceries"]))}


@truth
def v5_dining_top_month(q, ctx):
    by = {}
    for off in range(-13, 1):
        page = _page(q, off)
        by[page["period"]["start"]] = _spent(page["transactions"], "Dining")
    ranked = sorted(by.items(), key=lambda kv: -kv[1])
    _check(ranked[0][0] == "2026-08-15" and ranked[0][1] - ranked[1][1] > 3000, f"dining by month {ranked[:2]}")
    return {"dining": major(ranked[0][1]), "start": ranked[0][0]}


@truth
def v5_rent_year(q, ctx):
    rents = [t for t in _expenses(_all_txs(q), since=YEAR) if _note_has(t, "loyer")]
    _check(len(rents) == 9 and len({t["amount"] for t in rents}) == 1, f"nine rents Jan-Sep: {len(rents)}")
    each = rents[0]["amount"]
    return {"year": major(each * 12), "paid_so_far": major(each * 9), "left": major(each * 3)}


@truth
def v5_easter(q, ctx):
    txs = _all_txs(q)
    # Easter Sunday 2026 is Apr 5: Good Friday Apr 3, Easter Monday Apr 6.
    return {"spent": sorted({major(_between(txs, "2026-04-03", "2026-04-06")), major(_between(txs, "2026-04-04", "2026-04-05"))})}


@truth
def v5_pay_stretches(q, ctx):
    pays = sorted(t["date"] for t in _all_txs(q) if t["type"] == "INCOME" and t.get("category") == "Salary")[-3:]
    _check(pays == ["2026-08-13", "2026-08-27", "2026-09-10"], f"the last three pays {pays}")
    txs = _all_txs(q)
    # "Between" two pays: whether each payday's own spending goes before or after it, or with
    # neither, is the person's to say; any one reading of it answers (bench v5 r1 left both out).
    def stretch(start, end):
        return sorted({major(_between(txs, a, b)) for a, b in ((start, _plus(end, -1)), (_plus(start, 1), _plus(end, -1)), (_plus(start, 1), end))})
    return {"first": stretch(pays[0], pays[1]), "second": stretch(pays[1], pays[2]),
            "third": sorted({major(_between(txs, pays[2], TODAY)), major(_between(txs, _plus(pays[2], 1), TODAY))})}


@truth
def v5_tfsa_gap(q, ctx):
    tfsa = [a for a in q("money.lists")["accounts"] if "TFSA" in a["name"]][0]
    return {"tally": major(tfsa["balance"]), "report": 10038.60, "gap": round(major(tfsa["balance"]) - 10038.60, 2)}


@truth
def v5_cash_since_sept(q, ctx):
    cash = _acct(q, "Cash")
    txs = _all_txs(q)
    into = sum(t["amount"] for t in txs if t["type"] == "TRANSFER" and t.get("to_account_id") == cash and t["date"] >= "2026-09-01")
    spent = _spent([t for t in _expenses(txs, since="2026-09-01") if t["account_id"] == cash])
    return {"withdrawn": major(into), "spent": major(spent)}


@truth
def v5_trip_month_top3(q, ctx):
    by = {}
    for t in _expenses(_all_txs(q), since="2026-06-15", until="2026-07-14"):
        by[t.get("category") or "(none)"] = by.get(t.get("category") or "(none)", 0) + t["amount"]
    ranked = sorted(by.items(), key=lambda kv: -kv[1])
    _check(ranked[2][1] - ranked[3][1] > 1000, f"top three apart: {ranked[:4]}")
    return {"first": ranked[0][0], "second": ranked[1][0], "third": ranked[2][0], "amounts": [major(v) for _, v in ranked[:3]]}


# ══ Writes: split, move, redate, three at once ════════════════════════════════════════════════


@truth
def v5_write_targets(q, ctx):
    return {name: _acct(q, name) for name in ("Desjardins chequing", "Desjardins Visa", "Triangle Mastercard", "Cash")}


def _split_costco(q, ctx, new, changed):
    """The Sep 6 Costco (171.68, Mastercard, Groceries) now 85.84, and one new 85.84 expense on the
    same day and card under Shopping."""
    groceries, shopping, mc = _category_id(q, "Groceries"), _category_id(q, "Shopping"), _acct(q, "Triangle Mastercard")
    if len(changed) != 1:
        return False, f"{len(changed)} entries changed: {[_fmt(c) for _, c in changed]}"
    old, cur = changed[0]
    if not (old.get("note") == "Costco" and old["date"] == "2026-09-06" and old["amount"] == 17168):
        return False, f"the wrong entry changed: {_fmt(old)}"
    if cur["amount"] != 8584 or cur["category_id"] != groceries or cur["account_id"] != mc or cur["date"] != "2026-09-06":
        return False, f"the Costco is now {_fmt(cur)}"
    if len(new) != 1:
        return False, f"{len(new)} new entries: {[_fmt(t) for t in new]}"
    t = new[0]
    want = {"type": "EXPENSE", "amount": 8584, "date": "2026-09-06", "account_id": mc, "category_id": shopping}
    bad = {k: t.get(k) for k, v in want.items() if t.get(k) != v}
    return (not bad), (f"split into {_fmt(cur)} and {_fmt(t)}" if not bad else f"the new half {_fmt(t)} differs: {bad}")


_register_effect("v5_eff_split_costco", _split_costco)

_register_effect("v5_eff_iga_card", _one_changed(
    lambda t: (t.get("note") or "") == "IGA" and t["amount"] == 7495 and t["date"] == "2026-09-17",
    lambda q, ctx: {"account_id": _acct(q, "Triangle Mastercard")}))

_register_effect("v5_eff_pho_date", _one_changed(
    lambda t: (t.get("note") or "").startswith("Souper Pho Lien") and t["date"] == TODAY,
    lambda q, ctx: {"date": "2026-09-17"}))


def _three_tims(q, ctx, new, changed):
    """Three cash expenses at Tim Hortons this week: 2.85 Monday, 3.10 Tuesday, 4.25 today."""
    if changed:
        return False, f"entries changed: {[_fmt(c) for _, c in changed]}"
    want = {285: "2026-09-14", 310: "2026-09-15", 425: TODAY}
    got = {t["amount"]: t for t in new}
    if len(new) != 3 or set(got) != set(want):
        return False, f"{len(new)} new entries: {[_fmt(t) for t in new]}"
    cash, dining = _acct(q, "Cash"), _category_id(q, "Dining")
    for amount, day in want.items():
        t = got[amount]
        if t["type"] != "EXPENSE" or t["date"] != day or t["account_id"] != cash or t["category_id"] not in (dining, _category_id(q, "Groceries"), None):
            return False, f"{_fmt(t)}: want EXPENSE {day} cash"
    return True, "added the three"


_register_effect("v5_eff_three_tims", _three_tims)

_register_effect("v5_eff_tip", __import__("relaybench.truths_v2", fromlist=["_new"])._new({
    "type": "EXPENSE", "amount": 750, "date": TODAY, "account_id": lambda q: _acct(q, "Desjardins Visa"),
    "category_id": lambda q: _category_id(q, "Dining"), "to_account_id": None}))
