# Relay on Android

`apps/relay-android` is Relay's phone app: native Android (Kotlin, Jetpack Compose, Room on
SQLite), no web view, no on-device model. It replaced the Expo app that lived in
`apps/relay-mobile`. Tally is a separate app (`apps/tally`, in Rust) and is not part of it.

It is chat first, as Claude's own app is (design 14, "Phone app · chat-first redesign"), and it
shows no terminal: everything an agent's terminal asked for is a button. **Home** greets the
person, says in one pill what needs them, offers a row of things to start, and has one message box
whose chip says where it sends: a project, where the words open the New agent form with them as its
task, or Tally, Arbiter or Avex, where they start a thread. The **drawer** has New chat, Agents,
Board, Inbox, Changes, Files, Designs (the desktop's top-bar keys) and Notes, the three spaces as
tiles, the agents at work, the recent threads, the projects, and the person and their PC at the foot
(where the link stands, which was the status bar's; the person glyph until Settings has their name).
There is no Dev | Threads switch.

**Agents** lists every project's agents in one place, under each project's name, what needs the
person first and then the newest. A field finds one by what it is doing, its name, its task, its
branch or its project; chips keep only the ones that need the person, are working, are ready or are
parked, and one project or all of them (a project's row in the drawer opens it on that project,
with Files, Changes and Designs beside). Each agent is told apart the same way wherever it is
listed (`ui/dev/Identity.kt`): a badge in a colour of its own, picked from its name, with its
name's initials and its lamp; a title that is its intent, else its task's title, else its name; and
a line with its name, its project, its role and its task, then its state and when it last said
anything. The card's one key is the one its state offers, and a tap opens its conversation, whose
header carries the same badge and title.

The rest follows the same design. The **board** shows one column at a time under a row of pill
tabs, its cards saying who is on a task in words, with New task as a floating key; a **task**
opens with its agent on a card (Open chat), or "Start an agent on it", and its foot moves it on
(Start an agent, Send to review, Approve). **Changes** (the Git page) opens with how much changed,
across how many files, then the files on cards that open to their diffs ("In the next commit",
"Include all"), then Commit, Push and the pull request. The **inbox** puts what needs the person
first (held commands, agents waiting on an answer), then finished work, then earlier
notifications. **New agent** asks what it should do first, then the project, who works on it and
how hard it thinks, with Start agent across the foot. **Tally**, **Arbiter** and **Avex** have pill
tabs and a box at the foot whose words start a thread about that space.

Settings › Appearance picks a **background** (Grey, Slate, Midnight, Forest, Plum, Black) and an
**accent** (Clay, Ocean, Sage, Iris, Rose, Amber, Mint), with a preview of the pair
(`ui/theme/Theme.kt`: `Palette.BASES`, `Accent`; stored as `palette` and `accent`, where the PC's
older `matte`, `dark` and `oled` still read). The accent is the primary key, the send key,
switches and selections; words and lamps keep their colours in every theme. Geist and Sora are the
desktop's bundled files, glyph geometry comes from `icons.rs` (`ui/kit/Glyphs.kt`) with the phone's
own in `ui/kit/Icon.kt`, and the agent's replies are set in the phone's serif.

## One set of data

The phone is a window onto the PC and also holds the PC's data itself:

- **The replica.** Everything the PC owns that the phone shows (workspaces, projects, agents,
  tasks, modules, notes, mail, notifications, guardrail holds, threads and their messages,
  labels) is kept in the phone's Room database as the JSON the bus returned. On connecting the
  phone reads it all (`Syncer`, `Fetch.All`), then follows the PC's events: a `noun.changed`
  carrying the row is written as it is, a hint (`task_id`, `bulk`) is read again, `bus.lagged`
  reads everything again (BUS.md §1.3, §3.3). Anything a screen reads that is not an entity (git
  status, a folder, a file, usage, the budget) is cached by its op and payload, so a screen opened
  before shows its last answer with the PC away, marked "Saved on this phone".
- **The outbox.** An edit made on the phone (a task moved, a note written, mail to an agent, a
  message in a thread, a notification read, an agent asked to start) is written to the outbox
  with the bus request id it will be sent with, and shown at once as an overlay on the PC's row.
  With the PC in reach it is sent straight away; without, it waits. Because the request id is the
  idempotency key (BUS.md §5.3), an edit whose answer was lost is sent again under the same id and
  runs once. Entries go in order; a later edit that needs an earlier one's answer (a label on a task
  made offline) names it (`{"$ref": "<entry>", "path": "id"}`) and waits for it.
- **Conflicts.** Edits carry the original values of the fields they change (`expected`, as the
  desktop's editors do). If the PC changed the same field meanwhile, it refuses
  (`*.edit_conflict`) and the entry is parked, not retried: the Outbox page offers **Keep mine**
  (sent again without the check) or **Use the PC's** (dropped; the row goes back to the PC's).
  Fields nobody else touched simply merge. Other refusals are parked the same way with **Try
  again** / **Drop**. A parked entry never blocks unrelated ones behind it. Only the link being
  down or timing out, the PC quitting, or a `*.busy` / `*.rate_limited` answer leaves an entry
  waiting to be sent again; any other refusal, `unavailable` ones included (a provider not
  installed, a spawn that failed), is the PC's answer and parks it. Try again sends it under a
  new id, and a create's temp row and the entries that wait on its answer follow that id. An
  entry sent without an answer can be dropped too; the PC may have it already. A thread takes one
  message at a time: one refused with `thread.busy` (the agent is still answering) is queued
  again under a new id and sent when `thread.changed` says the turn is over.

The PC stays the authority for this data: it is where the agents, repositories and worktrees
are. The phone's copy converges on it, and the phone's edits converge into it.

The rules are in the pure-JVM module (`core/`): `wire/` (the door's handshake and the bus
envelopes, byte for byte as `crates/relay-remote` and `crates/relay-bus` speak them), `link/`
(dialing every route, proof, keepalive, reconnect), `sync/` (`Ledger`, `Optimistic`, `Outbox`,
`Syncer`), `term/` (the terminal emulator) and `Hub`, which puts them together. The app module
(`app/`) adds Room, OkHttp, the screens, and the background link.

## The PC on, off, or with Relay closed

| the PC | what the phone does |
| --- | --- |
| on, Relay running (desktop open or not) | live: terminals, events, edits applied at once |
| on, Relay closed | with the door running at login (`deploy/relay-door.service`), the door starts the engine when the phone connects; the phone says "starting Relay on <PC>" meanwhile |
| asleep | **Wake the PC** sends a Wake-on-LAN packet from the phone when it is on the same network; the PC told the phone its network cards' addresses in the door's welcome, once the phone was in |
| off or out of reach | everything readable from the replica; edits wait in the outbox and go, once, when the PC is back |

The desktop app was never needed for the phone: the engine (`relay serve`) is its own process and
outlives the window (ARCHITECTURE.md). What was missing is something to start the engine after a
reboot. `relay remote serve --start-engine` is that: a small door, started at login, that starts
`relay serve` for the same instance when a paired phone is admitted and none answers, then fronts
it. The engine it starts is in its own process group and outlives the door (`KillMode=process` in
the unit), so restarting the door never ends an agent. `./run.sh` reuses the engine if it is the
binary it just built; its own door stays shut while this one holds the port, and this one fronts
it. Install:

```fish
mkdir -p ~/.config/systemd/user && cp deploy/relay-door.service ~/.config/systemd/user/
# edit ExecStart to your checkout's target/debug/relay, then
systemctl --user enable --now relay-door
```

There is no server in any of this. The routes are the person's own network, Tailscale, or a
rendezvous the person runs (docs/MOBILE.md §3–4); nothing goes through anyone else's. There is no
push service either: notifications come from the link while **Stay connected** keeps it open in
the background (an ongoing notification), and otherwise from a catch-up every half hour
(WorkManager) that reaches the PC, sends the outbox and reads what changed.

## The server's copy

A phone may also pair with the cloud copy on your server (`docs/CLOUD.md`): on the PC's page,
**Your server's copy** takes a link from `relay --instance stable remote pair --via-only` run on
the server; pairing through the server offers it through Discord right after the PC is paired
(enroll kind `relay-cloud`) and takes a pasted link while the bot does not know that kind. It is a
second, data-only host and never replaces the PC. Once the PC's link has been down for three
seconds (not when it was disconnected on the phone, and not while the copy refuses this phone),
the phone dials the copy and asks it only for the ledger's and the training history's
reads (`Hub.CLOUD_READS`, the reads in `CLOUD_OPS`): their answers are cached as the PC's are and
say "From your server's copy" instead of "Saved on this phone", and the copy's events mark them
stale. Edits, acts, the outbox and the full resync go to the PC alone, and the copy's link stops
as soon as the PC's is back. A door's welcome names the op list it opens (`ops`: `phone` on a PC,
`cloud` on a cloud copy), so the app refuses a cloud copy where it expects a PC, and the other
way round.

`relay cloud connect` also points the PC's rendezvous at the server's (`wss://<server>/relay`)
when none is set, so a phone paired through the server is handed a route through it too; the
server must list the room it prints in `RELAY_RENDEZVOUS_ROOMS`. A rendezvous set before is kept.

## Agents as a conversation

Tapping an agent opens it as a conversation, not a terminal: the person's messages as bubbles,
the agent's words as text, and what it did as quiet lines ("Ran `cargo test`", "Edited
`src/main.rs`") that open to show the answer's head; three or more in a row fold into one line
("Ran 3 commands, edited 2 files"). It reads the log the provider keeps anyway, Claude Code's
`projects/<cwd>/<id>.jsonl` or Codex's rollout, through `session.transcript` (BUS.md), from a
cursor: about once a second while the agent works, less while it waits. Nothing new runs on the
PC and nothing streams.

Typing still goes to the agent's terminal (`session.input`): the text, then Enter, several lines
as one bracketed paste. Both conversations, an agent's and a thread's, are drawn as Claude's own
app draws one (`ui/threads/Talk.kt`): the person's words in a rounded bubble, the agent's in a
serif across the column, reasoning folded to a "Thought process" line, Claude's spark while it
works, and Claude's bar at the foot: one rounded box, the words on top, round keys under them.
In an agent's bar, **+** attaches a photo or screenshot (shrunk to 2048 px, sent to the agent's
checkout with `session.upload` as soon as it is picked, and named in the message by its path,
which both CLIs read as the picture); the settings key opens the Commands sheet below; its
permission mode as Claude Code's footer says it sits where Claude's app names its model, and a tap
cycles it. The round key sends, stops a working agent (Esc) with nothing
typed, is Enter while the agent asks something, and is the microphone otherwise.
Its plan (Claude Code's to-do list, Codex's `update_plan`) is pinned under the header while any
of it is left: how far along it is and the step under way, opening to every step. When the
agent is held at a question in its terminal (a permission, a menu), the phone follows the
terminal unseen while the question shows, reads the question off it, and offers each numbered
answer as a button, the first one in the accent, and Cancel (Esc); a yes/no prompt is Yes and
No. Over the message box, **Stop** (while it works), **Review changes** and **Commands**; Commands
opens a sheet with Stop, Free memory (`/compact`), Start fresh (`/clear`, Codex's `/new`), how much
it does alone (its mode, changed as Shift-Tab does) and "Ask it to…" rows for its commands and
skills. No screen of the phone opens the agent's terminal. The conversation is kept on
the phone, so it opens with the PC away.

## The rest of Dev

A task takes comments, and a done one has **Reopen** (`task.unapprove`, with the undo its
approval stored); its attachments are listed but not opened, since no op reads their bytes. A
note's checkboxes tick in place (`notes.update`, the old body as `expected`), **Create task** makes
one in Backlog from the note, and the note's tasks show under its title. The Guardrails page lists
the active exceptions (revoked on the PC) and its form says of each field whether it is set here or
inherited (`guardrail.config.layers`). A plugin or a skill opens to a read-only page; Git's
**Clean merged** names the branches it will delete before it does (`git.branch.clean_merged`, a dry
run first); Files moves a file, lists what was trashed with **Restore**, and finds in a file; and
Design lists a project's canvases and draws their pages as the PC does, read only (next section).

## A shell on the PC

**Shell** under "Who works on it" on New agent (or **New shell** in search) opens the owner's own
login shell on the PC (their passwd entry's: fish here), in a real PTY in the project's folder, on
its terminal: `session.create {project_id, provider: "shell"}` then `session.spawn`. `sudo` asks for
its password there, since the PTY is real. A shell is not an agent: no checkout, branch, hooks,
brief, MCP servers, task or pair, and none of an agent's `RELAY_*` variables. It is never counted as
working and never shown to agents as a peer.

- **Only the person opens one**, from the desktop or a paired phone. Agents, a thread's agent (the
  assistant, Aide) and the assistant's asks are refused, even for kinds of ask let through without
  asking, and none of them reads a shell's screen. The cloud door has no sessions at all.
- **The `relay` CLI is not available inside a Relay shell.** A process in a shell's tree may not
  claim `user` (D165), exactly as one in an agent's may not, and the refusal says so; use the app,
  the phone or a terminal outside Relay.
- **Nothing it shows is kept.** Keystrokes never reach the store or the audit log (D148), and a
  shell's screen is never written to the store: parked, or after Relay restarts, it comes back blank.
- **A shell is only as private as D165.** Another process of the same user outside the engine's
  tree (a `systemd-run --user` unit, a tmux server started elsewhere) can claim `user` on the socket
  like any terminal of yours, and so type into a shell or read it.
- **A shell opened while the PC is away** waits in the outbox for two minutes at most; after that
  it is dropped ("The PC was away; open the shell again"), rather than opening long after it was
  wanted.

## Threads on the phone

A thread's message box takes pictures as the agent chat's does (`ui/dev/Attach.kt` serves both):
up to four photos or screenshots, each shrunk to 2048 px and sent to the PC as soon as it is
picked (`thread.upload`), so the message names them by id (`images`), with or without words.
Picking needs the PC; a message naming pictures already sent may wait in the outbox like any
other, and its bubble shows them meanwhile (`Optimistic` carries `images` into the shown body).
The key is offered only on a Claude model: a thread on one of the PC's own models says pictures
need a Claude model, and a message the PC refuses for it (`thread.images_unsupported`) says so
under its bubble, and its Send again sends it with its pictures in its place. A message's pictures
are read once with `thread.image` and kept in the app's cache (the op cache keeps at most 600,000
characters of an answer), so they show with the PC away, or once it is back; a tap opens one full
screen, and a long press opens the message's keys, which a message of pictures alone has no words
for.

