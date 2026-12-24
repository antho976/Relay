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
| `cloth.skirt`, `cloth.frill`, `cloth.puff`, `cloth.drape`, `cloth.band` | pleats, gathers, ruffles, tiers, puffed sleeves | 0.3 s |
| `c.row("star4", "hem")`, `c.ribbon("hem")` | shapes sewn on in rows, a strip along an edge | as the garment |

## What I looked at, and what is weaker than a current AAA game

- Shirt, breeches and belt, hands on hips and walking: nothing comes through. The shirt's front above the belt has rough
  blotches in its fine relief; its placket is a line and has no buttonholes.
- The long coat, hands on hips, walking, sitting: whole at shoulder, back and waist. Lapels are flat and faceted, the cuffs
  coarse up close, the body has few folds. Sitting, some of the breeches still comes through its side (about 30 cm², reported).
- Trousers in a deep kneel are drawn out at the fork (about 70 cm² seen, reported as `torn`).

## Not done yet

A coat over a sword hilt, belts on a tabard or apron, trousers tucked into tall boots, thickness and roll of lapels,
buttonholes and fly, two-tone suits, curved metal ornament, hats and small things, the two showcase figures.

## To check in Unreal

Nothing here was run in the editor. A figure with clips has fewer body triangles under its clothes than before: look at
wrists, collar and hems from below for holes. Shapes `fold_NN` must play with their clips.
