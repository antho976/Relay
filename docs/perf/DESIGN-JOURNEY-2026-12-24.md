# From asking for a design to seeing it (2026-12-24)

The owner asked for Design to be 20 times faster overall and easier to work in, his own waiting being what
counts. So the whole wait was timed, from the words sent to the drawing seen, and not Relay's part alone.

**Relay was under 0.3 s of a 30 s wait.** The rest was the agent: two calls to learn what Relay already
knew (the skill, the picked layers), about 27 s of thought before its first line, then the writing. What
follows takes those away.

## How it was read

`scripts/perf/design-journey.py`: a throwaway engine in the dev profile (what the owner runs), a chat with
Design on, a stand-in for Claude Code that keeps what it is given, and the calls and drawings made for real
through the chat's own `relay mcp`. **Relay's figures are measured. A model's are worked out**, from the
recorded turns of `V5-DESIGN-2026-12-16.md` (Haiku 5.5: 26.8 s of thought at its default effort, 1.0 s at
low; 1.4 s for a round's first word; 690 characters a second). No model was run for this page: a real
reading is `stage.py up --claude --model M --effort E` on the owner's PC.

The machine is a cloud one, 4 cores, no graphics card; Rust 1.99. Before is b24d2727 (dev with the newest
Design work joined).

## The wait

| Asked for | First line, before | after | Drawn, before | after | | Calls | Tokens written |
|---|---:|---:|---:|---:|---:|---:|---:|
| A plain change of what is picked ("make it green") | 29.7 s | none needed | 29.8 s | **0.03 s** | about 1,000x | 2 → 0 | 65 → 0 |
| A change to a picked layer | 29.7 s | 2.4 s | 29.8 s | **2.5 s** | 12x | 2 → 1 | 65 → 55 |
| A new screen | 29.7 s | 2.4 s | 32.6 s | **3.6 s** | 9x | 2 → 1 | 548 → 232 |
| A flow of four screens | 29.7 s | 2.4 s | 41.3 s | **6.9 s** | 6x | 2 → 1 | 2,018 → 788 |

**A piece of work**, one new screen and then five changes: 182 s of waiting before. After, 8.7 s when three
of the five are plain ones (21x), 16 s when none is (11x).

A drawing shows while it is written, so the first line is when something is seen.

## What was done

1. **The message carries what drawing takes** (`handlers/design/ready.rs`). The skill's text once in a
   conversation, the picked layers as markup with the colours they use, or the project's newest designs.
   Two calls, each a round of the model, are not made.
2. **A drawing's turn runs at low effort**, told to the running Claude Code before the message
   (`apply_flag_settings`, 5 ms, no restart) and taken back when the turn ends. About 26 s of thought.
   `design.quick` (Settings, New chats, "Draw at once") switches it off, and words like "think hard" do for
   one message.
3. **Ready parts for what nearly every screen has** (`plugins/design/parts/screens.markup`, 13 of them) and
   `if=` in a part: a phone screen is about 800 characters where it was 2,000.
4. **One bad tag no longer costs the drawing** (`draw.rs`, `mend`). It was refused whole and written again,
   a round and the whole markup more. It is read the nearest way or left out, and said.
5. **A plain change needs no agent** (`apps/relay-desktop/src/design/plain.rs`): colours, bold, size,
   corners, opacity, width and height, darker and lighter, new words, delete, hide, duplicate, undo. Words a
   new ground would swallow turn dark or light with it. What could mean two things goes to the agent.

## Relay's own part

| | Before | After |
|---|---:|---:|
| New screen: message to agent, draw, picture | 78 ms | 78 ms |
| Change to a picked layer | 8 ms | 7 ms |
| Flow of four | 198 ms | 190 ms |
| Processor time for the four journeys | 220 ms | 210 ms |
| Memory the engine holds | 60 MiB | 60 MiB |

It was small already and is as it was.

The window, release build, lavapipe (a software driver: compare the columns, not with other pages);
`apps/relay-desktop/scripts/design.py`:

| | Before | After |
|---|---:|---:|
| Open a design of 44 layers | 42 ms | 13 ms |
| Open one of 2,190 layers | 89 ms | 40 ms |
| Move 2,190 layers, a frame | 12.8 ms | 12.4 ms |
| An agent's change of 2,190 layers, from the engine's word to the frame | 37 ms | 46 ms |
| "make it green", "radius 14", "darker": Enter to the frame that has it | by the agent | 35, 18, 34 ms |
| At rest with a design open | 2.5 ms/s, 159 MiB | 2.5 ms/s, 160 MiB |

One reading each: the first five rows did not change in code, and what differs between them is the
machine's noise. The point of the table is their size.

Seven pictures of the same drawings (a list screen, three artboards, Relay's own window, a gradient with a
blurred row and a chart) are the same bytes from both engines.

## Where it stops

- **A round of the model, 1.4 s, and a second of thought.** What is left before the first line is the
  model answering at all. Relay cannot shorten it; a faster model can.
- **The writing.** 230 tokens for a screen is 1.2 s. Fewer would be a poorer screen.
- **Relay's own part, under 0.2 s**, and the window's, under 0.1 s: a cut there is not seen.
- **Claude Code's start, 0.12 s** to its first answer here with nothing of a person's own loaded, so no agent
  is started ahead of the message.

## Checks

Every test of the default members (4,253 passed), the window's (162) and both Clippy runs. Five tests fail on
this machine for its git (2.43, and wrapped so that it runs no hook or filter a repository names) and nothing
they test was touched: `git init --ref-format` in `concluding_a_pick…`, the hook or filter in
`a_large_rewrite_asks…`, `a_rewrite_judged…`, `two_drafts_from…` and `repeated_status…`. Clippy 1.99 also
flags four loops of `relay-solid` that were there before.

## Not read here

A real model's turn with these changes; how good a first drawing at low effort is with the owner's
models; the window with a graphics card; Rust 1.100, which CI builds with (the window was built with 1.99
and two of its unstable features named).
