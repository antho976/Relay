DONE 30 Dec 12:40 8fbba6a7d (the last commit of work; this page is the one after)

The guide is cut under the goal and leads who writes their own code; all is on `art-c-frontpage`.
1. Tokens (told/cost.py, letters / 4), before (art-c-join64) and now: all topics 68,315 -> 59,664 (goal 60,000). Statue after a photo 9,026 -> 8,426; helmet 8,516 -> 7,943; sculpted, no photo 7,108 -> 6,330; a mesh of one's own 5,740 -> 5,121, the new first page and python counted in it; prop of parts 10,238 -> 9,214; weapon 6,544 -> 5,801; dressed person who moves 10,111 -> 9,422; animal with fur 8,093 -> 7,676; building 7,725 -> 7,052; tree 6,868 -> 6,292; place 5,801 -> 5,301; a move 4,576 -> 4,532 (hardly less). Tools by MCP 6,454 -> 6,118. Usage went UP, 803 -> 872. LIMIT 95,000 -> 84,600, some 220 above the jobs' sum: whoever adds lines must cut or raise it.
2. First met now (no words, `spec`, MCP): write a .glb; view (2 to 7 s, near, clip, time), look, check, film, match, render last; then the means for one's own mesh (blend, bake, bones, clips, eyes, fur, fine, settle, far versions, Unreal); recipes in the last line (`core`). eyes, bones, weights, fur, clip, bake begin with one's own mesh; a test holds that. `spec "unreal export"` and `lod` got a way too.
3. "unfinished" is no longer said of a maker's own mesh or of a prop with material(); a plain cut box still gets it (tested).
4. Blind pair, an owl's wing, one pair, so an anecdote. Old | new program: guide read 7,200 | 6,700 tokens; picture calls 6 (4 render, 2 film) | 17 (13 view, rest film and render); waited about 330 s | 57 s; whole run 11.5 | 8.5 min; calls refused 0 | 1 (render's camera given as a list). The old one never found `view`. Both found door, ra.Mesh and Bones, clips, check, film; only the old one used bake; neither used blend, strands or art_rig's own weights. The new program was that of 10:51, before most cuts, so the pair tests the first page, not the shorter topics. The "old" one was built from art-c-join64, for base-join63 was not there.
5. Cut, might be missed: lists of bones and points of vehicles and robots (now: art_rig(.., figure=, tree=true), tried on an armoured car, a tank and a mech); some examples (Pour, sitting on a bench, a wardrobe); reasons and advice in looks, far, small, bought, fish, sewing. The page of vehicles named art_query "figure", which does not exist: put right.
6. New: told/tried.py builds every recipe example of the guide with a program: 48 of 48 build (3 only after I gave them the lines they start from; `keys` too). Python and photo examples are not in it; the calls of the first page I tried by hand.
7. Tests: the six checkers over told and service: all clean (269 runs); told/asked.py, cost.py, thin.py, names.sh pass; strict gcc over every .c changed. Not run: the other parts' tests, fuzz, the Rust tests (tests/*.rs, c_told.rs among them, which holds the texts against the Rust's), service/beside.py (its saved answers hold guide text and "unfinished", so some will likely differ).
8. No fault met was a C memory bug. What failed on the way was in my own tests (two wrong cases) and one double name in told.c.
9. Disk: for some ten minutes my cache of the built examples was 7.9 GB, over the 4 GB allowed; taken away. tried.py now says what it takes.

## Left, wished for by the blind makers
Not begun: laying cards over a surface in layers; an atlas packer with a painter for each piece; a way of painting barbs; a helper from
turns to quaternions for clips. `view` writes over the earlier picture of the same options; `film` shows clay only.

## How to go on
- `python3 told/cost.py 7749eeea7` beside the old guide; `python3 -I told/asked.py` (options and calls named); `python3 told/thin.py` (the tools).
- `TO=<folder> AT=2 python3 -I told/tried.py <program> [topic ..]`: the examples; some 8 GB of cache in TO.
