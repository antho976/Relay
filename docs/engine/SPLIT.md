# A job split over chats

One chat does one thing at a time, and a big job fills its context. `chat.split` gives each part of a
job a chat of its own, at once, and brings the work back joined. The code is `relay-core`'s
`split.rs`, with the op in `handlers/chat.rs`. Readings: `docs/perf/SPLIT-2026-12-21.md`.

## How it goes

1. The chat's agent reads the code and calls `plan` with `split`: 2 to 8 parts, each `{text, brief,
   files, after?}`. `split: []` answers how, so what few chats need is not in every chat's tools.
2. Relay refuses a split whose parts would meet, and asks the person: one question in their list with
   the parts, their files and any that someone else holds now. Split again before the answer, the new
   question takes the place of the old. "Not now" goes to the chat as any answer does.
3. On the yes the chats start: every part that waits for none, on the asking chat's model and effort.
   The asking chat is not told, so the yes costs no turn. A part `after` others starts when they are
   done, from their work.
4. When all are done their work is joined and the asking chat is told once, asleep or not: the
   commit to merge, and a line or two of what each part reported. It checks the whole and submits it.

## What keeps the parts apart

- **Files.** Two parts that may run at once cannot name the same file, nor one a folder that holds the
  other's (`chat.split_shares`). A part that comes `after` another, through a third too, may: it
  has the other's work. What several parts need is committed first, or is a part of its own.
- **Claims.** Each part's files are its session's claims before its agent reads a word, so the others,
  and any chat besides, are told to keep off them (CHAT.md, "The plan").
- **Checkouts.** Each part has a branch `relay/<asking chat>-<n>` from the asking chat's last commit;
  tracked changes not in it are refused first (`chat.split_uncommitted`). A chat in the project's own
  checkout has its parts work there too, each committing only its files, and nothing is joined.

Only what is known is said. The repository's history was tried for files that "usually change
together", and guessed wrong more often than right (the readings), so it is left out.
`split::new_files` is where a map of the code's own links is to be asked, once there is one.

## When a part is done

When its turn ends well, nothing of it waits (a question, a run in the background), every step of its
plan is `done` and its checkout has nothing uncommitted. One that ends short of that is told once what
is missing. If it ends short again, or its chat is closed, the asking chat is told, with what the part
last said: it writes to the part, or finishes it itself and marks its step done, and the job goes on.

The parts are steps of the asking chat's plan, each with its chat's name and as far as that chat
is. They are Relay's to mark: a plan written again keeps them.

## Joining

`git merge-tree` and `git commit-tree`, so no checkout is touched and no agent spends a turn on it: a
merge commit a part, on the asking chat's branch as it stands. The commit has no branch, which would
be left behind; git keeps it two weeks. A branch that conflicts (its agent strayed) is left out and
named with its files. A git before 2.38 cannot do this: the branches are named instead.

## What is kept

A file a job in `splits/` beside the store, gone when the job is over or its chat closed. The engine
reads them at its start and goes on. One thread at a time moves jobs on, started by the end of a
part's turn; nothing polls, and a turn of any other chat costs a look at a map in memory.

The parts' chats stay open until the person closes them, as any chat; their branches go by the
usual cleanup once merged. A part is not split again.
