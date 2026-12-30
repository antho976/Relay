# 76: what the twelve makers said, and what they did

Each had an empty folder, one sentence of what is wanted, the program's path and the rule: shape and paint in your own Python, the program to look, measure, check and draw. The twelve came out of forty by dice (`dice.py`). A wrapper wrote down every call with its answer; the numbers below are from that, the rest from what each answered afterwards to the same seven questions. Their words are shortened here by me, not quoted, unless they stand in quote marks. The full conversations were not kept.

| # | Thing | Triangles | Own lines | Calls (render, view, check) | Of them failed | Seconds waited for renders |
|---|---|---|---|---|---|---|
| 1 | blow torch | 77,554 | 820 | 21 (7, 1, 3) | 1 | 647 |
| 2 | alarm clock, 12 nodes, one clip | 56,147 | 854 | 25 (7, 1, 6) | 4 | 970 |
| 3 | accordion | 102,670 | 1,110 | 24 (11, 0, 3) | 3 | 787 |
| 4 | boxing gloves | 79,464 | 1,111 | 51 (35, 2, 3) | 2 | 422 |
| 5 | roller skate | 115,636 | 1,231 | 55 (30, 8, 7) | 10 | 592 |
| 6 | hydrant | 71,480 | 866 | 22 (6, 3, 3) | 3 | 339 |
| 7 | bird cage, far versions, hulls | 92,190 | 770 | 58 (35, 2, 6) | 10 | 779 |
| 8 | wood stove with a pot | 60,971 | 1,045 | 38 (16, 2, 7) | 9 | 953 |
| 9 | forklift, 13 nodes | 115,911 | 1,597 | 22 (10, 0, 5) | 6 | 710 |
| 10 | hand plough | 47,208 | 788 | 88 (14, 60, 5) | 19 | 384 |
| 11 | diving helmet | 87,469 | about 1,000 | 48 (28, 7, 5) | 11 | 777 |
| 12 | seed pod, wet inside | 52,218 | 752 | 47 (31, 2, 8) | 5 | 1,069 |

37 to 72 minutes each. Up to four ran at a time on four cores, so the waiting is that of a busy machine.

**The 83 calls that failed:** 28 asked for help (`--help`, `-h`, a call alone) and got the whole usage as an error, or "--help: No such file or directory"; 16 named an option there is none of only to be told those there are; 8 were numbers and words as Python prints them (`.22`, `False`, a colour as three numbers); 17 were `check` with a true finding, which ends with 1; 6 named a file that was not made yet; 8 were options asked wrongly, six of them refused in good words.

## What was right, and was acted on
- Triangles turned over, at the exact place: 2, 5, 6, 8, 9. A strap as a loop inside out: 11.
- True holes: a ring gap of 1 mm (6), seeds without bottoms (7, 12), cooking openings of the stove (8), filler strips (9), the share's socket (10).
- Half metal in the paint (1, 7, 8). Pictures of over 90 MB (3, 4, 8; 9 left them at 129; 12 learnt it after the last bake).
- Glass in the air (11), a pane too thick (8), a foot off the ground and UVs outside (3), the budget (9), film lying on film (12), two nails standing off the wood, though told as `one_sided` (10).
- Sizes, pixels a metre, "low at z".

## What was wrong or of no use
1. **5, 7, 8, 10, 11:** learnt a call's options by asking for `foo=1`, `nope`, `zzz`. `render foo=1` answered "did you mean `fog`" and no list. All twelve began with `--help` or the bare name.
2. **All:** `one_sided .. make its material doubleSided` for bodies that stand in one another and show no back. `hole` first names ends that lie buried; the true ones stood behind them.
3. **1, 4, 5, 6, 8, 11:** a sheet of `view` with large pictures came as one tall strip, unreadable.
4. **3, 4, 10, 12:** nobody says which way is up; a camera placed in the file's own numbers sees nothing, and "the subject is not in the picture" does not say where it is.
5. **1, 2, 6:** `into .. Fix: nothing`: then why say it. **3, 6, 7, 8, 11:** `texels_uneven` where it is meant. **3, 5, 9:** `uv_overlap` of copies that share paint on purpose. **4, 7, 10, 12:** `thin` and `slot` for wires, cords, blades and slime.
6. **1, 4:** "it is dark .. unless it is made of dark things", for black things.
7. **2:** plain moving nodes taken for bones: "12 bones hang on nothing", `rig_ok: false`.
8. **4:** `floor=none` drew a floor. **6:** a clay view in studio light all white. **10:** `turn` with `views` refused with words about `from`. **12:** `draft=False` refused.
9. **2, 8:** `more=all` said nothing more. **11:** "49 more places" that it did not find how to see.
10. **3, 4, 8, 10, 12:** `uv_stretch` without which part, or whether that is seen. **9, 12:** one long line of JSON.
11. **6:** waited more than five minutes behind another's picture without a word of that. **5:** "the daemon knows of no such call any more" sounded like something broken.

## What they found themselves, and the tool was silent on
- Straps inside out, and a grille's holes half shut by wrong triangles (3); letters mirrored (5); folded triangles, 21 to 123 of them (1, 5, 7, 11); tangents of the wrong sign (1); a seam in the shading (11).
- Things loose, or sunk in (5, 9, 10); a collar open to the eye among 806 holes (9); small parts gone in a far version (7).
- A door and a hammer that go through what stands beside them when they turn (7, 2; 8 wished for it).
- Dotted red lines in finished pictures (12); dark lines in window glass (8).
- Everything about paint: too much wear, cracks like worms, rust like camouflage, bands in wood.

## What they wrote that they wished were there
- A bake of a heavy form onto their own UVs, unchanged: eleven of twelve or more wished for it, and beside the renders it was the longest wait.
- A sheet of several pictures side by side: nine of twelve, though `render` with several cameras makes one and says so last.
- A writer of .glb: all twelve; where it is a file by itself it has 23 to 48 lines.

## Words and deeds
- `view`, which answers in about a second, was used eight times or less by eleven of twelve; they drew finished pictures instead, 12 to 139 seconds a call on the whole. The plough's maker used it 60 times and waited the least but one.
- Six had several cameras in one ask (1, 2, 3, 6, 8, 9: 49 asks), the other six took one picture at a time, 173 of them. Of those six, five glued sheets of their own.
- Eleven asked `spec` for a page about one's own mesh, .glb or code, some three times in other words. There is none, and eleven read `adopt`, which is for models that others made. None used it.
- Four came to `check` only after eight pages of `spec` or more; one (7) began with it.
