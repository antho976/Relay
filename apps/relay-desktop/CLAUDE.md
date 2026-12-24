# Relay's v5 window: `apps/relay-desktop`

The window of Relay v5 (`docs/V5.md`, design 55), in Rust on GPUI. It is a second window on the
engine Relay runs today: it connects to the engine's socket and links none of its code. Until v4
is taken away (step 9 of the plan), `apps/relay-native` is the window the owner works in.

## Its parts

| File | What it holds |
|---|---|
| `src/link.rs` | The socket: requests on one thread's reader, events to the window. Never called on the window's thread. |
| `src/shell.rs` | The window: title bar, side list of chats by project, the new-chat page, history. A chat with no folder (`project.home`) lists under "Chats", first, like any other; its panel has no Changes, Files or Terminal. The side list's search (Ctrl K from anywhere) finds chats by title, session or folder, newest first, and Enter opens the first. Ctrl K bubbles, so the terminal keeps its own. Its foot is the person: their name and picture (`v5.me`, set in Settings' Look; the picture made small off the window's thread, `settings::picture`), a press opening Settings and a second closing it. The new chat's folder list, as Claude's: a search that takes the keys as it opens (Enter picks the first found), Recent (Start from scratch and the three folders of the newest chats), Folders ("Not found" beside one gone from the disk, looked at off the window's thread when the lists are read and when the list opens), Open a folder (the desktop's picker; the folder is made a workspace of its own when none holds it); it also names the repositories of the person's workspaces that are no project yet (`workspace.discover`, asked when the list opens) and adds one on a press (`project.add`). A chat's row names its session (`spry-walrus`, the name agents and branches use) in place of its key, which shows under the pointer (and a right press) to name it (`chat.rename`, the row becomes the field; a second press on the row and a press on the title over the page do too) and to close it (`session.close`, asked twice; a folder with changes not committed is kept, and the list's foot says nothing of it). Before the session's name, a mark of the chat's pull request when it has one (`ChatView::pr`, docs/engine/CHAT.md "Its pull request"): open in green, with conflicts in yellow, merged in purple, closed in red, its branch deleted in grey, each named in words under the pointer with the pull request's title; the row stays one line. A merged one whose folder the engine kept, for files or commits the pull request does not hold (`ChatPr::left`, `commits_left`; the folder goes by itself when nothing but build output, logs or a `.env` is left), reads "N left" beside its mark, in yellow, and names them under the pointer (`tell::left`). A project's head has a key (and a right press) for a chat started in it and its settings. A new chat is in the list at once: `session.create` with `later`, its checkout made after (docs/engine/CHAT.md, "A chat starts at once"). |
| `src/groups.rs` | Groups of chats (design `docs/design/v5-session-groups.svg`), kept under `v5.groups` in the engine's settings by session: join, leave, name, ungroup, and closed chats dropped (a group of one goes), tested without a window. In `shell.rs` a group lists as one foldable row with its count where its newest chat would, its chats set in under it; a chat's list has "Group with…" (and "Leave group"), and a row dragged onto another groups the two. A grouped chat has its group's chats as tabs over it (what each is doing, Ctrl 1–9, Ctrl Tab), `+` for a new chat in the group, and the group's name before the title. |
| `src/project.rs` | A project's settings: its name, base branch, build and run commands (`project.get`, `project.update`, only what changed), and whether its agents' commands run in Claude Code's sandbox, switched at once, with the folders they may write in from there (from an agent's next start), and what its agents ask before (`project.update {asks}`: Settings' choice, only risky changes, or most commands), chosen at once. A page in the chat's place, read again on `project.changed` while nothing is typed. |
| `src/chat.rs` | One chat: its rows, the line of what is happening, ask cards, the field. Three views, so that one is drawn without the others ("What is drawn again"): `Pane` (the state, the status line and the field), `Said` (the rows, GPUI's own `list`), `Edge` (the scrollbar and "Latest"). The person's own words with a web address in them are HTML (`relay_chat::links::said_html`), each address a link that opens the website (`linked`, `follow`); the agent's replies are markdown, whose bare and `[words](address)` links do the same. A chat on a model of this PC reads the same rows: the load, what was looked up, a proposal's card (Approve, Decline, then Undo), what the answer took. The key under the field names the model and effort ("Fable 5.2 · High") and changes them on a chat that has started (`chat.model`: from the next message). The agent's own questions (`relay_chat::asked`) are cards over the field, half the window at most, each file with its name and opened by a press; the words typed are a message until a card's "Write an answer" ties the field to it (`Pane::writing_to`, said on the line over the field), and are back when the answer is refused. What is typed and not sent waits for the chat (`Draft`, held by the shell) when another is shown. Escape closes the lists under the field. Models are named and offered as Claude Code lists them (`provider.list`'s `models`, read again on `provider.changed`), here, on the new-chat page and in Settings; the families in `shell::MODELS` until it has. A command in a stretch of work opens from its line to what it printed. |
| `src/attach.rs` | Pictures in a chat: those pasted or dropped on a field and held over it until sent (`chat.write`'s `pictures`; a paste is a file under `$XDG_RUNTIME_DIR/relay-v5` until the engine has its copy), and `small`, which makes a picture's file small off the window's thread. A message's pictures are made as high as they are shown when its row is first drawn (`strip`), twenty-four kept at most out of view and none when the chat leaves the window (`Pane::fewer`, `Pane::leave`). Files dropped that are no pictures are named in the field's words (`name`), here and on the new-chat page. |
| `src/chart.rs` | A chart among what was said (`relay_chat::chart`): bars, lines or a ring painted on a canvas from a `chart` block's numbers, read from the engine when first drawn and, after the person's data changed, when next drawn. The label under the pointer is said in words under the plot. |
| `src/cards.rs` | What a reply points at (`relay_chat::links`), as cards among its words: a design or 3D model with its picture and "Open in Design", a file, its changes, a video, a picture the agent made. A link alone on its line is a card; in a sentence it opens the same thing, as does a file linked the usual way. Pictures are made when first drawn, again when the design changed, twelve kept at most out of view and none when the chat leaves. A video file of the folder (`player::is_video`) is a poster with a play key, sized as the picture cards are, that plays in the card (`player`), 640 wide once played; "Open" sends it to Files and "Open in player" to the machine's own (`xdg-open`). |
| `src/panel.rs` | The panel beside a chat: its strip, the tab or page in view, and the tabs' shared pieces. A tab is made the first time it is shown; a closed panel holds nothing. The strip is one line: the tabs the chat has that are not hidden, then the pages that hold one of them (`pages.rs`); when they do not fit, the keys not in view keep only their icons. A page draws its tabs side by side (or one over the other), each slot a cached view of its own, with a line between two that a drag moves; the sizes are stored when the button is let go. `+`, at the strip's end and seen only under the pointer, opens a list: beside a tab alone, the tabs to make a page with; on a page, its tabs ticked on or off, its name, its way of laying out, and removing it. It stays open as what is in view changes, so a third tab is one more press; Escape closes it (the shell hears Escape before a terminal does). A right press on a key opens the same list for it, with hiding a tab; a tab dragged onto another key makes a page of the two, or joins that page. The tabs hidden are listed at the foot of each list, to keep in the strip again. A tab the agent points at (`chat.show`) is shown where it is: on the page in view if it holds it, else on a page that holds a hidden tab, else alone, a hidden one taking a key in its place while it is shown. A tab in a window of its own (`Own`) gives its room on a page to the others; a page whose tabs are all away shows the first one's note and the way back. The panel opens on the tab or page the person last chose (`chosen`, kept while the window runs); for a chat with nothing on it, Changes (no change or commit of the chat's own) and Design (no design the chat drew) are checked first, and the panel opens on the first of those that has something, else on the first page that holds one of the chat's tabs, else Agents, which always shows the chat's own agent. Nothing is drawn in the body until that is settled. |
| `src/pages.rs` | What the panel's strip holds, tested without a window: the tabs (`TABS`, in strip order, with each one's name, icon and stored name), the ones hidden, and the pages, each a list of two or more tabs with the share of the room each takes, a name or none (its tabs name it, "Terminal + Design"), and side by side or one over the other. Kept under `v5.panel` in the engine's settings, so it holds across chats and restarts: `{"hidden": ["files"], "pages": [{"id", "tabs": ["terminal", "design"], "sizes": [0.36, 0.64], "name"?, "stacked"?}]}`. What it reads is made sound: a tab it does not know is left out with its share, a page left with fewer than two tabs goes, shares are even when they do not add up. A tab is on a page once, and a page with the same tabs as another is not made again; a tab taken off a page of two ends the page. |
| `src/changes.rs` | Changes: what the chat did to its folder (`git.work`), one file's diff, the folder's history (by day, each commit a dot on one line and a merge a ring, with its branches, who made it, its short hash and when). A hunk of a file changed in place is taken back from the key in its first changed line's margin (`file.write` with the hash of what was read, so a file changed since is left alone) and put back from the line that says so, which stands until a person picks another file. A read that brings the same text leaves the diff as it is (its place, its selection). A chat gone back to shows what it had when its panel was last open (`panel::Known`, eight chats), then what it has now. |
| `src/files.rs` | Files: the folder as a tree, files opened to read. Read only. A video plays in place of its text (`player`): `file.read` names where it is (`path`) and sends none of its bytes. So does a 3D model (`model`). Either is read again when its file was written again, by its time and not its size alone. Which files changed is read once for the whole folder (`file.tree` with `all_badges`), after the tree is there: folders are listed without asking git. |
| `src/colours.rs` | A file's colours and folds, made where the file was read, off the window's thread: the kit's own highlighter compiles its language's queries as an editor is first drawn (50 ms a file). It is made as the pointer rests on a file's name, and a file whose colours take over 30 ms shows its words first. |
| `src/model.rs` | A `.glb` or `.stl` opened in Files: drawn by what draws a design's models (`solids`), at the size it has on the screen, turned by a drag, its clips played from the keys under it. Its file is read off the window's thread, 256 MB at most; written again, the model before stands, from where it is seen, until the new one is read. |
| `src/player.rs` | A video played in the window, in Files and in a card. At rest a poster (one `ffmpeg` frame grab) and nothing running; played, `ffmpeg` decodes to raw pixels at the width it is drawn (1280 at most) and `ffplay -nodisp` sounds it, both begun together, each frame taken on the window's frame clock (`on_next_frame`) when its time has come. A seek begins both again; pause, a tab left, a card scrolled away (a frame asked for and not drawn), the window hidden (its clock stops: a watch of 0.5 s), the file closed or changed, each kills both. With `V5_TIMES=1` what they say goes to standard error. |
| `src/agents.rs` | Agents: the chat's agent and helpers (`chat.tally`), the plan it keeps (`chat.plan.get`, read only), and who else works in the project (`session.peers`). |
| `src/meters.rs` | The line under the side list: what Relay holds (the window, the engine, each agent, the machine; `app.resources.get`), and a ring of the plan's usage that opens the 5-hour and weekly limits, and those of one model where the plan has them (`usage.get`; the ring is of the limits that stop every model). Read every 15 s while the window is in front, none behind another. Also the small ring the chat's context is drawn with. |
| `src/design.rs` | Design: the design the chat draws (`design.list`, `design.get` a page at a time), there when the Design plugin is on for the project. It opens on the first artboard and goes to what the chat's agent drew last (`design.changed`), to a design the agent points at (`chat.show`) or one opened from the Library; drag, wheel, `+` `-` `0` (and keys for them at its top), a double click for an artboard (on a text, it is written in place). A canvas that changes size keeps its middle. Its last key puts the design in a window of its own, full screen (`Own`, the same `Design`, which the panel finds again and still tells what the agent draws); Esc there with nothing picked, or closing it, brings it back. What is picked, one layer or several, is what the field under the canvas tells the agent to change (`chat.write` with `about`, whose `design` names the layers so the engine hands them over); a plain change of it is done at once with no agent (`design/plain.rs`). While the chat's agent writes a `design.draw` call, what it has written is drawn on a copy of the page (`relay_bus::design::draft`), at every batch of events; `V5_TIMES=1` in the window's environment says on standard error what each such redraw took. |
| `src/design/` | The person's own edits of a design. `edit.rs`: what a press takes hold of (`grab`), a drag shown on a copy of the page (`haul`) and kept as one `design.apply` list on release (`commit`), sent one at a time with what it expects to find; undo and redo (Ctrl Z, Ctrl Shift Z) send the engine's own `inverse`, `lenient`, so what the agent changed since is left; an edit refused is said and the page read again whole. While a hand is on the page (`Design::holds`) nothing is read under it. The keys and the right-press menu are one list (`Act`): delete, duplicate, group, restack, walk the tree, hide, lock, cut, copy, paste, align, looks, export; the menu puts the longer of these in lists of their own. `moves.rs`: what a drag, a handle or a line's end comes to, worked out from the page as it was at the press, with the shared builders (`relay_client::design::{edit, snap}`), as v4 does; tested without a window. `marks.rs`: outlines, handles, ends, snap lines, the sweep and the gaps, drawn over the page and never by `canvas.rs`. `words.rs`: a field over a text, the page laid out with what is typed; a text just drawn is made with its first words, as one edit, or not at all. `strip.rs`: the numbers of what is picked, over the field under the canvas; a number takes a sum, Up and Down step it and a run of them is one edit; the design's named colours stand over it while a colour is typed. `align.rs`: two layers or more lined up with each other by keys in the strip, one with the frame that holds it (Alt with v4's letters, or the menu). `clip.rs`: layers on the clipboard in v4's own form (`application/x-relay-design+json`, by `wl-clipboard-rs`, as the toolkit's clipboard takes no kind of its own), so the two windows paste each other's; a picture or picture files go through `design.asset.add`. `adding.rs`: the row of tools (F R O L T S), there only while nothing is picked, and the layer each makes from a press or a drag, tested without a window. `gaps.rs`: with Alt held, how far what is picked is from the layer under the pointer. `export.rs`: what is picked as PNG files in the person's Pictures folder or as one picture on the clipboard, drawn by `relay-draw` off the window's thread. `looks.rs`: a layer's look copied and pasted (Ctrl Alt C, Ctrl Alt V), and the design's named styles. `find.rs`: the field that finds in a list, there from 8 designs or 16 layers. `layers.rs`: the page's tree, a `uniform_list`, there when its key is on. `moving.rs`: a page's motion played (Space), a thirtieth of a second at a time by a timer only a drawn frame sets, so it costs nothing at rest or out of view. `shelf.rs`: designs named, deleted and put back in the list. `plain.rs`: a plain change asked for in words ("make it green", "bigger", "bold", "delete it", "say Save"), read and done here with no agent, as the edits a hand would make (one Ctrl Z takes it back); words a new ground would swallow turn dark or light with it; what could mean two things goes to the agent. Tested without a window. |
| `src/canvas.rs`, `src/canvas/` | A design's page painted: boxes as quads, shapes, lines and icons as paths, words shaped by the window's fonts, which also measure them for the shared layout (`relay_client::design`). `gradient.rs`: the toolkit has two-colour lines only and mixes far colours too dark, so any other gradient is a small picture. `outline.rs`: shapes as points, and what a frame's rounded corners leave of a box. `words.rs`: texts of several sizes, spaced letters, words that run right to left or two lines and more with a "…", laid here once and measured by the same lines; the breaks it finds are handed to the engine's renderer, so a picture's words break where the window's do. `pictured.rs`: what the toolkit cannot paint (blur, blends, frosted glass, turned frames and words, shadows of odd shapes, faded groups) drawn by the engine's renderer (`crates/relay-draw`) off the window's thread, at the size on the screen, and only for layers that need it (`Paint::way`), a 3D model in one as the person turned it. `stand.rs`: what stands for such a layer until its first picture, so none is ever missing. `corners.rs`: what a frame holds, cut to its rounded corners: a small picture of each corner something really crosses, the rest painted round it. `canvas.rs`'s head lists what is painted short of the engine's picture: keep it true. |
| `src/solids.rs` | A design's 3D models (`relay_solid` draws them, on the processor): each one's mesh and its picture from where the person turned it, made off the window's thread, one at a time for each model and the newest turn last. A model out of view gives its picture back; one inside a layer drawn as a picture has none of its own (`rest`), and is turned, played and picked all the same. A drag turns it, its `3D`/`2D` keys (or `3`, `2` and the arrows) change the view, and a second click picks a part, which the field then names. One whose file has clips has a bar at its foot (`Design::bar`) that plays them: a step of a thirtieth of a second at a time, each waited for by a timer of its own (`Solids::next`), so one that is held, flat or out of view costs nothing. With `V5_TIMES=1` each picture's time is said. |
| `src/viewport.rs` | Viewport: the 3D work the chat's agent puts before the person with `art_show`, live. It reads `.relay-art/viewport/state.json` of the chat's folder and the `.glb` files it names (`viewport/steps.rs`: the last eight steps, a strip at its foot), again at each `file.changed`; the engine tells of a folder only after a file op on it, so the tab asks for `file.tree` when it is made. Drag turns it, Shift or the right button moves it, Alt turns the lamps, the wheel comes nearer where the pointer is, a double click goes to a place; `F` sees all, `0` `1` `3` `9` `7` are its sides, `5` takes the depth away, `W` `C` `G` `P` are wires, clay, grid and parts, `H` hides and `I` leaves alone the picked part, Space plays. A click picks a part, which the field at its foot then tells the agent of (`about`, sent as Design's: `chat.write` with `about`), with the point as its recipe has it and the line that made it. A model made again while in view keeps the eye, the clip, what is hidden and what is picked. An agent's show opens a closed panel here once a turn; in an open one the tab's key gets a dot. Its last key gives it a window of its own (`Own`), as Design's does. |
| `src/viewport/stage.rs` | The thread the Viewport is drawn on (`relay_solid::studio`), never the window's: the newest want wins, a view that moves is drawn at the scale that keeps up (`Pace`: fewer pixels only where fewer are faster), one at rest is drawn over itself until it is fine, and then the thread sleeps. Out of view the tab drops the thread, its pictures and its models. A model that cannot be drawn is said and does not end the thread. `V5_TIMES=1` says each picture's time. `viewport/eye.rs` is the eye's easing and the clip's clock. |
| `src/terminal.rs` | Terminal: the person's shell in the chat's folder (a `shell` session opened `beside` the chat's), drawn from a `vt100` screen; its own window (`Own`) and back. |
| `src/mirror.rs` | Phone: the person's Android phone mirrored in the panel, to try an app on it, in every chat (a phone is no folder's). It asks `device.mirror.start` on a connection of its own, where the pictures come up and a press, a drag, the wheel, keys, typed text and a paste go down (`relay_client::mirror::input`; right press Back, middle Home, Esc Back), and the three keys under it. The H.264 is decoded in process on a thread of its own (`mirror/avcodec.rs`, libavcodec opened at run time, v4's settings) and made BGRA there (`yuvutils-rs`); the window takes the newest picture as soon as it lands, never on a frame tick, and a picture a newer one has already replaced is not made at all. It runs only while seen: the tab left, the panel closed, the chat changed or the window hidden (or pictures coming with none painted for 1 s) stop it, the server on the phone with it, and it starts again when the window is shown. adb missing, no phone, USB debugging not allowed and each way a mirror ends are said in the phone's frame; a phone that went away is mirrored again when adb sees it back (`device.watch`). With `V5_TIMES=1` each picture's times and each input sent go to standard error (`docs/perf/V5-PHONE-2026-12-20.md`). |
| `src/kits.rs` | Skills and plugins, switched from a chat: the key beside the model's under the field opens them, each on or off for the chat's project (`skill.enable`, `plugin.enable`), read when it opens. There is no page of them, and the window writes no rules (`rule.*` stays the engine's). |
| `src/notes.rs` | Notes: lists of things to fix with their pictures, stored as the Markdown v4 writes (`relay_chat::note`), handed to a chat as its plan (`notes.hand`: a new chat, or one of the project's) and ticked as the plan is (`notes.hands`); pinned (`notes.pin`), moved to another project (`notes.move`), its items reordered by drag or Alt with Up or Down. Always a window of its own (`Own`), opened from the side list's Notes and brought forward when open, with a bar that moves it and keys to make it small, large and close it; closed, it opens again on the note it had in view. Copy puts a note on the Wayland clipboard as Markdown, HTML with its pictures in it, its first picture as PNG and the pictures' files (`wl-clipboard-rs`, as GPUI's clipboard offers words alone); elsewhere, the words. A picture whose file is gone is left out and that is said. Only its lines in view are built (`lazy`), and the side list is a `uniform_list`. A note copied and pasted on a line comes in as its items with their pictures (`pasted_note`). What is typed is stored 0.7 s after the last key and when the window closes. |
| `src/lazy.rs` | A column of rows of any height of which only those near the view are built: what a row was last measured at stands for it out of view, and the rest are measured a few a frame. For rows that hold editors, which GPUI's `list` would drop. |
| `src/library.rs` | Library: every project's designs (`design.list`), videos (`video.list`) and the clips that have a file (`clips.clip.list`), filtered by kind and project, in a grid that fills the page's width (as many tiles a row as fit, each as wide as the room shared out). Its rows are a `uniform_list`: only those in view are drawn, and only their designs and frames have pictures made; each project's lists are asked at once. A video or clip opens its file with `xdg-open`, off the window's thread. A design's tile is its first artboard as the engine draws it (`design.thumb`, which the engine keeps on disk by the design's revision; three at a time) and opens the Design tab beside the chat that drew it, else its project's newest (a tile with no chat to open beside says why); the pictures' textures are given back when the page is left (`leave`). |
| `src/settings.rs` | Settings: the accent and text size, what the person is told, what a new chat starts with and what agents ask before (`guardrails.asks`, "Before agents act"), and what answers a chat (Claude Code as it is installed; the models of this PC from `thread.models`, with Unload and how long an unused one keeps the card), and Sound (the ElevenLabs key, saved, replaced and removed through `video.elevenlabs.*` and never shown, its field emptied when it is saved or left; the plan's credits, asked for when the section is shown; what agents may spend a day, `sound.credits_a_day`). Stored under `v5` in the engine's settings; the window reads them back on `settings.changed`, and the models on `thread.local`. |
| `src/tell.rs` | Being told: what is worth a notification (a chat needs the person, a chat is done, a chat's pull request merged and its folder was kept for what it holds that the pull request does not, `left`), held while a game is open and said once after. Nothing is said while the window is in front, but a folder kept, which is said once whatever the window is. Pressing one brings the window forward on its chat. A chat's newest notification stands for it, and all are taken back when the window comes to the front; the waits for a press hold no thread (the bus library's one runtime wakes them). |
| `src/kinds.rs` | A file's icon and colour from its name (design 55, sheet 12), for both trees. |
| `src/fields.rs` | The menu a text field opens on a right press: Cut, Copy, Paste and Select all, each greyed when it cannot act (no selection, a field that cannot change, an empty clipboard). Every field passes `context_menu(fields::menu(&state))`, `Input` and `Textarea` alike; the kit draws it, in the window's colours (`theme::apply`). |
| `src/theme.rs`, `src/icons.rs` | Design 55's colours and type (code's colours too), and Relay's outline icons served as SVG. |

What a chat is doing shows in two places. The side list marks each chat by its phase
(`relay_chat::Phase`): what needs the person in the accent (a yes, `ChatView::asks`, or an agent's question, which the engine counts apart and `Shell::questions` keeps: `Shell::waits`), a turn running in green, a turn ended
while the person was not looking at it (`Shell::done`, a turn seen to end) in white, an agent
waiting as a ring, a chat asleep with none, and a chat asleep after a turn cut off mid-work (`Phase::Cut`, from `ChatView::cut`) with a red ring; each named under the pointer. Above the field, a turn's
line while it runs, and once it ended the chat's rest (`relay_chat::rest`, in words by `Rest::words`):
idle or asleep, how and when it ended (finished, stopped, failed, the usage limit, cut off mid-turn
with what cut it, closed), what it took. A chat no agent runs for (`asleep`, `terminal`, `new`) has no turn
under way whatever its events say (`Screen::agent_gone`): one that ended on what was said, with no
end recorded, counted its clock for days. Beside the model's key, a ring of the context as the last
turn left it (`relay_chat::context`), which opens what it comes to.

What a chat shows is not decided here. `relay_chat::rows` turns a chat's events into rows
(stretches of work, what was said, asks, notices) and `relay_chat::status` into the line above the
field; both are tested in `crates/relay-chat` without a window. A change to how a chat reads
belongs there, and the phone will draw the same rows.

## Build and check

Its own Cargo workspace, with its own `Cargo.lock`, so plain `cargo test` at the root never builds
GPUI. Keep the target folder on disk (`/tmp` is memory here):

```fish
cd apps/relay-desktop
set -x CARGO_TARGET_DIR $PWD/../../target/relay-desktop
cargo build --release
cargo clippy --release --all-targets -- -D warnings
```

The release profile is built for size (`opt-level = "s"`): the window's own code is the largest
thing it holds, and this is 4 MiB less at rest with the frame bars kept. The four crates every
frame is made of (`gpui`, `taffy`, `slotmap`, `rustc-hash`) and `relay-solid` are built for speed instead.

CI lints and tests it (`.github/workflows/relay-desktop.yml`, in the dev profile, for changes
here and in `relay-chat`, `relay-bus` and `relay-client`). It opens no window there: say in a
summary which of the checks below you ran.

## See it, without opening a window on the desktop

`scripts/stage.py` starts a throwaway engine with seeded chats and a stand-in agent
(`crates/relay-core/examples/chat_stage.rs`), a hidden compositor, and the window inside it:

```fish
cargo build -p relay-core --example chat_stage      # at the root, once
python3 apps/relay-desktop/scripts/stage.py up --turns 1000 --live   # in the background
python3 apps/relay-desktop/scripts/stage.py shot <a folder on disk>/home.png
python3 apps/relay-desktop/scripts/stage.py click 120 125            # also: drag, type, key, stat
python3 apps/relay-desktop/scripts/stage.py drag 1585 600 0 -500     # from a point, by a distance
python3 apps/relay-desktop/scripts/stage.py key ctrl+shift+v         # keys held together
python3 apps/relay-desktop/scripts/stage.py ask session.list '{"project_id":1}'   # the stage's engine (`-` reads the payload from stdin)
python3 apps/relay-desktop/scripts/stage.py down
```

The stage's ledger has two months of spending, and its stand-in agent answers by a word of the
message: "chart" with five charts, "money" or "metro" with a `data` call through the chat's own
`relay mcp`, "short" with two sentences, "draw" with a design drawn through the chat's own `design.draw`
(a second "draw" adds an artboard; "draw slow" writes the call at 30 characters a second),
"link" with cards of two designs, a change, a file and a picture ("many links" with 28 more),
"point" with the project's oldest design shown through the chat's own `show`; "clip" with a video
saved in the chat's folder and its card (a copy of the file `STAGE_CLIP` names, else forty seconds it
makes; what it plays is heard nowhere); "long" with a
command longer than a row's column, still running for 12 s, then one asked outside the sandbox
("long alone" with the long command only); in a chat on the model of this PC, "delete" proposes
a change. The Design plugin is on in the stage's first project.

A stage starting deletes every `relay-chat-stage-*` folder under `$TMPDIR` and `$XDG_RUNTIME_DIR`:
two stages on one machine (two sessions) delete each other's engines and chats, so give each its own
folders (`env TMPDIR=… XDG_RUNTIME_DIR=…`, short paths, the second 0700) for `up` and every command after.

`up --changes N` gives the stage's first chat a folder with 302 changed files, the first of them changed
in N places (1,500 is near the most `git.diff.file` answers), to time the Changes tab. With `--files M` a commit
made in the chat adds more, M in all, as a game's branch: one in five a texture or a font.

`up --rows FILE.sql` runs SQL on the stage's main store before the chats are made, for what no op
can make there (a rendered video for the Library); the engine holds that store alone, so nothing
outside can write it. Clips have a store of their own (`store/clips.db` in the stage's folder),
which `sqlite3` can fill while the stage runs. Do not click a Library tile on the stage, nor a
picture in a message or a reply, nor a clip's "Open in player": each starts the machine's own player or
viewer, on the desktop.

A picture is pasted on the stage through its own clipboard: `WAYLAND_DISPLAY=<"wayland" in
target/desktop-stage/state.json> wl-copy --type image/png < shot.png`, then `stage.py key ctrl+v`
with the field in focus. Nothing can be dropped there.

`up --phone` mirrors the phones adb lists in the Phone tab (the stage's engine starts no mirror
otherwise). What is sent there reaches the real phone: keep to what changes nothing on it.
`scripts/phone.py` times it there, a touch's way back as a picture and each picture's way through
the window, with the phone locked (`docs/perf/V5-PHONE-2026-12-20.md`).

`up --claude` gives the chats the Claude Code that is installed (its smallest model, or
`--model M`, at `--effort E` when given) in place of the stand-in, to try what a real agent
does with what Relay tells it. Each message spends the owner's usage: one small turn, for a
reason.

Look at the picture before calling a change done. The fake wheel does nothing in a GPUI window
(it carries no click steps): drag the scrollbar's thumb instead, and in the terminal press
Shift PageUp. The stage's keyboard is a US one, whatever the desktop's is.

The stage's bus is its own and has no notification service, so a notification reaches nobody's
screen: `stage.py told 40 press` stands in for one for 40 seconds, printing each notification
and pressing it. The window says nothing while it is in front: minimize it first (its key at
1519,20), or open any small window on the stage's compositor (`"wayland"` in
`target/desktop-stage/state.json`) to take the focus from it.

## The bars it must keep

`python3 apps/relay-desktop/scripts/bars.py` measures them (about four minutes) and exits 1 when
one is missed: at rest under 150 MiB and under 1 ms of processor a second; every event drawn
within 1 s; a 2,000-message chat scrolled without a late frame. Readings are in
`docs/perf/V5-WINDOW-2026-12-15.md`; add to it in the same form when a step changes the window.
What wakes it at rest and what its memory is made of: `docs/perf/V5-REST-2026-12-21.md`. To compare two
builds on one machine, `V5_WINDOW=<the other build>` in the environment of `stage.py` or `bars.py`.
What each everyday action takes, from the press to the picture that answers it: `V5_TIMES=1` in the
stage's environment, `stage.py up … --repo <a repository>`, `scripts/dress.py` once (designs and notes to
open), then `scripts/actions.py` (about 100 s, or only the actions named). It reads the lines
`src/times.rs` writes; readings in `docs/perf/V5-ACTIONS-2026-12-21.md`. `scripts/design.py` (about a
minute; `--plain`) is the same for Design: opening, moving, an agent's change, a change that needs no agent, at rest.
Do not time anything while the owner plays (`machine.turns` says `playing`).

Five things that cost a bar, or would, so they do not come back:

- A timer that never ends. The caret stands still after 8 s without typing; the clock in the
  status line runs only while a turn does. Nothing else may tick at rest.
- The whole list told about one changed row. `Pane::changed` splices only the rows that differ,
  at either end.
- A request on the window's thread. Every `Link::call` runs on the background executor.
- Memory the allocator keeps. glibc gives each thread an arena and keeps what is freed in it,
  so a big answer parsed on a background thread stayed held on every thread that parsed one:
  `main` sets one arena, and the Design tab gives freed pages back (`malloc_trim`) when a read
  is replaced and when it goes.
- A tab that works while nobody looks. A panel tab reads again from its own `render`, so one that
  is not drawn asks nothing; the engine says when a folder changed (`file.changed`). Only the meters
  under the side list read on a clock, every 15 s while the window is in front, and Agents while its chat's turn runs.
  The terminal's cursor does not blink, and what its shell prints is parsed off the window's
  thread, the window told once for all that arrived since it last drew.

## What is drawn again

A frame costs what is drawn in it, and GPUI redraws the whole window unless told otherwise.
`docs/perf/V5-SPEED-2026-12-17.md` has what each of these was worth.

- **A part that changes at its own pace is a view of its own**, placed with `.cached(style)`: GPUI
  reuses its last frame until it is notified. Never put a cached view inside another: a cached view
  that is redrawn redraws all it holds. Notify the one that changed, not `Pane`.
  The panel is drawn uncached for that reason and each of its tabs is cached in its slot: on a page,
  the terminal printing redraws the terminal, not the Design beside it.
- **Nothing that animates lives in the view with the rows.** A scrollbar fades by asking for
  frames, and each was the whole chat drawn again: 205 of 467 frames of one answer. It is in
  `Edge`, beside the rows.
- **Text being written goes straight to its row.** When an event only made the last answer longer
  (`Pane::only_written`), the text is handed to that row's `TextViewState` and nothing is
  notified: one frame a batch where there were two.
- **A change costs what changed.** The chat hands over the rows that differ; the Design tab asks for
  what came after the revision it holds (`design.get` `since_rev`), and the layout places again only
  the artboards that were touched (`relay_client::design::layout::place_again`). A copy of a
  page shares what it does not change (`shards.rs`).

## Rules of the look

Load `house-style` before changing what it draws. Colours and type come from `theme.rs`, never a
literal in a view. One accent, for what waits on the person: `accent()`, which the person picks
in Settings, as they pick the size of what is read at length (`body()`, `terminal()`). Nothing that does nothing: a key or
a row appears when the step that makes it work lands (a section of Settings appears with what it sets).
A list that drops from a key goes through `theme::dropped` (or `rises`, for one above its key),
which is the one place its arrival (120 ms, then still) is set; its key goes through `theme::drops`,
which acts on the press, so a second press of the key closes the list the press outside would
otherwise close and the click reopen. What takes another's place (a panel tab, Changes and History, a file or diff picked) goes
through `theme::shows`, keyed by what is shown (`theme::named` for a path), so the same thing read again
does not play it again: 100 ms, a fade from 35 %, no movement; `turns` is the same for one element whose
meaning changed in place (the line over the field). What arrives by itself (a picture made, a chat's
mark, a row another made) `appears` (120 ms from nothing), and in a list that forgets what scrolls out
it does so only while `theme::fresh`, so scrolling back replays nothing. Fades are never nested.
Where the window moves and why not elsewhere is `docs/v5-animations.md`; nothing there may make the
person wait. `V5_SLOW=15` in the window's environment (`V5_SLOW=15 stage.py up …`) makes every one
fifteen times longer, so a picture on the stage catches it part way. Words a person may want to copy are `SelectableText` or a
selectable `TextView`: the window-wide selection is a layer inside the frame (`shell.rs`), as the
frame's border takes the pointer's moves before the kit's Root sees them. A right press on selected text
offers Copy (`Shell::offer_copy`, the text taken when it opens), and the terminal's offers Copy and Paste
(`Terminal::offer_menu`); both are the kit's `PopupMenu`, where the press was.

## The terminal

Off until its tab is opened, then one shell per chat: `session.create {provider: "shell", beside:
<the chat's session>}`, which starts it in the chat's folder and closes it with the chat. Closing
the panel or changing chats leaves the shell running; the tab finds it again (`session.list`) and
the engine replays what it printed. A program that asks the terminal about itself (what it is,
where the cursor is, its colours) is answered in `Asked`: unanswered, the owner's shell started
late and printed its greeting out of order. Its size is the room it is drawn in, the panel's or its own
window's: the screen follows at once, and 150 ms after the room last changed the shell is told
(`session.resize`) and what it printed is read again into a screen of the new size (`Heard`, the
last 2 MiB, some 25 ms off the window's thread), because `vt100` cuts what no longer fits and never
wraps a line again. Tab, Shift Tab and Ctrl C are bound in the "Terminal"
context because the kit's Root takes them otherwise. Copy is Ctrl Shift C, paste Ctrl Shift V or
Shift Insert.
