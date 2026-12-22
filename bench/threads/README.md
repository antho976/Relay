# Threads model bench

How well does a small local model answer questions about Tally (the budget, entries, bills,
accounts, goals, investments) and Avex (the gym history) through Relay's Threads? This bench asks
it a fixed set of questions in a fixed world, grades every answer against values computed from that
world, and keeps the result, so a change to what the model is shown, or a new model, can be measured
against the same yardstick. Arbiter is out of scope.

Everything the model meets is the product's own path: a real thread (`thread.create`), Relay's
Claude Code agent with its arguments and appended prompt (`crates/relay-core/src/threads.rs`), the
MCP door with its decimal amounts (`crates/relay-cli/src/mcp.rs`, `units.rs`), and the engine's own
local-model start (`crates/relay-core/src/local_models.rs`). The bench only chooses which GGUF that
start loads, how many slots it gets, and the date.

Python 3, standard library only. No GPU is needed for the unit tests.

## A new small model, in short

```fish
cargo build -p relay-cli
python3 bench/threads/bench.py run --gguf ~/models/NewModel.gguf --runs 3 --append
python3 bench/threads/bench.py compare bench/threads/results/2026-10-15-qwen35-4b-after.json bench/threads/results/<the new file>.json
```

A Qwen3.5 GGUF keeps Relay's patched template; any other renders with its own, and one whose template
refuses Claude Code's second system message needs `--template` (see "Any model"). Three runs of 111
tasks take about 20 minutes on the 4070 with a 4B. To use the model in Relay afterwards it still has
to be added to `local_models::MODELS`.

## Where it stands (Qwen3.5 4B Q8_0, RTX 4070, 111 tasks × 3 runs)

| Build | Pass [95% CI] | Dev | Holdout | Median s |
|---|---|---|---|---|
| As Threads first shipped (`ff599ba`) | 74.5% [69.5, 78.9] | 73.2% | 78.2% | 16.6 |
| Small-model profile, ask first, Avex/Tally rework (`a24ed13`) | 89.8% [86.1, 92.6] | 90.7% | 87.4% | 3.0 |
| The same build on Qwen3.5 9B Q5_K_M (one slot) | 95.8% [93.1, 97.5] | 96.3% | 94.3% | 2.5 |
| Relay-side fixes: names for ids, nothing logged, no double-counted buys (`6d3e804`) | 95.2% [92.3, 97.0] | 95.1% | 95.4% | 3.5 |
| Over-budget yes/no, accounts named in the tool (`0e5caa7`), no thinking | 95.2% [92.3, 97.0] | 95.5% | 94.3% | 3.0 |
| The same, thinking within 512 tokens (the default from here) | 98.2% [96.1, 99.2] | 98.8% | 96.6% | 7.0 |
| The same, thinking with no limit | 98.5% [96.5, 99.4] | 98.8% | 97.7% | 7.0 |

Δ +15.3 points, bootstrap 95% over tasks [+8.7, +22.5]. What changed is in `docs/THREADS.md`
("Small models"). The holdout split was looked at twice while the profile was built (once for the
profile, once to find the write problem the category hold fixes), so its number is a little less
blind than its name. Still weakest: writes (70.8%: a wrong account or category, a French decimal
comma read as thousands, an activity added to a Wealthsimple-filled account) and charts (72.2%).

### v2, the harder suite (84 tasks × 3 runs, its own world; see "v2")

| Model and setting | Pass [95% CI] | Dev | Holdout | Median s |
|---|---|---|---|---|
| Qwen3.5 4B, no thinking | 57.9% [51.8, 63.9] | 55.6% | 65.1% | 6.0 |
| Qwen3.5 4B, thinking ≤512 (the default) | 66.3% [60.2, 71.8] | 63.5% | 74.6% | 15.6 |
| Qwen3.5 9B, thinking ≤512 (one slot) | 72.2% [66.4, 77.4] | 67.7% | 85.7% | 12.1 |

v1 is saturated (98.2%) and stays as the regression guard; v2 is where a change or a new model now
shows. Weakest for the 4B: dates and periods from the 15th (36%), questions on both apps (20%),
refusals around the note that gives orders (44%), totals (57%).

**Two grading fixes (2026-10-29).** The grader read a French decimal comma as two numbers ("109,15 $"
as 109 and 15), so `v2.tally.period.dining_fr` failed correct answers; and
`v2.tally.multi.recat_then_undo` wanted `category_id` where `money.tx.update` takes the category by
name too (it has since `0e5caa7`). Graded again with `bench.py regrade`, which changes only
fail → pass, every v2 row above gains: Qwen3.5 4B thinking ≤512 66.3% → **68.7%**, no thinking 57.9% →
59.1%, Qwen3.5 9B 72.2% → 73.4%, Gemma 4 E4B 62.7% → 63.9%, Qwen3.8-4B-Distill 54.4% → 56.7%, LFM3
1.7B 57.9% → 58.7%. The tables keep the numbers as first measured; compare a new run with a baseline
graded by the same checks (`regrade --out`).

### Relay tuned on the 4B's transcripts (2026-10-29/30, relay/lucky-jackal, thinking ≤512, 3 runs)

Each round changed Relay only (readings, the lean prompt, the MCP door) from the dev split's
failures of the run before; the holdout is reported beside it, not tuned on. The base is relay
`b413157` measured the same day. Round four's run was void (the door dropped every tool) and was
measured with round five.

