# The task: review relay-art for a first rough usable version

You review; you do not change the tool. You are on branch `art-c-review` (if not: `git fetch origin art-c-review && git switch art-c-review`; the default branch does not have this code).

## What it is
relay-art is a 3D art tool for AI makers. It was written in Rust and is being rewritten in C, in this folder. The owner decided it is a WORKBENCH: the maker writes shapes and textures in its own code, and the tool shows, measures, checks and does the heavy work on the maker's own mesh. It speaks when something is wrong and is silent when all is well; a false remark is worse than a missing one. So propose no new ready shapes, recipes, generators or guides that hold the maker's hand; the existing generators are frozen. All guide topics together stay under 60,000 tokens (`python3 told/cost.py`; now 59,998): an added line is paid for with a cut one. The owner's art wishes: better fur, eyes clear and mirroring like real ones, really small details that stay sharp, bodies whose parts are truly joined.

"First rough usable version" means: a maker (Claude Opus 5.6) who writes its own Python can take a wish or a photo, make a prop, a creature, a person or a plant that holds up near by, find out what is wrong with it, and hand over a file that Unreal 5.9 imports unchanged, without fighting the tool. Rough is fine; wrong, misleading or missing is not.

## How
Read `CLOUD.md` first: how to build and test in the cloud (clang 19 or newer, because of `#embed`). Then `PLAN.md`, `SWITCH.md` and the `HANDOVER-*.md` notes for what is known to be open. Build from this folder with `sh art/build.sh <where the program goes>`.
1. Make the inventory from the program itself, not from the notes: `relay-art spec` and its topics, the calls in `told/tools.json`, the Python module (`relay-art door relay_art.py`, source `door/relay_art.py`, tests `door/tried.py`).
2. USE it as a maker would, in a scratch folder, with `import relay_art as ra` and your own numpy code. Make three small things from start to finish: a hard prop, an animal with bones, fur and eyes, and something thin or leafy: build, join, thin, unwrap, bake, paint, look, check, write. Open the pictures and judge them honestly. Write down every place where you were stuck, misled or falsely accused, or wrote by hand what the tool should do, with the exact message and your rough time.
3. Try wrong input on the main calls: is each refusal clear, and does it give a fix that works?
4. See what a new maker reads first: does it lead to the right calls quickly? What is missing, what is never needed?

Known already, so confirm or rank it: 20 mm fur looks flaky at 40,000 triangles; ear rims are tufty; makers wanted a pale blue-green sample in the colour table, the camera height and lens of a single photo, a test for floating parts that works with thousands of pieces, and a warning when a cut-out picture is wholly empty; `foot` and `odd_one` may accuse falsely; growing part of a mesh to a shape seen on a photo is done by hand.

## Deliver one file here, `REVIEW.md`, in plain words for an owner who is not a programmer, at most two pages
- A verdict in three sentences: how near is the first rough version?
- A table of what it can do: area, works / rough / broken, and whether you tried it or only read it.
- MUST HAVE before the first version: at most 8, ranked, each with what goes wrong today, how to see it, the smallest mend, and small / medium / large.
- SHOULD IMPROVE soon: at most 10. CAN WAIT. CAN BE CUT: what does not help a maker with own code.
- What you could not check, such as Unreal, a graphics card or a real window.
- A crash or memory fault in the C code: the exact command, and say plainly that it is one.

Commit only that file, and small pictures that prove a point (under 1 MB in all, in `review-pictures/`), and push to `origin art-c-review`. Open no pull request. Never put this C code on `dev` or `main`, never change other branches, never run `cargo fmt`. End with a short summary of the verdict and the must-haves.
