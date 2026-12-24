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
| `f.hat("toque", "Satin", trim="Red", swags=6, front=.., sides=..)` | eleven kinds of hat measured on the head they sit on, with bands, bead strings, a crest and tassels | 0.1 to 0.4 s |
| `forge.ornament("crest")`, `forge.wing()`, `forge.blade("horn")` | bevelled, keeled blades in the round, in clusters round a stone, or feather by feather | under 0.1 s |
| `forge.tassel()`, `forge.medallion(chains=3)` | hang plumb from the belt, or at the side of a hat | under 0.1 s |
| `f.strap("thigh", ..)`, `f.strap("throat", ..)` | a strap with its buckle round a limb over what is worn, going exactly as the cloth under it; a choker | about 0.2 s |
| nothing to call | an ornament put on the body rests on what is worn there by its foot, and goes with that cloth | nothing |
| `tex.suit(f)` | a close suit of two tones cut by mirrored curves with thorns, ribs, studs, a stitched edge | about 12 s at 4096, with the painting |

## What I looked at, and what is weaker than a current AAA game

- Shirt, breeches and belt, hands on hips and walking: nothing comes through. The shirt's front above the belt has rough
  blotches in its fine relief; its placket is a line and has no buttonholes.
- The long coat, hands on hips, walking, sitting: whole at shoulder, back and waist. Lapels are flat and faceted, the cuffs
  coarse up close, the body has few folds. Sitting, some of the breeches still comes through its side (about 30 cm², reported).
- The swinging skirt in runs: whole at the waist but for one or two specks; near the hem one strip still stands ragged in
  some poses (Run at 0.13 s), a tight fold between two of its bones.
- The two-tone suit, all round and close: flowing cut, thorns, ribs and studs read well and are the same on both sides. The body under it shows
  its facets at the hips at 16,000 triangles; the pattern has one drawing, others are lines of one's own.
- Hats: all eleven sit on the head and read at once. Felt and straw are plain cloth up close; a cap has no stitching.
- Ornament: bevels, ridges and points catch the light. No wear in the hollows but what the material brings.
- Trousers and shorts in a deep kneel hold together at the fork (it was 20 to 60 cm² drawn out, now none). In a crouch a sliver of
  the belly shows over the waistband (1.6 cm², reported).

## Tests

Green on this commit, which has `art-join` 9b55731c in it: `cloth` (23), `dressed` (5), `shoes` (24), `figure` (7). `--lib` (188) and `worn` (5) were green
before that merge and run again after it. Clippy has not been run on it yet.

`a_hem_over_a_shoe_goes_with_the_ankle_in_a_kneel` is green: the 33 mm near calf_l were an ankle seen up the leg of its own trousers, which the look now
knows, and the 6 mm at the waistband were the web at the fork. (Messages from this session to others are refused, so answers are here.)

The captain's coat that tears at 1.03 s has not been seen here: a coat over a shirt was whole in Hips, Slash, Wave and Sit. Which clip and which recipe
does it?

## Not done yet

The long coat of one who sits, a coat over a sword hilt, belts on a tabard or apron, thickness and roll of lapels,
buttonholes and fly, the two showcase figures.

## To check in Unreal

Nothing here was run in the editor. A figure with clips has fewer body triangles under its clothes than before: look at
wrists, collar and hems from below for holes. Shapes `fold_NN` must play with their clips.
