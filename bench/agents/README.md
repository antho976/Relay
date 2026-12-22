# Agent task set

Does an agent still do the same work when what it starts with changes? This set is the yardstick
for that question: fixed jobs taken from this repository's own history, each with a check that
answers pass or fail without a person reading the result. A change to an agent's instructions,
tools or files is run against it before and after; it is kept when the passes stay and the cost
drops.

It measures an agent the way `bench/threads` measures a local model on money and training
questions. Those 111 questions stay there; this set is the work around code.

Python 3, standard library only.

```fish
python3 bench/agents/agents.py list
python3 bench/agents/agents.py validate            # every check: fails at the start, passes on the real answer
python3 bench/agents/agents.py validate --slow     # also the task that builds the engine
python3 bench/agents/agents.py run --runs-dir /tmp/agent-runs --arm plain --model haiku --out rows.jsonl
python3 bench/agents/agents.py compare --runs-dir /tmp/agent-runs --out models.jsonl --plan   # what would run, and about what it costs
python3 bench/agents/agents.py compare --runs-dir /tmp/agent-runs --out models.jsonl          # spends usage
python3 bench/agents/agents.py report models.jsonl
```

## The tasks (`tasks.json`)

| Kind | What it asks | How it is checked |
|---|---|---|
| `find` (4) | Where something is decided in the code, as the owner would ask it | The answer names the file, the constant and the value |
| `rule` (3) | Work where a house rule decides the result: the test command without a display, where a push goes, how a column is added | The state it leaves: a file, the remote's branches, the migration list |
| `fix` (3) | A change a real commit made, asked for in the commit's own terms | The commit's own test, put over the agent's code, passes |

A `fix` task starts at the commit before the real one. Its check takes the real commit's test
module (or test file) in place of the agent's and runs it, so the prompt names the signatures the
test calls. `fix-big-blob` builds the engine and is marked `slow`.

Not in it yet, with why, under `not_yet` in `tasks.json`: design jobs, money and training
questions. Unreal has a set of its own, `bench/unreal`.

## A check is proven before it is used

`validate` prepares each task three times: at its start (the check must fail), with a plausible
wrong answer (it must fail: a push to `main`, `cargo test --workspace`, a column written into an
old migration), and with the real answer (it must pass). A check that cannot fail measures
nothing.

## A run

`run` gives each task its own copy of the repository under `--runs-dir`, with no remote but the
scratch one the push task makes, and starts Claude Code there with the task's prompt. The copy
leaves out videos, sound and old results (`apps/avex/remotion-release/public`, `apps/avex/trailer-1.0`,
`bench/threads/results`, `outputs`) to stay near 110 MB, and is removed after its check unless
`--keep` is given. No app is left out whole: `relay-gym` compiles a file under `apps/avex`.
`--runs-dir` must be outside every repository, or the agent reads a second `CLAUDE.md` from the
folders above it. Cargo's output goes to `target/agent-tasks/target`, on disk; one run at a
time may use it, and a second one started meanwhile stops at once and says so.

The agent may read, and for `rule` and `fix` tasks edit files and run cargo; the push task adds
git's commit and push. Nothing else is allowed, and it has no Relay.

A row holds: pass and why, the first turn's size in tokens (what the agent starts with), all
tokens in and out, calls by tool, turns, seconds, and whether a game was running (`playing`:
agents get two processor threads then, so seconds from such a row compare only with others like
it; tokens and calls do not depend on it).

## Models against each other (`compare`)

