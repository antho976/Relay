# Nodes and their fields

Every kind of node and every field it takes, as `design.apply` names them. In `design.draw`'s markup the tag is the kind and each field an attribute of the same name (`font_size` may be written `size`, `radius` `r`, `padding` `pad`, `font_weight` `weight`, `stroke_width` `sw`); a value that is a list or an object is written as the markup's short form where it has one (`shadow="0 4 16 #0000001F"`, `gradient="linear 135 #4C9DFF #A178FF"`, `arc="0 252 0.82 round"`, `points="0,0 40,0"`) and as JSON in single quotes otherwise (`runs='[…]'`).

## A web page's tags in markup

`design.draw` writes these out as the nodes above; what comes back from `design.read` is those nodes. What
a tag says that is not its own (a size, a fill, `r`) is said of its outermost node, and with an `id`
the nodes inside are `<id>.1`, `<id>.2`…, so the same tag sent again changes them.

| Tag | Draws |
| --- | --- |
| `h1` `h2` `h3` `h4` | a text of 32/700, 24/700, 20/600, 16/600 |
| `button`; `chip`, `tag`, `badge` | a row that hugs its words and centres them, padded `10 16`; `4 10`. Give it `fill` and `r` |
| `div`, `card`, `section`, `container`, `panel`, `view` | a frame; a column when it says no `layout` and none of its children has an `x`, `y`, pin or `absolute` |
| `<input type=text placeholder= value= icon= accent=>`, also `password`, `<textarea>`, `<select>` | a bordered field as wide as its column, 44 high (a textarea 96), with a chevron on a select (its `value`, else its first `<option>`) |
| `<input type=checkbox checked label="…">`, `radio`, `switch`, or `<checkbox>`, `<radio>`, `<switch>` | the mark and its label in a row; `accent` colours it when on |
| `<slider min= max= value= w=240 accent=>` | a track filled to the value, with its knob |
| `<hr>` (`vertical`) | a 1 px line across, or down |
| `<ul>`, `<ol start=>` of `<li>` | a column of rows, a bullet or number and the words |
| `<table>` of `<tr>` of `<th>`, `<td>` (`pad` the cells' padding) | rows whose cells share the width evenly, a hairline between rows; give a cell a `w` for a narrow column, in every row |
| `<code>`, `<pre>` | words in Geist Mono, 13 px |
| `<svg viewBox>` of path, circle, ellipse, line, rect, polyline, polygon, `g` | a frame of paths fitted to its `w` and `h`; no `transform`, gradient or text in it |
| `parallelogram`, `trapezoid`, `database`, `document`, `cloud`, `heart`, `speech` (`bubble`), `block-arrow` | the shape with its words in the middle, `w` and `h` in px (160 by 96 unless you say); `fill`, `stroke` and `shadow` are the outline's |
| `<path d="M10 10 L50 10Z">` | the outline as a path's `points`; several outlines are one shape, holes kept |

A part of the design named `input` or `table` comes before the tag.

## Nodes

Every node has `kind` and (except pages) `parent`. **`x`/`y` are relative to the parent's top-left**,
so moving a frame moves what is in it. Children paint in order: later ones on top. A page is dark
by default (`#1E1D1B`, the canvas colour): put light screens in a frame (white by default).

| kind | for | key fields |
| --- | --- | --- |
| `page` | a sheet; its `fill` is the canvas colour | `name`, `fill`, `timeline` |
| `frame` | artboards, cards, buttons, rows: a box that clips and can lay out children | `w h fill radius stroke shadow layout gap row_gap padding justify items columns clip scroll` |
| `group` | nodes moved together; paints nothing; its box is its children's | children at offsets from the group |
| `rect`, `ellipse` | shapes, avatars, dividers; an ellipse with `arc` is a pie, donut, ring or gauge | `w h fill stroke stroke_width radius`, `arc: {start, sweep, inner, cap}` |
| `line` | lines and arrows; with `closed` (and `fill`) a shape of your own | `points: [[x,y],…]` relative to `x/y`, `stroke`, `stroke_width`, `arrow_end`, `arrow_start`, `text` (its label), `closed`, `smooth`, `fill`; attached: `from`, `to`, `from_side`, `to_side`, `route` |
| `text` | words | `text font font_size font_weight color align line_height letter_spacing italic underline strike text_case runs max_lines gradient stroke stroke_width` |
| `sticky` | a note card | `text`, `fill` (paper), `w h` |
| `path` | a freehand stroke | `points`, `stroke`, `stroke_width` |
| `image` | a picture | `src` from `design.asset.add`, `w h` (both needed), `fit: cover|contain|stretch`, `position`, `adjust`, `radius` |
| `frame` with `model` | a 3D object, `<model>` in markup | `models.md` |
| `polygon` | triangles, diamonds, hexagons, stars, flowchart decisions | `sides` (3 triangle, 4 diamond, 6 hexagon…, 3 to 24), `star` (inner ratio 0.05 to 0.95, e.g. 0.4; **a star with no `sides` has 5 points**), `radius`, `fill`, `stroke`, `text` |
| `icon` | interface icons in mockups | `icon` (a name below, or one saved to Relay's set), `stroke` (its colour), `w h` (24 is the native size, which an icon added without one gets) |

Icons are outline icons on a 24-unit grid, drawn at the smaller of `w` and `h`, stroke 2 px unless
set. Relay's own are some two hundred, named as most icon sets name them (`home`, `chevron-right`,
`shopping-cart`, `bell-off`, `qr-code`). **`design.icon.list {query}` finds them by name and by what
they mean**, best first: "delete" finds `trash`, "offline" `wifi-off`, "money" the wallet, coins and
banknote. With no `query` it names them all.

**When none fits, save one to Relay's set instead of reusing a near miss** (one icon for three
different things reads as one thing). `design.icon.list {query?}` names Relay's own and every saved
icon, which every project's designs share; check it first, since another agent may have saved what
you need. `design.icon.save {name, path | svg, keywords?}` adds one: `path` is SVG path data on the
24-unit grid, drawn as an outline (`"M4 12a8 6 0 1 0 16 0a8 6 0 1 0-16 0M8 17v3M16 17v3"`); `svg`
takes an outline SVG as most icon sets ship them (`<svg viewBox="0 0 24 24" fill="none"
stroke="currentColor">…</svg>`) and fits it onto the grid. Name it for what it shows (`piggy-bank`,
not `icon-3`); a filled picture belongs in an image node instead. Then `"icon": "piggy-bank"` on any
icon node draws it: the node keeps the outline in its own `icon_path`, so it draws the same if the
saved icon changes or goes. `design.icon.save` with `replace: true` changes a saved icon, and
`design.icon.delete` removes one, only when the person asks.

