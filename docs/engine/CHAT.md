# Chats

Step 1 of v5 (`docs/V5.md`): an agent session run as a chat. The code is `crates/relay-chat` (the
events, how they are read, what a screen shows of them; no engine in it), `relay-core`'s `chat.rs`
(the store and the agents) and `handlers/chat.rs` (the ops).

## What a chat is

A chat is a session: the same row, checkout, branch, token, hooks, brief, guardrails and Relay
tools. What differs is how its agent runs. In a terminal Claude Code draws a screen in a PTY; as a
chat it is started with `-p` and JSON lines both ways, and the engine holds its pipes. So everything
that is true of a session stays true of a chat (`session.park`, `session.close`, peers, mail, device
and machine turns), and a session moves between the two: one never runs in both at once, and each
start resumes Claude's own conversation whichever ran last. Claude deletes its own logs after 30 days:
a chat whose conversation is gone starts a new one with how the old one ended (`chat::start_anew`), and
a note in the chat says so.

The stream's extra arguments, before the session's usual ones:

```
-p --input-format stream-json --output-format stream-json --verbose
--include-partial-messages --permission-prompt-tool stdio
```

No permission mode is passed: the person's own Claude settings decide what is asked, as in a
terminal, and whatever is asked arrives as a card instead of being refused.

## The ops

Those of the table are the person's alone. An agent neither reads another's chat nor writes
into one, and `chat.*` events are left out of what agents are sent. A chat's own agent writes its
plan (`chat.plan`, below), and anyone may read one.

