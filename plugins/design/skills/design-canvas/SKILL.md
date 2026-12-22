---
name: design-canvas
description: Draw and revise designs on Relay's design canvas with design.draw's markup - one call draws a screen and the person sees it as you write it - then read a design back, change exactly the layers a person picked, look at what you drew, and make a mockup read as real. Use whenever a task asks to design, sketch, mock up, wireframe, diagram or animate something, or a message names a design ("[Relay design]", "design_id").
---

# Relay design canvas

**Act only when asked.** Every agent may call the `design.*` tools, but a design is the person's:
start, change or delete one only when they asked for it (a task, a message, or an Ask from the
board). They can undo any change you make.

A **design** belongs to a project and holds **pages**; a page holds **nodes**. You draw and
change with `design.draw`, which takes markup, and read with `design.read`, which answers it.

**The person watches the drawing appear as you write it,** and until the call begins they look
at an empty canvas. So think for a few lines only: what the screen is for, its frame, the order
of its parts. Never write markup, copy, sizes or colours in your thinking: decide them in the
call, as you write it, top of the screen first. One screen, one call; what comes out wrong is a
second, small call.

## Draw: `design.draw`

```text
<col id=login name="Log in · iPhone" w=390 h=844 fill=#fff gap=16 pad="72 24 32" color=#141414>
  <text size=30 weight=700 ls=-0.6>Welcome back</text>
  <text w=fill size=15 color=#6B6B6B>Sign in to pick up where your agents left off.</text>
  <row id=email name="Email field" w=fill h=52 r=12 fill=#F4F4F4 stroke=#E2E2E2 pad="0 16" items=center color=#6B6B6B>you@example.com</row>
  <row id=go name=Button w=fill h=52 r=12 fill=#141414 justify=center items=center color=#fff size=16 weight=600>Continue</row>
</col>
```

- **A tag is a node**, and what it holds is inside it: `frame` (`row` and `col` are frames laid
  out), `text`, `rect`, `ellipse`, `line`, `path`, `polygon`, `icon`, `image`, `sticky`, `group`,
  `page`. Words straight in a frame are a text in it.
- **An attribute is a field.** Short forms: `r` radius, `pad` padding, `size` and `weight` of
  the font, `sw` stroke width, `lh` line height, `ls` letter spacing; `w=fill`, `w=hug`; a bare
  name is true (`clip`, `absolute`, `italic`). Lists are numbers apart by blanks (`pad="72 24"`,
  `points="0,0 40,0"`); `shadow="0 4 16 #0000001F"`, `gradient="linear 135 #4C9DFF #A178FF"` and
  `arc="0 252 0.82 round"` read in that order; anything else is JSON in single quotes.
- **Words** read as a web page shows them: blanks run together, `<br>` breaks the line, and
  `<b>`, `<i>`, `<u>`, `<s>`, `<span size= color=>` style part of them.
- **A mockup's defaults:** a frame inside another has no fill; a `row` or `col` hugs what it
  holds, but straight in a `col` it is as wide as that column, as a block in a web page is
  (`w=hug`, or `items=` on the column, for one that is not). What a frame says of text
  (`color`, `font`, `size`, `weight`) holds for the text in it; a text's `fill` is the colour
  of its words. A screen on the page is white unless you say; the page is dark.
- **Never place by guessing `y`.** You cannot measure text. Stack with `col` and `row`, `gap`
  and `pad`; `justify` (start, center, end, space_between) along the direction, `items` (start,
  center, end, stretch) across it; `w=fill` takes the room left. `layout=wrap` for chips.
  Pins, floating children and scrolling: `reference/layout.md`.
- **Give ids** to what the person or you will name again (`id=login`, `id=login-title`), and a
  `name` to every artboard and component. **A tag whose id the design has changes that node**:
  only what the tag says is set (`<row id=go fill=#2EC469/>`, `fill=null` puts a default back),
  so sending a markup twice draws once.
- **Place:** a screen with no `x`/`y` goes 80 px right of what the page holds, the next beside
  it. With no `design_id` the call makes a new design, named by `title`.
- **Colours and styles first,** then the nodes that use them:
  `<color ink=#141414 muted=#6B6B6B/> <style name=title size=30 bold color=$ink/>`, used as
  `color=$muted` and `style=title`. Naming one again restyles everything that uses it.
- **Name what repeats once, as a part,** and place it with one tag. The design keeps its parts
  for later calls (`design.read` lists them), so a second screen places what the first named:

  ```text
  <part name=nav-row icon=file label="">
    <row w=fill h=32 pad="0 10" gap=8 items=center r=8><icon icon={icon} size=16/><text size=13>{label}</text><slot/></row>
  </part>
  <nav-row id=library icon=layers label=Library fill=$selected/>
  ```

  A part holds one node; its attributes besides `name` are what a use may say, each with its
  default. What else a use says is said of the part's node, and what it holds goes at `<slot/>`.
  **A screen of Relay itself** starts from parts every design has (`<relay-window>`,
  `<relay-sidebar>`, `<relay-page>`, `<relay-field>`…): `reference/relay.md`.
