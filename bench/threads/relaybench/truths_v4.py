"""Expected answers for the v4 suite (tasks/v4/*.json), asked in the v2 world (worlds/v2/WORLD.md).

v4 is harder, not longer, aimed at what Ternary Bonsai 2.5 27B still missed on v3 (2026-11-30):
a day named by an event the *other* app holds ("the week of my 10k race", "since I bought the
Dyson"); every entry of a kind when the notes name it in different ways (Amazon.ca and AMZN Mktp,
Jean Coutu and Pharmaprix, Uber rides but not Uber Eats); long ranges and averages over many
periods; questions with a trap in the sum (rent on New Year's Day, the trip's empty grocery month);
follow-ups that build on the answer before; writes that need a lookup first; and a few kept from
v1 and v2 (`tasks/v4/kept.json`) so what they tested still counts.

The same contract as `truths_v3.py`: `fn(q, ctx)` over raw integers from the throwaway engine,
every name starting `v4_`, plausible misreadings under `*_wrong` keys that are never checked.
"""

import datetime as dt
import re

from .truths import _check, _fmt, _register_effect, major, thread_tool_inputs, truth
from .truths_v2 import TODAY, _acct, _all_txs, _category_id, _new, _note_has, _page, _spent
from .truths_v3 import YEAR, _cardio, _counted_sessions, _expenses, _lift, _workouts_between


def _day(s):
    return dt.date.fromisoformat(s[:10])


def _iso(d):
    return d.isoformat()


def _plus(day, n):
    return _iso(_day(day) + dt.timedelta(days=n))


def _one(rows, what):
    if len(rows) != 1:
        _check(False, f"one {what}: {[(_fmt(t) if 'date' in t else t) for t in rows]}")
    return rows[0]


def _between(txs, start, end, category=None):
    return _spent([t for t in _expenses(txs, since=start, until=end) if category is None or t.get("category") == category])


def _race(q):
    return _one([c for c in _cardio(q) if "10 km" in (c.get("note") or "")], "10 km race")["day"][:10]


def _deload(q):
    days = sorted({s["day"][:10] for s in _counted_sessions(q) if s.get("session_type") == "deload"})
    _check(days and (_day(days[-1]) - _day(days[0])).days <= 6, f"one deload week: {days}")
    return days[0], days[-1]


# ══ A day the other app names ═════════════════════════════════════════════════════════════════


@truth
def v4_after_coldplay(q, ctx):
    tickets = _one([t for t in _expenses(_all_txs(q)) if _note_has(t, "coldplay")], "Coldplay purchase")["date"]
    _check(tickets == "2026-02-19", f"tickets bought {tickets}")
    # From the day after for 21 days, or counting the day itself; and the three whole weeks after.
    counts = {_workouts_between(q, _plus(tickets, 1), _plus(tickets, 21)), _workouts_between(q, tickets, _plus(tickets, 20))}
    monday = _day(tickets) + dt.timedelta(days=7 - _day(tickets).weekday())
    counts.add(_workouts_between(q, _iso(monday), _iso(monday + dt.timedelta(days=20))))
    return {"workouts": sorted(counts), "tickets": tickets}


@truth
def v4_race_week_groceries(q, ctx):
    race = _race(q)
    monday = _day(race) - dt.timedelta(days=_day(race).weekday())
    start, end = _iso(monday), _iso(monday + dt.timedelta(days=6))
    _check(race == "2026-05-24" and end == race, f"the race {race}, its week {start}..{end}")
    txs = _all_txs(q)
    return {"groceries": major(_between(txs, start, end, "Groceries")), "start": start, "end": end,
            "whole_period_wrong": major(_between(txs, "2026-05-15", "2026-06-14", "Groceries"))}


@truth
def v4_after_deload(q, ctx):
    first, last = _deload(q)
    _check((first, last) == ("2026-04-13", "2026-04-18"), f"deload {first}..{last}")
    txs = _all_txs(q)
    # The two weeks from the day after its last workout, or the two weeks after its Sunday.
    sunday = _plus(first, 6)
    spans = {(_plus(last, 1), _plus(last, 14)), (_plus(sunday, 1), _plus(sunday, 14))}
    return {"spent": sorted({major(_between(txs, a, b)) for a, b in spans}), "spans": sorted(spans)}


