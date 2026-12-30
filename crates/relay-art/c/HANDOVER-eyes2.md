# What is left of the eyes' second round (30 Dec, branch art-c-eyes2)

Pictures: `~/.local/share/relay-art-lessons/non-procedural/round7/tries/eyes/`: `three.png` (ours), `unreal60.png` (Unreal 5.9).

## In Unreal the eye does not mirror
The clear skin comes in as `M_Art_Glass` and is drawn, but no window and no point of light is seen on it, by a sun, a sky or a broad lamp.
Tried without a change to be seen: the pass before the lens (`MTP_BEFORE_DOF`), Lumen's front layer reflections, a lamp without MegaLights.
Not tried: a cornea of its own way of shading (an opaque ball with clear coat, or the engine's eye) in place of thin glass in `import_art.py`.

## touch-300: the coat of one who sits down
Chance in the cloth, not the eyes: the same recipe at 20 heights within 3 cm fails 13 times before the eyes (base-join59) and 14 after (base-join60).
- Mended: a pocket sewn on the breeches was a second wall for the coat (`unpatched`, dress/swing.c). With it 6 of the first 13 fail; the count goes on.
- Left: a coat is held to the skin above its skirt and let go below, and the lap folds right there. `coat-gives.patch`, beside the pictures, lets
  it go little by little (`let_go` in cloth/sway.c, `swept_gives` in dress/): 10 of 20 fail, where I had asked for 8 at the most, so it is not in.
  Without its part in dress/ it does nothing (12 of 17). Six of the ten are breeches that come through at the front of the seat: look there next.
- Judge any change by the 20 heights (1.7400 1.7401 1.7402 1.7404 1.7407 1.741 1.742 1.744 1.746 1.748 1.750 1.755 1.7399 1.7397 1.7393 1.739
  1.738 1.735 1.73 1.72), not by the recipe's own: that one passes and fails with every small change.

## The beast cat's head
Its lids fit now, but the head is a great cat's with its eyes wide apart, and from ahead it stares. A house cat wants a head form of its own.
