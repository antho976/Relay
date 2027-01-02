#!/usr/bin/env python3
"""seconds.py <log of check.sh> ..: seconds.txt anew from what those logs say each run took, by which check.sh shares the runs out over machines (SHARE).
Some of those machines are twice as fast as others, so what it had counts as much as what a log says: give it the logs of several checks. Of a run that
no log tells of it keeps what it has; one that no test.c has any more goes. The logs of GitHub's machines will do as they come:
    gh api repos/{owner}/{repo}/actions/jobs/<job>/logs"""
import pathlib
import re
import sys

here = pathlib.Path(__file__).parent
there = here / "seconds.txt"
took = {}
if there.exists():
    for line in there.read_text().splitlines():
        seconds, run = line.split("\t", 1)
        took[run] = int(seconds)
for log in sys.argv[1:]:
    for seconds, folder, how, words in re.findall(r"(?:^|Z )took (\d+) (\S+) (run|threads) (.*)$", pathlib.Path(log).read_text(errors="replace"), re.M):
        run, now = f"{folder}\t{how}\t{words}", max(1, int(seconds))
        took[run] = max(1, round((took.get(run, now) * now) ** .5))
runs = [f"{test.parent.name}\t{how}\t{words}" for test in sorted(here.glob("*/test.c")) for how, words in re.findall(r"^// (run|threads): (.*)$", test.read_text(), re.M)]
there.write_text("".join(f"{took[run]}\t{run}\n" for run in sorted(set(runs)) if run in took))
print(f"{len(runs)} runs, {sum(run not in took for run in runs)} of them not known, {sum(took.get(run, 0) for run in runs)} s in all")
