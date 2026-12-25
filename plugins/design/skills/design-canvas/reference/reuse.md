# Reuse: copies, components, colours and styles, charts

Written here as `design.apply` edits. In markup the same edits are tags: `<copy id=card as=card-2 dx=360/>` (add `instance` for a component's instance), `<color ink=#141414 card=#171717/>`, `<style name=title size=30 bold color=$ink/>`, and a chart is `chart='{…}'` on a frame. For what one design repeats, a part (SKILL.md) is shorter than a copy.

## Reuse: copies, colours and styles

**`copy`** `{"op":"copy","id":"card","as":"card-2","dx":360}` copies a node and everything inside
it as one edit (`parent`, `index`, `dx`, `dy` optional; a page copies as a new page, the way to
make a variant). The copy is `as` (or an assigned id, answered in `ids`), and `copied` in the reply
maps each new root to the node it copied. Nodes inside take ids from it: an id starting with the
copied id and `-`, `_`, `.` or `:` has that start swapped (`card-title` becomes `card-2-title`), any
other gets the copy's id and `:` in front (`text-14` becomes `card-2:text-14`), so later edits of
the same list can name them. **When the ids inside share a start that is not the copied id's, pick
them with `rename`**: copying `v2-phone` with `"rename": {"v2-": "v3-"}` makes `v3-phone` (when `as`
is left out) and `v3-fade` from `v2-fade`, instead of `v3-phone:v2-fade`. A later edit naming an id
the copy did not make is refused with the ids it did make. **A connector inside the copy joins the copies of its ends; an end
outside the copy is let go**: the line stays drawn where it was, attached to nothing at that end.
`dx`/`dy` add to the copy's stored `x/y`, which a laid-out parent ignores.

**Charts are data, not drawings.** Never build a chart from hand-placed rects and labels: give a
frame (no `layout`, a `w` and `h`) a `chart`, and the engine draws its parts from the data as the
frame's children, placed exactly, so every label sits under its bar. **In a card or a column, give
the chart `"w_sizing": "fill"`** (or `h_sizing`): it is drawn at the width the layout gives it, and
drawn again when that room changes, so a narrower screen never pushes it out of its card:

```json
{"op":"add","node":{"id":"spend","parent":"screen","kind":"frame","w":358,"h":220,"padding":[16],"fill":"$card",
  "chart":{"kind":"bar","labels":["Jan","Feb","Mar","Apr"],"series":[{"name":"Spent","values":[420,380,515,610]}],"prefix":"$"}}}
```

`kind` is `bar` (with `stacked` or `horizontal`), `line`, `area` (with `stacked`), `donut`, `pie`,
`radar` (a spoke per label, 3 or more, nothing below 0) or `heatmap` (a row per series, a square per
label, stronger the higher). `series` holds a value per label, `null` where there is none: a line
breaks there and a bar is left out. A donut or pie draws the first series, a slice per label,
`center` words in its hole. A series' own `kind` (`bar`, `line` or `area`, in an upright chart of one
of those) puts a line over bars: `{"name":"Target","kind":"line","values":[400,400,450,450]}`.
`marks` draws dashed lines across at a value, up to 8, on a chart with axes:
`"marks":[{"value":500,"label":"Budget","color":"$accent"}]`. `x_title` and `y_title` name the axes.
Options: `values` (each value written), `legend` (on by default with several series and for a ring),
`min`/`max`, `ticks` (about how many steps, 0 for none), `grid`, `prefix`/`suffix`/`decimals`,
`smooth` and `points` (lines), `inner` (a donut's hole), `gap` (bars), `color`, `grid_color`,
`font_size`, `palette` (colours for series that name none; may be `$name`s). Values that do not
fit over their bars or points are set smaller, then without the `suffix`, then short (`7.3k`), and
the axis does the same past a quarter of the width; give the chart more width, or fewer labels,
to keep them whole. A series' `colors`, one
per label, gives single values a colour of their own, `null` keeping the series': `"colors": [null,
null, null, null, null, null, "$accent"]` brings out today's bar (a line's point, a ring's slice). The
parts are named
`<frame>.<part>` (`spend.bar-0-2`, `spend.label-2`, `spend.tick-0`, `spend.slice-1`) and marked
`generated`: they are redrawn whenever the chart, the frame's size or its padding changes, so an edit
of one by hand is refused (`design.chart`). Change the chart instead, and add a title or note as your
own children of the frame. `chart: null` takes the parts out.

**Components** are for anything repeated with the same build: a card, a list row, a button, a tab
bar. **Build it once, then place instances of it instead of copies**:
`{"op":"copy","id":"card","instance":true,"rename":{"card":"rent"},"dy":120}` makes an instance and
makes `card` the main component (`component: true`). The instance's nodes are real nodes you can
name (`rent`, `rent-title` by the rename), and each names the main's node it follows
(`instance_of`). **Change the main and every instance follows** when the list has run, in the same
undo step: its fields, the nodes it gains or loses, its order. An edit of an instance's node is an
override: its fields are kept (`overrides` lists them) while the rest follows; `"overrides": []`
puts it back to the main. The instance's root keeps its own place (`x`, `y`, pins, rotation,
`hidden`). Its structure is the main's: adding to, moving or deleting a node inside an instance is
refused (`design.instance`); change the main, or hide the node (`hidden: true` is an override). A
main may hold instances of another (a button in a card), and both settle. `instance_of: null` on
an instance's root detaches it into plain nodes that look as they did; deleting the main, or
`component: null`, detaches every instance. An instance inside its own main is refused
(`design.component_cycle`).

**Colours and styles** keep a design consistent and restylable. **Name the palette first**, then
the type ramp and component looks, before the nodes that use them (a `$name` or `style` the design
lacks is refused):

```json
{"op":"color","name":"ink","value":"#141414"},
{"op":"style","name":"title","set":{"font":"Geist","font_size":30,"font_weight":700,"color":"$ink"}},
{"op":"style","name":"card","set":{"fill":"#FFFFFF","radius":16,"shadow":{"y":4,"blur":16,"color":"#0000001F"}}},
{"op":"add","node":{"id":"card","parent":"page-1","kind":"frame","style":"card","w":320,"h_sizing":"hug","layout":"column","gap":8,"padding":[16]}},
{"op":"add","node":{"id":"card-title","parent":"card","kind":"text","style":"title","text":"Plan"}},
{"op":"copy","id":"card","as":"card-2","dx":360},
{"op":"update","id":"card-2-title","set":{"text":"Usage"}}
```

- `color` `{name, value}` names a colour (`#RGB`, `#RRGGBB` or `#RRGGBBAA`); any colour field of a
  node or style takes it as `"$ink"`, including gradient stops, shadows and runs. Naming it again
  changes it everywhere it is used. Motion keys take a `$name` like any field.
- `style` `{name, set}` names a look: `set` takes the style fields (fill, gradient, stroke,
  stroke_width, dash, radius, radii, shadow, shadows, opacity, blur, blend, color, font, font_size,
  font_weight, italic, underline, strike, align, line_height, letter_spacing, text_case,
  stroke_cap, stroke_join, stroke_gradient, stroke_widths, backdrop_blur); `null` takes a field out
  of the style. A node takes it with `"style": "card"`: each style field the node does not set
  itself applies (a node's own field wins; its `stroke_width` keeps a style's `stroke_widths` off,
  as its `radius` keeps `radii` off), and changing the style restyles every node that names it. A
  frosted bar is a good style: `{"fill": "#14161ACC", "backdrop_blur": 20, "stroke": "#FFFFFF1F",
  "stroke_widths": [1, 0, 0, 0]}`.
- `delete_style` `{name}` removes a colour or style; what used it keeps its look (the values are
  written into it). Colours and styles share one namespace: names are 1 to 64 id characters, at
  most 256 together. `design.get` answers `colors` and `styles`.
