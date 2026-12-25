# Report: flesh (branch `art-flesh`)

**Short:** the five features work, are documented and tested. The quality bar is not met. A reviewer who built none of it gave
six pictures of the two creatures 3.5 to 6 out of 10; the bar is 8. Nothing here was run in a real Unreal editor.

Times: a 4-core cloud machine, a half-optimised build, whole figure by `convert`, unless it says otherwise.

## Features

| what | call | time |
|---|---|---|
| Heavy bodies | `f.fat("belly", much=1.5, sag=.9)`, or `f.human(weight=1.6)`; 18 places by word, a lobe at any place | 4 to 9 s with a walk |
| What a skin has on it | `f.skin(age=66)`, `f.skin(["warts", "pits"], at="back", much=.8)`; 21 kinds | painted: the body is not made again |
| Bodies that are no men | `f.human(without="trunk")`, `f.maw("spine_03:.35@0", teeth=30)`, `f.eye(...)`, `f.horn(...)` | 10 s with pictures at 1024 |
| Blood, wet, dirt | `f.stain("blood", at="chest", much=.6)`; 11 kinds, any place, skin or cloth | up to 1 s a call at 2048 |
| Hands, feet, anatomy | nothing to ask for: `f.human()` | in the body's own time |
| Drawings on skin | `f.ink("skull", at="spine_05:.4@25", size=.13)` | under 1 s each |
| Bony crust and spikes | `f.crust(["shoulders", "brow"], much=.6, spikes=.5)` | 1.5 s; 15 s more bake at 2048 |

`recipes/flesh.star` has both creatures. With two clips and pictures at 2048, while tests ran beside them: the glutton 109 s, the
mouth on legs 75 s. The glutton alone
took about 42 s before the last merges. So an edit of the shape without `texture()` shows in 4 to 13 s, one with pictures at 2048 does not show
"within seconds".

## Since the last report

- `c691533c` Feet by measured shares: arch, ankle bones, cords, nails that lie smooth. On the mesh, man of 1.8 m / woman: length 264 /
  239 mm, ball 39 % of it, heel 27 %, inner ankle bone 82 to 87 / 81 to 86 mm high, outer 74 to 77 / 71. A test holds the shares.
- `380ca973`, `3e0b5c40` Fat no longer opens the seam between a head and its body, an ogre's too; the check `neck` tells of one that is open.
- `1a67eaad` The two creatures; shorts go under a belly that hangs; `skin()` and `stain()` take a list of kinds; what a hand holds no longer
  counts as coming through its own glove.
- `3e3e5c15` Rolls at a nape showed 6 to 28 cm2 of the skin's back on every body past weight 1: now 0. The check `skin` tells of marks with no `texture()`.
- `a650d8c5` A maw's throat had 20 cm2 of strips turned inside out: now 1.
- Earlier, `49bd6ea6` to `7eaa05bd`: chins in the head's own net, heavy bodies in half the time, stains round a maw's rim, blood that runs on over folds.

## How near AAA it looks

The reviewer's scores, and the worst thing in each view:

| view | score | worst |
|---|---|---|
| glutton, whole | 4 | a lean head and thin hands on a fat body; forearm fat ends in a cuff: a man in a fat suit |
| glutton, bust | 4 | the chins are two rings round the neck like a scarf, not flesh that hangs from the jaw |
| glutton, belly from the side | 3.5 | the shorts are a flat patch of colour with a straight edge |
| mouth on legs, whole | 6 | the legs have no pelvis, buttock or thigh mass that carries the body |
| mouth, close | 6 | the throat is a smooth cone with a stretched, blocky picture; no real folds |
| its foot, close | 5.5 | creases are parallel bands like cord; nails hardly differ from skin |

I agree with it. In that order I would mend: cheeks, lids and lips that swell with `weight`, chins that begin at the jaw, fat that
runs out into the hand; blood with a source, pools in folds and smears (drips are too even and too bright); a real throat with folds
in the mesh; dead skin that is less like glazed stone.

Also weak:
- Small toes are even sausages, and a man's foot and a woman's differ in size more than in shape. Pores show only at 4096.
- Crust plates do not follow the muscles; spikes are plain up close. The violet brute's ridges along the muscles were not made.
- Not made: `f.tentacle()`.

## Known faults

- In the walk of the mouth on legs the eye check still tells of one error: 7 cm2 of the inside of a tooth's gum collar at 0 s (over 5 is an
  error). The glutton's walk has one warning, 4 cm2 at a fold of the back. Standing, both pass every check.
- A shirt's hem over a bare thigh in a walk lets skin through on 2 of 14 body sizes from 5,000 to 12,000 triangles, none at 40,000. Tests on
  bodies of 8,000 triangles flip with any change of the net for that reason.
- Trousers over bare feet show about 4 cm of calf in a kneel; a muscular giant's groin comes through close trousers in a deep kneel.

## Tests

Green as pushed: `flesh` (15), `heads`, `brute`, `limbs`, `ink`, `effects`, `dressed`, `worn`, `--lib hide::`, 23 of 24 in `shoes`; clippy
over all targets but for three lints in the scenery's `world/course.rs` and `world/spill.rs`. The other files ran once, before the last
two commits. Red, each of them on `art-join` (`25f61203`) without my work as well, with the same words and numbers:

- `gait` (two): came with my new feet; the motion helper has answered them in `dd1a3aa0`, on `art-join` now but not on this branch.
- `shoes what_comes_through_is_told_by_the_size...`: it passed before that round was merged in. Legs that walk out of trousers are counted as
  7.5 cm2 where the test wants 20: the poke check sees less than it did.
- `cloth what_swings_goes_on_bones...`, `human helpers_follow_in_clips`, `honest the_advice_is_of...`, `lines a_short_cord...`,
  `materials what_the_spec_shows...`, `godot a_body_says...`, `--lib beast::nap::short_hair_covers...`.
- `physics a_heap_that_falls_hard...`: red on plain `dev` too, in this build; not run on that round.

`cargo test -p relay-cli` was not run to its end: nothing of it is changed here. This branch merges into the newest `art-join` (`dbbb9a7a`)
without a conflict; the tests were not run on that.

## To check in Unreal

- `ue_model` on both figures of `recipes/flesh.star`: one skeleton, clips play, nothing to mend by hand.
- The inside of a maw's throat is dark and not lit through the back; the gum collars show no hole, as back faces are not drawn there.
- `upperarm_half_*` bones move as well as turn: their translation retargeting must be Animation, or the armpit collapses.
- Fat on belly and thighs in a walk and a kneel: folds close and do not flicker.
