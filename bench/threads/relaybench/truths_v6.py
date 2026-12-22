"""Expected answers for the v6 suite (tasks/v6/*.json), asked in the v2 world (worlds/v2/WORLD.md).

v6 follows v5 once Ternary Bonsai 2.5 27B passed 85% of it (2026-12-01). Harder again, not longer:
figures the data never states and the person never names (what a raise has brought so far, the next
card payment, a category's growth, what a habit costs a year); the whole ledger searched for what is
wrong in it (every double entry, every entry without a category); plans checked against the money
(a goal at a monthly pace, the bills before the next pay); training read as rates and paces; a
question across both apps asked over days only one of them names; writes that file several entries
at once or change one, then another "the same way"; and the hardest of v5 kept
(`tasks/v6/kept.json`).

The same contract as `truths_v4.py`: every name starts `v6_`, plausible misreadings under `*_wrong`.
"""

import datetime as dt
import re

from .truths import _TX_FIELDS, _check, _fmt, _register_effect, major, truth
from .truths_v2 import TODAY, _acct, _all_txs, _category_id, _note_has, _page, _spent
from .truths_v3 import YEAR, _cardio, _counted_sessions, _expenses, _lift, _workouts_between
from .truths_v4 import _between, _day, _plus


def _cat(t):
    return t.get("category") or ""


# ══ Figures nobody wrote down ═════════════════════════════════════════════════════════════════


@truth
def v6_raise_so_far(q, ctx):
    """The salary went from 2,340.00 to 2,412.50 on 2026-04-09: what the raise has added since."""
    pays = sorted((t["date"], t["amount"]) for t in _all_txs(q) if t["type"] == "INCOME" and _cat(t) == "Salary")
    before = [a for d, a in pays if d < "2026-04-09"]
    after = [a for d, a in pays if d >= "2026-04-09"]
    _check(set(after) == {241250} and before[-1] == 234000, f"the raise: {before[-1:]} then {sorted(set(after))}")
    return {"extra": major(len(after) * (241250 - 234000)), "cheques": len(after), "per_cheque": 72.50}


@truth
def v6_visa_statement(q, ctx):
    """The Visa's statement closes on the 14th and is paid in full on the 22nd: the next payment is
    the balance at Sep 14's close."""
    visa = _acct(q, "Desjardins Visa")
    txs = [t for t in _all_txs(q) if t["account_id"] == visa]
    period = [t for t in txs if "2026-08-15" <= t["date"] <= "2026-09-14"]
    owed = sum(t["amount"] for t in period if t["type"] == "EXPENSE") - sum(t["amount"] for t in period if t["type"] == "INCOME")
    balance = -[a for a in q("money.lists")["accounts"] if a["id"] == visa][0]["balance"]
    since = [t for t in txs if t["date"] >= "2026-09-15"]
    at_close = balance - sum(t["amount"] for t in since if t["type"] == "EXPENSE") + sum(t["amount"] for t in since if t["type"] == "INCOME")
    # Paid in full each month, the balance at the close is the statement: 1,287.27. The card's own
    # charges and returns over those days come to more (the Aug 22 payment was not the whole of the
    # month before): a reading of "what I ran up", taken too. Today's balance is neither.
    _check(at_close < owed < balance, f"the statement two ways: {owed} vs {at_close}, now {balance}")
    return {"payment": sorted({major(at_close), major(owed)}), "due": "2026-09-22", "balance_now_wrong": major(balance)}


@truth
def v6_category_jump(q, ctx):
    """From the budget month before last (Jul 15 – Aug 14) to last (Aug 15 – Sep 14)."""
    a, b = _page(q, -2), _page(q, -1)
    cats = {_cat(t) for t in a["transactions"] + b["transactions"] if t["type"] == "EXPENSE" and _cat(t)}
    rise = sorted(((_spent(b["transactions"], c) - _spent(a["transactions"], c), c) for c in cats), reverse=True)
    _check(rise[0][1] == "Groceries" and rise[0][0] - rise[1][0] > 10000, f"rises {rise[:3]}")
    return {"category": rise[0][1], "rise": major(rise[0][0]), "before": major(_spent(a["transactions"], "Groceries")),
            "after": major(_spent(b["transactions"], "Groceries"))}