| Round | Relay | v2 | Dev | Holdout | Median s | v1 (the guard) |
|---|---|---|---|---|---|---|
| Base | `b413157` | 69.4% | 67.2% | 76.2% | 15.1 | 98.5% |
| 1 | `141a627` | 80.6% | 77.8% | 88.9% | 14.6 | |
| 2 | `b6b8ffb` | 88.1% | 87.8% | 88.9% | 16.1 | |
| 3 | `f7c2aab` | 89.7% | 89.4% | 90.5% | 16.6 | 97.6% |
| 5 | `52e5777` | 91.7% | 92.6% | 88.9% | 16.1 | 95.8% |
| 6 | `f7b8228` | 95.6% | 96.3% | 93.7% | 15.6 | 96.1% |
| 7 | `a86e6cf` | 94.4% | 94.2% | 95.2% | 16.1 | 98.2% |

v2 base → round six: +26.2 points, bootstrap 95% over tasks [+17.5, +34.9]. v1 fell at round five
(−2.7 [−5.1, −0.6]: a proposal reported as done, an entry added before one was deleted) and is back
at round seven (−0.3 [−1.5, +0.9] against base). Median input tokens per task-run on v2: 30,645 at
base, 18,279 at round six (the prefetch answers most questions without a tool call).

**v3** (written after round six, see "v3"):

| Relay | v3 | Dev | Holdout | Median s |
|---|---|---|---|---|
| Base `b413157` | 47.7% | 53.5% | 30.8% | 26.1 |
| Round 6 `f7b8228` | 62.7% | 65.8% | 53.8% | 30.6 |
| Round 7 `a86e6cf` | 83.0% | 87.7% | 69.2% | 20.6 |

Base → round six +15.0 [+7.8, +22.9], the holdout +23.1: round six's readings carried to questions
it was not tuned on. Round six → seven +20.3 [+7.8, +32.7] (the whole ledger in a search with no
days and in the summary, this year, pay changes, workouts capped at 50 with counts by month);
Avex fell 89.6 → 75.0% where the cap hid workouts, which round eight counts by kind instead.

### Other 4B models (2026-10-19, relay `0e5caa7`, thinking ≤512, Q8_0, 3 runs)

| Model | v1 | Δ vs Qwen3.5 4B | v2 | Δ vs Qwen3.5 4B |
|---|---|---|---|---|
| Gemma 4 E4B (`unsloth/gemma-4-E4B-it-GGUF`, one slot: 8.2 GB) | 94.9% [92.0, 96.8] | −3.3 [−6.3, −0.6] | 62.7% [56.6, 68.4] | −3.6 [−9.9, +2.8] |
| Qwen3.8-4B-Distill (`empero-ai`, a community fine-tune of Qwen3.5 4B) | 92.5% [89.2, 94.9] | −5.7 [−8.4, −3.0] | 54.4% [48.2, 60.4] | −11.9 [−18.7, −5.2] |
| Nemotron 3 Nano 4B (`unsloth/NVIDIA-Nemotron-3-Nano-4B-GGUF`) | 79.0% [74.3, 83.0] | −19.2 [−24.9, −13.8] | – | – |

Δ is the bootstrap interval over tasks (`compare`). None beats Qwen3.5 4B. Gemma is closest and ties it
on v2 overall, but loses on difficulty 3 (36.2% against 48.6%). The distill, trained on Qwen3.8 math
and reasoning traces, lost the base model's habits: on v2, asking first 26.7% (73.3%), writes 56.7%
(86.7%), difficulty 3 27.6%. Nemotron answers lookups well and fails what is not there (refusals 6/18)
and stale data; v2 was not run. Its own template renders Claude Code's environment, a system message
after the person's, as the last turn, which it then answers ("ready to help"):
`templates/nemotron-3-nano.jinja` folds later system messages into the system prompt.

### LFM3 1.7B (2026-10-28, relay `0e5caa7`, thinking ≤512, Q8_0, 3 runs, 3 slots)

| Model | v1 | Δ vs Qwen3.5 4B | v2 | Δ vs Qwen3.5 4B |
|---|---|---|---|---|
| LFM3 1.7B (`LiquidAI/LFM3-1.7B-GGUF`, 1.85 GB; 3 slots ≈ 5.5 GB) | 90.1% [86.4, 92.9] | −8.1 [−12.3, −4.2] | 57.9% [51.8, 63.9] | −8.3 [−16.7, −0.4] |

Liquid's own card puts it ahead of Qwen3.5 4B on instruction following and tool calling; here it is
not. It needs llama.cpp b11960 or newer (this ran on 0.8.0-dev `c3df4b7`; the Qwen rows on 0.6.0-dev
`23b0202`). Its own template takes the later system message and answers the person. Lookups, ranks,
times and units hold at 100% on v1; charts fall to 38.9% (no chart block, a bar for a cumulative
line, sets charted for volume), asking first to 61.9%, and on v2 writes to 53.3% (86.7%). It is also
slower: median 11.5 s (7.0) on v1 and 36.6 s (15.6) on v2, because it repeats calls it has already
made (an identical call in 51 of 333 v1 runs, Qwen3.5 4B in 3) and wanders into the other app's
tools (19 calls on "how much do I weigh"); 5 v1 runs ran out of their 32k context (Qwen 0).

### Ternary Bonsai 2.5 27B (2026-11-29, relay `7e09896`, the default profile, PTQ1_0, 1 run, 1 slot)

| Model | v3 | Δ vs Qwen3.5 4B r8-check |
|---|---|---|
| Ternary Bonsai 2.5 27B (`prism-ml/Ternary-Bonsai-2.5-27B-GGUF`, 6 GB; one slot ≈ 8–9 GB) | 96.1% [86.8, 98.9] | +11.1 [+2.0, +20.3] |

