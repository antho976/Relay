DONE 11:45 156eef581
Report, eyes' second round. Tests not run to the end are named; the picture is `three.png` (photograph, before, now; no photograph of a man's eye was there).
1. **A man's white: done in our picture.** No disc edge from the front or at 45 degrees, in lamp light or daylight; darker and warmer to the outer corner and under the lid; soft rim of the iris. Veins are fainter since that picture (1.1 to .85).
2. **Iris of the cat, nearer, not all the way.** Left eye, photo / before / now: spread along rings .136/.085/.069, fine contrast .45/.74/.66, saturation .158/.187/.146. Right eye: .069/.102/.090, .58/.63/.52, .109/.208/.160. The left's rings moved away from the photo.
3. **touch-300: chance, not the eyes, and not mended.** At 20 heights within 3 cm: 13 fail before the eyes, 14 after. One cause mended (a sewn-on pocket was a second wall), with a test; still 13 of 20. The recipe passes at its own height now, by luck. A further change (`coat-gives.patch`) gave 10 of 20; I had asked for 8, it is not in.
4. **Beast cat's lids: done.** Ball fills the opening, thin dark rim, no grey patch. From ahead it stares: that is the head's form (a great cat's), left.
5. **Unreal 5.9: a picture one can judge (`unreal60.png`, 35 min), and it shows a fault.** Shape, white, veins and iris hold; the clear skin MIRRORS NOTHING there. So "clear and mirroring" holds in our own pictures only. That run's man has the older, stronger veins.
Tests: one.sh for cloth dress globe (20 ok, with a cloth change since taken out) and earlier globe stuff eye human beast (63 ok); quick gcc clean; the 24 quoted recipes with cloth or braids: none newly broken against join60.
Six checkers over globe stuff beast dress: NOT finished. gcc with its analyzer and clang build clean. Under the address and arithmetic checker 24 of 43 runs are clean (all globe and stuff, 13 of beast, 2 of 7 of dress, the new pocket test among them), the rest not run. gcc's address, unwritten-memory and thread checkers: no run. Not run: gcc with analyzer apart, the other 520 quoted recipes, cargo test.
C memory bugs met: none.
Memory and rules: for some minutes about 10:35 to 10:43 up to nine of my counts ran at once, over the four threads allowed (a stop that did not take); put right. 25 GB of my scratch cleared; `target/kept` (7.5 GB) in this worktree is partly older than me and left.

# What is left of the eyes' second round (30 Dec, branch art-c-eyes2)

Pictures: `~/.local/share/relay-art-lessons/non-procedural/round7/tries/eyes/`: `three.png` (ours), `unreal60.png` (Unreal 5.9).

## In Unreal the eye does not mirror
The clear skin comes in as `M_Art_Glass` and is drawn, but no window and no point of light is seen on it, by a sun, a sky or a broad lamp.
Tried without a change to be seen: the pass before the lens (`MTP_BEFORE_DOF`), Lumen's front layer reflections, a lamp without MegaLights.
Not tried: a cornea of its own way of shading (an opaque ball with clear coat, or the engine's eye) in place of thin glass in `import_art.py`.

## touch-300: the coat of one who sits down
Chance in the cloth, not the eyes: the same recipe at 20 heights within 3 cm fails 13 times before the eyes (base-join59) and 14 after (base-join60).
- Mended: a pocket sewn on the breeches was a second wall for the coat (`unpatched`, dress/swing.c). With it alone 13 of 20 fail still.
- Left: a coat is held to the skin above its skirt and let go below, and the lap folds right there. `coat-gives.patch`, beside the pictures, lets
  it go little by little (`let_go` in cloth/sway.c, `swept_gives` in dress/): 10 of 20 fail, where I had asked for 8 at the most, so it is not in.
  Without its part in dress/ it does nothing (12 of 17). Six of the ten are breeches that come through at the front of the seat: look there next.
- Judge any change by the 20 heights (1.7400 1.7401 1.7402 1.7404 1.7407 1.741 1.742 1.744 1.746 1.748 1.750 1.755 1.7399 1.7397 1.7393 1.739
  1.738 1.735 1.73 1.72), not by the recipe's own: that one passes and fails with every small change.

## The beast cat's head
Its lids fit now, but the head is a great cat's with its eyes wide apart, and from ahead it stares. A house cat wants a head form of its own.