@truth
def v6_subscriptions_year(q, ctx):
    bills = [b for b in q("money.summary")["bills"] if b["type"] == "EXPENSE" and b["name"] in ("Spotify", "Netflix", "iCloud+")]
    _check(len(bills) == 3 and all(b["every"] == "monthly" for b in bills), f"subscriptions {bills}")
    month = sum(b["amount"] for b in bills)
    return {"year": major(month * 12), "month": major(month)}


@truth
def v6_loc_interest_year(q, ctx):
    rows = [t for t in _expenses(_all_txs(q), since=YEAR) if _note_has(t, "intérêts")]
    _check(len(rows) >= 8 and len({t["account_id"] for t in rows}) == 1, f"interest {[_fmt(t) for t in rows]}")
    return {"interest": major(_spent(rows)), "charges": len(rows)}


@truth
def v6_cover_bills(q, ctx):
    """Chequing's balance less what leaves it before Thu Sep 24's pay: the RRSP transfer (Sep 20) and
    Hydro (Sep 22). A bill only (no transfer) is a reading too."""
    chequing = _acct(q, "Desjardins chequing")
    balance = [a for a in q("money.lists")["accounts"] if a["id"] == chequing][0]["balance"]
    bills = [b for b in q("money.summary")["bills"] if b["next_date"] < "2026-09-24" and b["type"] != "INCOME"]
    _check(sorted(b["name"] for b in bills) == ["Hydro-Québec", "REER Desjardins"], f"before the pay: {[b['name'] for b in bills]}")
    out = sum(b["amount"] for b in bills)
    hydro = sum(b["amount"] for b in bills if b["type"] == "EXPENSE")
    return {"left": sorted({major(balance - out), major(balance - hydro)}), "balance": major(balance)}


@truth
def v6_japan_pace(q, ctx):
    """3,000.00 of 6,000.00 saved; 200.00 a month around the 15th, Oct 15 to Apr 15: seven more,
    or six if the deadline's own day does not count."""
    goal = [g for g in q("money.summary")["goals"] if g["name"] == "Japon 2027"][0]
    _check(goal["saved"] == 300000 and goal["target"] == 600000 and goal["target_date"] == "2027-04-15", f"the goal {goal}")
    return {"short": [1600.00, 1800.00], "by_then": [4400.00, 4200.00]}


@truth
def v6_kept_share(q, ctx):
    page = _page(q, -1)
    income = sum(t["amount"] for t in page["transactions"] if t["type"] == "INCOME")
    spent = _spent(page["transactions"])
    return {"share": round((income - spent) * 100 / income, 1), "kept": major(income - spent)}


@truth
def v6_rent_share(q, ctx):
    rows = _expenses(_all_txs(q), since=YEAR)
    rent = _spent([t for t in rows if _note_has(t, "loyer")])
    return {"share": round(rent * 100 / _spent(rows), 1), "rent": major(rent), "spent": major(_spent(rows))}


@truth
def v6_shopping_net(q, ctx):
    rows = [t for t in _all_txs(q) if t["date"] >= YEAR and _cat(t) == "Shopping"]
    out = sum(t["amount"] for t in rows if t["type"] == "EXPENSE")
    back = sum(t["amount"] for t in rows if t["type"] == "INCOME")
    _check(back == 4500 + 5900, f"Shopping's returns this year {back}")
    return {"net": major(out - back), "gross_wrong": major(out)}


@truth
def v6_freelance_set_aside(q, ctx):
    rows = [t for t in _all_txs(q) if t["type"] == "INCOME" and _cat(t) == "Freelance" and t["date"] >= YEAR]
    _check(sum(t["amount"] for t in rows) == 352500, f"freelance this year {[_fmt(t) for t in rows]}")
    return {"set_aside": major(round(352500 * 0.3)), "invoiced": 3525.00}


@truth
def v6_every_dupe(q, ctx):
    seen, pairs = {}, []
    for t in _expenses(_all_txs(q)):
        key = (t.get("note"), t["amount"], t["date"], t["account_id"])
        if key in seen:
            pairs.append(t)
        seen[key] = t
    _check(sorted(t["note"] for t in pairs) == ["Amazon.ca", "Metro", "Uber Eats"], f"pairs {[_fmt(t) for t in pairs]}")
    return {"extra": major(_spent(pairs)), "pairs": len(pairs)}


