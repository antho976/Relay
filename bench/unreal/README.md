# Unreal task set

Did a change to the Unreal plugin help? Six small jobs in a small game, asked the way the owner asks,
each scored by the engine: the C++ is built and automation tests the agent never saw ask the game itself.
Run before and after a change, it says whether an agent still gets them right, and what it cost: tokens,
calls, builds, seconds. `bench/agents` is the same for work on Relay's own code, and its rows have the same words.

Needs a Linux machine with Unreal 5.9 built and Claude Code signed in; no window opens and the graphics card is
used only by an editor the agent starts itself. Python 3, standard library only.

```fish
python3 bench/unreal/unreal.py setup --at ~/unreal-bench       # once, and after an engine update
python3 bench/unreal/unreal.py validate --at ~/unreal-bench    # no agent, no usage
python3 bench/unreal/unreal.py run --at ~/unreal-bench --out rows.jsonl --offline       # says what it would run
python3 bench/unreal/unreal.py run --at ~/unreal-bench --out rows.jsonl --offline --go  # runs it: spends usage
python3 bench/unreal/unreal.py report rows.jsonl
```

## The tasks (`tasks.json`)

| Task | What it asks | What decides |
|---|---|---|
| `property` | An opening time for each door | The property is there, can be set on each door, and a door of 2 s is half open after 1 s |
| `fix-error` | The project builds again | It builds, and the guard still walks: three mistakes, each shows only when the one before is fixed |
| `test` | An automation test for a rule | It passes on the right code and fails on each of three broken ones |
| `table-row` | A new kind of enemy | The Data Table holds him, and the others as they were |
| `tuning` | A number to change without a build | Another number in the table is another blow |
| `blueprint` | A Blueprint with a light and a default | It compiles without a complaint and stands in a level with both |

The first three are offline: a build and a test run without an editor of the agent's. The other three change
assets, so the agent has to start an editor.

`validate` proves each check: it refuses the untouched game and a plausible wrong answer (a property nothing reads,
the guard's work deleted, a test that misses a rule, the text changed and not the asset, the number changed in C++),
and takes the real answer.

## Comparing a change to the plugin

```fish
set R bench/unreal/unreal.py
python3 $R run --at ~/unreal-bench --out rows.jsonl --runs 3 --plugin-ref main --go   # the plugin as it was
python3 $R run --at ~/unreal-bench --out rows.jsonl --runs 3 --go                     # as it is here
python3 $R report rows.jsonl
```

`--plugin-ref` takes the plugin's texts from a commit; its tools are the `relay` program, so give the older one with
`--relay` when those changed too. `--arm bare` is Claude Code alone with the engine's path: what the plugin is worth at all.
Passes first, then tokens in. One run of a task is a pilot; three is the least that tells two arms apart.

## How a run goes

The game always stands in `DIR/project`, because a build holds its own path, and comes back from `DIR/base`, built, before
each task: with shared extents that takes no time and no disk. The agent gets it as a repository with one commit. It may
read, edit, run the engine's build script and command-line editor, and with the plugin use its tools; it has no Relay. An editor it
left open is closed before the check. Run it from your own terminal: started inside an agent, Claude Code may leave out the
project's skills.

`python3 bench/unreal/test_unreal.py` tests the bench itself, with a stand-in for the engine and for Claude Code.

## Where it stands (2026-12-21)

Written where there is no Unreal. The runner is tested against the stand-ins; **the game, the checks and the real
answers have not been compiled yet**. `setup` and `validate` on a PC with the engine are the first thing to do
(`docs/perf/UNREAL-PC-LIST.md`, section 4), and no agent has run a task.