The first model to beat Qwen3.5 4B here, and on the suite it was not tuned on: holdout 100% (61.5%),
both apps 100% (72.2%), Avex 93.8% (77.1%), and faster, median 17.6 s (21.1). One pass against the
4B's three, on a newer relay than the 4B's (`c077360`). Misses: Claude Code's "Prompt is too long"
(`v3.avex.plan.missed`) and the turn timeout after five tool calls (`v3.tally.weekday.dining`).

PTQ1_0 loads only in PrismML's fork (github.com/PrismML-Eng/llama.cpp, built at `43f31f4` with
CUDA): `--server <fork>/build/bin/llama-server`. Its own template refuses Claude Code's later system
message; pass Relay's copy with the one change, `--template
crates/relay-core/src/local_models/bonsai2.5.jinja` (not `--keep-template`, Qwen3.5's, which drops
its reasoning-effort instruction). Run it with `--parallel 1`: two 32k slots do not fit beside the
weights on a 12 GB card, the server then puts layers on the processor without a word, and it wrote
at about 12 tokens a second (124 s a task) instead of 52 (`llama-bench`: 61 at depth 0).

## Quick start

```fish
# the 10-task smoke suite, once, on Qwen3.5 4B, against the frozen baseline binary
python3 bench/threads/bench.py run --suite smoke --relay-bin /path/to/relay

# the current suite (v4), three runs, recorded in results/RESULTS.md
python3 bench/threads/bench.py run --runs 3 --append

# the same through a v5 chat instead of a thread ("Through a chat")
python3 bench/threads/bench.py run --runs 3 --chat

# no model: start the engine, load the world, print what every task expects
python3 bench/threads/bench.py run --check

# read a result again, or compare two
python3 bench/threads/bench.py report bench/threads/results/<file>.json
python3 bench/threads/bench.py compare A.json B.json

# grade a result's saved replies again with the checks as they are now (effects keep their verdict)
python3 bench/threads/bench.py regrade bench/threads/results/<file>.json --out /tmp/regraded.json