A chart block may carry the reply's own numbers instead of a question (`data`), for what the
ledger does not hold, such as what is to come: amounts as decimals (numbers or strings) in the
ledger's currency, or figures in a `unit` ("kg", "%", "" for a count). A point missing or not a
number is left out rather than drawn as 0; a `projected` series is dashed on a line and lighter
as bars, and its key says "(projected)". The card's foot says they are Claude's numbers, not
Tally's, and that it does not redraw (`ui/threads/Charts.kt`, `readWritten`).

A thread's agent asking first shows as the PC's card (`ui/threads/Proposals.kt`): its rows read
from the ledger by `thread.proposal.list` (again on `thread.proposal` and `money.changed`), the act
on its key and **Not now**, **Review again** when a row moved since, and once answered Done with
**Undo**, Not done, Failed or Undone. A changed entry's card has Undo and Redo (`money.tx.update`
with only the fields that changed); one that gave an entry its first category has none. The model
picker lists the PC's own models under On this PC (`thread.models`); picking one loads it
(`thread.pick`), and its chip says "· loading" until it answers. Such a model has no effort and no
pictures. A new thread has a Tally | Arbiter | Avex switch: its line, its questions and the line
under the message box follow it, Avex's questions read from `gym.summary`.

Tally's panel has Overview, Entries (back and forward a period, a search, one account or
category, 60 at a time), Plan (read only: each category's budget, last month's spending and the
average of the last three months) and Invest, whose Activity deletes a line with Undo. Arbiter has
Overview, Orders and a read-only Settings; a strategy opens its own page with its rule, its price
and trades, its records, its limits, its decisions and its orders. Avex's Workouts shows cardio and
rest days among the workouts by month; its Lifts are grouped moving up, holding and slipping, and a
lift opens its own page. Each page has the desktop's Ask keys, and a bill, an entry, an account or
a holding opens to the question it asks; asking starts a new thread with those words.