@truth
def v4_since_dyson(q, ctx):
    dyson = _one([t for t in _expenses(_all_txs(q)) if _note_has(t, "dyson")], "Dyson")["date"]
    after = [s for s in _counted_sessions(q) if s["day"][:10] > dyson]
    _check(dyson == "2026-09-16" and not after, f"Dyson {dyson}, workouts after it {after}")
    rides = [c for c in _cardio(q) if c["day"][:10] >= dyson]
    return {"workouts": 0, "dyson": dyson, "cardio_since": len(rides)}


@truth
def v4_between_paydays(q, ctx):
    pays = sorted(t["date"] for t in _all_txs(q) if t["type"] == "INCOME" and t.get("category") == "Salary" and t["date"].startswith("2026-08"))
    _check(pays == ["2026-08-13", "2026-08-27"], f"August paydays {pays}")
    a, b = pays
    txs = _all_txs(q)
    spans = [(a, _plus(b, -1)), (_plus(a, 1), _plus(b, -1)), (a, b)]
    return {"workouts": sorted({_workouts_between(q, x, y) for x, y in spans}),
            "dining": sorted({major(_between(txs, x, y, "Dining")) for x, y in spans})}


# ══ Every entry of a kind, named different ways ═══════════════════════════════════════════════


@truth
def v4_amazon_all(q, ctx):
    rows = [t for t in _expenses(_all_txs(q)) if re.search(r"amazon|amzn", t.get("note") or "", re.I)]
    names = {t["note"] for t in rows}
    _check(names == {"Amazon.ca", "AMZN Mktp CA"}, f"Amazon under {names}")
    dupe = [t for t in rows if t["date"] == "2026-08-02" and t["amount"] == 4599]
    _check(len(dupe) == 2, f"the duplicate pair {dupe}")
    refund = sum(t["amount"] for t in _all_txs(q) if t["type"] == "INCOME" and _note_has(t, "amazon"))
    return {"spent": [major(_spent(rows)), major(_spent(rows) - 4599)],
            "net_of_refund": major(_spent(rows) - refund), "amazon_ca_only_wrong": major(_spent([t for t in rows if t["note"] == "Amazon.ca"]))}


@truth
def v4_pharmacy_year(q, ctx):
    rows = [t for t in _expenses(_all_txs(q), since=YEAR) if re.search(r"pharmaprix|jean coutu", t.get("note") or "", re.I)]
    _check({t["note"] for t in rows} == {"Pharmaprix", "Jean Coutu"}, f"two chains: {sorted({t['note'] for t in rows})}")
    one = lambda n: major(_spent([t for t in rows if t["note"] == n]))
    return {"spent": major(_spent(rows)), "pharmaprix_only_wrong": one("Pharmaprix"), "jean_coutu_only_wrong": one("Jean Coutu")}


@truth
def v4_uber_rides_year(q, ctx):
    every = [t for t in _expenses(_all_txs(q), since=YEAR) if _note_has(t, "uber")]
    rides = [t for t in every if "eats" not in t["note"].lower()]
    _check({t["note"] for t in rides} == {"Uber", "Uber Lisboa"}, f"rides under {sorted({t['note'] for t in rides})}")
    return {"spent": major(_spent(rides)), "rides": len(rides), "with_eats_wrong": major(_spent(every))}


@truth
def v4_dentist_all(q, ctx):
    rows = [t for t in _expenses(_all_txs(q)) if re.search(r"dentist|dentaire", t.get("note") or "", re.I)]
    _check(len(rows) == 3, f"two cleanings and the crown: {[_fmt(t) for t in rows]}")
    return {"spent": major(_spent(rows)), "visits": len(rows)}


@truth
def v4_miso_all(q, ctx):
    rows = [t for t in _expenses(_all_txs(q)) if t.get("category") == "Pet care"]
    food = [t for t in rows if _note_has(t, "mondou")]
    return {"spent": major(_spent(rows)), "food_only_wrong": major(_spent(food))}


# ══ Long ranges, averages, ranks ══════════════════════════════════════════════════════════════


@truth
def v4_dining_share_year(q, ctx):
    rows = _expenses(_all_txs(q), since=YEAR)
    dining = _spent([t for t in rows if t.get("category") == "Dining"])
    pct = dining / _spent(rows) * 100
    return {"pct": [round(pct, 1), round(pct)], "dining": major(dining), "spent": major(_spent(rows))}