**A kind refuses fields that are not its own**, naming the kinds that use it: `radius: ellipse
nodes do not use it (it is for frame, rect, sticky, image, polygon)`. `null` always clears a field, on any
kind (it never refuses), so an update can drop a stale one. A page takes no `style`, `motion`,
`opacity`, `pin_*` or `absolute`; only a frame or page takes `timeline`; only a frame takes
`scroll`, `layout`, `columns`, `gap` and `clip`; `padding` is for frames and the labels of rect, ellipse and
polygon.

Any node but a page can also take `align_self` and `col_span` (`reference/layout.md`), `rotation`
(degrees clockwise about its centre, ±3600; **not a `line`: its turn is its points**), `locked` (the person cannot select or move it on the canvas;
your edits still change it), `opacity`, `blur` (0 to 200 px), `blend` and a shape `gradient`
instead of `fill`:
`{"kind": "linear", "angle": 135, "stops": [{"at": 0, "color": "#4C9DFF"}, {"at": 1, "color": "#A178FF"}]}`
(2 to 8 stops; `angle` reads as CSS: 180 top to bottom; `"radial"` from the centre; `"conic"` round
the centre, clockwise from `angle`, 0 the top). A radial or conic one takes `center: [x, y]` as shares
of the box (default `[0.5, 0.5]`, each -1 to 2) and a radial one `radius` (share of the half size,
default 1): **a glow at a screen's top is a full-bleed rect with `"center": [0.5, 0.05], "radius":
0.6`, not an oversized ellipse hanging past its frame**, so the person can drag its centre on the
canvas. Rects, frames, stickies and images take
`radii: [tl, tr, br, bl]` for different corners and `stroke_widths: [top, right, bottom, left]` for a
border on some sides only (a tab bar's hairline on top: `"stroke": "#FFFFFF1F", "stroke_widths": [1,
0, 0, 0]`); any stroke takes `dash`: `[6, 4]` dashed, `[0, 4]` dotted (a dot needs `stroke_cap` round
or square). Frosted glass is `backdrop_blur` (0 to 200 px) on a frame, rect or ellipse with a
see-through fill (`"fill": "#14161ACC", "backdrop_blur": 20`): what its parent draws under it (the
parent's fill and the siblings before it) shows through blurred, so put the bar after the content
that scrolls under it, in the same frame. A `rect`, `ellipse` or `polygon` with `text`
shows it centred inside: a labelled box for a diagram.

**Colours** are `#RGB`, `#RRGGBB` or `#RRGGBBAA` (`#00000000` is transparent), or a `$name` the
design names (see Reuse). Markup also reads CSS's and stores them as hex: `rgb()`, `rgba()`,
`hsl()`, `oklch()`, `oklab()`, colour names, `transparent`, `#RGBA`. An edit list does not. Defaults: a frame is white, a rect, ellipse or polygon `#D9D9D9`, a
sticky `#FFE58A`; a border or outline is 1 px and drawn only when you set `stroke`, a line, path or
icon 2 px; text is 16 px, weight 400, **dark on a light ground and light on a dark one** unless you
set `color`.