## Design on the phone

Design is read only on the phone; an agent changes it (Ask, below). **Design** in a project lists its canvases (`design.list`, the deleted ones
apart) as the gallery's cards do: title, the terminal it belongs to with its lamp or "Project only",
when it last changed and by whom, its pages and its layers. A design opens to its page, one at a time
(`design.get` with `pages_only` for the page chips, then with `page`; a PC too old for the flag is read
whole), drawn on a canvas under the chips with the page's top-level frames listed by name and size.
It reads again when the design changes, so an agent's drawing shows while the screen stays open. A tap
opens the page full screen: fitted, pinched up to 8 times, panned, a double tap fits it again.

What it draws is what the PC draws at rest, by ports of the PC's rules rather than a second
design (`apps/relay-android/core/.../core/design/`, drawn by `ui/code/DesignCanvas.kt`): auto
layout in rows, columns and wraps, hugging text and stickies, pins, absolute children, min and max
sizes and scrolling frames (each at its start); every kind (frames, groups, rectangles, ellipses with
arcs, polygons and stars, lines and connectors in their routes, pen paths, stickies, icons (a saved icon by
the outline its node carries, `icon_path`), text with its runs, and
pictures) with fills, linear, radial and conic gradients (a radial or conic one at its `center`, a radial one to its `radius`), strokes with dashes and ends, borders of
their own width on each side, per-corner radii, inner and drop shadows, opacity, blend modes, rotation and flips; and a design's named colours
and styles, resolved as the PC resolves them (`skip_checks` changes nothing drawn: it is for the
PC's checks; nor do `component`, `instance_of` and `overrides`, since an instance is real nodes the
PC keeps in step, nor `chart` and `generated`: a chart is drawn as its frame's children, which the
phone draws as any). Words are set by Compose in the fonts the app carries (Geist,
Geist Mono, Sora, Fira Sans, Fira Sans Condensed, Fira Mono; any other family is the phone's sans
serif), so a line may break a word earlier or later than on the PC. Pictures are read with
`design.asset.get` in pieces of at most 3 MiB, kept on the phone (64 MiB, the least recently drawn
going first), decoded to at most 2,048 px on a side and shown as a placeholder until they arrive; two
are read at a time.