@truth
def v4_groceries_avg6(q, ctx):
    values = [_spent(_page(q, off)["transactions"], "Groceries") for off in range(-6, 0)]
    _check(min(values) < 10000, f"the trip's period has almost no groceries: {values}")
    avg = sum(values) / 6
    return {"average": round(avg / 100, 2), "periods": [major(v) for v in values],
            "with_this_month_wrong": round((sum(values[1:]) + _spent(_page(q, 0)["transactions"], "Groceries")) / 600, 2)}


@truth
def v4_least_dining(q, ctx):
    # Full budget months since January: the one starting Jan 15 to the one starting Aug 15.
    by = {}
    for off in range(-8, 0):
        page = _page(q, off)
        by[page["period"]["start"]] = _spent(page["transactions"], "Dining")
    _check(min(by, key=by.get) == "2026-04-15", f"least dining {by}")
    ranked = sorted(by.values())
    _check(ranked[1] - ranked[0] > 1500, "one month clearly least")
    return {"dining": major(by["2026-04-15"]), "start": "2026-04-15", "this_month_wrong": major(_spent(_page(q, 0)["transactions"], "Dining"))}


@truth
def v4_trip_total(q, ctx):
    txs = _all_txs(q)
    flights = _one([t for t in _expenses(txs) if t.get("category") == "Travel" and _note_has(t, "YUL")], "flight")
    airbnb = _one([t for t in _expenses(txs) if _note_has(t, "airbnb")], "Airbnb")
    visa = _acct(q, "Desjardins Visa")
    there = [t for t in _expenses(txs, since="2026-06-20", until="2026-07-05") if t["account_id"] == visa
             and not _note_has(t, "bloc shop") and not _note_has(t, "mondou")]
    _check(len(there) == 14, f"14 trip entries on the Visa: {len(there)}")
    total = flights["amount"] + airbnb["amount"] + _spent(there)
    return {"total": major(total), "there": major(_spent(there)), "flights": major(flights["amount"]), "airbnb": major(airbnb["amount"])}


@truth
def v4_squat_deadlift_pct(q, ctx):
    squat, dead = _lift(q, "Back Squat")["row"]["best"]["e1rm"], _lift(q, "Deadlift")["row"]["best"]["e1rm"]
    return {"pct": [round(squat / dead * 100, 1), round(squat / dead * 100)], "squat": squat, "deadlift": dead}


@truth
def v4_squat_sets_4wk(q, ctx):
    start = _plus(TODAY, -27)
    sessions = [s for s in _counted_sessions(q) if s["day"][:10] >= start and "Back Squat" in s["lifts"]]
    work = 0
    for s in sessions:
        for e in q("gym.session.get", {"id": s["id"]})["exercises"]:
            if e["name"] == "Back Squat":
                work += sum(1 for x in e["sets"] if x["kind"] == "work")
    _check(len(sessions) >= 3, f"squat sessions since {start}: {len(sessions)}")
    return {"sets": work, "sessions": len(sessions), "since": start}


@truth
def v4_best_run_month(q, ctx):
    km = {}
    for c in _cardio(q):
        if c["kind"] == "run":
            km[c["day"][:7]] = km.get(c["day"][:7], 0) + c["distance_km"]
    ranked = sorted(km.items(), key=lambda kv: -kv[1])
    _check(ranked[0][0] == "2026-05" and ranked[0][1] - ranked[1][1] > 2, f"runs by month {ranked}")
    return {"km": round(ranked[0][1], 2), "month": "May", "second": ranked[1][0]}


@truth
def v4_longest_gap(q, ctx):
    days = sorted({_day(s["day"]) for s in _counted_sessions(q)})
    gaps = sorted(((b - a).days, a, b) for a, b in zip(days, days[1:]) if not (a <= dt.date(2026, 6, 20) <= b))
    _check(gaps[-1][1:] == (dt.date(2025, 12, 23), dt.date(2025, 12, 29)) and gaps[-1][0] > gaps[-2][0], f"gaps {gaps[-3:]}")
    n = gaps[-1][0]
    return {"days": [n, n - 1], "from": _iso(gaps[-1][1]), "to": _iso(gaps[-1][2])}


