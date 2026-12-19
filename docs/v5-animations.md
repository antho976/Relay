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

- `dropped` / `rises` (existed): a list from a key, 120 ms, fade and a 4 px settle.
- `shows(id, el)` (new): what takes another's place, 100 ms, fade from 35 %, no movement.
- `named(kind, text)` (new): an id for `shows` from a path or name.

## The spots

"Built" means in this change. "Owner" means another session is rewriting that code now (Notes,
chat status, sidebar, pages); its entry is the spec they or a follow-up build against, using
`shows`/`dropped`, after their work is on `dev`.

### Panels, pages and switching

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Panel tab switched (Design, Changes, Agents, Monitor, Files, Terminal) | `panel.rs` | fade from 35 %, keyed by tab | 100 | ease-out quint | Tells the eye the body changed while the strip stays put; same tab redrawn does not replay. | **built** |
| Changes ⇄ History | `changes.rs` | fade, keyed by page | 100 | ease-out quint | Same as a tab. | **built** |
| A file picked in Changes (its diff) | `changes.rs` | fade, keyed by path | 100 | ease-out quint | Picking down a list of similar diffs is easy to lose; a re-read of the same file (it changed on disk) must not blink, and does not. | **built** |
| A file opened in Files | `files.rs` | fade, keyed by path, played when its text arrives | 100 | ease-out quint | Text arrives after the read; fading it in at that moment covers the pop, and adds no wait. | **built** |
| Panel opened beside a chat | `shell.rs` | fade of the panel only | 100 | ease-out quint | **No slide or width change**: that relays out the whole chat every frame. | owner: sidebar |
| Switching chats | `shell.rs` | `shows` keyed by session | 100 | ease-out quint | Same chat redrawn, or a row arriving, must not replay; keying by session does that. | owner: sidebar |
| Pages taking the chat's place (Library, History, Settings, Rules, Notes, project settings, new chat) | `shell.rs` + pages | `shows` keyed by page | 100 | ease-out quint | | owner: pages |
| Design or terminal into its own window and back | `design.rs`, `terminal.rs` | none | — | — | A new OS window; the compositor animates it. | no |

### Lists, menus and overlays

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Lists from keys: model, project, chat menu, note menus, rule menu, choices, library filter | `theme::dropped` / `rises` | fade + 4 px settle toward the key | 120 | ease-out quint | Says where the list came from. | built before |
| Context menus (fields, Copy, terminal) | kit `PopupMenu` | kit's enter | 150 | ease-out cubic | | kit |
| Tooltips | kit `Tooltip` | none (kit shows after its delay) | — | — | The delay is the kit's; an extra fade would only lengthen it. | no |
| "Close this chat?" asked twice | `shell.rs` | the key's words change in place, instant | — | — | It is a second press on the same spot; motion would move the target. | no |
| Pictures held over the field (pasted or dropped) | `chat.rs` `Pane`, `shell.rs` | fade in, keyed by file | 100 | ease-out quint | Confirms the paste landed. Lives in `Pane`, not `Said`. | owner: chat status |

### Chat status and what is going on

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Active ⇄ idle | `chat.rs` `Part` | dot colour cross-fade | 150 | ease-out quint | A change of state is worth seeing; a flip of colour is easy to miss. | owner: chat status |
| While a turn runs | `chat.rs` `Part` | dot opacity pulse 60 %↔100 %, `with_max_fps(10)` | 1,200 loop | ease-in-out | Shows life when no text is coming. Only while the turn runs (the clock already ticks then), in `Part`, a cached view of its own; stops dead at idle. | owner: chat status |
| Context and usage meters changing | `chat.rs` `Part`, `monitor.rs` | width eased from old to new | 150 | ease-out quint | A jump reads as a glitch. Monitor reads every 5 s, so ~6 frames per 5 s while that tab is in view. | owner: chat status |
| Side list: needs-you / done mark appearing | `shell.rs` | fade | 120 | ease-out quint | The accent is what waits on the person; its arrival should be noticed. | owner: sidebar |
| A slow read (panel settling, Library, Agents, a card's picture) | `panel.rs`, `library.rs`, `agents.rs`, `cards.rs` | quiet indicator after 250 ms, fade in | 120 | ease-out quint | Rule 7: fast reads show nothing. | next, per owner |
| Ask card arriving | `chat.rs` `Said` | none | — | — | In the rows' view (rule 5). Its accent and the side list's mark carry it. | no |

### Lists of things

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| Side list: chat added, renamed, closed | `shell.rs` | added: fade in 120; closed: instant | 120 | ease-out quint | Added rows are the news; a closing fade would delay the rows under it moving up. | owner: sidebar |
| Notes: item added, ticked, reordered | `notes.rs` | added: fade 100; tick: mark fade 100; reorder: none | 100 | ease-out quint | A dragged item already follows the hand. | owner: notes |
| Library tiles' pictures | `library.rs` | fade when the picture arrives, keyed by design | 120 | ease-out quint | Pictures arrive one at a time; a pop per tile is jumpy. | owner: pages |
| Files tree folder opened | `files.rs` | none | — | — | A `uniform_list`: rows have no own state to animate, and a tree must answer the arrow keys at once. | no |
| New chat rows, text being written, a stretch of work or a command opened | `chat.rs` `Said` | none | — | — | Rule 5, and text already arrives as written. | no |

### Moving things

| Spot | File | Kind | ms | Easing | Why | State |
|---|---|---|---|---|---|---|
| "Latest" key appearing | `chat.rs` `Edge` | fade + 4 px rise | 120 | ease-out quint | In `Edge`, beside the rows. | owner: chat status |
| Scrollbar shown on hover | `chat.rs` `Edge` | fade | as built | | | built before |
| Design: going to what the agent drew last (`design.changed`, `chat.show`) | `design.rs` | none for now | — | — | An eased pan (150 ms) would show where the view went, but any drag or wheel must cancel it at once; worth doing as its own step, with that rule tested. | later |
| Design pan, zoom, 3D turn, clips | `design.rs`, `solids.rs` | none added | — | — | They follow the hand; clips already play at their own rate. | no |

## Cost

An animation draws the view it lives in for about six frames, then asks for nothing. `shows` on a
tab, a page or a file plays once per switch; at rest nothing changes. `bars.py` readings for this
change are in `docs/perf/V5-WINDOW-2026-12-15.md` ("After the first animations").