What it leaves out, said in a line under each page ("Not drawn on the phone: …") and never silently:

- a layer's blur, frosted glass (`backdrop_blur`: what lies under the layer is drawn sharp through its
  fill), and the glow a text, line, path or icon casts as a shadow (other layers' shadows are drawn);
- SVG pictures (the phone has no SVG decoder and does not read them), shown as a placeholder;
- a line's words, its arrowheads other than a triangle and the sides a connector joins (it aims at each
  node's middle), a text's outline and gradient (hollow letters are filled with their outline's colour),
  a picture's `position` and `adjust`, a polygon's rounded corners, and a stroke's place: each layer is
  drawn in its plain form;
- a frame's 3D object (`model`): the frame is drawn, the object is the PC's to show;
- motion: a layer that moves is drawn at rest, and the line says the PC plays it;
- layers of a kind, and the contents of a frame with an auto layout, from a newer Relay, and layers
  nested more than 64 deep. A node whose fields a newer Relay wrote that this phone cannot read is
  left out or drawn without that field, and the screen says how many.

**Ask** (the pen key over a design or a page) is the PC's Ask for a whole page: what should change
is written as the PC writes it (`ui/code/DesignAsk.kt`, word for word as `ask.rs` `prompt` with
nothing selected and no picture, held to it by `DesignAskTest`), then either put in the design's
own agent's message box, its conversation open and the words ready to send, or given to the New
agent form as its task. The phone has no selection and sends no picture.

It does not edit, restore, delete for good or export; a stock photo's credit is read but no
screen shows it; and Play, the inspector and the time bar are the PC's.

Two tests tie it to the PC. `crates/relay-client/tests/phone_fixtures.rs` lays out every case of
`core/src/test/resources/design/layout-cases.json` with the PC's own code and holds the icon set
(`core/src/main/resources/design/icons.json`) to the PC's, name for name; `DesignLayoutTest` and
`DesignShapesTest` hold the Kotlin port to the same file. `crates/relay-bus/tests/phone_fixture.rs`
fails when a node gains a field, kind or enum value that `get-reply.json` does not use. So a change
to the PC's layout, shapes or node model fails `cargo test` until the fixture says what it does, and
the changed fixture fails here until the port follows: **a rule changed on one side is changed on
the other in the same piece of work.**

## On the phone itself

- **Notifications** say when an agent is held by a guardrail, blocked, or done. A held command's
  notification has **Deny** and **Allow once**, and an agent's request for an exception has **Deny**
  and **Approve once**, which lifts the rule for one use whatever the agent asked for (Android 12
  and up asks for the phone's unlock first); in the app the card offers **Approve once** and
  **Approve for this session**, the agent's ask first, as the desktop does. A blocked agent's
  notification has **Reply**, which sends it priority mail it reads at its next step. A key that
  cannot reach the PC says so on its notification.
- **Share to Relay**: text from any app becomes a task, a note, a new thread, or mail to an agent.
- **Shortcuts** on the launcher icon: New agent, New task, New thread, Inbox.
- **Search** finds pages, projects, agents, tasks, notes and threads in the phone's copy, with or
  without the PC.
- **Starting an agent with the PC away** queues it: `session.create` and `session.spawn` wait in
  the outbox and run when the PC is back.

## Security

The same door and the same model as `docs/MOBILE.md` §6: a paired phone acts as `user`, only for
the ops in `PHONE_OPS`, proves its token on every connection without sending it, and the link is
not sealed after the handshake, so use Tailscale or a network you trust. The token is sealed on the
phone with a key in Android's keystore; the pairing and the replica are excluded from cloud backups
and device transfers. Wake-on-LAN targets, like the PC's name and Relay's version, are sent in the welcome, only to a
phone the door has admitted; the greeting before it names nothing.

This app adds to `PHONE_OPS`: an agent's conversation (`session.transcript`), the bottom of its terminal as drawn (`session.screen`: a status line, a permission question) and a picture for it (`session.upload`), the Threads space (`thread.*`, with a message's pictures, `thread.upload` and `thread.image`, the PC's own models, `thread.models` and `thread.pick`, and the cards a thread's agent asks on, `thread.proposal.*`), the ledger's reads for the Tally
panel and the Undo of an entry a thread added or changed, and its Redo (`money.summary/lists/series/tx.list/invest.*`,
`money.tx.delete/restore/update`, `money.invest.delete/restore`, the last also for the Invest page's
Activity), Arbiter's reads, a proposal's answer and its halt and restart keys, Avex's reads, a
task's comments and Reopen (`task.comment`, `task.unapprove`), the guardrail form's layers and the
active exceptions (`guardrail.config.layers`, `guardrail.requests.list`), a skill's page
(`skill.get`), Files' Move and trash (`file.move`, `file.trash.list`) and the design canvases
(`design.list`, `design.get`, and `design.asset.get` for their pictures). A phone still cannot add, import, reset or replace
the ledger except through Tally's sync.

## Building and installing

An Android SDK (platform 37) and JDK 21; Gradle comes with the wrapper.

```fish
cd apps/relay-android
./gradlew :core:test                 # wire, sync, outbox, terminal: JVM only
./gradlew :app:assembleDebug         # app/build/outputs/apk/debug/app-debug.apk
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

`LiveDoorTest` runs the app's own link and sync code (OkHttp, the handshake, the replica on Room,
the outbox) against a real door, on the JVM, with no phone: pair with a code, let the door start
the engine, make a project and a task, edit with the link down, and check both sides agree.

```fish
relay --instance test remote serve --bind 0.0.0.0:7431 --start-engine &   # a door with no engine
set link (relay --instance test remote pair --no-confirm | string match -r 'relay://pair\S+')
RELAY_E2E_LINK=$link RELAY_E2E_REPO=/tmp/relay-e2e ./gradlew :app:testDebugUnitTest --tests '*LiveDoorTest*'
```

Run it against a throwaway engine (another instance, or `XDG_DATA_HOME` / a short
`XDG_RUNTIME_DIR` of its own): it adds a workspace, a project and a paired device there.

The application id is `com.quietsoftware.relay.android` (`.debug` for debug builds); the retired
Expo app was `com.quietsoftware.relay`, so a phone that still has it keeps both until it is
uninstalled. CI (`.github/workflows/relay-android.yml`)
runs the core tests, the app's unit tests, Lint and the APK builds, and uploads the debug APK as
`relay-android-apk`. Pair from the app's first screen with `relay remote pair` on the PC.

### Pairing through your server

Every build can pair through the person's own server, the way Tally 2 connects (docs/CLOUD.md,
"Connecting through your server"): on the first screen, **Server**, type the server's address
(the one Tally uses; a bare host, `https://…` or the PC's `wss://…/relay` all read), then Connect
through my server. The server DMs Allow on Discord, the PC opens a pairing window and asks on its
own screen, and the phone pairs. No scanning, no typing a code, on the WiFi or away from it. The
PC needs `relay cloud connect <server>` once. The address is remembered (`Prefs.server`), and the
Server tab comes first whenever one is known; Scan, Link and Code stay beside it.

### The personal build

`./gradlew :app:assemblePersonal` builds Antho's own copy: the release, plus `app/src/personal`,
which fills in his server's address (`BUILT_IN_SERVER`) so the first screen needs one tap. Only
that source set knows the address: `src/standard` leaves it blank for `debug` and `release`, and
CI fails if the debug or release APK carries it. The personal build keeps the release application
id and signs with the release key when `keystore.properties` is complete, else with the debug key.