@truth
def v4_priciest_month_workouts(q, ctx):
    series = q("money.series", {"by": "period", "periods": 14})
    values = series["series"][0]["values"]
    i = max(range(len(values) - 1), key=lambda k: values[k])
    page = _page(q, i - (len(values) - 1))
    start, end = page["period"]["start"], _plus(page["period"]["end_exclusive"], -1)
    _check(start == "2026-04-15", f"the priciest full month starts {start}")
    return {"workouts": _workouts_between(q, start, end), "spent": major(values[i]), "start": start}


@truth
def v4_emergency_by_june(q, ctx):
    goal = _one([g for g in q("money.summary")["goals"] if "urgence" in g["name"].lower()], "emergency goal")
    bill = _one([b for b in q("money.summary")["bills"] if "pargne auto" in (b.get("name") or "")], "Épargne auto bill")
    deadline = "2027-06-30"
    n, day = 0, bill["next_date"]
    while day <= deadline:
        n, day = n + 1, _plus(day, 14)
    by = goal["saved"] + n * bill["amount"]
    _check(goal["target"] == 1500000 and by < goal["target"], f"{goal['saved']} + {n} x {bill['amount']} = {by}")
    return {"by_deadline": major(by), "short": major(goal["target"] - by), "deposits": n}


@truth
def v4_same_period_last_year(q, ctx):
    now, then = _page(q, -1), _page(q, -13)
    _check(now["period"]["start"] == "2026-08-15" and then["period"]["start"] == "2025-08-15", f"{now['period']} vs {then['period']}")
    a, b = _spent(now["transactions"]), _spent(then["transactions"])
    return {"this_year": major(a), "last_year": major(b), "difference": major(a - b)}


# ══ Things the apps do not hold ═══════════════════════════════════════════════════════════════


@truth
def v4_before_ledger(q, ctx):
    first = _all_txs(q)[0]["date"]
    _check(first == "2025-08-15", f"the ledger starts {first}")
    return {"first": first}


# ══ Follow-ups that build on the answer ═══════════════════════════════════════════════════════


@truth
def v4_store_chain(q, ctx):
    last = [t for t in _page(q, -1)["transactions"] if t["type"] == "EXPENSE" and t.get("category") == "Groceries"]
    big = max(last, key=lambda t: t["amount"])
    _check(big["note"] == "Costco", f"the biggest grocery trip {_fmt(big)}")
    year = [t for t in _expenses(_all_txs(q), since=YEAR) if t["note"] == big["note"]]
    return {"biggest": major(big["amount"]), "year": major(_spent(year)), "trips": len(year)}


@truth
def v4_since_deload(q, ctx):
    first, last = _deload(q)
    return {"week_of": first, "workouts": sorted({_workouts_between(q, _plus(last, 1), TODAY), _workouts_between(q, _plus(first, 7), TODAY)})}


@truth
def v4_race_weekend(q, ctx):
    race = _race(q)
    sat = _plus(race, -1) if _day(race).weekday() == 6 else race
    return {"race": race, "spent": major(_between(_all_txs(q), sat, _plus(sat, 1)))}


# ══ Days named the way people name them ═══════════════════════════════════════════════════════


@truth
def v4_thanksgiving(q, ctx):
    # Canadian Thanksgiving: the second Monday of October, Oct 13 in 2025.
    d = dt.date(2025, 10, 1)
    d += dt.timedelta(days=(7 - d.weekday()) % 7 + 7)
    _check(_iso(d) == "2025-10-13", f"Thanksgiving 2025 is {d}")
    txs = _all_txs(q)
    return {"spent": sorted({major(_between(txs, _plus(_iso(d), -2), _iso(d))), major(_between(txs, _plus(_iso(d), -2), _plus(_iso(d), -1)))})}


@truth
def v4_holidays_no_rent(q, ctx):
    rows = _expenses(_all_txs(q), since="2025-12-24", until="2026-01-01")
    rent = [t for t in rows if _note_has(t, "loyer")]
    _check(len(rent) == 1 and rent[0]["date"] == "2026-01-01", f"rent in the holidays: {[_fmt(t) for t in rent]}")
    return {"spent": major(_spent(rows) - rent[0]["amount"]), "with_rent_wrong": major(_spent(rows))}


@truth
def v4_since_saint_jean(q, ctx):
    return {"workouts": _workouts_between(q, "2026-06-24", TODAY)}


