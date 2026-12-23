# Edit lists: design.apply and the other design tools

`design.draw` is one `design.apply` of the edits its markup stands for. This is the edit list itself and every other `design.*` tool, for a change markup does not say well (many layers by a filter, a list replayed, a fix to one refused edit) and for an agent in a terminal, which has them all as tools. A chat is offered only those SKILL.md names; the others are bus ops it can still call from a shell.

## The tools

| Tool | Use |
| --- | --- |
| `design.list {project_id, session?}` | The project's designs, newest change first. Yours carry your session name. |
| `design.create {project_id, title?}` | A new design with one empty page (`page-1`); answers `{design, nodes:[page]}`. Tied to your terminal. |
| `design.get {design_id, page?, nodes?, since_rev?, pages_only?}` | The design and its nodes (parents before children, siblings bottom to top), plus `colors`, `styles` and picture `credits`. `page`: one page, by id or by a name no other page has. `nodes`: 1 to 500 ids and what is inside them. `since_rev`: only what changed after that rev (`nodes`, and `removed` ids). `pages_only`: the page list alone. A whole design past ~80 KB comes back as its pages with `whole_too_big`: read it a page at a time. |
| `design.find {design_id, kind?, name?, text?, match?, fill?, stroke?, color?, any_color?, font?, page?, inside?, with_nodes?}` | The ids of nodes that match every filter, in paint order; `with_nodes: true` adds the first 200 as stored. `name` and `text` match whole words by default ("Edit" passes over "CREDIT"); `match: "prefix"`, `"contains"` or `"exact"` asks for the others. Use it instead of reading a whole design to find a colour, a word or a kind. |
| `design.fonts {name?}` | The font families the desktop app can draw. |
| `design.apply {design_id, ops, base_rev?, lenient?, reply?, render?, fix?, drop?}` | Add, update, move, copy, delete nodes (`update_many` and `delete_many` for many in one edit); name colours and styles. `render: true` also answers with the picture of what it changed. Answers `{rev, prev_rev, ids, removed_count, audit_id}`, with `rebased`, `copied`, `contrast`, `skipped` and `warnings` when there are any. `contrast` lists the contrast flags your change made (words it made too faint, or whose ground it changed), on every page a colour or style edit reaches: read it before you move on, and fix what it names. It is worked out without the desktop app, so `design.render` has the last word. |
| `design.render {design_id, page?, nodes? or since_rev?, at_ms? or frames?, …}` | A picture of a page, some nodes, or what changed after a rev, and every node's laid-out box. See "Check what you drew". |
| `design.update {design_id, title?}` | Rename the design. |
| `design.asset.add {design_id, path}` | Store a PNG/JPEG/GIF/WebP/SVG (a file up to 20 MiB, or `bytes_b64` up to 1 MiB); answers `{src, w, h}` for an image node. A `.glb` or `.stl` is stored for a `<model>` (`models.md`). |
| `design.duplicate`, `design.delete`, `design.restore` | Copy a design, or move it to the deleted ones and back. Delete only when the person asked. |

## Few calls: each one is a turn

Every tool call is a turn of yours the person waits on. Spend them on the work, not the plumbing:

- **One `design.apply` per screen or per request**, every edit in it (up to 2000, all or none),
  with your own ids so later edits of the same list can name what earlier ones added.
- **Change and look in one call:** `"render": true` on the apply answers with design.render's
  picture and issues of what it changed (`since_rev`: its `prev_rev`), or pass render's options
  (`{"max_side": 900}`, `{"nodes": ["login"]}`, `{"frames": 6}`). Boxes come only when you give
  `boxes_limit`. If the picture fails, the edits still apply and the answer says why.
- **Many layers, one edit:** `{"op": "update_many", "where": {"fill": "#FF3B30"}, "set": {"fill":
  "$danger"}}` changes every node design.find would find with those filters (`page`, `inside`,
  `kind`, `name`, `text`, `match`, `fill`, `stroke`, `color`, `any_color`, `font`), and `"ids": […]`
  names them outright; `delete_many` takes the same. No design.find first, no edit a node. The
  reply's `matched` counts each one's nodes; a `where` that finds none warns.
