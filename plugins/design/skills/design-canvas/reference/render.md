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
- **Several screens at once** come out small. Under scale 0.6, where small words cannot be read, the
  MCP tool adds a picture of each screen on its own, up to 6, and names the rest to ask for with
  `nodes`; when you gave a `scale` or `max_side`, it only names them. One screen's `nodes` is the
  cheapest look at one screen.
- `area` is the page rectangle pictured: picture pixel (u, v) is page point (`area.x + u/scale`,
  `area.y + v/scale`).
- `boxes.rows` are `["id","kind","parent","x","y","w","h","rx","ry","rot"]` for every visible node,
  laid out, hugged text measured: x, y, w, h in page px, rx, ry from the parent's origin. At most
  `boxes_limit` rows (default 200, most 500); `boxes.total` counts all, `boxes.hidden` the hidden.
- `issues` (worst first, at most 100; `issue_count` counts all) name problems by `code`, each
  with the layers' `ids` and a `message` that says what to do:

  | code | what is wrong |
  | --- | --- |
  | `overflow` | a child is past its frame's padding |
  | `overlap` | siblings of a layout lie over each other |
  | `text_overlap` | words are drawn over words, in one frame or from two (a caption over a card's text) with nothing between that hides the lower |
  | `words_cut` | a word is wider than its room and breaks in the middle, or the words run out of a box of fixed height |
  | `clipped` | a clipping frame cuts it: past its edge, its shadow or glow squared off, or by a rounded corner it is not flush with (full-bleed content rounded with its card is fine) |
  | `contrast` | words are too faint on what is painted under their centre (through a ring's hole, past a round corner), under 4.5:1, or 3:1 when large |
  | `unseen` | it has no size, or opacity 0 with no motion to bring it in |
  | `filler` | lorem ipsum |
  | `crossing` | a connector runs through a layer it does not join |
  | `small_text` | words under 10 px |
  | `small_target` | a layer named or with an id of button, btn or cta measures under 24 px one way (a phone's want 44) |
  | `out_of_line` | in a frame with no layout, an edge or middle is 1 to 3 px off a line two or more others share |

  Fix them and render again. Read `warnings` too. A node you mean to leave as it is (words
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
  What a motion can bring is `text_overlap`, `clipped` and `contrast`; the other codes are the still's.
- Relay's v4 desktop app draws it when one is open; otherwise the engine draws it itself: blur, blend,
  frosted glass, inner shadows, gradient strokes, flips, SVG pictures, emoji and motion too (a `warnings`
  line names a letter or a weight no font here has). **`design.render.no_renderer`** means neither can: carry on without sizes (never
  guess them) and say you could not look. The other refusals say what to do: `busy` (try again in a few seconds), `timeout` and
  `renderer_gone` (once more, then say so), `args` (an option out of range). An open board shows a
  note that you looked. `base_rev` refuses a picture of a design that moved on (`design.stale`).
