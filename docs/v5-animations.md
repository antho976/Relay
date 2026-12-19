# Relay v5: where the window moves

Item 11 of note #23: *animation that enhances the experience, never something to wait for.*
This lists every spot in the v5 window (`apps/relay-desktop`) where motion was considered, what
it gets, and why; then what GPUI and the kit offer to build it with.

## The rules every entry keeps

1. **150 ms or less, eased out.** Fast at first: with `ease_out_quint` a 100 ms fade is ~90 %
   there by 35 ms, so the eye reads it as "arrived", not "arriving".
2. **Nothing waits on it.** What arrives is laid out, drawn and takes the pointer and keys from
   its first frame. Fades start from 35 % (not 0) where content replaces content, so a quick
   switch never flashes an empty pane. Nothing slides into place over its final position while
   it can be clicked somewhere else.
3. **Leaving is instant.** GPUI drops an element the frame it is no longer rendered; holding one
   back to fade it out would delay what replaces it, and click-through on a half-gone list is a
   trap. Exits are not animated anywhere.
4. **Nothing ticks at rest** (a bar: under 1 ms of processor a second). An animation asks for
   frames only while it plays. One that repeats runs only while what it shows is going on, at a
   capped rate (`Animation::with_max_fps`).
5. **Nothing that animates lives in the view with the rows** (`chat.rs`'s `Said`, CLAUDE.md "What
   is drawn again"): a frame there is the whole chat drawn again. Inside a cached view, motion
   costs only that view.
6. **Hover and press stay instant.** GPUI has no style transitions, and a hover that lags 100 ms
   behind the pointer reads as a slow app, not a smooth one.
7. **Waits get an indicator only once they are long.** A read that answers in 50 ms must not flash
   a spinner; one appears after 250 ms of waiting, fading in over 120 ms.

## What GPUI 0.3 and gpui-component 1.0 give

| Tool | Where | What it does / why used or not |
|---|---|---|
| `AnimationExt::with_animation(id, Animation, f)` | gpui `elements/animation.rs` | Calls `f(element, t)` each frame for `t` 0→1; its state is kept under `id`, so it plays once when the element first appears and **again only when `id` changes**. That is the whole trick: key by what is shown (tab, path, page), and re-reads of the same thing do not replay. |
| `with_animations`, `repeat`, `repeat_synced`, `with_max_fps`, `with_steps` | same | Chains, loops, a frame cap for a slow pulse that costs little, stepped motion. |
| Spring animation | same | Settles with no fixed length; not used, since the length is the rule. |
| Easings: `linear`, `quadratic`, `ease_in_out`, `ease_out_quint()`, `bounce`, `pulsating_between` | same | `ease_out_quint` for arrivals; `ease_in_out` only for a loop (a pulse). |
| `.opacity()` | styles | Applied at paint (`with_element_opacity`) to quads, text and pictures alike, so a fade costs a repaint, not a relayout. Margins and widths cost a relayout of what they move. |
| `.hover`, `.active` | styles | Instant; kept so (rule 6). |
| Kit `Popover`, `PopupMenu` (context menus) | `popover.rs` | Enters in 150 ms, ease-out cubic, no exit: within the rules, used as is. |
| Kit `Notification` | `notification.rs` | Slides and fades in and out; the window does not use the kit's toasts. |
| Kit `Sheet` (150 ms), tab indicator (200 ms) | `sheet.rs`, `tab/tab.rs` | Not used: the panel's strip is the window's own, and 200 ms is over the rule. |
| Kit `Spinner`, `Skeleton`, `Shimmer`, `Progress` | | Loop forever while drawn. Fine for a wait that is really going on (rule 7); never left drawn at rest. |

The window's helpers, in `theme.rs`, are the one place each length is set:

| Helper | For | Motion |
|---|---|---|
| `dropped` / `rises` | a list from a key | 120 ms, fade and a 4 px settle toward the key |
| `shows(id, el)` | what takes another's place: a page, a panel tab, a file | 100 ms, fade from 35 %, no movement, in a box of its own |
| `turns(id, el)` | one element whose meaning changed in place | as `shows`, with no box |
| `appears(id, el)` | what arrives by itself: a picture made, a mark that changed, a row another made | 120 ms, fade from nothing, its place held from the first frame |
| `rises_in(id, el)` | a key that comes when it is useful | 120 ms, fade and a 4 px rise |
| `named(kind, text)` | an id from a path or a name | |
| `fresh(at)` | whether an arrival at `at` is still to be shown arriving (300 ms) | |

Three things about GPUI decide how these are used:

- **An animation plays once per element state, under its id.** Keyed by what is shown (the page,
  the file's path), a redraw of the same thing never replays it, and another thing always does.
- **A list that drops rows out of view forgets.** `uniform_list` (the Library's grid, the Files
  tree) and a side list folder opened again lose a row's state, so a fade keyed only by the row
  would replay on every scroll back. What arrives there is asked with `fresh`: the time it came
  is kept by the view, and past 300 ms it is drawn plain.
- **A cached view under a fade is not stuck faint.** GPUI's cache key holds the opacity a view
  was painted at (`view.rs`, `ViewElementCacheKey`), so a cached view inside a fade is drawn
  again each frame of it, then reused again. Fades are never nested: a fade inside a fade starts
  at a third of a third, near a blank flash, so the panel has none of its own (its tab's body
  has), and the line over the field does not turn on a chat's first drawing (the page fades).

## The spots

### Panels, pages and switching

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Switching chats | `shell.rs` | `shows`, keyed by the chat's session | 100 | ease-out quint | Says the page changed though it looks the same; a chat drawn again, or a row arriving, does not replay it. | **built** |
| Pages taking the chat's place (new chat, Library, Settings, a project's settings) | `shell.rs` | `shows`, keyed by page | 100 | ease-out quint | As a chat. | **built** |
| Panel opened beside a chat | `panel.rs` | its tab's body, `shows` | 100 | ease-out quint | The panel is made for each chat, so its body fades on open and on a switch. **No slide or width change**: that would lay the chat out again every frame. No fade around the panel too (fades are not nested). | **built** |
| Panel tab switched (Design, Changes, Agents, Monitor, Files, Terminal) | `panel.rs` | `shows`, keyed by tab | 100 | ease-out quint | The body changed while the strip stays put. | **built** |
| Changes ⇄ History | `changes.rs` | `shows`, keyed by page | 100 | ease-out quint | As a tab. | **built** |
| A file picked in Changes (its diff) | `changes.rs` | `shows`, keyed by path | 100 | ease-out quint | Picking down a list of similar diffs is easy to lose; a re-read of the same file must not blink, and does not. | **built** |
| A file opened in Files | `files.rs` | `shows`, keyed by path, when its text arrives | 100 | ease-out quint | Text arrives after the read; fading it in then covers the pop, and adds no wait. | **built** |
| Notes, design and terminal in a window of their own | `notes.rs`, `design.rs`, `terminal.rs` | none | — | — | A new window; the compositor animates it. | no |

### Lists, menus and overlays

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Lists from keys: model, project, chat menu, note menus, choices, Library filter, context card | `theme::dropped` / `rises` | fade + 4 px settle toward the key | 120 | ease-out quint | Says where the list came from. | built before |
| Context menus (fields, Copy, terminal) | kit `PopupMenu` | kit's enter | 150 | ease-out cubic | | kit |
| Tooltips | kit `Tooltip` | none (kit shows after its delay) | — | — | The delay is the kit's; a fade would only lengthen it. | no |
| "Close this chat?" asked twice | `shell.rs` | words change in place, instant | — | — | A second press on the same spot; motion would move the target. | no |
| Pictures held over the field (pasted or dropped) | `attach.rs` | `appears` when its small copy is made, keyed by its file | 120 | ease-out quint | Says the paste landed. Keyed by file, so taking one off does not replay the others. | **built** |

### Chat status and what is going on

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| The line over the field changing meaning: working ⇄ asking ⇄ at rest (idle, asleep, finished, stopped, failed) | `chat.rs` `Pane` | `turns`, keyed by what it says, only when it changed in view | 100 | ease-out quint | A change of state is worth seeing; a flip of colour alone is easy to miss. The seconds ticking in it are the same line and never replay it. In `Pane`, beside the rows' view, not in it. | **built** |
| Side list: a chat's mark changing (needs you, working, done, idle) | `shell.rs` | `appears`, keyed by chat and phase | 120 | ease-out quint | The accent is what waits on the person; its arrival should be noticed. | **built** |
| While a turn runs: a pulse on the dot | `chat.rs` | none | — | — | Considered (60 %↔100 %, capped at 10 frames a second) and left out: the line already ticks each second while a turn runs, which says it is alive, and a pulse would draw the chat's foot ten times a second through every turn for nothing that tick does not say. | no |
| Context ring and usage meters changing | `chat.rs`, `meters.rs`, `monitor.rs` | none | — | — | Considered (width eased old→new) and left out: they change once a turn or by a little every 5 s, a step of a 3 px bar reads as an update, not a glitch, and easing needs each meter to keep its last value. | no |
| A slow read (panel settling, Library, Agents, a card's picture) | `panel.rs`, `library.rs`, `agents.rs`, `cards.rs` | quiet indicator after 250 ms, fade in | 120 | ease-out quint | Rule 7: fast reads show nothing. Each needs a wait to be timed where it starts; its own step. | later |
| Ask card arriving | `chat.rs` `Said` | none | — | — | In the rows' view (rule 5). The line over the field turns to asking, and the side list's mark appears in the accent. | no |

### Lists of things

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Side list: a chat added | `shell.rs` | `appears` while `fresh`, only for a chat that came after the list was first read | 120 | ease-out quint | Added rows are the news. The list read at start, a folder opened again or a search draw plain. | **built** |
| Side list: a chat renamed, closed | `shell.rs` | none | — | — | A rename is typed in place; a closing fade would hold the rows under it from moving up. | no |
| Notes: a step ticked by the chat's plan | `notes.rs` | the check `appears` while `fresh`, only for a step that became done while the notes were open | 120 | ease-out quint | Shows the plan moving. A note opened with ticks shows them still. | **built** |
| Notes: a line added, reordered | `notes.rs` | none | — | — | A line is added by Enter and the caret is on it at once: a faint line under typing reads as lag. A dragged line already follows the hand. | no |
| Library tiles' pictures | `library.rs` | `appears` while `fresh`, keyed by when the picture came | 120 | ease-out quint | Pictures come one at a time; a pop per tile is jumpy. A tile scrolled back to has its picture plain; a design drawn again appears again. | **built** |
| Files tree folder opened | `files.rs` | none | — | — | A `uniform_list`, and a tree must answer the arrow keys at once. | no |
| New chat rows, text being written, a stretch of work or a command opened | `chat.rs` `Said` | none | — | — | Rule 5, and text already arrives as written. | no |

### Moving things

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| "Latest" key appearing | `chat.rs` `Edge` | `rises_in` | 120 | ease-out quint | Comes when the person scrolls up; in `Edge`, beside the rows. | **built** |
| Scrollbar shown on hover | `chat.rs` `Edge` | fade | as built | | | built before |
| Design: going to what the agent drew last (`design.changed`, `chat.show`) | `design.rs` | none for now | — | — | An eased pan (150 ms) would show where the view went, but any drag or wheel must cancel it at once; its own step, with that rule tested. | later |
| Design pan, zoom, 3D turn, clips | `design.rs`, `solids.rs` | none added | — | — | They follow the hand; clips already play at their own rate. | no |

## Cost

An animation draws the view it lives in for about seven frames, then asks for nothing. A chat
switched to is drawn whole seven times in 100 ms, once; at rest nothing changes. `bars.py`
readings are in `docs/perf/V5-WINDOW-2026-12-15.md` ("After the first animations", "After the
second round of animations").
