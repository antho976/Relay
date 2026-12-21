# A screen drawn in Relay's Design tab, as a Widget Blueprint

Load `ue_model` with ToolSearch. The person draws and approves the screen, or you draw it (`design.draw`), then one call makes it:

```json
{"design": "relay:design/12/title-screen", "into": "/Game/UI", "parent": "/Script/MyGame.TitleWidget"}
```

`parent` is optional. After a change in the design only `{"design": "…"}`: the same asset gets it. None of this has run in an editor yet [judgement].

## Draw it so that it becomes a good widget

| In the design | In Unreal |
|---|---|
| A frame 1920 by 1080, or another screen size | The whole screen, scaled to 1080 lines. A smaller frame is a part of one, at its own size |
| `layout` row, column, wrap with `gap`, `padding`, `justify`, `items` | Horizontal, Vertical and Wrap Box, so longer words push and nothing overlaps |
| No `layout` | Canvas Panel. `pin_x` and `pin_y` become anchors: pin every layer of a HUD to its edge |
| A frame with `button` or `btn` in its id | Button, with hover and press made from its fill |
| A frame with `bar`, `meter`, `gauge` or `progress` in its id, and in it one box with `fill`, `value` or `level` | Progress Bar. Set `Percent` from the game |
| Text | Text Block. The font is the game's Font asset of that name, else Roboto |
| `scroll` | Scroll Box |
| Icon, image, gradient, line, dashes | A picture: sharp, but its colour can't be changed in Unreal |
| Named text styles | `DT_<Name>Text`, a table a Rich Text Block takes |
| A hidden layer | Nothing. Hide the mock game behind a HUD |

- The id is the name: `play-button` is `PlayButton` in C++ (`UPROPERTY(meta = (BindWidget))`). Give an id to every layer the code needs, and don't change it afterwards.
- Left out, and told under `notes`: shadows of boxes, blur of what is behind, blend modes, motion, parts of a text with their own look.

## What stays when it is made again

Everything the design doesn't name: the graph, the bindings, the parent class, widgets somebody added. What the design says is
set again, so change a colour in the design and not in the widget. A layer that became another kind of widget is made anew, and what the graph
did with it is lost. A Widget Blueprint that isn't from a design is refused.

## After it

1. `differs` says how far Unreal's picture is from the drawing. Over 5 % you get the picture: a missing font is the usual cause.
2. `notes` and `compiler`: what to do by hand, and which `BindWidget` names the design lacks.
3. Buttons do nothing yet. Bind them in the C++ parent or with `toolsets.md`, give the first one focus (`input-and-focus.md`), then click it with `ue_play`.