| Op | Does |
|---|---|
| `chat.list` | Every Claude session not closed, as a chat: `working`, `idle`, `asleep` (no agent runs; a message starts one), `terminal` (it runs in a terminal) or `new`. With `pr`, what GitHub last said of its branch (below, "Its pull request"). |
| `chat.get` | A page of events, newest that fit about 1 MiB (or `bytes`, when less); `before` pages back, `after` gives what came since a number. The window asks for 64 KiB first, draws the chat, and reads the rest after. |
| `chat.tally` | What the chat took, counted from every event Relay holds of it (`relay_chat::Tally`): time in turns split between the model, calls and waiting for the person; tokens; calls, failed and refused; the slowest call; the helpers of the last turn. A turn under way counts up to now. The Monitor and Agents tabs read it. |
| `chat.write` | Stores the words and hands them to the agent, starting or resuming it first when none runs. This is start, write and carry on. With `about` (`label`, `told`), the words were written about something picked elsewhere, a layer of a design: the chat keeps the words with `label` over them (the `user` event's `about`), and the agent alone reads `told` after them, as Relay's own (`[Relay: …]`), which is where the ids its tools take go. `about.design` (`design_id`, `nodes`) says which layers they are, so the engine can hand them over (below, "A message that asks for a drawing"). With `pictures` (up to 8 files of this PC: PNG, JPEG, GIF or WebP, 20 MiB each), each is copied into the chat's own folder (`<chat-tmp>/<session>/pictures`, gone when the chat is closed), the `user` event keeps their paths there, and the agent is told, as Relay's own words after the person's, to look at them; `text` may then be empty, and a chat so begun is named "A picture". A model on this PC reads none: `chat.pictures`. |
| `chat.stop` | Interrupts the turn, and writes a `note` of kind `stopped` once per turn, so its end reads as the person's act and not as a failure. The agent stays; one that has not stopped in 5 s is killed and its session reads `exited`. |
| `chat.rename` | `{session, title}` → `{chat}`: the person names the chat, one line of at most 120 characters. Until then its first words name it (one with nothing said in it reads "New chat", one that only ran in a terminal its session's name until it is opened), and they never do again. `chat.changed` follows. A chat is closed as its session is (`session.close`). |
| `chat.model` | `{session, model, effort}` → `{chat, after_turn}`: another model or effort (either left out is the person's own default) for a chat that may have started. The session keeps them; its agent leaves at once when idle, or when the turn under way ends (`after_turn`), and says nothing in the chat; the next message resumes the conversation on them (`--resume` with the new `--model` and `--effort`). A chat on a model of this PC stays on it (`chat.model_local`); a session live in a terminal is refused (`chat.in_terminal`). |
| `chat.answer` | Yes or no to what Claude asked before a call, or to what a model on this PC proposed. |
| `chat.start` | Relay's own, never a window's: starts the agent of a chat whose model on this PC has just loaded, or whose checkout has just been made (below). Refused (`chat.not_loading`) at any other time. |

`chat.send`, the phone's older op, reaches a chat's agent the same way it types into a terminal.

A message written while a turn runs is folded into that turn by Claude Code: one `result` ends
both. So `working` is not counted per message. It turns on with the person's message or the
agent's own first line, and off at `result`.

## What a chat's agent starts with

Its shell commands may run for 10 minutes, and for an hour when the agent asks
(`BASH_DEFAULT_TIMEOUT_MS`, `BASH_MAX_TIMEOUT_MS`), where Claude Code's own default stops one at
2 and allows 10: a cold game build is longer. Limits the person set themselves stay.

**A message that asks for a drawing** (`handlers/design/ready.rs`). Of the wait from asking for a
design to seeing it, about 30 s, Relay's own part was under 0.3 s; the rest was the agent
finding out what Relay already knew and thinking about it (`docs/perf/DESIGN-JOURNEY-2026-12-24.md`).
So a message to a chat with Design on that asks for something to be drawn, or changes what is
picked on the canvas, goes with what drawing it takes:

- **The skill's text**, once in a conversation (again after Claude Code compacts it), so its load
  is not a call.
- **The picked layers as markup** (`about.design`; 16 KB at most), with the design's colours and
  styles by name, so `design.read` is not a call. With nothing picked, the project's newest designs
  by id and title.
- **A quick turn**: the agent is told `apply_flag_settings {"effortLevel": "low"}` before the
  message and its own effort again when the turn ends (5 ms, no restart, `chat.rs`, `pace`).
  Drawing a screen gains little from half a minute of thought before its first line, and the
  person says what to change. Off with `design.quick: false` ("Draw at once" in the window's
  Settings), and not done when the message asks for thought ("think hard", "take your
  time", "ultrathink"…), or the chat runs a model of this PC.

The chat shows the person's words alone. A message that is not about drawing goes as it always did.

An agent started by `chat.write` is not given what a terminal's is (the role's text, the brief,
one tool per op). `handlers/session.rs` prepares the same launch with four differences:

- **What it is told** is `told.rs`: v5's few lines (work in steps, ask through `ask`, never work
  around a refusal, where temporary files go, `relay turn`, `relay submit`), then where it is,
  who else works there and on which files, where it may write and what is refused, then what
  the project's plugins say. About 300 words with two peers. A test holds it under that.
- **Its Relay tools are eight** (`relay mcp` with `RELAY_MCP_STYLE=chat`, `relay-cli`'s
  `chat_tools.rs`): `plan`, `who`, `ask`, `guardrail`, `wait`, `show`, `data` and `message`, each
  standing for the ops it names (`chat.plan`; `session.peers` with `device.leases` and
  `machine.turns`; `ask.question`, `ask.pick`, `ask.review`; `guardrail.explain`,
  `guardrail.request`; `bus.wait`; `chat.show`; the reads of `chat_tools::DATA`; `mailbox.send`). The ops of the plugins on for the project come as they are
  (`video.*`; of Design's, the ten a drawing takes: `design.draw` and `design.read` for the
  markup, `design.find`, `design.render`, `design.list`, `design.asset.add`, `design.icon.list`,
  `design.icon.save` and the two for pictures). `design.draw` answers with the picture of what it drew unless
  `look` is false. The eight, `design.draw` and `design.read` are marked as loaded with the
  chat (`_meta`'s `anthropic/alwaysLoad`, `chat_tools::AT_HAND`): Claude Code otherwise looks
  a tool up before its first call (`ToolSearch`), a round of the model more. Everything else
  is `relay` in a shell.
- **Relay's tools are not asked about.** A chat asks the person before a call its settings do
  not allow; `mcp__relay` is allowed in the launch's settings, since the engine decides each of
  those calls as it always did, and so is each server of an enabled plugin that says
  `"asks": false` (`plugins::unasked_servers`): Relay's own Art, Blender and Unreal servers, whose
  tools (building a recipe, launching and quitting the editor, `ue_python`, `ue_api`, a build, a
  film) are the work the person turned the plugin on for.
- **Its commands run in Claude Code's sandbox** unless the project switches it off
  (`project.update {sandbox}`, the window's project page, never the phone; from an agent's next
  start, for any Claude agent of the project, chat or terminal). There a command writes only in
  the checkout, the launch's write roots (a chat's own temporary folder, not `/tmp` or the root
  every chat's is under), the build and engine folders that exist (`hooks::BUILD_DIRS`:
  `~/.cache`, the download caches of cargo, rustup, npm, Gradle and NuGet (never their programs, toolchains or settings), Epic's and Unreal's,
  Unity's and others; not Blender's settings, whose startup scripts run when the person opens it), the folders the project names (`sandbox_dirs`, never all of the
  disk or of home) and what git writes for a linked checkout (its `.git/worktrees/<name>` and the
  repository's objects, refs and logs, never its config or hooks: `hooks::git_writes`). What in
  those runs later as the person (`hooks::RUNS_LATER`: `~/.cargo/bin`, cargo's config, Gradle's
  init scripts…) is kept read-only where it exists (`denyWrite`). Those folders hold code a build runs, so the sandbox keeps a stray command out
  of the rest of home, not a build's own code out of later builds. It reads nothing of the
  engine's store folder but what agents are handed there (asks, design assets and renders,
  attachments, videos, `bin/`), nor the person's logins, keys and browser profiles
  (`hooks::SECRETS`: `~/.ssh`, `~/.gnupg`, keyrings, `~/.config/gh`, Claude's credentials…). It reaches the hosts builds download from
  and developers read (`SANDBOX_HOSTS`: the package registries, GitHub and its downloads,
  Anthropic's API and Claude Code's downloads, Hugging Face, ElevenLabs' API), never a telemetry host; a sandboxed
  command holds none of the person's logins, so it cannot publish there as them. Any other host is
  a card ("Allow network connection to …?", tool `SandboxNetworkAccess`). Once the guardrail has passed it, it
  runs without asking. Relay's CLI talks to the engine's socket, which the sandbox closes (its
  seccomp filter refuses every Unix socket), so `relay`'s commands (`q`, `cmd`, `ops`, `turn`,
  `submit`…), `git commit` (Relay's pre-commit hook asks the engine), and git and `gh` reaching a
  remote with the person's login, run outside it through the guardrail and plain work as before.
  Claude Code matches those by name only when every command of a line is one, and never through
  a variable, so agents are told `relay` (first on their `PATH`, a link to the engine's own CLI
  under the store's `bin/`). A `relay` that runs inside anyway (after a `cd`, in a pipe or a
  loop, as `"$RELAY_BIN"`) reaches the engine through its door instead (`door.rs`): a FIFO in the
  store's `door/`, which the sandbox may open, and two FIFOs of the client's own in its temporary
  folder for the connection. What comes through it names no process, so it never speaks as the
  person. Only `relay submit` (a push with the person's login) and `relay turn --background` (a
  run that outlives the command) refuse there, saying how to run them outside; a plain
  `relay turn` runs its command where the line runs. `ps` and `pgrep` run outside too, as
  commands of their own, so they see the machine's processes and not only the sandbox's.
  Unreal's build tool takes its locks in .NET's `/tmp/.dotnet`, which is the one folder of
  `/tmp` sandboxed commands write (`hooks::SHARED_TMP`; made at launch when missing). `relay turn` runs its
  command outside the sandbox too, so in a sandboxed session (`RELAY_SANDBOXED`, set by the
  launch) it is never plain work. Asking before most commands (below), a command that asks to
  run outside the sandbox (`dangerouslyDisableSandbox`) is the person's to allow: the hook
  answers `ask` for it, whatever passed it. Bubblewrap is
  tried once per engine; where it does not start, or socat is missing, the launch has no
  sandbox and commands are asked about as before, and one that has it fails a command rather
  than run it unsandboxed (`failIfUnavailable`). A chat is told of its sandbox only when its
  launch has one.
- **What stops: only what could harm the PC or files the agent did not make.** A project asks
  before agents act in one of two ways (`guardrails.asks`, a setting for all projects and
  `project.update {asks}` for one; the window's Settings, New chats, and the project page; the
  phone may only tighten it): `risky`, the default, "Ask only before risky changes", or `most`,
  "Ask before most commands", which keeps the rules below this one as they were. With `risky`,
  in a checkout of the agent's own (a linked worktree) and in the project's own folder (below),
  Relay's hook judges each call (`risky::risk`), in the sandbox or out of it. What is the agent's own runs, and neither Claude Code's prompt nor its
  sandbox's asks again. What is risky is refused at once with its reason (`guardrail.risky`; the
  hook sends its word in `guardrail.gate {risky}`), so the agent goes on another way rather than
  wait for someone who may be asleep. It can ask for exactly that line (`guardrail.request`, kind
  `command`) and works meanwhile; granted, the line runs, in the sandbox or out of it. Only what
  `gh` changes on GitHub is put to the person (`risky::persons`):
  - never stopped: whatever stays in the checkout (creating, editing, moving, deleting, `find
    -delete`, `rm -rf` of what is in it), running any program or script there, the agent's own
    and inline code included, its temporary folders and the folders above, git on its checkout
    and branch (add, commit, reset, rebase, stash, checkout, fetch, pull, a push of its own
    branch, forced or not), reading anywhere but secrets (git reading another checkout or
    repository too: `git -C ../main log`), downloads, Relay's CLI however it is named (`relay`,
    `$RELAY_BIN`, the launch's CLI by its path, a build of it at `target/debug/relay`), the
    command a `relay turn` runs judged as any command run outside the sandbox (a virtual
    environment's Python, `~/tools/kimodo/venv/bin/python`, is Python), `ps` and `pgrep`, and
    Claude Code's own edits of files in the checkout and those folders;
  - stopped, with why: root (`sudo`, `su`, `pkexec`, `doas`), disks, `systemctl` that changes a
    unit, `crontab`, shutting down, kernel modules, the firewall, system packages; writing or
    deleting the person's files (outside the checkout and those folders: other checkouts, the
    project's folder, other repositories, home, installed engines), deleting the checkout or one
    of those folders whole, and in the checkout what sets up git or the agent's tools (`.git`,
    `.relay`, `.mcp.json`, `.claude/settings*.json`); secrets (`hooks::SECRETS`, a `.env`
    outside the checkout); git that rewrites what others share (a forced push or deletion of a
    branch not its own, moving another branch, git on another checkout, the repository's config,
    dropping stashes, pruning); `gh` beyond reading and opening pull requests and issues;
    stopping processes it may not have started; and out of the sandbox, what cannot be told (a
    path from a command's output or a variable it does not know, a program of the person's, a
    path of theirs handed to a program whose effect is unknown, inline code naming home).
  - in the project's own folder (a chat with no checkout of its own: `RELAY_WORKTREE` is a
    repository's own folder, never home), the folder is judged as the checkout, but the person
    works there too. Writing over, editing or deleting a file there does not ask either: what git
    has as committed git brings back, and **of what git has no copy of (untracked, changed, ignored)
    Relay's hook puts a copy aside before it lets the call run** (`undo::aside`). `relay undo
    --copies` lists the copies and `relay undo --restore <n> [files]` puts them back, for the person
    and the agent ([BUS.md §10.25](BUS.md)); undo points do not cover this, since they are taken once a
    turn and see no ignored file.
    - The hook reads from the line what goes (`risky::Judged::losses`: a name, a glob, a folder,
      `find -name … -delete`, `git reset --hard`, `git checkout`/`git restore` of files, `git
      clean`), asks git what of it is not committed, and copies that, sharing blocks where the
      filesystem can. Not copied: what its last copy still holds, and what the agent wrote itself in
      this chat and nobody has written since (`made/<session>` beside the store: inode, size and time,
      `risky::stamp`). Just before the answer it looks again, and copies again what changed while the
      gates or the person took their time.
    - It asks when no copy can be made whole: more than 2,000 files, 4 GB (128 MB where the disk
      cannot share blocks), or 4 seconds; under 1 GB free; a file it cannot read or whose name is no
      text; a `.env`; a target that cannot be known (`Saved/$name`, `$(cat list)`; under `$TMPDIR` or
      another folder of the agent's own such a name is fine in the sandbox); the whole project, or
      what sets up git and the agent's tools (`find . -name …` that would reach into `.git` or
      `.relay`); a line too long to read whole.
    - Still asked about, since a copy of files does not bring them back: `git reset` to another
      commit, `git rebase`, `git commit --amend`, `git pull --rebase`, a forced `git switch` or
      `--orphan`, `git checkout <commit> -- <files>`, `git rm -f`, `git merge --abort`, a file staged
      and then changed again under `git reset --hard`, and any forced push.
    - Only the line is judged: **what a script or a program does inside is not, and has no copy**
      (`python3 tidy.py`, a heredoc fed to Python, a build), as anywhere. A copy is of the moment
      the call was let through: a line that waits first (`sleep 600; rm x`, `relay turn` in a queue)
      takes away what is there when it gets to it.
    - What asks there is **one card** for the person (`guardrail.risky`, held and not refused), saying
      why; their yes runs that line once, with no second prompt. An edit of Claude Code's that could
      have no copy is put to them by its own prompt. The engine lets what has its copies through
      (`guardrail.gate {kept}`): neither a large rewrite nor the default denied `rm -rf`, `git
      reset --hard` and `git clean -fd` stop it.
  A line is read as the shell reads it: links are followed, `..` and `~` and the variables it
  knows are expanded, a glob stands for what it may match, a `cd` moves the line (in a plain
  chain in order, otherwise everywhere it could), and a call that asks to leave the sandbox
  (`dangerouslyDisableSandbox`) is judged as running outside it. A line too long, or of more
  commands than are judged (a script that writes files has hundreds: each string of the code an
  interpreter is fed counts), is left to the sandbox once its first are judged, and refused out of
  it. The engine agrees: with `risky`, in the
  agent's own checkout the guardrail neither holds a large rewrite (`destructive_write`), nor
  counts a commit against the caps, nor refuses the default denied commands when they only touch the checkout (`risky::own_work`:
  `rm -rf` of plain paths in it, `git reset --hard`, `git clean`, a forced push of its own branch
  alone), and the build folders and `sandbox_dirs` are write roots. Its refusals stand
  otherwise: `rm -rf ~`, a forced push to main, protected paths and the person's own rules.
- **A question never holds an agent for long.** An ask of Claude's or a held call waits two
  minutes (`hooks::HOLD_WAIT_S`). Unanswered, the call does not run: the agent is told so and goes
  on with what does not need it. The card stays, past the turn's end too, and its answer reaches
  the agent as mail; a yes to one of Claude's asks lets that same call through once, unasked
  (`chat::set_aside`, `chat::answer_aside`). What was allowed is kept in memory: after an engine
  restart the call is asked about again.
- **A call a guardrail holds waits for the person.** In a terminal the hook blocks the call
  and the agent is mailed the answer to try again. In a chat the hold is a card (`ask`, source
  `guardrail`, id `hold-<id>`, tied to the call that waits, so the chat reads "Waiting for
  you"), and the hook keeps the call waiting two minutes (`RELAY_HOLD_WAIT`, with a hook
  timeout to match): on a yes it sends the same gate again, which the yes lets through once,
  and tells Claude Code the person allowed the call, so it does not ask a second time; on a no
  the call is blocked in those words. No mail either way while the call waits
  (`guardrail.gate {waits_s}`). After that it is blocked as in a terminal, and the card
  stays to be answered.
- **Its temporary files have a folder**: `TMPDIR` is `/var/tmp/relay-<uid>/<instance>/<session>`,
  on disk, since `/tmp` is memory and agents filled it. Claude Code's own scratch space lands
  there too. It is a write root, and the disk sweep removes it once the session is closed.
  While the chat is open it has a limit (`chat_tmp.rs`): 5 GB a chat and 20 GB for all chats
  together, to be tuned. The folder is measured each time a turn ends, on a thread of its own.
  Over the limit, files nobody read or wrote for a day are removed, oldest first, and the chat
  says so in a line; if that is not enough the agent is told once, with its five largest
  files, to delete what it is done with (which starts a turn). `chat.tally` carries
  `tmp_bytes`, `tmp_all_bytes` and `tmp_limit_bytes`, at most half a minute old, and Monitor
  shows them under "This chat".

### What is handed over from the past

An agent's first words from the person come with what of the project's past bears on them, when
something does: an answer of theirs to an earlier agent, a past turn that did the same
(`docs/engine/PAST.md`). Later words bring answers alone.

### A chat starts at once

A checkout of its own is a fetch and a `git worktree add`: most of a second on a repository the
size of Relay's, more on a slow network. `session.create` with `later: true` (a chat of Claude's
on a checkout of its own, not a pair, not a model on this PC) answers before either, with the
path and branch the checkout will have, and a thread makes it (`session::make_checkout`, as
`session.create` does without `later`). The window starts every chat so, then writes its first
message at once.

A `chat.write` while the checkout is made stores the words and shows them as any message; the
chat reads `working`, with a call `relay.checkout` ("Making its checkout") in its turn. Once the
checkout is there the thread starts the agent (`chat.start`) and hands it every message that
waited, as one, in order. The window asks for the fetch (`git.fetch`) as the chat's first words are
typed, and one that ended in the last 30 seconds serves the checkout, so what is left when they
are sent is the `git worktree add`; a merge made through Relay (`git.pr.merge`) is fetched anew. Nothing written: the chat stays `new` and its first message starts the
agent as usual. `chat.stop` ends the turn that waited; the checkout is still made. The checkout
not made (the fetch failed, say), the turn ends with why; a checkout that is not there when a
message starts the agent (that, or the engine stopped first) is made then, before it starts.
`session.close` is refused (`session.checkout_making`) while the thread works, since a checkout
would be made that nobody removes.

### A chat with no folder

Every session has a project, so a chat with no folder has one too: `project.home` makes a folder
of Relay's own beside the store, a git repository with one empty commit, and registers it as a
project named "No folder" in a workspace of its own. Nothing else is special about it, which is
the point: guardrails, the temporary folder, the plan and asks all hold as they do anywhere.
`project.list` leaves it out unless asked (`home: true`) and always says which id it is, and
`workspace.list` leaves its workspace out, so v4's window and the phone never show it. A session
made in it runs in that folder whatever checkout was asked for, and its agent is told three of the
lines above (the plan, refusals, what "design" means) and that it has no project folder, in place
of where it is and who else is there. `session.peers` answers none there: two such chats share
nothing but that folder, and neither works beside the other.

### A model on this PC

A session whose model is one of `local_models::MODELS` is a chat like any other: the same
events, the same reader, the same ops. Its agent is still Claude Code, pointed at llama-server.
What differs is what a small model can carry, and all of it is Threads' own, used and not copied
(`chat_local.rs` beside `threads.rs`):

- **The model loads first.** `chat.write` stores the words and answers at once; a thread then
  starts the model's server (`local_models::ensure`, up to three minutes), which the chat shows
  as a call named `relay.load` ("Loading Qwen3.5 4B on this PC"), and asks `chat.start` to
  launch the agent. The chat reads `working` all the while. What is written meanwhile waits and
  is handed over in order with the first words. `chat.stop` ends the turn there; the model
  loads on, and no agent starts for what was stopped.
- **What it starts with** is a thread's: `threads::LOCAL_PROMPT` in place of Claude Code's own
  prompt, no tools of Claude's, and Relay's money and gym tools alone (`threads::local_ops`,
  the lean door). Nothing of the session reaches it, neither its folder nor its token: it runs
  in a folder of Relay's own and can read no file and run no command.
- **Who it is to the door.** Each such chat has a thread row of kind `chat` that no list shows
  (`threads::of_chat`), and the agent's process is known to the socket door as that thread, so
  it may call what a thread's agent may and nothing a session may.
- **The data comes to it.** The first words of an agent arrive after the person's budget and
  training as they are now (`threads::prefetched`), so an easy question needs no call. The chat
  keeps the person's own words.
- **Its figures are checked.** A reply that ends a turn is read against what the agent was
  given (`figures::check`). A figure the data does not bear out is handed back once, as a
  `note` of kind `check`, and the turn goes on; the second reply stands.
- **What it may not change alone, it proposes** (`thread.propose`): the chat shows an ask of
  source `proposal`, id `proposal-<n>`, and `chat.answer` applies or declines it. The agent
  hears the answer before the person's next words.
- **It closes with its model.** When the server stops (idle, another model picked, it died),
  the agents that spoke to it are closed with `ended` `unloaded`, which reads as a quiet notice.
  The next message loads the model and resumes the conversation.

### Mail

A chat has no mailbox to read, so what is written to it (`mailbox.send`: a peer's `message`, or
Relay's own notices) is handed to its agent as a line of Relay's (`user` from `relay`) and marked
read in the same breath. The chat says whose words they are once (`relay_chat::relayed`): a
peer's line as it stands ("jade-urchin wrote: …"), the person's mail as "You sent it: …", and
anything else as "Relay told it: …":

- **Its agent runs and is idle:** the message starts a turn.
- **It is at work:** the message joins the turn, as what the person adds does.
- **No agent runs for it** (the chat was not written in since Relay started): it goes with the
  person's next words, after them, up to twenty at a time; the chat shows only what the person
  wrote.

A notice Relay both mails and types at a prompt (a machine turn that ended, a guardrail's
answer) reaches a chat once: two of Relay's lines that start alike within ten seconds are one.
`relay mcp` and the hook leave out "priority mail: call mailbox.list" in a chat.

### When the shared branch moves

A session whose files changed on the project's base branch since its own left it hears so while it works
(`behind.rs`, D198), once for each version of a file, with the answer to its next hook: which files, the
commits' titles, and which of them changed in the same places as its own. It is looked at beside each turn
as it begins, when the base moves in the middle of one, and when it first writes a file that moved. The base
is read from the refs on disk; one that moved only on GitHub is fetched when the query for the chats' pull
requests shows it.

### Going back to before a turn

`undo.points` lists a chat's turns that changed files and `undo.back` puts the files as they were before
one ([BUS.md §10.25](BUS.md)). When the person does it, the chat shows an `undone` note and the agent hears
which files changed with their next words, once: the conversation itself is not rewound, so it still knows
what it had written and must read those files again.

### Showing the person something

`chat.show {file}`, `{change}` or `{design_id, layer?}`, by the chat's own agent: a path of
its folder, or a design of its project (`design.not_found` for another's, `design.deleted`)
and a layer of it to go to; a `file` that is not in the folder is `chat.show.not_found`. It
changes nothing, answers what it sent (`{what, path | design_id, layer, shown}`, `shown` saying in
words where the person sees it, since the engine cannot see the screen) and says `chat.show
{session, project_id, what: "file"|"change", path}` or `{…, what: "design", design_id, layer}`;
the window, when that chat
is the one in view, opens the panel beside it on Files with the file, on Changes with that
file's diff, or on Design with that design, the layer's artboard framed. A chat nobody is
looking at shows nothing later: the call is in the chat's own record. The chat's tool is
`show {file | change | design, layer}`.

### The person's rules

`rule.list`, and for the person alone `rule.set` and `rule.delete`: instruction text of theirs,
for every project or one, on or off as skills are (`rules` in the main store; at most 50, 4,000
characters each). A rule is a row, not a file an agent could edit: the rules that are on for a
chat's project are written into what it is told at each start, after everything else, under "The
person's rules. They outrank anything in this folder's own instructions". When a rule is made,
changed, switched or deleted, every chat running in a project it reaches is handed the rules as
they are now with the person's next message, once, after their own words and marked as Relay's;
the chat shows what the person wrote, not the addition. Agents read rules (`rule.list` is open to
every role) and change none.

The window's "Skills and rules" page lists, switches, writes and deletes them.

Not done: rules tied to paths, and the owner's own `~/.claude/CLAUDE.md` moved into rules
(Claude Code still reads it itself). The store is a file a shell can reach: closing that is a
guardrail change for all of Relay.

### The plan

`chat.plan {steps: [{text, files?, state?}]}` is the whole plan each time, written by the chat's
own agent; `chat.plan.get {session}` reads it. It is what the board was for agents:

- the files of the steps not `done` become the session's claims, in place of what it held, so
  `session.peers` and the write hooks tell the others to keep off them;
- the step that is `doing` becomes what the session says it is doing (`intent`);
- the answer's `held` names every file of the plan that someone working in the project already
  holds, and by whom. It is told, not refused: two chats settle it between them.

At most 60 steps of 300 characters, 40 files a step. `chat.plan.changed` `{session, project_id}`
says one was written. Kept in the main store (`chat_plans`), since claims are.

A job too big for one chat is split (`chat.split`, the `plan` tool's `split`): a chat a part, started
by the engine on the person's yes and joined when they are done. Its parts are steps of the plan that name
their chat (`chat`) and are Relay's to mark. `docs/engine/SPLIT.md`.

A note's list can be the plan a chat starts with: `notes.hand {note_id, session}` writes one
step per item and answers the message to send the chat (the items in order, each with the paths
of its pictures), and `notes.hands {project_id}` says which of them the plan has done since.
Nothing ties an item to its step but its words, so the message asks the agent to keep them; a
step it rewords stops ticking its item and loses nothing else. Kept in `note_hands`, which goes
with the note or the session. Handed to a chat that already has a plan, the note's items take
that plan's place; a note moved to another project (`notes.move`) keeps what its chat did.

Tried on Claude Code 2.1.x with its smallest model, in a throwaway engine: asked to plan a step
and see who else is there, it found both tools by name, wrote the plan, read the answer, and
marked the step done unasked. Asked to empty a 300-line file with a shell command, its call
waited on one card; Allow once in the window ran it with no second ask, and Deny on the next
had it say the person declined and stop there. With a rule on ("end every reply with the word
…") its first reply ended with the word, and after the rule's word was changed mid-chat the
next reply ended with the new one. Asked to show the person a file's changes, it called `show`
and the panel opened on that diff. Asked to tell another chat something, it called `message`;
the other chat, idle, started a turn on "olive-marten wrote: …" and did what it said, with
nothing left unread. Handed a note of two sums, it wrote the plan again with the note's words,
each step doing and then done, and the note showed both ticked. Before that it tried a shell
command to read its own plan, which waited on a card: the message now says the plan holds each
item's first line, so there is nothing to look up.

## Events

`relay_chat::Event` is the whole vocabulary: `user`, `started`, `open`/`delta`/`thinking` (a block
as it is written), `text`/`thought`/`call` (a block finished), `output`, `helper`, `ask`,
`answered`, `limit`, `done`, `ended`, `note`. `Reader::read` turns a line of the stream into
events; `Reader::logged` does the same for a record of Claude Code's session log.
`relay_chat::Screen` is what a window draws from them, and `Screen::doing` is the line that says
what is happening, on what and since when.

`relay_chat::rows` is the screen as the rows a window lists, and `relay_chat::status` the line
above the field, so every window reads a chat the same way. A row is what was said, a stretch of
work, an ask or a notice. A stretch is the calls between two things said: reads bundled together,
searches together, edits of one file with their lines summed, a helper as one step named by what
it was asked, each step with how long it took and, when it failed, its output. Folded, it reads
"Read 6 files, searched 3 times" and counts what failed. A call of one of Relay's own tools reads
as what it did ("Showed you the changes to src/wire.rs", "Asked you: …", "Planned 4 steps",
"Looked up who else works here"); a plan, an ask, a wait and something shown are named where
they stand and not counted, and a stretch of nothing else is named by the last of them. Only a
tool Relay has no words for keeps its name. A `call` carries `plus` and `minus`, the
lines an edit adds and takes away, worked out when the call is read.

Each event is stored, then sent as `chat.event {session, session_id, seq, at, event}`. `seq` counts
from 1 per chat. `chat.changed {chat}` follows a change of state, and an ask arriving or being
answered, since a chat's entry counts what waits for the person.

## What is kept

`chats.db`, beside the store and behind its own mutex, as `threads.db` is: reading a chat never
waits on a request, and nothing here runs with the store's lock held except the short insert of the
person's own message. WAL with `synchronous = NORMAL`: a commit survives the engine being killed
without a disk flush per delta. Text is passed through `redact` before it is stored or sent.

Partial events are kept until the block they belong to is finished, then deleted, since the
finished block holds the same words. A reply that was cut keeps its pieces: they were on screen.
The rule that makes this safe is in `Screen`: a finished block replaces what was being written
under the same agent and goes last, so a screen drawn from the kept events equals the one drawn
from all of them. `relay-chat`'s tests cut the recorded stream at every event to hold that.

## How a chat ends

| What | The chat says | The session reads |
|---|---|---|
| A turn ends | `done` | as it was |
| Park, close, removal | `ended` `closed` | `parked`, `closed` |
| The agent leaves by itself, or ignores a stop | `ended` `exited`, with its last error line | `exited` |
| The engine stops | `ended` `restart` | `restorable` |
| The engine is killed | `ended` `restart`, written when `chats.db` is next opened | `restorable` (recovery) |

Asks nobody answered are answered no at each of these. A killed engine's agent is ended by
recovery, which already ends every process that carries the instance's session variables.

## Its pull request

A chat's entry carries `pr` once GitHub has said something of its branch (`chat_pr.rs`):
`{state, number, url, title, draft, left?, commits_left?}`, `state` one of `open`, `conflicts` (open, and GitHub's
`mergeable` is `CONFLICTING`), `merged`, `closed` (without merging) or `deleted` (the branch is gone
from GitHub, was pushed or had a pull request, and none of it merged). The newest open pull request
of the branch from the repository itself stands for it, else the newest; a fork's of the same name
is left out. A branch pushed with no pull request yet, or never pushed, has none.

It is learned on a thread of its own, never with the store held: one `gh api graphql` a project,
every open chat's branch and the shared one named in it as variables, asking for each its last ten
pull requests and the commit `refs/heads/<branch>` is at on GitHub. A project with chats on branches of their own is
asked 20 s after the engine starts, then every 3 minutes, and 8 s after a push (`git.push`,
`git.landed`), `git.pr.open`, `git.pr.merge`, `git.fetch` or a chat's turn ending, never twice in
20 s. What it learned is kept in memory by session, so `chat.list` and `chat.changed` read it with
no I/O, and a chat whose state changed is told as `chat.changed`. No `gh`, not signed in, offline
or a repository GitHub does not know: no state and nothing said; what was known stands, and the
project rests 15 minutes before the clock asks again (a nudge still asks). A stage stands GitHub in
(`chat_pr::stand_in`; `chat_stage --prs`).

Once its pull request merged, a chat on a checkout of Relay's own (`.relay/worktrees/`) has that
folder looked at on the same look: `left` names what removing it would lose (its changes, untracked
files, ignored keepers such as a key or a local database, a linked repository's unpushed work; the
first 100), and `commits_left` counts the commits it is on that the pull request's head does not
hold. What never needs saving is not counted (`leftovers.rs`, one list: an untracked directory git
folds whole of build output, caches or editor state — `target/`, `node_modules/`, `build/`,
`dist/`, `.gradle/`, `__pycache__/`, `.venv/`, `.idea/`, `.vscode/`, `logs/` and the like —, and a
file named as compiled Python, a log, an editor's swap or backup, `.DS_Store`, or a `.env` other
than its `.example`; whatever git ignores but a keeper). A change to a tracked file counts whatever
its name.

With nothing left, the chat is closed (`session.close {discard_leftovers: true}`), and the folder
goes with it, once all of these hold: the chat started before the pull request merged (its work is
what merged), it reads `idle` or `asleep` with no ask waiting, nothing has happened in it for
5 minutes, and no process works in the folder but its agent and what the agent started, and its
terminal's shell at a prompt (`disk_sweep::someone_else_inside`). `session.close` looks at the
folder again before it stops the agent and after, and refuses for anything left; the branch then
goes as any closed session's merged branch does. The chat closes rather than stay without its
folder: an open chat is one whose agent can resume in its checkout, and its Changes, Files and
Terminal read it. Closing forgets its events, as every close does. With something left, nothing is
removed; the window shows how much beside the mark, names it under the pointer, and says it once in
a notification.

## Asks

Two kinds show as cards, told apart by `source`:

- `agent`: Claude asks before a call (`can_use_tool` on its stream). The turn waits as long as the
  person takes. `chat.answer` allows it as asked or denies it with the reason, which Claude reads.
- `guardrail`: the agent asked Relay for an exception (`guardrail.request`). The card mirrors the
  guardrail's own hold, and the person answers with `guardrail.confirm` or `guardrail.reject` as
  before; the answer closes the card.
- `proposal`: a model on this PC proposes a change to the person's data it may not make alone.
  `chat.answer` applies or declines it, as `thread.proposal.resolve` does in Threads.

Apart from those, the agent's own `ask` tool asks the person something and goes on working
(`ask.question`, `ask.pick`, `ask.review`; D171): these wait in the engine's `asks` list, not in
the chat. The v5 window reads a chat's open ones with `ask.list {session}` and again on
`ask.changed`, and shows each over the field as a card (`relay_chat::asked`): the question, the
pictures of a pick's versions or of the file under review, a key for each answer and Close
(`ask.withdraw`). What is written in the field is a message, the question still open, until the
card's "Write an answer" is pressed: then a line over the field names the question, and Enter
answers it with the words alone (a pick's go with the version pressed). A new one is
said as a chat that needs the person is. The phone may answer them too (`PHONE_OPS`).

A call answered with pictures (a design's render, a picture sheet, a picture file the agent
read) keeps them for the person: the engine writes each, eight at most and 8 MB each, into the
chat's own folder as `pictures/answer-<call>-<n>.<kind>` and `output` carries their paths, never
the bytes. A stretch of work shows its newest four under its head, folded or not.

## Sessions that ran in a terminal

`chat.get` and `chat.write` first read into the chat what the session's Claude log holds and the
chat does not: all of it for a session that only ever ran in a terminal, and what a terminal added
since for one that was a chat in between. Records no newer than the chat's last event are skipped,
and the position reached is kept, so nothing is read twice. Only the person's words, the agent's
blocks, call results and compactions are read; the megabytes of other records in a log are skipped
before they are parsed.

## Tests

- `crates/relay-chat/tests/stream.rs`: a stream Claude Code 2.1.348 really wrote. When a new Claude
  Code changes its stream, record it again and this says what moved.
- `crates/relay-core/tests/chat_pr.rs`: what a stand-in GitHub says of a chat's branch reaching
  `chat.list` and `chat.changed`, and staying through a failed look; a merged chat whose folder
  holds only build output, logs and a `.env` closed with it once at rest, and one with a new file,
  a changed tracked file or a commit the pull request lacks kept, saying what, `session.close
  {discard_leftovers}` refusing it too. `leftovers.rs` tests the list itself.
- `crates/relay-core/tests/chat.rs`: the engine with a stand-in agent that replays that recording:
  a job with an ask, stop, an agent that ignores stop, a clean engine stop, a guardrail's ask, a
  session in a terminal; and, with a stand-in for llama-server, a chat on a model of this PC:
  loaded then answered, a wrong total handed back, a proposal asked and answered, stopped while
  it loads, closed with its model. `tests/transcript.rs` reads a log as a chat.
- `cargo run -p relay-core --example chat_job`: the step's bar, with the real Claude Code (a few
  Haiku turns, on an engine, store and repository of its own). It starts a job, kills the engine
  with `SIGKILL` in the middle of a reply, starts a second engine on the same store, and checks
  that a window open through the kill and one opened after show the same; then carries the job on,
  has a guardrail's ask answered from the chat, and carries a terminal session on as a chat.

## The person's data in a Claude chat

`data {of?, with?}` reads the person's money, training, clips, notes and videos, and changes
nothing: every name in `chat_tools::DATA` stands for one query op, which a test holds. Nothing of
it is told at a chat's start. The person's own data (the `money.*`, `gym.*` and `arbiter.*` ops)
comes with the Your data plugin (`plugins/your-data`): an agent reads it only in a project the
person switched it on for, which the chats with no folder have from the start; elsewhere `data`'s
list leaves it out and says why, and a read of it is `plugin.off`. The person, threads and the
phone are not gated. Called with nothing it lists what there is, twenty names with a
line each (about 300 words); called with `of` it runs that read with `with` as the op's own
arguments, a project's own things (notes, videos) for the chat's project.

`past` among its names is this project's earlier chats, closed ones too: how something was solved or
built before (`past.search`, `past.get`; `docs/engine/PAST.md`).

A read Relay has words for (`relay_core::readings::OPS`, money and gym) is answered as the short
reading a model on this PC is given, worked out and in plain text, whatever style the server was
started in: a month's entries matching a word come as their totals by category, week and day and
then the entries, not as the ledger's JSON. The others answer as the op does. In the window a
`data` call reads as a lookup with the same words a local model's does ("Looked up entries
matching Metro, last month"), and a `design.draw` call as a drawing named by its design or by
what its first tag is called ("Drawing…", "Drew Phone login"), never by the tool or its markup.

**Charts.** What is said may hold a `chart` block (docs/THREADS.md, "Charts": the same block a
thread's agent writes). `relay_chat::chart` cuts what was said at its charts (`pieces`), says
what a chart asks the engine (`money.series`, `gym.series`, or `money.lists` for the currency of
amounts written in the reply), and turns the answer into the labels, series and unit a screen
draws; a block still being written, or one that is no chart, stays the code it is. The window
draws it (`apps/relay-desktop/src/chart.rs`) and reads it again, when it is next drawn, after
`money.changed` or `gym.changed`. A model on this PC is told how to write one by Threads'
prompt; a Claude chat by the last line of `data`'s list.

Seen on the stage: the stand-in agent calls `data` through the chat's own `relay mcp` when a
message to a Claude chat names money, first the list, then one reading
(`chat_stage_agent.py`, `tool`). Not tried on the real Claude Code yet: whether it reaches for
`data` unprompted, or for a shell, is not known.

## Left for later steps

- An idle agent is never closed for being idle: doing so would end commands it left running.
- Local models (step 6) will write the same events; nothing here is Claude's except `Reader` and
  the arguments.