- **A refused list costs only its fix:** the refusal's `resend` says how. Send `{"design_id": 12,
  "fix": {"63": <that edit, corrected>}}` (or `"drop": [63]`) instead of `ops`, and the other edits
  go again as you sent them, still all or none; after `design.stale`, `"fix": {}` with the new
  `base_rev` (and the edits that collided, fixed).
- **Read only what you need:** `design.find` for ids, `design.get` with `nodes`, `page` or
  `since_rev` rather than the whole design, and `reply: "full"` only when you need nodes back.

**Photos.** Stock photographs come through `design.picture.search` / `thumb` / `add`, only in a
project where the Pictures plugin is on: load the `design-pictures` skill. A stored photo keeps its
credit (`design.get` answers `credits`); name the credits in your reply.

## Ids: build a screen in one call

Give nodes your own ids (letters, digits, `- _ . :`, at most 64), then later edits in the same list can use them
as `parent`. Use readable, stable ids — the person's selection and your next revision name them.
Send **one screen or component per `design.apply`** (tens to a few hundred edits): the person sees
it arrive piece by piece, each piece is one undo step, and the engine stays responsive.

```json
{"design_id": 12, "ops": [
  {"op": "add", "node": {"id": "login", "parent": "page-1", "kind": "frame", "name": "Log in · iPhone",
    "x": 0, "y": 0, "w": 390, "h": 844, "fill": "#FFFFFF",
    "layout": "column", "gap": 16, "padding": [72, 24, 32, 24]}},
  {"op": "add", "node": {"id": "login-title", "parent": "login", "kind": "text", "text": "Welcome back",
    "font_size": 30, "font_weight": 700, "letter_spacing": -0.6, "color": "#141414"}},
  {"op": "add", "node": {"id": "login-hint", "parent": "login", "kind": "text", "w_sizing": "fill",
    "text": "Sign in to pick up where your agents left off.", "font_size": 15, "color": "#6B6B6B"}},
  {"op": "add", "node": {"id": "email", "parent": "login", "kind": "frame", "name": "Email field",
    "w_sizing": "fill", "h": 52, "radius": 12, "fill": "#F4F4F4", "stroke": "#E2E2E2",
    "layout": "row", "items": "center", "padding": [0, 16]}},
  {"op": "add", "node": {"id": "email-text", "parent": "email", "kind": "text", "text": "you@example.com",
    "color": "#9A9A9A"}},
  {"op": "add", "node": {"id": "login-button", "parent": "login", "kind": "frame", "name": "Button",
    "w_sizing": "fill", "h_sizing": "hug", "radius": 12, "fill": "#141414",
    "layout": "row", "justify": "center", "padding": [16]}},
  {"op": "add", "node": {"id": "login-button-label", "parent": "login-button", "kind": "text",
    "text": "Continue", "font_size": 16, "font_weight": 600, "color": "#FFFFFF"}}
]}
```

## Replies, revs and collisions

- A `design.apply` answers short: `ids` (each edit's node id, in order; an add's assigned one too),
  `rev` (the design's rev now) and `prev_rev`. Ask for `reply: "full"` only if you need the nodes as
  stored.
- Pass `base_rev` every time: the rev you read, then the `rev` each reply gives. The engine refuses
  (`design.stale`) only when a node your list changes, moves or deletes (or one inside a node it
  deletes) changed after that rev; otherwise it applies on top and says `rebased: true`. Adds and
  colour or style edits never collide. A `prev_rev` that is not the rev you last saw means someone
  else changed the design in between.
- On `design.stale`, read only what changed: `design.get {design_id, since_rev: <your base_rev>}`
  (`details.conflicts` names the nodes), redo the edits that touch them, and send again with the
  new `rev`. `since_rev` reaches back 1000 revs; older is `design.since_too_old`: read it again (page by page on a big design).
- Read `warnings` (a font the desktop lacks, a rule a lenient list let through) and `skipped`
  (what did not apply, and why: `missing`, `changed`, `fields`, …).
- **`lenient: true`** is for replaying an undo or a list built from an old read: an edit whose node
  or parent is gone, or that would overwrite a change since your `base_rev`, is skipped and listed
  in `skipped`, and a rule a strict list would refuse (a field the kind does not take, a key that is
  no field) is applied as written with a warning instead of refusing the list. Charts are still
  drawn and fitted, instances still follow their main, and a shape added without a size still gets
  one, as in a strict list. The default, strict, refuses and teaches: prefer it. A list that applies
  nothing changes nothing.

## Errors

(In markup most of these cost a warning, not the drawing: a value no field can hold, a name that is
no field and an unknown tag inside a drawing are left out or read as the nearest thing, and the
answer's `warnings` say so by line. An unknown tag outermost, a `$name` the design lacks and an
unknown icon are still refused.)

A refusal names the edit and the field: `ops[3] update "hero": fill: "red" is not #RGB, #RRGGBB,
#RRGGBBAA or a $name colour`. A misnamed field, id or page gets a suggestion (`"fil" is not a node
field; did you mean "fill"?`, `did you mean "card-title"?`). Nothing in a refused list was applied;
send only the corrected edit with `fix` (its `resend` says how), not the whole list again. `details`
carries `{index, id, field}`.

| code | meaning |
| --- | --- |
| `design.node_invalid` | a field's value or kind rule; the message says which |
| `design.node_not_found`, `design.page_not_found` | an id the design lacks (the message names the nearest) |
| `design.node_exists`, `design.parent`, `design.cycle`, `design.too_deep` | an id taken; a parent that is gone or holds nothing; a move into itself; nesting past 64 |
| `design.style_not_found`, `design.style_invalid`, `design.style_exists` | a `$name` or style the design lacks; a bad colour; a name taken |
| `design.position` | `keep_position` where a place is laid out |
| `design.stale` | a node you write changed since `base_rev`; read `since_rev` |
| `design.too_large` | a limit below |
| `design.asset_not_found` | an image `src` that `design.asset.add` did not store |

**Limits:** 5000 nodes, 1536 KiB of node JSON (as `design.get` returns it) and 64 levels of nesting
per design; 2000 edits per `design.apply`; 256 named colours and styles; 10000 characters per text;
4000 points per line or path; ids 64 characters, names and fonts 200; 1 to 8 shadows, 1 to 64 runs,
2 to 64 motion keys, 2 to 8 gradient stops; coordinates and sizes within ±1,000,000. A connector's
`from` and `to` are nodes on its own page; an image's `src` is one `design.asset.add` returned.

## Revising with an edit list

A request from the board is one line:

`[Relay design] "Settings" (design_id 12, page "Flows" (page-7)). Selected: save-button (frame "Button"). Picture of it: "/…/ab12….png". Request: make it green — read it with design.get {"design_id":12,"nodes":["save-button"]} and change it with design.apply.`

- `page "Flows" (page-7)` is the page's name and its **id**: `page` in `design.get` and
  `design.render` takes the id, or the name when no other page has it.
- With nothing selected it says `Nothing selected; picture of the whole page page-7: "….png".` and
  the read is `design.get {"design_id":12,"page":"page-7"}` (also used when more than 500 layers are
  selected). Past 8 selected layers the first 8 are named, the rest listed by id.
- The picture path is quoted: it is a PNG you can read. If it could not be attached the prompt says
  `(A picture was requested but could not be attached: …)`.
- If what was asked about moves, the picture is a **contact sheet of 6 frames** and the prompt gives
  their times (`It moves: the picture is a contact sheet of 6 frames at 0, 600, … ms, left to right
  then down`); with no sheet it says to use `design.render` with `frames` or `at_ms`.
- If you were busy when the person pressed Send, the request reached you as **priority mail**, which
  you read with your next tool call; at your prompt it was typed in.

1. Look at the picture and read the selection (`nodes`) or the page as the prompt says.
2. Change those layers with `update`: `{"op":"update","id":"save-button","set":{"fill":"#2EC469"}}`.
   `set` takes any node field except `id`, `kind` and `parent`; `null` puts a field back to default.
3. `move` reparents or reorders: `{"op":"move","id":"x","parent":"card","index":0}` (index 0 is the
   bottom / first in a layout; no index puts it last / on top). `"keep_position": true` keeps the
   node where it is drawn on the page, rewriting `x/y` for the new parent; it is refused
   (`design.position`) when it or a parent on either side is placed by auto layout, since that
   place is not stored.
4. Keep ids and the person's layers; don't delete and re-add what an `update` can change.
5. Pass `base_rev`; on `design.stale` read `since_rev` and redo only what collided.
6. Look at what you changed (`"render": true` on that same apply; `render.md`), then say what you
   did.

**Undo.** One request → one `design.apply`, so the person's **Undo <agent>** button on the board
(after you change a design) takes it back in one press, each press one more of your changes; if they
edited what you changed since, it asks for a second press. **Ctrl+Z undoes only the person's own
edits**, never yours. A change whose undo is over 256 KiB (deleting thousands of layers) has no
undo: keep each apply to one screen.

**On the canvas** the person scrolls a `scroll` frame with Alt+wheel (view only, never stored). A
vector path (a `line` with points) turns by rewriting its `points` about the middle of their box,
since a `line` takes no `rotation`; a `path` node takes `rotation`.
