---
name: art-recipes
description: Writing and fixing relay-art Starlark recipes for game props and rooms - the kit API (Asset, box, span, sheet, lathe, tube, loft, bolt, hull, done, put), the build-query-view-export loop, reading check failures, and keeping picture tokens low. Use for any .star art recipe, and before reporting an asset as done.
---

# Art recipes

You write art as a recipe and the tool builds it; you never see a viewport. Read `art_spec` once
(under 1,500 tokens) for the full API.

## The loop

1. Write or edit the recipe. Metres, +Z up, one `Asset("SM_Name")` per mesh, ending in `.done()`.
2. `art_build(recipe)`. Each asset is one line; a failure names the check, the fix and the recipe
   line of the part to blame. Fix those first. Unknown options are errors that name the right one.
3. Measure with `art_query`: `{"bbox": a}` for size, `{"clearance": [a, b]}` for fit and contact
   ("touching" is within 0.5 mm), `{"section": [a, z]}` for a slice, `{"layout": true}` for things
   that float, cross or leave the room. `art_where(point)` says which line made a surface.
4. Look once with `art_view` (about 790 tokens at 768 px): `overlay="parts"` shows which call made
   what, `"wear"` and `"dirt"` show the vertex colour channels the materials use.
5. `art_export(recipe, dir)` when the build has no failures.

## Rules of thumb

- Bevel what a hand touches (`bev=` 1 to 4 mm); `bev=0` on what is never seen close.
- Keep `seg` low on small lathes and tubes: triangles cost; the budget is in `art.toml`.
- A thing that rests on another should be "touching", not "near": check with clearance.
- Never report an asset done until `art_build` passes it and its layout has no floating findings.
