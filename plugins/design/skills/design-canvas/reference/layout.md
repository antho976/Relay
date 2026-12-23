# Layout: auto layout, pins, absolute children, scrolling

How a frame lays out what it holds, and how a child that is free in its frame follows it. In markup `<row>` and `<col>` are frames with `layout`, and `w=fill`, `w=hug`, `h=fill`, `h=hug` are the sizings. `w=50%` is that share of what the frame around it leaves inside its padding, worked out once, as the markup is read: it needs a frame whose own size is given (or fills one that has), else it becomes `fill` with a warning.

## Auto layout: let screens lay themselves out

You cannot measure text, so never stack things by guessing `y` values. Put them in a frame with
`layout: "column"` (or `"row"`) and let the frame place them:

- `gap` between children, `padding` as `[all]`, `[vertical, horizontal]` or `[top, right, bottom, left]`.
- `justify` along the direction: `start` (default), `center`, `end`, `space_between`. There is no
  `space_around` or `space_evenly`: markup reads them as `space_between` and warns; add `padding`.
- `items` across it: `start` (default), `center`, `end`, `stretch`.
- On a child: `w_sizing` / `h_sizing` of `fixed` (its `w`/`h`), `hug` (shrink to content: text's
  words, a laid-out frame's children; only a text, a sticky or a frame hugs) or `fill` (take the
  room left, or the full depth across).
- A text with no `w` hugs its words; give it `w_sizing: "fill"` in a column to wrap at the column's
  width. A laid-out frame with `h_sizing: "hug"` grows with its children.
- Children of a laid-out frame ignore their own `x`/`y` (unless `absolute`, below). A group in a
  layout takes its children's bounds.
- **`layout: "wrap"`** is a row that starts a new line when the next child would pass the frame's
  width: chips and tags. `gap` along a line, `row_gap` between lines (default `gap`); a frame that
  hugs its width wraps only at its `max_w`; `fill` takes the room left in its line.
- **Bounds**: `min_w`, `max_w`, `min_h`, `max_h` limit whatever decides a size (hug, fill, stretch,
  a pin): a button `min_w: 120`, a chat bubble text `w_sizing: "hug", max_w: 260` (it wraps there).
  A fixed `w` must already lie between its bounds.
- **Turning layout off** (`layout: null`) leaves each child at its *stored* `x/y/w/h`, not where
  the layout drew it: send each child's placed `x/y/w/h` (and `fixed` sizing) in the same
  `design.apply`. The `design.render` boxes give the placed values (`rx`, `ry`, `w`, `h`).

## Pinning, absolute children and scrolling

A child's `x/y/w/h` are its box while its parent frame is at its **stored** `w`/`h`; `pin_x` /
`pin_y` say how it follows when the parent is another size. Only a child that is free in its frame
(the frame has no auto layout, or the child is `absolute`) is pinned; children of a page or group
never are.

| pin | follows the parent by |
| --- | --- |
| `pin_x`: `left` (default), `right`, `center` | keeping its distance from that edge, or from the centre line |
| `pin_x`: `left_right` | keeping both distances: its width stretches (needs a fixed width) |
| `pin_x`: `scale` | keeping its place and width as fractions of the parent's |
| `pin_y`: `top` (default), `bottom`, `center`, `top_bottom`, `scale` | the same, for height |

- **Resize a frame and its pinned children follow in the same apply**: when an `update` changes a
  frame's stored `w` or `h`, each pinned free or absolute child moves on every axis your list did
  not set on that child itself (x/y you give in that list are read against the new size). Each
  follow is part of the same undo step.
- A tab bar in a 390×844 screen: `{"parent":"screen","kind":"frame","name":"Tab bar","x":0,"y":764,"w":390,"h":80,"pin_x":"left_right","pin_y":"bottom"}`;
  update the screen to `h: 700` and the bar stays at the bottom, 390 wide. A floating button:
  `"pin_x": "right", "pin_y": "bottom"`.
- A frame with no stored `w` (it fills or hugs) reads pins against 0: a right-pinned child's `x`
  counts from the right edge (`x: -40, w: 24` sits 16 px in). **A stretching pin there keeps
  its stored distance to the far edge**: a photo `h: 260` pinned `top_bottom` in a card that
  fills (stored `h` 0, drawn 260) is drawn 520 tall. Give the card the `h` it draws, or pin the
  photo `top`; design.apply warns when a pin draws a node past its frame or to nothing.
- **`absolute: true`** takes a child of a laid-out frame out of the flow: it keeps its own `x/y`
  from the frame's top-left corner (padding ignored), takes no room, is not counted when the frame
  hugs, and can be pinned (a close icon: `absolute: true, pin_x: "right", x: -40`). It cannot
  `fill`: pin it `left_right` instead.
- A pin that cannot work is refused naming the field: a stretching pin on a line, path or group,
  or on a node whose size is not fixed.
- **`scroll: "x" | "y" | "both"`** on a frame: what overflows is clipped (`clip: false` is
  refused), and every still picture, export and `design.render` shows the start. A carousel is a
  `layout: "row"` frame with `scroll: "x"`, a fixed `w` and fixed-width cards, the next card
  peeking in. The scrolling axis needs a fixed or `fill` size, not `hug`. `design.render` does not
  flag the scrolled-away part as overflow.
