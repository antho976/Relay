# Motion

Keys and timelines, as node fields. In markup they are JSON attributes: `motion='{"keys":[…]}'`, `timeline='{"duration_ms":3000}'`.

## Motion

When asked to animate, make something move, or make a motion piece, give layers `motion` and the
artboard a `timeline`. Never draw a still of a motion request. A layer's own fields are its look
**at rest** (the canvas until Play, exports, `design.render` without `at_ms`): build the finished
design first, then say how it gets there. Any node but a page moves.

- `motion.keys`: 2 to 64 keys in time order, each `{"at_ms": …}` plus what it sets. Times are
  **milliseconds** (half a second is 500; the last key must be at 50 or later, none past 600000).
- **Moves**, from where layout puts it, so they work inside auto-layout frames: `dx`, `dy` (px),
  `rotate` (degrees added), `scale`, `scale_x`, `scale_y` (0 to 100), about `origin`. **Looks**,
  shown instead of the node's own: `opacity`, `fill`, `stroke`, `color` (a `$name` too), `blur`,
  `sweep` (an ellipse's arc: a ring that fills), `angle` (a gradient's), `trim` (0 to 1 of a line or
  path drawn on).
- Before its first key a property holds that key's value (that is how a delay is written), after
  its last it holds that one's. Between two keys it is eased.
- `ease`, on the motion or on a key (the move that starts at that key): `linear`, `ease`
  (default), `ease_in` (departures), `ease_out` (arrivals), `ease_in_out`, `overshoot` (goes a
  little past and settles: pops), `hold` (jumps at the next key: blinks), `spring` (swings a little
  and settles by the next key; `"spring(0.5)"` bounces more, 0 not at all, 0.8 most: give it 500 ms
  or more), or a curve of your own, `"cubic-bezier(0.2, 0, 0, 1)"`.
- `origin: [0.5, 1]` turns and scales about the bottom middle (fractions of the box; default the
  centre); `loop: true` plays the layer's keys again from 0 every last-key ms (spinners, pulses).
- `timeline` `{"duration_ms": 3000, "loop": true}` on a frame or page is the clock for the motion
  inside it, the nearest one up the tree (default: as long as the latest key, looping; `loop:
  false` holds the last frame).

```json
{"op":"update","id":"hero","set":{"timeline":{"duration_ms":3000}}},
{"op":"update","id":"hero-title","set":{"motion":{"ease":"ease_out","keys":[
  {"at_ms":0,"dy":24,"opacity":0},{"at_ms":500,"dy":0,"opacity":1}]}}},
{"op":"update","id":"hero-cta","set":{"motion":{"ease":"overshoot","keys":[
  {"at_ms":300,"scale":0.6,"opacity":0},{"at_ms":700,"scale":1,"opacity":1}]}}},
{"op":"update","id":"ring","set":{"motion":{"keys":[{"at_ms":0,"sweep":0},{"at_ms":1200,"sweep":270}]}}},
{"op":"update","id":"loader","set":{"motion":{"ease":"linear","loop":true,"keys":[
  {"at_ms":0,"rotate":0},{"at_ms":1000,"rotate":360}]}}}
```

`sweep` is for an ellipse, `trim` for a line or path. **Check it:** `design.render {"design_id": 12,
"nodes": ["hero"], "frames": 6}` returns a contact sheet; look at it before you answer. If nothing
in scope moves, the reply warns and gives one picture at rest.