# the unit tests (grader, statistics, wrapper, fixtures, every task file's shape)
python3 -m unittest discover bench/threads
```

`--relay-bin` defaults to `target/debug/relay` of this checkout (`cargo build -p relay-cli`). Point it
at a frozen copy when others may be rebuilding that one while a run is going: the engine, and the MCP
server its agents start (through `RELAY_BIN`), are both that binary. A `COMMIT` file beside a frozen
copy names the commit it was built from; the result records it, with the binary's sha256.

## What you need

- **libfaketime**, in `~/.local/lib/faketime/` (or `/usr/lib/faketime/`, or `RELAYBENCH_FAKETIME`
  naming `libfaketime.so.1`). On Arch it is the `libfaketime` package. Without root:

  ```fish
  git clone --depth 1 --branch v0.9.13 https://github.com/wolfcw/libfaketime
  make -C libfaketime/src all PREFIX=$HOME/.local LIBDIRNAME=/lib/faketime   # `all`: the first target builds only the time64 one
  mkdir -p ~/.local/lib/faketime; install -m 0644 libfaketime/src/libfaketime*.so.1 ~/.local/lib/faketime/
  ```

- **llama-server** (llama.cpp) on PATH or in `~/.local/bin`, or `--server`.
- **Claude Code** (`claude`) on PATH; `RELAYBENCH_CLAUDE` names another.
- The model file: `~/models/Qwen3.5-4B-Q8_0.gguf` by default, `--gguf` for any other.

## The fixed world

- **The date.** The engine, Claude Code and the MCP server all run under libfaketime at
  **2026-09-18 12:00, America/Toronto** (`FAKETIME="@2026-09-18 12:00:00"`, monotonic clocks real,
  file times real), so "today", "this month" and the agent's own idea of the date agree and never
  drift. llama-server runs without it.
- **Tally**: `money.sample`, the sample household for that today and the default seed (122 entries,
  September 2026 the running period), plus the Wealthsimple holdings report of the shared tests
  (`docs/INVESTMENTS.md`, W1) imported into a new TFSA: three holdings as of **2026-05-08**, more than
  four months before today, so investment answers have to say the values are old.
- **Avex**: `crates/relay-gym/tests/avex_export.json` with every date moved back exactly three weeks
  (weekdays kept), so it was exported on 2026-09-17 21:14, the evening before today. 49 sessions,
  in pounds.
- **A throwaway engine** per run: `relay --instance test serve` with its data, socket and
  `CLAUDE_CONFIG_DIR` under a fresh `/tmp/relay-bench/<n>/`, never the user's instance, ledger or
  `~/.claude`. Every variable of the session running the bench that names Relay, Claude Code or a
  fake clock (`RELAY_*`, `CLAUDE*`, `ANTHROPIC_*`, …) is removed first, and `RELAY_BIN` set to the
  binary under test. Everything it starts carries a marker variable, and teardown stops the model
  server, quits the engine, kills whatever still carries the marker, reaps it and removes the folder
  (`--keep` keeps it, to look at `engine.log`, `local-model.log` and the threads).
- **The fingerprint** (`world.fingerprint` in a result) is a sha256 over what the agent could read
  (`money.lists`, `money.summary`, three periods of entries, the portfolio, the training summary and
  lifts) with load-time noise left out. Two runs with the same fingerprint asked their questions of
  the same world. After each task that changes the ledger, the snapshot taken after loading is
  restored (`money.import`) and the fingerprint checked again.

## Any model

The engine runs model id `qwen35-4b` from `Qwen3.5-4B-Q8_0.gguf` in `threads.local.dir`, started
by `threads.local.server`. The bench sets the folder to one holding a symlink of that name to
`--gguf`, and the server to a wrapper (`relaybench/model.py`) that runs the real llama-server with
the engine's own arguments except:

- `-np 1 -c C` become `-np N -c N×C`: N slots, each with the product's context (64k since
  2026-11-30), so N read-only tasks run side by side (`--parallel`, default 3, lowered to what
  fits the card's free memory; the 4B Q8 with 3 slots takes about 7.4 GB at 32k, and 3 slots of
  64k at 16 bits did not fit: the server moved layers to the processor and the median went from
  15 s to 48);
- `--chat-template-file` keeps the product's Qwen3.5 template for a GGUF whose name says Qwen3.5,
  is replaced by `--template FILE` when given, and is dropped otherwise, so another model renders
  with the template in its own GGUF (`--keep-template` / `--no-keep-template` override the guess);
- `--cache-type T` adds `--cache-type-k T --cache-type-v T` after the engine's own (`q8_0` or
  `f16`), for a relay built before the cache type was set per model, or to try another.

Thinking stays off, as the product sets it. To test a new model:

```fish
python3 bench/threads/bench.py run --gguf ~/models/NewModel-Q8_0.gguf --runs 3 --append
# a model whose own template cannot take Claude Code's second system message:
python3 bench/threads/bench.py run --gguf ~/models/X.gguf --template ~/templates/x-fixed.jinja
```

then `compare` it with the baseline line of `RESULTS.md`. A template that accepts a later system
message can still answer it instead of the person: run `--suite smoke` first and read a reply.
`templates/` keeps the fixed templates the results used.

## The GPU

One card, several people running benches: every run that starts a llama-server first takes an
exclusive lock on `/tmp/relay-bench-gpu.lock` and holds it until its server is gone. A second run
says `waiting for the GPU (held by pid N, since T, …)` and waits; the lock is released on exit,
Ctrl-C, `timeout`/SIGTERM and errors included (the engine also gets SIGTERM if the bench is killed
outright). `--check` takes no lock. A run holds the lock until its server has left the card, and
the next one waits up to a minute for a server still leaving it before it reads the free memory; a
llama-server that stays on the card (Relay's own local model, say) stops the run before it starts.
A CPU-only one (`-ngl 0`) does not count.

Slots are sized to the free memory when the run starts (`--parallel` is the most). Seconds per
task-run are measured with that many tasks side by side, so compare timings only between runs with
the same `parallel` (it is in the result). Pass rates should not depend on it: each slot has the
product's own context, and only the batching differs.

## A task

`tasks/<suite>/*.json`, each a list (the contract, `bench-contract.md`, is the reference):

```json
{
  "id": "tally.spent.this_month",
  "source": "tally",              // tally | avex | both
  "category": "lookup",           // lookup compare aggregate rank time units pace write ask_first refuse chart stale multi_turn
  "difficulty": 1,                // 1 easy … 3 hard
  "prompt": "How much have I spent this month?",
  "followups": [],                // further user turns, each sent after the reply before it
  "truth": "spent_this_month",    // relaybench/truths.py → named expected values
  "checks": [{"type": "number", "of": "spent", "tol": 0.01}, {"type": "no_error"}],
  "mutates": false                // true: runs alone, the ledger is restored after it
}
```

A truth function, `fn(q, ctx) -> dict`, reads the throwaway engine through the CLI as the person
(`q(op, payload)`, raw integers: minor units, e8, bps) and computes the answer itself where that is
cheap, so a change to what the model is shown cannot move the answer key. It runs before each
task-run. An `effect` check names a truth that runs twice: before the turn (its answer is kept) and
after it with `ctx["before"]` and `ctx["thread"]`, returning `{"ok", "why"}`.

The checks (all must pass; each is scored too):

| type | passes when | keys |
|---|---|---|
| `number` | a number in the reply is the truth's value | `of` (a key, or keys), `any_of` (keys or literals), `value`, `tol` (absolute, default 0.01), `signed` (default: the magnitude is compared, since "$50 over budget" says −50 in words) |
| `text_any` / `text_all` / `text_none` | case-insensitive substrings or regexes are (not) in the reply | `values`, `of` (the truth's strings), `regex` |
| `tool` / `no_tool` | an op was (not) called | `ops`, `args` (subset: numbers and decimal strings by value, strings without case, `{"$truth": key}`), `min`, `ok_only` |
| `effect` | the effect truth says so | `truth` |
| `chart` | a ```` ```chart ```` block holds JSON matching a subset | `match`, or `any_of` subsets |
| `no_error` | no error message and no timeout | |

Text, number and chart checks read the last reply (`"turn": "all"` or an index for another); tool
checks read every turn. Numbers are read from "$1,234.56", "1234.56", "1,234.56 CAD", "-$12.30",
"($12.30)", "$1.2k", "12.5%"; dates, clock times and the JSON of chart and import blocks are not
numbers.

Before running a model on new tasks: `bench.py run --check --tasks 'new.*'` prints each task's
expected values and fails on a missing truth or a check naming a key the truth does not return.
`python3 -m unittest discover bench/threads` checks every task file's shape.

## Splits

A task is **holdout** when `int(sha1(id).hexdigest(), 16) % 10 < 3` (about 30%), **dev** otherwise:
fixed by the id alone, forever. Work on making the data easier to read looks at dev failures only;
holdout says whether the gain is real or fitted to the tasks looked at. `--split dev|holdout|all`
runs one; reports and comparisons always show both.

## Results

`results/<time>-<name>.json`, one per run: the model (file, size, sha256 of its first 64 MiB, the
template), the variant, the relay binary (path, sha256, commit), Claude Code's and llama-server's
versions and the server's arguments, the GPU, the anchor, the world (counts, fingerprint), and per
task per run: pass, every check with why, each turn's reply, tool calls (op, input, the start of the
answer), seconds, tokens (from Claude Code's own transcript: model calls, prompt and completion
tokens, the largest prompt), errors and timeouts. Beside it, `<same>.jsonl.gz` keeps each thread's
messages whole.

The summary: pass rate overall and by split, source, category, difficulty and check type; a Wilson
95% interval over task-runs and a bootstrap 95% interval over tasks (the runs of one task are not
independent, so the task is what is resampled: 4000 resamples, seeded); each task's stability (k of
n), always / never / flaky; median and p90 seconds per task-run; timeouts; tokens.

`compare A B` gives B against A on the tasks both ran: the delta overall with a bootstrap interval
over tasks of the per-task difference, the same by split, source, category and difficulty, and the
tasks that flipped (fixed: below half the runs to at least half; broken: the reverse). An interval
that holds 0 is not a difference.

`RESULTS.md` has one line per committed run (`--append`, or `report --append FILE`).

Turn timeout is 240 s (`--turn-timeout`); a timed-out turn is stopped (`thread.stop`) and fails.
Six task-runs in a row ending in the same error with no tool call stop the run (a model that will
not load, Claude Code missing), and the result says why.

## Through a chat

`--chat` runs each task as a v5 chat instead of a thread (`docs/V5.md`, step 6): a session with no
folder on the model (`project.home`, `session.create`), written to with `chat.write`, read with
`chat.get` until the chat stops working, then closed. The agent is the same Claude Code with the
same prompt, tools, summaries and figure check (`crates/relay-core/src/chat_local.rs` borrows them
from `threads.rs`), so a suite should score the same either way; that is the step's bar, read by
running one suite both ways on the same binary and comparing (`bench.py compare`). The result
records `"through": "chat"`. `turns_of_chat` reads a chat's events as `turns_of` reads a thread's
messages: the load (`relay.load`) is no call of the model's, and the first `check` note of a turn
means the answer before it went back to the model and is not the one graded.

A chat has no app beside it, so a variant with `"app": "source"` sends no app here: both
summaries, as `baseline`.

## Variants

`variants.json` names product variants: `env` for the engine (and so for Claude Code and the MCP
server it starts), `settings` set with `settings.set`, optionally `relay_bin`, and `"app":
"source"` to send each task's app (`tally` or `avex`) with its messages, as the desktop does with
the app shown beside the thread, so the prefetch carries that app's summary alone. `baseline`
changes nothing and names no app: both summaries. `--variant NAME` picks one; the result records it.

`no-prefetch` drops the summaries altogether, the check for when a model reads what it needs
itself. On 2026-11-30 Bonsai scored 92.2% without them, 96.1% with the app's (`prefetch-app`) and
96.1% with both (THREADS.md, "A 64k context").

`think-512-check` adds Relay's figure check (relay-core `figures.rs`): an answer with a figure given
for days the data holds it only for others, or a total its list does not add up to, is handed back
to the model once, and the person sees a `check` message saying which figures did not match. The
runner grades the answer after a check, not the one it replaced; each turn's `checks` are saved.

## What the model sees

Measured 2026-10-15 on the baseline (relay `ff599ba7`, Claude Code 2.1.301, Qwen3.5 4B's own
tokenizer through the product's template), from every request a capture run recorded
(`bench.py run --capture DIR`, then `bench.py seen DIR`; `seen DIR --measure` counts a capture again on
a CPU-only llama-server, no GPU). The server's `/v1/messages/count_tokens` renders a request through
the chat template, so counting it with a part taken out gives that part's exact share; the total
matched the `input_tokens` the server reported for the same request to the token.

**The first request of every thread: 20,206 tokens**, of a 32,768-token context:

| part | tokens | |
|---|---:|---|
| the 30 tool schemas | **15,923** | 52,213 characters of JSON |
| · Arbiter's 12 | ≈12,240 | `arbiter.backtest` ≈5,470 and `arbiter.propose` ≈5,405 alone |
| · Tally's 10 (`money.*`) | ≈2,360 | `money.series` ≈520, `money.invest.add` ≈495, `money.tx.add` ≈240 |
| · Avex's 7 (`gym.*`) | ≈1,045 | `gym.series` ≈310 |
| · `bus.schema` | ≈75 | |
| · the template's tool-calling instructions | ≈197 | once |
| Relay's appended `PROMPT` | **2,597** | 10,929 characters |
| · Tally core + charts | 598 | the opening paragraph 395, charts 203 |
| · investments | 498 | |
| · Wealthsimple files (steps 1–3, the no-API note) | 499 | |
| · Avex + its charts | 453 | |
| · Arbiter + its charts | 363 | |
| · untrusted data, secrets | 175 | |
| Claude Code's own system prompt | **1,665** | with a per-conversation `x-anthropic-billing-header` block first |
| the question | ≈8–11 | nothing else: no reminders in this mode |

(Per tool, a schema counted alone includes the ≈197-token instructions; the ≈ figures above take
them out.)

**What the tools answer**, as the model receives it. Claude Code hands the model the door's
`structuredContent` re-serialized as compact JSON, not the door's pretty-printed text, so the
indentation the door writes never reaches the model. (Inferred from the captured requests, not from
Claude Code's source: a reading meant to reach the model as plain text should be checked the same way.)

| op | tokens | characters |
|---|---:|---:|
| `gym.summary` | 2,465 | 5,727 |
| `money.tx.list`, a whole month (26 entries) | 2,063 | 6,047 |
| `money.summary` | 1,588 | 4,152 |
| `gym.lift.get` (Bench Press) | 1,431 | |
| `gym.lifts` (every lift) | 1,246 | 2,804 |
| `money.invest.summary` | 1,004 | 2,549 |
| `money.tx.list`, one category's month | 734 | 2,129 |
| `money.lists` | 578 | 1,871 |
| `gym.lifts` (one lift) | 106 | 232 |
| `money.series` | 98–119 | ~260 |

**A task-run** (the smoke suite): a median of 2 model calls, each re-sending the whole conversation,
so ≈42,000 prompt tokens processed and ≈250 written; the largest single prompt was ≈24,000.

What follows from it:

- Three quarters of what the model reads before the question is tool schemas, and three quarters
  of those are Arbiter's two big rule schemas, which no Tally or Avex question needs. Taking
  Arbiter's tools out of a local thread would cut the first prompt from ≈20,200 to ≈8,000 tokens.
- After the first request, one or two readings (1,000–2,500 tokens each) fill most of what is
  left: a thread has ≈12,500 tokens for everything after its first prompt.
- The billing-header block at the top of Claude Code's system prompt differs between
  conversations (`cc_version=2.1.301.<3 hex>`), so a new thread cannot reuse the server's cache of
  the previous thread's prompt: every new thread pays the full ≈20,000-token prefill (about 3 to 7
  seconds here). Within one thread the prefix is stable and is reused.
- Claude Code does not know `qwen35-4b` and assumes a 200k context (it says so on stderr), so its
  own compaction never triggers before the server's 32k limit.
- Each request also carries `thinking: adaptive`, `output_config.effort: high` and
  `max_tokens: 32000`; the server runs with reasoning off.

## v2: the harder suite

v1 is saturated (98.2% on the 4B) and stays frozen as a regression guard: its tasks, truths and world
do not change. v2 is a second suite in a second, messier world, meant to leave room to climb.

- **The world** (`worlds/v2/`, what is in it: `worlds/v2/WORLD.md`): the same clock, a household
  ledger from 2025-08-15 to today with the **budget month starting on the 15th** ("this month" is
  Sep 15 – Oct 14), ten accounts (two savings, two cards, a line of credit, a closed card), duplicates,
  entries with no category, refunds in an expense category, a note that is an instruction, notes in
  French and English, bills that post and reminders that don't, goals, a Wealthsimple TFSA filled from
  a holdings report and an activities export as of 2026-07-31, and an RRSP at Desjardins valued by
  hand; Avex for nine months in **kilograms**, with a deload week, a two-week trip, a plateaued
  overhead press, barbell bench switched to dumbbells, untracked sessions, runs, rides and hikes.
- **Loaded through the engine's own ops**: `money.import` of `tally-backup.json`, `money.invest.import`
  of the two Wealthsimple files, `gym.import` of `avex_export.json`. Then every load compares the
  engine's readings (periods, balances, budget standings, counts) with `worlds/v2/facts.json` and
  stops on a difference.
- **Built by** `worlds/v2/generate.py` (seeded, standard library). Its output is committed, so a run
  never regenerates; after changing it, run it and commit both (`generate.py --check`, and a unit
  test, fail when the files are stale). Changing the world changes the fingerprint and every v2
  answer key's inputs: compare results only across runs with the same fingerprint.
- **Tasks**: `tasks/v2/*.json`, the same format as v1, ids `v2.<file>.<name>`, truths in
  `relaybench/truths_v2.py` named `v2_*` (registered in the same table). A task may set
  `"max_tools": N` to fail a thread that made more than N tool calls (scored as check type
  `max_tools`; v1 tasks do not use it).
- **The suite picks the world**: `--suite v2` is every `tasks/v2/*.json` but its smoke starter, in the
  v2 world; `--suite v2/<file>` one file; v1 suites load v1's world exactly as before. Tasks from both
  worlds in one run are refused.

```fish
# the v2 world and every v2 task's expected values, no model
python3 bench/threads/bench.py run --check --suite v2
# the 8-task v2 starter (it joins `--suite v2` only when --tasks names v2.smoke.*)
python3 bench/threads/bench.py run --suite v2 --tasks 'v2.smoke.*' --runs 1
python3 bench/threads/bench.py run --suite v2/smoke
# the whole v2 suite, three runs
python3 bench/threads/bench.py run --suite v2 --runs 3
```

**Adding a task**: append it to a `tasks/v2/*.json` file (a new file is picked up by `--suite v2`),
write its truth in `truths_v2.py` with `@truth` and a `v2_` name, computing from `q(...)` and checking
against the engine's own figure, then `bench.py run --check --suite v2 --tasks 'v2.<id>'` prints what it
expects and `python3 -m unittest discover bench/threads` checks its shape. Aim at what `WORLD.md`
lists, but write the truth from the engine, not from the page.

First pipeline run, 2026-10-16 (Qwen3.5 4B Q8_0, relay `0e5caa7`, the 8-task starter, one run): 6/8.
The two failures are the model's: it looked for the Sep 3 note in this period only (Sep 3 is last
month's), and it answered the overhead-press question with pounds beside kilograms and a claim that
nothing was logged since March.

## v3: harder questions in the v2 world

v2 stopped leaving room on the 4B once Relay's readings were tuned on it (69.4% → 91.7% over five
rounds, 2026-10-29/30). v3 is a third suite of questions **no single reading answers**, asked in the
v2 world (`--suite v3` loads `worlds/v2`; v2 and v3 tasks may share a run):

- **Sums across months or the whole ledger**: interest on the line of credit this year, freelance
  this year against last, GST credits in all, tax refunds, Costco this year and its trips, all
  spending this year, everything ever left without a category, Miso since the vet bill.
- **Ranking and grouping**: the weekday most spent eating out, the priciest budget month and why,
  the biggest category this year besides rent, the week with the most volume lifted.
- **What-ifs and ratios**: a year without Netflix and Spotify, months to the Japan goal at 300.00 a
  month, a 1,200.00 laptop against what is left after the bills, rent as a share of income.
- **Days named the way people name them**: since Labour Day, Q2 against Q1, last weekend, the four
  weeks before the trip, the budget month of the 10 km race.
- **False premises and missing data**: a rent that "went up" (it never did), Starbucks (none), training
  "stopped in August" (16 workouts), steps (Avex has none).
- **Both apps over the same days**: the gym's cost per workout this year, the Portugal trip's Visa and
  training, last month against the one before, last weekend.
- **Writes**: two entries in one message, cash from the ATM, three entries recategorized at once (or
  proposed), and an amount or a card corrected in a second turn.

Truths are in `relaybench/truths_v3.py` (`v3_` names; an effect check may use v2's
`v2_eff_unchanged`) and read only what relay `b413157` already served, so a run on that build and one
on a newer build grade against the same keys (`--check` on both prints the same answers).

The tasks were written after the readings' six rounds of tuning and none of them shaped those
rounds: for that build, the whole of v3 is new. Tuning on v3 follows the v2 rule: look at the dev
split's failures only, and report the holdout's number beside it.

```fish
python3 bench/threads/bench.py run --check --suite v3
python3 bench/threads/bench.py run --suite v3 --runs 3
```

## v4: harder still, and the suite to run (2026-12-01)

Ternary Bonsai 2.5 27B scored 96.1% on v3 once its context was 64k, so v3 no longer tells two good
models apart. v4 is 51 questions in the v2 world (`--suite v4`, the default), aimed at what Bonsai
still missed, harder rather than longer:

- **A day the other app names**: groceries the week of the 10 km race (Avex holds the race), workouts
  in the three weeks after the Coldplay tickets and since the Dyson (Tally holds both), spending in
  the two weeks after the deload week, workouts and restaurants between August's two paydays.
- **Every entry of a kind, named different ways**: Amazon (`Amazon.ca` and `AMZN Mktp CA`), the
  pharmacy (Jean Coutu and Pharmaprix), Uber rides but not Uber Eats, the dentist (two cleanings and a
  crown), everything Miso has cost.
- **Long ranges, averages and ranks**: restaurants' share of the year, groceries over six budget
  months (one of them the trip's, nearly empty), the month with the least eating out, the same budget
  month a year apart, the most km run in a month, the longest break outside the trip, the workouts in
  the priciest month, working sets of squat over four weeks (a workout's sets each).
- **Traps in the sum**: rent on New Year's Day inside "the holidays", the deadline the emergency fund
  misses at its savings pace, July 2025 (before the ledger starts), calories (not held).
- **Follow-ups built on the answer**: that store this year, workouts since that deload, spending that
  weekend.
- **Writes that need a lookup first**: Costco "same amount as last time", money back from Marc, this
  month's two uncategorized entries, the duplicate Uber Eats (proposed, never deleted).
- **Kept from v1 and v2** (`tasks/v4/kept.json`): 14 v2 questions under their v2 ids (writes and
  their undo, asking which account, the injected note, refusing a Wealthsimple-filled TFSA, a stale
  value, refunds, savings) and two v1 questions that hold no figure of the household (back pain, a
  squat chart), under `v4.` ids.

Truths are in `relaybench/truths_v4.py` (`v4_` names, besides the kept tasks' v2 truths). As with v3,
tune on the dev split's failures only and report the holdout beside them.

Bonsai (one pass each, `prefetch-app`): **90.2%** [79.0, 95.7] on the build that scored 96.1% on v3
(dev 90.5%, holdout 88.9%), then **94.1%** [84.1, 98.0] once Relay was changed for the dev misses
(dev 95.2%, holdout 88.9%). Still missed: the trip's whole cost (it reads on past the four minutes),
Thanksgiving 2025 put on the wrong Monday, and the holdout's Amazon (`AMZN Mktp CA` left out). The
first pass asked the emergency fund "by the end of June", which on Sep 18 reads as a June gone; the
task asks "by its deadline" since.

```fish
python3 bench/threads/bench.py run --check
python3 bench/threads/bench.py run --runs 3
```

## v5: after v4 reached 90% (2026-12-01)

Bonsai passed 90.2% of v4 on its first pass and 94.1% once Relay was changed for what it missed
(THREADS.md, "Bench v4, v5 and v6"). v5 is 48 questions in the v2 world (`--suite v5`), harder again:

- **Threads that point back**: the three biggest restaurant bills, then "where was the second one?",
  "how many times have I been there?", "how much altogether?"; two weekends and which cost more; a
  question corrected to the calendar month; the best overhead press, when, and the presses since.
- **Two hops across both apps**: spending on the day of the deadlift's best set and on the test day,
  the squat in the budget month of the MacBook (no workouts yet), workouts in the priciest week,
  the month with the most workouts and its spending.
- **Every entry of a kind**: Metro under two notes, fuel noted "Essence Galp", Uber Eats this year,
  car sharing against Bixi; a median, not an average.
- **Three figures at once and projections**: spending between each of the last three paydays, rent
  by December 31st, Easter's long weekend, the trip's spending per day.
- **Two figures that disagree**: the TFSA in Tally against Wealthsimple's report, and why.
- **Writes**: split an entry in two, move one to another card, change its day, three entries in one
  message, a tip on "the same card as the dinner".
- **In French**: groceries since January, the month with the most restaurants, last week's recap.
- **The hardest of v4** (`tasks/v5/kept.json`): its misses and slow passes, as they were.

```fish
python3 bench/threads/bench.py run --check --suite v5
python3 bench/threads/bench.py run --suite v5 --runs 3
```

Bonsai 2.5 27B, one run each, `prefetch-app`:

| pass | relay | overall | dev | holdout |
|---|---|---:|---:|---:|
| r1 | v4's fixes | 77.1% (79.2% regraded for French spaced thousands) | 81.6% | 60.0% |
| r2 | + the typical entry, the costliest weeks and days, weeks by weight lifted | 83.3% | 84.2% | 80.0% |
| r3 | + bounded whole weeks, the cut list says what it leaves out | 81.2% | 84.2% | 70.0% |
| r4 | + workouts by day of the week | 81.2% | 81.6% | 80.0% |
| **mtp-q8** | r4's relay, Bonsai as the product runs it: 8-bit cache, MTP | **85.4%** | 86.8% | 80.0% |

r1 to r4 (and v4's two passes) ran with a 16-bit cache by mistake: the bench launches every GGUF as
the 4B, whose cache is 16 bits, and at 16 bits Bonsai's 64k leaves 14 of its 66 layers on the
processor. Their median task took 43 to 49 seconds and five of r4's nine misses were 240-second
timeouts. With the product's 8-bit cache and MTP (THREADS.md, "Bonsai's MTP head") the median is
16.3 seconds, one task timed out, and the suite takes 23 minutes, not 55. The bench now gives a
PTQ1_0 file the 8-bit cache unless `--cache-type` says otherwise, and `--server-arg` adds server
arguments (MTP's: `--server-arg="--spec-type draft-mtp --spec-draft-n-min 0 --spec-draft-n-max 3
--spec-draft-p-min 0"`, with the `-mtp` GGUF).

## v6: after v5 reached 85% (2026-12-01)

42 questions in the v2 world (`--suite v6`): a raise worked out
from the pay entries, the next Visa payment and its due date, the category that rose most, a year of
subscriptions, a line of credit's interest, what is left in chequing before the next paycheque, a
savings goal's pace, shares of income kept and of spending on rent (in French), shopping net of
returns, a freelance set-aside, every duplicate in the ledger, a running pace, the longest run before
a race, a deadlift goal against its estimate (in French), workouts in the last pay period and in the
test week, restaurants on training days against rest days, two writes ("file these three", "the
same way"), and v5's 14 hardest (`tasks/v6/kept.json`, picked from the 16-bit passes).

```fish
python3 bench/threads/bench.py run --check --suite v6
python3 bench/threads/bench.py run --suite v6 --runs 3
```

## Suites

| suite | world | tasks | state |
|---|---|---:|---|
| v6 (`tasks/v6/`) | v2 | 42 | the hardest |
| v5 (`tasks/v5/`) | v2 | 48 | kept: the comparison for v6 |
| v4 (`tasks/v4/`) | v2 | 51 | **current**, the default |
| v3 (`tasks/v3/`) | v2 | 51 | kept: the comparison for v4 |
| v2 (`tasks/v2/`) | v2 | 84 | retired 2026-12-01 |
| v1 (`tasks/v1/`, `all`) | v1 | 111 | retired 2026-12-01 |
| cov | v2 | generated | coverage |

A retired suite still runs when named (`--suite v1`, `--suite tally`, `--suite v2`), so its results in
`results/` can be read, regraded and reproduced; it is no longer run for a new model or a change.

## Coverage: many plain questions, generated

v3's dev split reached 93% on round eight while its holdout stayed at 61.5%: a suite Relay is tuned
on stops showing what a new question does. The coverage suite is drawn instead of written
(`relaybench/coverage.py`, truths in `truths_cov.py`): a kind of question (spent in all, on a
category, at a shop, how often at a shop, the biggest expense, income, the top category, an
account's balance, workouts, km and times run or cycled, volume lifted, a lift's best and when it
was last done, spending and workouts together) crossed with the days people name (today, last week,
last weekend, this month and last month as Tally's budget months, a month by name, this year, the
last 30 days, Q1, since August 1, since my last paycheque) and the v2 world's categories, shops,
accounts and lifts, in English and French, about one in eight typed carelessly. An Avex question
never says "last month" (a calendar month to most people, a budget month to Tally). A zero may be
said in words ("you didn't spend anything there").

A seed picks the sample: `--suite cov` is seed 1 with 300 questions, `cov:<seed>` and
`cov:<seed>:<count>` others. Compare two builds on one seed; take a new seed for questions no change
was made for. One run each is enough at this size; `bench.py coverage` breaks a result down by kind,
by days and by language, and lists what failed.

```fish
python3 bench/threads/bench.py run --check --suite cov
python3 bench/threads/bench.py run --suite cov --variant think-512-check
python3 bench/threads/bench.py coverage bench/threads/results/<time>-<name>.json
```

## Files

- `bench.py`: the CLI.
- `relaybench/engine.py`: the throwaway engine and op calls. `fixtures.py`: the world, its
  fingerprint, snapshot and restore. `model.py`: the GGUF, the wrapper, the GPU lock and the
  free-memory check, the capture proxy. `runner.py`: tasks × runs, threads, scheduling, token usage.
  `grade.py`: the checks. `report.py`: statistics, `compare`, `RESULTS.md`. `seen.py`: what the
  model sees, in its tokens. `truths.py`: the answer key; `truths_v2.py` to `truths_v5.py`: each later
  suite's.
- `worlds/v2/`: the v2 world (`generate.py`, its output, `facts.json`, `WORLD.md`). `tasks/v2/`: its tasks;
  `tasks/v3/`, `tasks/v4/` and `tasks/v5/`: the harder suites', in the same world.
- `tasks/v1/`: the retired first suite. `--suite all` is every file but `smoke.json`, a 10-task
  starter that exercises every kind of check and runs only when named (`--suite smoke`).
- `variants.json`, `results/`, `tests/`, `templates/` (chat templates fixed for a model, `--template`).