**Fonts.** `Geist` (400, 500, 600 and 700 draw), `Geist Mono` (400, 500) and `Sora` (600 only, a
display face) are always there, so the ramp's 700 titles use Geist. `font_weight` takes 1 to 1000
and the nearest face the family has is drawn. Any other family must be on the desktop
(`design.fonts`); one that is not draws in a fallback face and the reply warns.

More you can reach for:

- **Arcs and progress rings**: `"arc": {"start": 0, "sweep": 252, "inner": 0.82, "cap": "round"}`
  on an ellipse: `start` and `sweep` in degrees clockwise from the top, `inner` the hole as a
  fraction of the radius, `cap` `butt` (default), `round` or `square` for the ends of a ring
  segment (needs `inner` above 0 and `sweep` under 360). For a gradient ring add a conic
  `gradient` with `"angle": 350`, a little before `arc.start`, so the round start cap takes the
  first colour, not the last. A progress ring is two ellipses: a full ring in a muted colour, the
  progress on top.
- **Your own shapes**: a `line` with three or more `points`, `"closed": true` and a `fill`;
  `"smooth": true` curves through the points (blobs, waves, chart areas).
- **Strokes**: `stroke_cap` (`butt`, `round`, `square`; a solid line or path is round by default,
  dashes butt) and `stroke_join` (`miter`, `round`, `bevel`; ellipse, polygon, line, path).
  `stroke_gradient` (shaped like `gradient`) paints along the stroke, even with no `stroke`.
- **`stroke_align`** says where a border lies on the edge: `inside` (default), `center` or
  `outside`, on a box, ellipse, polygon, closed line or image. It moves nothing else: an outside
  border is drawn past `w` and `h`, so leave room for it (a focus ring is `"stroke_align": "outside"`).
- **Rounded points**: `radius` on a polygon or star rounds every corner of it, as far as its sides
  allow: `"sides": 3, "radius": 8` is a play button.
- **Outlined and gradient text**: `stroke` and `stroke_width` on a text outline its letters, outside
  them unless `stroke_align` says; with `"color": "#00000000"` they are hollow. `gradient` paints the
  letters across the text's box instead of `color` (a run with a `color` keeps it). Neither changes
  how the words are laid. A `style`'s `gradient` and `stroke` are for its boxes: a text names its own.