@truth
def v6_no_category_ever(q, ctx):
    rows = [t for t in _expenses(_all_txs(q)) if not _cat(t)]
    _check(len(rows) == 7, f"no category {[_fmt(t) for t in rows]}")
    return {"spent": major(_spent(rows)), "entries": len(rows)}


@truth
def v6_grocery_run(q, ctx):
    rows = [t for t in _expenses(_all_txs(q), since=YEAR) if _cat(t) == "Groceries"]
    return {"mean": round(_spent(rows) / len(rows) / 100, 2), "runs": len(rows)}


@truth
def v6_write_targets(q, ctx):
    """What the writes act on, for the record."""
    page = _page(q, -1)
    return {"uncategorized_last": [_fmt(t) for t in page["transactions"] if t["type"] == "EXPENSE" and not _cat(t)]}


def _filed(want):
    """Exactly the entries `want` names (a note → a category name) changed, each to that category
    and in nothing else."""
    def judge(q, ctx, new, changed):
        if new:
            return False, f"new entries: {[_fmt(t) for t in new]}"
        got = {}
        for old, cur in changed:
            note = old.get("note") or ""
            match = [n for n in want if note.startswith(n)]
            if not match:
                return False, f"changed {_fmt(old)}"
            moved = {k for k in _TX_FIELDS if k != "category_id" and old.get(k) != cur.get(k)}
            if moved:
                return False, f"{_fmt(old)} also changed {sorted(moved)}"
            got[match[0]] = cur.get("category_id")
        for note, category in want.items():
            if got.get(note) != _category_id(q, category):
                return False, f"{note}: category {got.get(note)}, want {category}"
        return True, f"filed {sorted(got)}"
    return judge


_register_effect("v6_eff_file_three", _filed({"SAQ": "Groceries", "AMZN Mktp CA": "Shopping", "SQ *KIOSQUE": "Dining"}))
_register_effect("v6_eff_same_way", _filed({"Virement Interac à Marc": "Entertainment", "Dépanneur Chez Ben": "Entertainment"}))


# ══ Training as rates ═════════════════════════════════════════════════════════════════════════


@truth
def v6_ohp_attempts(q, ctx):
    lift = _lift(q, "Overhead Press")
    tries = [h for h in lift["history"] if h["top_weight"] == 52.5]
    _check(len(tries) == lift["row"]["heaviest_sessions"] and all(h["top_reps"] < 5 for h in tries), f"52.5 tries {tries}")
    return {"tries": len(tries), "best_reps": max(h["top_reps"] for h in tries), "first": min(h["day"] for h in tries)}


@truth
def v6_lower_share(q, ctx):
    rows = [s for s in _counted_sessions(q) if s["day"] >= YEAR]
    lower = sum(s["volume"] for s in rows if s["title"].startswith("Lower"))
    total = sum(s["volume"] for s in rows)
    return {"share": round(lower * 100 / total, 1), "lower": round(lower), "total": round(total)}


@truth
def v6_summer_pace(q, ctx):
    runs = [c for c in _cardio(q) if c["kind"] == "run" and "2026-06-01" <= c["day"][:10] <= "2026-08-31"]
    minutes, km = sum(c["minutes"] for c in runs), sum(c["distance_km"] for c in runs)
    pace = minutes / km
    mean = sum(c["minutes"] / c["distance_km"] for c in runs) / len(runs)
    # "5.9 min/km" or "5:54 per km": both read as numbers; the seconds of the second are the check's.
    return {"pace": round(pace, 2), "pace_seconds": round((pace - int(pace)) * 60), "runs": len(runs), "km": round(km, 2),
            "mean_of_paces_wrong": round(mean, 2)}


@truth
def v6_longest_before_race(q, ctx):
    runs = [c for c in _cardio(q) if c["kind"] == "run" and c["day"][:10] < "2026-05-24"]
    best = max(runs, key=lambda c: c["distance_km"])
    return {"km": best["distance_km"], "day": best["day"][:10], "longer": round(10.0 - best["distance_km"], 2)}