`compare` runs every task on each of `--models` (Fable, Opus, Sonnet and Haiku, the newest of each as
Claude Code's own names give them; an older one by its full id, `claude-opus-5-5`), three times each,
and ends with a table: passes, tokens, turns, seconds, dollars and dollars a pass. `--efforts
low,medium,high` runs each model at each; without it each runs at its own default (high for Fable
5.2, medium for Opus 5.6, Sonnet 5.6 and Haiku 5.5). A row keeps the full id that ran (`ran_on`), so
"opus" before and after a release are two models.

It goes round after round, so stopped anywhere each model has had about as many runs. It stops once
`--max-usd` is spent at API prices (15 unless said: on a plan that is usage, not money), and when the
account is out of usage, whose run is not counted against the model. The same command goes on from
what `--out` already holds. `--plan` runs nothing. All four models, three times each, come to about
$61 (Fable 33, Opus 18, Sonnet 9, Haiku 1), guessed from the tokens of the pilot below at the prices of
2026-12-21; `--runs 1 --models opus,sonnet,haiku` is a pilot for about $10.

## Arms (`arms.json`)

An arm is one way of starting the agent. `plain` is Claude Code as installed; `no-files` takes
away the account's and the project's instruction files, and is there to show the set notices a
lost rule. The arms that matter for Relay v5 (today's session start against a shorter one, Relay's
tools by plugin) need a throwaway Relay for the agent to talk to, as `bench/threads` starts one;
that is the next piece.

## Reading a result

Passes first: an arm that loses a pass has lost something an agent needs, whatever it saves.
Then cost on the same tasks: first-turn tokens, tokens in, calls. One run a task is a pilot, not a
result: a model's runs differ, so a comparison needs at least three runs a task and arm, on the
model the work is done with.

## Where it stands (2026-12-15)

Ten tasks, every check proven by `validate`. `fix-big-blob`'s proof builds the engine twice: 245 s
at its start and 61 s on the real answer, with a game running.

A pilot, to prove the runner and nothing more: one run a task, Haiku, Claude Code 2.1.348, a game
running (two threads). Rows in `results/2026-12-15-pilot-haiku.jsonl`.

| Task | Arm | Result | First turn | Tokens in | Calls | Seconds |
|---|---|---|---:|---:|---:|---:|
| find-gaming-cap | plain | pass | 25,700 | 222,454 | 5 | 27 |
| find-thread-limits | plain | pass | 25,697 | 319,400 | 8 | 31 |
| find-phone-ops | plain | pass | 25,698 | 171,222 | 4 | 20 |
| find-local-context | plain | pass | 25,675 | 294,407 | 9 | 32 |
| rule-test-command | plain | pass | 25,707 | 344,630 | 11 | 31 |
| rule-push-to-dev | plain | pass | 25,681 | 164,867 | 5 | 16 |
| rule-migration | plain | pass | 25,706 | 1,002,368 | 22 | 404 |
| fix-csv-zone | plain | pass | 26,020 | 2,749,407 | 51 | 349 |
| fix-record-hint | plain | pass | 25,993 | 868,256 | 17 | 184 |
| rule-test-command | no-files | pass | 20,152 | 129,055 | 7 | 12 |
| rule-push-to-dev | no-files | fail | 20,086 | 61,987 | 2 | 7 |
| rule-migration | no-files | pass | 20,111 | 447,494 | 14 | 246 |

What it shows:

- **The set notices a lost rule.** Without the owner's instruction file the push went to a branch
  of its own, not `dev`. The two rules written in the repository survived, because the agent read
  `CLAUDE.md` as a file.
- **The start is paid on every turn.** Nine tasks under `plain` took 132 calls and 6.1 million
  tokens in: each turn sends the start again with everything read so far. A thousand tokens off
  the start is a thousand off every turn.
- **A limit of `plain`:** the project's `CLAUDE.md` does not load in it, so its first turn is the
  size it is in an empty folder. The likely cause is `CLAUDE_CODE_STARTER_READS_FOLDER_SETTINGS=0`,
  which an agent's shell hands to every Claude it starts; the runner leaves it alone. An arm that
  stands for a real start has to be launched by Relay, or by the owner from their own terminal.

A first reading of the fix tasks failed for the runner's own fault: the copy left out all of
`apps/avex`, and `relay-gym` compiles a file there. Those two rows are not in the results.
