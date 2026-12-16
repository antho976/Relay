# Looking at a design: design.render

Every option and everything the answer holds.

## Check what you drew

You cannot measure text, and `design.get` reads hugged text as `w 0, h 0`. After you draw or change
a screen, **look at it**: `"render": true` on the apply that drew it, or `design.render {"design_id":
12, "page": "page-7", "nodes": ["login"]}`; `"since_rev": <a prev_rev>` in place of `nodes`
pictures what changed after that rev (the outermost changed nodes, on the page most of them are on;
a warning names the other pages).

- `png.path` is a picture of the page, or of `nodes` (the outermost of up to 200, on one page); the
  MCP tool shows it to you as an image. `png: false` gives boxes and issues alone; `scale` 0.25 to
  2 and `max_side` 64 to 2560 (default 1568) bound its size.
- `area` is the page rectangle pictured: picture pixel (u, v) is page point (`area.x + u/scale`,
  `area.y + v/scale`).
- `boxes.rows` are `["id","kind","parent","x","y","w","h","rx","ry","rot"]` for every visible node,
  laid out, hugged text measured: x, y, w, h in page px, rx, ry from the parent's origin. At most
  `boxes_limit` rows (default 200, most 500); `boxes.total` counts all, `boxes.hidden` the hidden.
- `issues` (worst first, at most 100; `issue_count` counts all) name layout problems by `code`:
  `overflow` (a child past its frame's padding), `overlap` (siblings laid over each other in a
  layout), `text_overlap`, `clipped` (cut off by a clipping frame: past its edge, its shadow or glow
  squared off by an edge it stands near or by a frame that hugs it, or cut by a rounded corner it
  is not flush with; full-bleed content rounded with its card is fine), `contrast` (words too faint on
  what is painted under their centre: through a ring's hole or past a round corner, not the shape's
  box). Fix them and render again. Read `warnings` too. A node you mean to leave as it is (words
  meant to be faint, a caption on a photo the check cannot read) takes `"skip_checks": true`, and
  no issue names it first again; never use it to quiet a real problem.
- Motion: `at_ms` (0 to 600000) pictures one time, `frames` (2 to 24) a contact sheet labelled by
  `times_ms`; not both (`design.render.args`). With either, `issues` also lists what the motion
  brings that the still does not have, each with `at_ms`, the first time it shows (a slide-in drawn
  over a label, a fade that stops with words faint): you may not see a later frame clearly, but you
  will hear of it. What is on its way is not flagged where it passes: a fade under way is read at
  its resting opacity, and `overflow`/`overlap` are the still's alone (motion moves a box after
  layout, so words sliding up inside a hugging frame have not outgrown it). `motion_checks: "end"`
  checks only where the motion ends, as it holds; `"off"` leaves the still's issues alone.
  `frames: 12, png: false` checks a motion without a picture.
- Relay's desktop app draws it when one is open; otherwise the engine draws it itself, at rest
  (a warning says so when you asked for `at_ms` or `frames`) and without blur, blend or inset
  shadows. **`design.render.no_renderer`** means neither can: carry on without sizes (never
  guess them) and say you could not look. The other refusals say what to do: `busy` (try again in a few seconds), `timeout` and
  `renderer_gone` (once more, then say so), `args` (an option out of range). An open board shows a
  note that you looked. `base_rev` refuses a picture of a design that moved on (`design.stale`).