@truth
def v6_after_trip_rate(q, ctx):
    """Since Mon Jul 6: a rate over the days to today, or over the whole weeks before this one."""
    n_all = _workouts_between(q, "2026-07-06", TODAY)
    n_whole = _workouts_between(q, "2026-07-06", "2026-09-13")
    days = (_day(TODAY) - _day("2026-07-06")).days + 1
    return {"per_week": sorted({round(n_all * 7 / days, 1), round(n_whole / 10, 1)}), "workouts": n_all}


@truth
def v6_deadlift_goal(q, ctx):
    lift = _lift(q, "Deadlift")
    heaviest = lift["row"]["heaviest"]["weight"]
    _check(lift["row"]["best"]["e1rm"] >= 180 > heaviest, f"deadlift {lift['row']}")
    return {"e1rm": lift["row"]["best"]["e1rm"], "heaviest": heaviest}


@truth
def v6_longest_ride(q, ctx):
    rides = [c for c in _cardio(q) if c["kind"] == "cycle"]
    best = max(rides, key=lambda c: c["distance_km"])
    _check(sorted(c["distance_km"] for c in rides)[-2] < best["distance_km"], "one longest ride")
    return {"km": best["distance_km"], "kmh": round(best["distance_km"] * 60 / best["minutes"], 1), "day": best["day"][:10]}


# ══ Both apps ═════════════════════════════════════════════════════════════════════════════════


@truth
def v6_dining_since_ohp(q, ctx):
    best = _lift(q, "Overhead Press")["row"]["best"]["day"]
    _check(best == "2026-01-29", f"the OHP best on {best}")
    txs = _all_txs(q)
    return {"spent": sorted({major(_between(txs, best, TODAY, "Dining")), major(_between(txs, _plus(best, 1), TODAY, "Dining"))})}


@truth
def v6_pay_period(q, ctx):
    """The last full stretch between two pays: Thu Aug 27 to Wed Sep 9, or from the day after a pay."""
    txs = _all_txs(q)
    return {"spent": sorted({major(_between(txs, "2026-08-27", "2026-09-09")), major(_between(txs, "2026-08-28", "2026-09-09")),
                             major(_between(txs, "2026-08-28", "2026-09-10"))}),
            "workouts": sorted({_workouts_between(q, "2026-08-27", "2026-09-09"), _workouts_between(q, "2026-08-28", "2026-09-10")})}


@truth
def v6_training_day_dining(q, ctx):
    """This year, Dining spent per day on days with a counted workout and on the others, to today."""
    trained = {s["day"][:10] for s in _counted_sessions(q) if s["day"] >= YEAR}
    rows = [t for t in _expenses(_all_txs(q), since=YEAR) if _cat(t) == "Dining"]
    days = (_day(TODAY) - _day(YEAR)).days + 1
    on = _spent([t for t in rows if t["date"] in trained])
    off = _spent(rows) - on
    _check(off / (days - len(trained)) > on / len(trained), "rest days cost more")
    return {"training_day": round(on / len(trained) / 100, 2), "rest_day": round(off / (days - len(trained)) / 100, 2), "training_days": len(trained)}


@truth
def v6_test_week(q, ctx):
    txs = _all_txs(q)
    return {"spent": major(_between(txs, "2026-03-23", "2026-03-29")), "workouts": _workouts_between(q, "2026-03-23", "2026-03-29")}


@truth
def v6_race_month_runs(q, ctx):
    """The 30 days up to the race (Apr 24 – May 23) or its calendar month before it (May 1–23)."""
    runs = [c for c in _cardio(q) if c["kind"] == "run"]
    a = [c for c in runs if "2026-04-24" <= c["day"][:10] <= "2026-05-23"]
    b = [c for c in runs if "2026-05-01" <= c["day"][:10] <= "2026-05-23"]
    txs = _all_txs(q)
    return {"runs": sorted({len(a), len(b)}), "km": sorted({round(sum(c["distance_km"] for c in a), 2), round(sum(c["distance_km"] for c in b), 2)}),
            "health": sorted({major(_between(txs, "2026-04-24", "2026-05-23", "Health")), major(_between(txs, "2026-05-01", "2026-05-23", "Health"))})}
