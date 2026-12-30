#!/usr/bin/env python3
"""cost.py [a git revision] [-v]: what an agent has to read of the guide for a usual job, in tokens (letters / 4: roughly).
Beside a revision (its topics as they stood there) each job shows both and how much less it is now; -v names each topic's share, --deep counts every deeper page too.
The jobs' topics are those makers opened: 17 of them after photographs (rounds 4 to 6, their calls counted), fifteen newcomers of c/cloud/23 to 25
for the rest. `clay+` is a topic with its deeper page (`clay more`): counted where the job needs it. By the command line an agent reads `usage` too; by MCP the list of tools instead, in every
session, whatever the job. LIMIT holds the sum, WHOLE all topics: a change that makes it longer than that ends 1 (names.sh runs it): cut something, or raise it and say why."""
import os, re, subprocess, sys
HERE = os.path.dirname(os.path.realpath(__file__))
JOBS = {
    "a statue after a photo": "start core photo clay sculpt forms adopt textures materials review",
    "a helmet after photos": "start core photo review adopt textures materials armour clay",
    "a sculpted thing, no photo": "start core clay sculpt forms textures review",
    "a mesh of one's own": "start python look adopt textures materials review",
    "a prop of parts": "start core solids modelling forge sculpt textures materials render review checks",
    "a weapon": "start core weapons forge textures render",
    "a dressed person who moves": "start core person figures cloth hair textures clips acting render",
    "an animal with fur": "start core beasts hair textures clips acting render",
    "a building": "start core rooms generators solids covers textures render",
    "a plant or tree": "start core generators textures materials covers render",
    "a place": "start core places generators covers sky water render",
    "a move for a body": "start core clips acting moves",
}
LIMIT, WHOLE = 83300, 50000                                         # tokens, all jobs together, and all topics: just over what they read at the end of 30 Dec
def text(name, rev):
    if not rev: return open(os.path.join(HERE, name), encoding="utf-8").read()
    r = subprocess.run(["git", "show", f"{rev}:./{name}"], cwd=HERE, capture_output=True, text=True)
    return r.stdout if not r.returncode else ""
def pages(name, rev):
    """A topic's first page, and its deeper one (told.c cuts them the same way)."""
    t = text(name + ".txt", rev); at = re.search(r'^More: art_spec\("\w+ more"\).*\n?', t, re.M)
    return (t[:at.end()], t[at.end():]) if at else (t, "")
def cost(job, rev):
    """A `+` stands for the deeper page; a revision without one had it all in the first, and one without `beasts` had them in figures."""
    out = {}
    if rev and not text("beasts.txt", rev): job = job.replace("beasts", "figures")
    for w in job.split():
        a, b = pages(w.rstrip("+"), rev)
        out[w] = len(a) + (len(b) if w.endswith("+") else 0)
    return out
def main():
    rev = next((a for a in sys.argv[1:] if not a.startswith("-")), None); every = "-v" in sys.argv
    say = lambda n: f"{n / 4:7.0f}"
    total = [0, 0]; deep = "--deep" in sys.argv
    if rev: print(f"{'letters / 4':30}{rev[:9]:>9}{'now':>9}{'less':>7}")
    for job, topics in JOBS.items():
        now = cost("+ ".join(topics.split()) + "+" if deep else topics, None); n = sum(now.values()); was = cost(topics, rev) if rev else {}; w = sum(was.values()); total[0] += w; total[1] += n
        print(f"{job:30}" + (f"{say(w):>9}{say(n):>9}{100 - 100 * n / w:6.0f}%" if rev else f"{say(n):>9}"))
        if every: print("    " + ", ".join((f"{k} {was.get(k, 0) // 4} > " if rev else k + " ") + f"{v // 4}" for k, v in now.items()))
    line = lambda what, name: print(f"{what:30}" + (f"{say(len(text(name, rev))):>9}{say(len(text(name, None))):>9}{100 - 100 * len(text(name, None)) / len(text(name, rev)):6.0f}%" if rev else f"{say(len(text(name, None))):>9}"))
    line("+ command line: usage", "usage.txt"); line("+ or MCP: the tools", "tools.json")
    files = [f for f in sorted(os.listdir(HERE)) if f.endswith(".txt") and f not in ("topics.txt", "usage.txt", "ways.txt")]
    print(f"{'all topics':30}" + (f"{say(sum(len(text(f, rev)) for f in files)):>9}" if rev else "") + f"{say(sum(len(text(f, None)) for f in files)):>9}")
    whole = sum(len(text(f, None)) for f in files) // 4
    if whole > WHOLE: print(f"cost.py: all topics are {whole} tokens, the limit is {WHOLE}: pay for what is new by shortening what is told of ready-made things"); return 1
    if not deep and total[1] / 4 > LIMIT: print(f"cost.py: the jobs read {total[1] // 4} tokens, the limit is {LIMIT}: cut something, or move it to a deeper page"); return 1
if __name__ == "__main__": sys.exit(main())
