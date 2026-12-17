#!/usr/bin/env python3
"""What agents' tool calls cost in the field, read from Claude Code's own session transcripts.

For every tool call in the transcripts changed in the last N days: how long the answer took
(the result's timestamp minus the call's, counted only for the last call of a message: an earlier
call's clock also runs while the model writes the rest of that message), how many bytes of text
came back, and whether it was an error. Shell commands are also grouped by what they run. Prints per-tool rows (calls, errors, wait p50/p95/total, bytes p50/p95/total) and, per
session, the context a session starts with. Nothing but names of tools and numbers leaves the
transcripts: no arguments, no results.

    scripts/perf/agent-tools.py [--days 21] [--project RelayV4] [--match relay] [--top 40] [--json FILE]
"""
import argparse, collections, datetime, json, os, re, statistics, sys, time
from pathlib import Path

ROOT = Path.home() / ".claude" / "projects"


def ts(s):
    try:
        return datetime.datetime.fromisoformat(s.replace("Z", "+00:00")).timestamp()
    except Exception:
        return None


def pct(v, p):
    if not v:
        return 0
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p))]


SKIP = re.compile(r"^(cd\s+\S+\s*(&&|;)\s*|\w+=\S+\s+|timeout\s+\S+\s+|sudo\s+|time\s+|nice\s+(-n\s*\d+\s+)?)+")
TWO = {"cargo", "git", "gh", "adb", "npm", "npx", "docker", "systemctl", "uv", "pip"}


def bucket(block):
    cmd = ((block.get("input") or {}).get("command") or "").strip()
    cmd = SKIP.sub("", cmd)
    w = cmd.split()
    if not w:
        return "(empty)"
    head = w[0].rsplit("/", 1)[-1].strip('"\'')
    if head in ("$RELAY_BIN", "relay") or "RELAY_BIN" in w[0]:
        return "relay " + (w[1] if len(w) > 1 else "")
    if head.startswith("gradlew"):
        return "gradlew"
    if head in TWO and len(w) > 1:
        return head + " " + w[1]
    return head


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--days", type=float, default=21)
    ap.add_argument("--match", default="")
    ap.add_argument("--top", type=int, default=40)
    ap.add_argument("--json", default="")
    ap.add_argument("--project", default="", help="only transcripts whose folder name holds this")
    a = ap.parse_args()
    cut = time.time() - a.days * 86400
    files = [p for p in ROOT.rglob("*.jsonl") if p.stat().st_mtime >= cut and a.project in str(p.relative_to(ROOT))]
    tools = collections.defaultdict(lambda: {"n": 0, "err": 0, "wait": [], "bytes": []})
    starts, outs, sessions = [], 0, 0
    shell = collections.defaultdict(lambda: {"n": 0, "wait": []})
    err_kinds = collections.Counter()
    for f in files:
        pending, first, seen, last = {}, None, set(), {}
        try:
            fh = open(f, errors="replace")
        except OSError:
            continue
        for line in fh:
            if '"tool_use"' not in line and '"tool_result"' not in line and '"usage"' not in line:
                continue
            try:
                r = json.loads(line)
            except Exception:
                continue
            m = r.get("message") or {}
            c = m.get("content")
            t = ts(r.get("timestamp", ""))
            if r.get("type") == "assistant":
                u = m.get("usage")
                if u and m.get("id") not in seen:
                    seen.add(m.get("id"))
                    ctx = u.get("input_tokens", 0) + u.get("cache_read_input_tokens", 0) + u.get("cache_creation_input_tokens", 0)
                    if first is None:
                        first = ctx
                    outs += u.get("output_tokens", 0)
                if isinstance(c, list):
                    for b in c:
                        if b.get("type") == "tool_use":
                            pending[b["id"]] = (b.get("name", "?"), t, m.get("id"), bucket(b) if b.get("name") == "Bash" else None)
                            last[m.get("id")] = b["id"]
            elif r.get("type") == "user" and isinstance(c, list):
                for b in c:
                    if b.get("type") != "tool_result":
                        continue
                    name, t0, mid, bk = pending.pop(b.get("tool_use_id"), ("?", None, None, None))
                    clean = last.get(mid) == b.get("tool_use_id")
                    body, n, text = b.get("content"), 0, ""
                    if isinstance(body, str):
                        n, text = len(body), body[:400]
                    elif isinstance(body, list):
                        for x in body:
                            if x.get("type") == "text":
                                n += len(x.get("text", ""))
                                text = text or x.get("text", "")[:400]
                    d = tools[name]
                    d["n"] += 1
                    d["bytes"].append(n)
                    if clean and t and t0 and 0 <= t - t0 < 3600:
                        d["wait"].append(t - t0)
                        if bk:
                            shell[bk]["wait"].append(t - t0)
                    if bk:
                        shell[bk]["n"] += 1
                    if b.get("is_error"):
                        d["err"] += 1
                        low = text.lower()
                        kind = ("guardrail" if "guardrail" in low else "hook" if "hook" in low else
                                "design." if "design." in low else "denied" if "denied" in low or "permission" in low else "other")
                        err_kinds[(name, kind)] += 1
        if first is not None:
            starts.append(first)
            sessions += 1
    rows = []
    for name, d in tools.items():
        if a.match and a.match not in name:
            continue
        rows.append({"tool": name, "calls": d["n"], "errors": d["err"],
                     "wait_p50_s": round(pct(d["wait"], 0.5), 2), "wait_p95_s": round(pct(d["wait"], 0.95), 2),
                     "wait_total_min": round(sum(d["wait"]) / 60, 1),
                     "bytes_p50": pct(d["bytes"], 0.5), "bytes_p95": pct(d["bytes"], 0.95),
                     "bytes_total_kb": round(sum(d["bytes"]) / 1024)})
    print(f"{len(files)} transcripts, {sessions} with turns, {a.days:g} days; output tokens {outs:,}")
    if starts:
        print(f"context at a session's first turn: p50 {int(statistics.median(starts)):,}  p95 {pct(starts, 0.95):,} tokens")
    for key, title in (("bytes_total_kb", "by text returned"), ("wait_total_min", "by time waited"), ("errors", "by errors")):
        print(f"\n== {title}")
        print(f"{'tool':46s} {'calls':>6s} {'err':>5s} {'p50 s':>7s} {'p95 s':>7s} {'min':>7s} {'p50 B':>8s} {'p95 B':>8s} {'KB':>8s}")
        for r in sorted(rows, key=lambda r: -r[key])[: a.top]:
            print(f"{r['tool'][:46]:46s} {r['calls']:6d} {r['errors']:5d} {r['wait_p50_s']:7.2f} {r['wait_p95_s']:7.2f} "
                  f"{r['wait_total_min']:7.1f} {r['bytes_p50']:8d} {r['bytes_p95']:8d} {r['bytes_total_kb']:8d}")
    print("\n== shell commands by time waited")
    print(f"{'runs':24s} {'calls':>6s} {'p50 s':>7s} {'p95 s':>7s} {'hours':>7s}")
    for k, d in sorted(shell.items(), key=lambda kv: -sum(kv[1]["wait"]))[:28]:
        print(f"{k[:24]:24s} {d['n']:6d} {pct(d['wait'], 0.5):7.2f} {pct(d['wait'], 0.95):7.2f} {sum(d['wait']) / 3600:7.1f}")
    print("\n== error kinds")
    for (name, kind), n in err_kinds.most_common(25):
        if not a.match or a.match in name:
            print(f"{n:5d} {kind:10s} {name}")
    if a.json:
        Path(a.json).write_text(json.dumps(rows, indent=1))


if __name__ == "__main__":
    main()