- **Icons** are outline icons by name: `<icon icon=search size=16 stroke=#888/>`. Common names
  are there (home, search, settings, user, bell, plus, x, check, chevron-right, arrow-left,
  trash, edit, file, folder, calendar, clock, play, lock, star, heart…); `design.icon.list
  {query}` finds the rest. Never reuse a near miss for something else.
- **Charts are data, not drawings:** a frame with
  `chart='{"kind":"bar","labels":["Jan","Feb"],"series":[{"name":"Spent","values":[420,380]}]}'`
  (`reference/reuse.md`). **Pictures:** `design.asset.add {design_id, path}` answers the `src`
  an `<image src= w= h=>` names; stock photos need the `design-pictures` skill.
- **A real object is a 3D model** the person turns, flips flat with its sizes and changes part by
  part: `<model id=stool w=400 h=400><cylinder id=seat size="36 4" at="0 45 0" color=#8B5A2B/>…</model>`.
  Read `reference/models.md` before the first one. A `.glb` or `.stl` file shows the same way,
  and a `.glb`'s clips play.
- **The other edits are tags too:** `<del id="a b"/>`, `<move id=x into=card index=0/>`,
  `<copy id=card as=card-2 dx=360/>`.

The answer gives the `design_id`, the ids of what is outermost, `warnings` (a name that is no
field was left out: read them) and a picture of what it drew with its `issues`, unless
`look: false`. When the answer has a `link`, end your reply with it on a line of its own,
`[Writing desk](relay:design/12/desk)`: the chat shows the drawing there, with the key that opens
it. A refusal names the line: fix that tag and send the markup again.

## The tools

| Tool | Use |
| --- | --- |
| `design.draw {design_id?, title?, page?, markup, look?}` | Draw or change. Everything above. |
| `design.read {design_id, page?, nodes?}` | The design as markup, with its `colors`, `styles` and `parts`. `nodes`: only these ids and what is inside them. |
| `design.list {project_id?}` | The project's designs, newest change first, when asked to change one you were not given the id of. |
| `design.find {design_id, kind?, name?, text?, fill?, color?, font?, inside?}` | The ids that match, without reading the design. |
| `design.render {design_id, page?, nodes?}` | A picture, and what is wrong in it, when you did not just draw (`reference/render.md`). |

**A new screen is one `design.draw` and nothing before it:** no `design_id` makes the design,
and the picture comes with the answer, so no list, find or render around it. Every other
`design.*` tool (edit lists with `design.apply`, copies of a design, saved icons) is in
`reference/edits.md`.

## Revise: change exactly what was asked

A request names the design and usually the layers: `design_id 12 … layer save-button (frame
"Button")`, from the canvas beside a chat, or a line starting `[Relay design]` from the board
with a picture of it (a PNG you can read).

1. Read only that: `design.read {"design_id": 12, "nodes": ["save-button"]}`.
2. Change those layers by their ids: `<row id=save-button fill=#2EC469/>`. Keep ids and the
   person's layers; never delete and redraw what a tag with its id can change.
3. Look at the picture that comes back, then say what you changed in a sentence.

One request, one call: it is one undo step for the person.

## Look at what you drew

The picture in `design.draw`'s answer is the screen as laid out, with text measured. Read its
`issues` before you answer: `overflow` (a child past its frame), `overlap`, `clipped`,
`contrast` (words too faint on what is under them; text needs 4.5:1). Fix what they name with
one more call. If there is no picture the answer says why: say you could not look, and never
guess sizes.

## Make it look real

- **Artboards**: name them (`"Settings · iPhone"`); phone 390×844, tablet 834×1194, desktop
  1440×900; variants side by side, flows left to right with arrows between them
  (`<line from=a to=b arrow_end/>`).
- **Rhythm**: spacing and padding on an 8 px scale (4, 8, 12, 16, 24, 32, 48); radii 8–16 for
  cards and buttons, consistent across a screen.
- **Type**: one ramp: 32–40/700 titles, 20–24/600 headings, 15–16/400 body, 12–13/500
  captions; line height 1.2 for headings, 1.4–1.5 for body. Geist, Geist Mono and Sora are
  always there.
- **Colour**: a neutral ground, one accent used for one job (the primary action), text contrast
  of at least 4.5:1; check dark variants separately.
- **Content**: real, specific copy from the product (names, numbers, states), never lorem
  ipsum. Show the states that matter (empty, error, loading) as their own frames for a flow.
- **Structure**: a frame per component (card, row, button) so the person can pick and restyle
  it; stickies for notes and open questions beside the artboards, not inside them.

## When you need more

| For | Read |
| --- | --- |
| Every kind and field: gradients, arcs and rings, shadows and glow, runs, blend, connectors, your own shapes, saving an icon | `reference/nodes.md` |
| Pins, floating (`absolute`) children, scrolling frames, size bounds, wrap | `reference/layout.md` |
| Components and instances, copies, named colours and styles, charts | `reference/reuse.md` |
| 3D models: solids, sizes, files, what makes one look real | `reference/models.md` |
| Anything that moves: keys, eases, timelines, checking a motion | `reference/motion.md` |
| `design.render`'s options, boxes and every issue code | `reference/render.md` |
| `design.apply` edit lists, every other tool, revs and collisions, the board's `[Relay design]` requests, errors and limits | `reference/edits.md` |
