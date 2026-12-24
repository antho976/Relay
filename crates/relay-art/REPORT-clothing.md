# Clothing and worn metal: where it stands

Branch `art-clothing`. Written anew with each push. Times are of the tool built with
`LTO=off CODEGEN_UNITS=256 opt-level=1` on four cores unless said otherwise.

## What is there

| Call | What it does | Time |
|---|---|---|
| `cloth.wear("shirt", on=f, fit="loose", folds=1)` | cut by measure to the body in five widths, with folds at elbow, armpit, knee and hem nobody asked for | 8 to 17 s to fall once, then kept |
| nothing to call | hems, seams, stitching, wear at cuffs and hems worked into cloth and leather from the garment's own cut | with the painting |
| nothing to call | each garment kept inside those over it, over whole faces and not only at points | under 0.3 s |
| nothing to call | what never shows in any clip cut away: body, linings, a shirt under a coat | 4 s for three clips of a coat |
| clip checks `poke`, `torn` | from ten sides: how many cm² one sees come through, or drawn out | about 1 s a clip |
| nothing to call | pockets, plackets, collars, cuffs, belt loops, lapels: what a tailor sews on, on each garment `cloth.wear` makes | with the garment |
| nothing to call | cloth in layers is untangled after it falls, so a cape over a pauldron no longer runs through itself | under 1 s |
| nothing to call | a garment all of whose cloth has a lining goes out one-sided, and a lining that turns outward in a pose is not drawn | nothing |
| `cloth.wear("skirt", swing=True)` | swings stiffer across, and no thigh comes through it in any run clip | 1 s a clip |
| `cloth.wear("trousers", tuck=True)` | hems fall over shoes put on before, or go into boots | as the garment |
| `cloth.skirt`, `cloth.frill`, `cloth.puff`, `cloth.drape`, `cloth.band` | pleats, gathers, ruffles, tiers, puffed sleeves | 0.3 s |
| `c.row("star4", "hem")`, `c.ribbon("hem")` | shapes sewn on in rows, a strip along an edge | as the garment |

## What I looked at, and what is weaker than a current AAA game

- Shirt, breeches and belt, hands on hips and walking: nothing comes through. The shirt's front above the belt has rough
  blotches in its fine relief; its placket is a line and has no buttonholes.
- The long coat, hands on hips, walking, sitting: whole at shoulder, back and waist. Lapels are flat and faceted, the cuffs
  coarse up close, the body has few folds. Sitting, some of the breeches still comes through its side (about 30 cm², reported).
- The swinging skirt in runs: whole at the waist but for one or two specks; near the hem one strip still stands ragged in
  some poses (Run at 0.13 s), a tight fold between two of its bones.
- Trousers in a deep kneel are drawn out at the fork (about 70 cm² seen, reported as `torn`).

## Tests

Green on this commit: `--lib` (175), `armour` (14, the silk cape among them). Red, and red on `art-join` alone too: `shoes`
`a_shoe_hangs_on_its_own_leg_and_stands_on_the_floor_on_any_body` and `clips_go_from_bare_feet_to_heels_and_back`.

## Not done yet

The long coat of one who sits, the web between the legs of wide trousers, a coat over a sword hilt, belts on a tabard or apron, thickness and roll of lapels,
buttonholes and fly, two-tone suits, curved metal ornament, hats and small things, the two showcase figures.

## To check in Unreal

Nothing here was run in the editor. A figure with clips has fewer body triangles under its clothes than before: look at
wrists, collar and hems from below for holes. Shapes `fold_NN` must play with their clips.