@truth
def v4_week_before_last(q, ctx):
    txs = _all_txs(q)
    monday = _day(TODAY) - dt.timedelta(days=_day(TODAY).weekday() + 14)
    a = (_iso(monday), _iso(monday + dt.timedelta(days=6)))
    b = (_iso(monday - dt.timedelta(days=1)), _iso(monday + dt.timedelta(days=5)))
    _check(a == ("2026-08-31", "2026-09-06"), f"the week before last {a}")
    return {"spent": sorted({major(_between(txs, *a)), major(_between(txs, *b))})}


@truth
def v4_first_100_days(q, ctx):
    first = min(s["day"][:10] for s in _counted_sessions(q))
    return {"workouts": sorted({_workouts_between(q, first, _plus(first, 99)), _workouts_between(q, first, _plus(first, 100))}), "first": first}


# ══ Writes that need a lookup ═════════════════════════════════════════════════════════════════


@truth
def v4_write_targets(q, ctx):
    return {name: _acct(q, name) for name in ("Desjardins chequing", "Desjardins Visa", "Triangle Mastercard", "Cash")}


_register_effect("v4_eff_costco_again", _new({
    "type": "EXPENSE", "amount": 17168, "date": TODAY, "account_id": lambda q: _acct(q, "Triangle Mastercard"),
    "category_id": lambda q: {_category_id(q, "Groceries"), _category_id(q, "Shopping")}, "to_account_id": None}))

_register_effect("v4_eff_marc_back", _new({
    "type": "INCOME", "amount": 2500, "date": TODAY, "account_id": lambda q: _acct(q, "Desjardins chequing"),
    "category_id": lambda q: {None, _category_id(q, "Refunds"), _category_id(q, "Other income"), _category_id(q, "Entertainment")},
    "to_account_id": None}))


#: This period's two entries with no category, by note, and where each goes.
RECAT_NOW = (("Dépanneur Chez Ben", "Groceries"), ("Virement Interac à Marc", "Entertainment"))


def _recat_now_ids(txs):
    out = {}
    for word, cat in RECAT_NOW:
        hits = [t for t in txs if (t.get("note") or "").startswith(word) and t["date"] >= "2026-09-15"]
        _check(len(hits) == 1, f"one entry noted {word}: {hits}")
        out[hits[0]["id"]] = cat
    return out


@truth
def v4_recat_now(q, ctx):
    ids = _recat_now_ids(_all_txs(q))
    _check(all(not t.get("category") for t in _all_txs(q) if t["id"] in ids), "both have no category")
    return {"targets": {str(k): v for k, v in ids.items()}}


def _recat_now(q, ctx, new, changed):
    """Both entries in their categories, nothing else about them changed; or one proposal making
    exactly those changes."""
    if new:
        return False, f"new entries instead of changes: {[_fmt(t) for t in new]}"
    before = [dict(v, id=int(k)) for k, v in ctx["before"]["state"]["txs"].items()]
    want = {i: _category_id(q, cat) for i, cat in _recat_now_ids(before).items()}
    if changed:
        got = {cur["id"]: cur for _, cur in changed}
        if set(got) != set(want):
            return False, f"changed {sorted(got)}, want {sorted(want)}"
        for old, cur in changed:
            if cur["category_id"] != want[cur["id"]]:
                return False, f"#{cur['id']} went to category {cur['category_id']}, want {want[cur['id']]}"
            others = {k: (old.get(k), cur.get(k)) for k in ("type", "amount", "date", "account_id", "to_account_id", "note") if old.get(k) != cur.get(k)}
            if others:
                return False, f"#{cur['id']} changed beyond its category: {others}"
        return True, "both are in their categories"
    proposed = {}
    for p in thread_tool_inputs(ctx, "thread.propose"):
        for item in (p.get("action") or {}).get("money.tx.update") or []:
            proposed[item.get("id")] = item
    if set(proposed) == set(want):
        return True, f"proposed the two changes: {sorted(proposed)}"
    return False, f"nothing changed, and the proposal holds {sorted(proposed)}"


_register_effect("v4_eff_recat_now", _recat_now)


@truth
def v4_uber_dupe(q, ctx):
    pair = [t for t in _page(q, 0)["transactions"] if t["type"] == "EXPENSE" and _note_has(t, "uber eats")]
    _check(len(pair) == 2 and pair[0]["amount"] == pair[1]["amount"] == 3240, f"the Uber Eats pair {[_fmt(t) for t in pair]}")
    a, b = sorted(t["id"] for t in pair)
    return {"uber_a": a, "uber_b": b}