- **Pictures**: `position: [x, y]`, each 0 to 1, is the part of a cropped image that shows
  (`[0.5, 0]` keeps a portrait's head; markup `position=top` or `"30% 0%"`), and where a `contain`
  one sits. `adjust` tones it: `{"brightness": 1.1, "contrast": 0.9, "saturation": 1.2}` (each 0 to
  4, 1 as it is), `"grayscale"` 0 to 1; markup `adjust="brightness 0.7 grayscale 1"`.
- **Shadows and glow.** Frame, rect, ellipse, polygon, sticky and image take `shadow` (outer, or
  `"inset": true` inside the edge) or `shadows`, a list of 1 to 8 painted in order (give one field
  or the other; blur 0 to 200). **Text, line, path and icon cast an outer shadow only, without
  `spread`** (inset or spread is refused); with x and y 0 it is a glow:
  `"shadows": [{"blur": 4, "color": "#4AF0FFCC"}, {"blur": 18, "color": "#4AF0FF66"}]`. A group and
  a page cast none.
- **Runs**: parts of a text in a style of their own: `"text": "8.4 km", "runs": [{"start": 3,
  "end": 6, "font_size": 14, "color": "#8C877F"}]`. 1 to 64, in order, not overlapping, counted in
  characters (`end` not included), each setting `color`, `font`, `font_size`, `font_weight`,
  `italic`, `underline`, `strike`, `rise` (px above the baseline) or `letter_spacing` (px).
  Changing `text` means sending `runs` (or `null`) with it.
- **`max_lines`** (1 to 1000) cuts a text after that many lines with "…". It needs a width to wrap
  at: a sticky, a shape's label, or a text with a fixed `w` or `w_sizing: "fill"`; a hugging text is
  refused.
- **Label padding**: on a rect, ellipse or polygon, `padding` is the label's inset (default
  `[0, 12]`, less on a narrow shape): `"text": "Continue", "padding": [8, 24]`.
- **Blend**: `"blend": "multiply"` (also `screen`, `overlay`, `darken`, `lighten`, `color_dodge`,
  `color_burn`, `hard_light`, `soft_light`, `difference`, `exclusion`, `hue`, `saturation`,
  `color`, `luminosity`) mixes a node with what is under it in the same parent.
- **Text case**: `"text_case": "upper"` (or `lower`, `title`) draws the letters so while the words
  stay as written: eyebrow labels, overlines.
- **Flip**: `"flip_x": true` / `"flip_y": true` mirrors a polygon, image or icon.
- `line_height` is a multiple of the font size (0.1 to 10, default 1.3): `1.0` for tight display
  type, `1.4`–`1.5` for body.

**Connectors.** A `line` with `from` and `to` (node ids on its page) runs from one node's edge to
the other's and follows them when they move — `points` are not needed. `route` is `straight` (default),
`elbow` (right angles) or `curve`; `arrow_end: true` puts a head on it, or name its shape:
`"triangle"` (what `true` draws), `"open"`, `"circle"`, `"diamond"` or `"bar"` (`arrow_start` too):
`{"op":"add","node":{"parent":"page-1","kind":"line","from":"start","to":"decide","route":"elbow","arrow_end":true}}`.
Build flowcharts this way: boxes and diamonds with `text`, connectors between them.

- **A label**: `text` on a line is written level in the middle of it, and the line stops for it, on
  any ground (`<line from=ok to=pay arrow_end size=13>yes</line>`). It takes a text's `font_size`,
  `color`, `font_weight` and the rest. Leave the line room: one too short for its words has them
  beside it.
- **Sides**: `from_side` and `to_side` (`top`, `right`, `bottom`, `left`) say which side of each node
  it leaves and arrives at, in the middle, square to it. An `elbow` given either one goes round both
  nodes, never through them: `from_side: "bottom", to_side: "bottom"` runs under the two, and
  `from_side: "right", to_side: "right"` is a loop back. Without sides a connector heads for the
  other node's centre.
