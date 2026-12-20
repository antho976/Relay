# relay-art: game art as code, without starting Blender

relay-art builds a game's 3D props and rooms from Starlark recipes that read like game-test's
`Art/Home/kit.py`, natively and through a content cache. It is the build of the report "A fast,
agent-first 3D tool for game dev" (briefs R to Y and AA), without its viewport: pictures come from
relay-solid, the drawing the v5 window already uses.

| Piece | Where | What it does |
| --- | --- | --- |
| Mesh kernel | `crates/relay-mesh` (root workspace) | Flat arrays (positions, face offsets, corner vertices), typed layers by domain behind `Arc`, edges from sorted `u64` keys, the report (open, flipped, non-manifold edges, shells, genus, volume, first leak), weld, triangulation with holes, a BVH for rays and nearest points |
| Recipes | `crates/relay-art/src/starlib.rs`, `recipe.rs` | Starlark: `Asset` with box, span, sheet, lathe, tube, loft, bolt, hull, done; rr, rect, arc, flat, put, xf, Rng, `math`, `vec`. Calls record parts with their line and column; nothing is built during evaluation |
| Shapes | `shapes.rs` | Each call as kit.py builds it: rounded boxes with Blender's bevel triangle count, sheets with holes and rounded rims, lathe, tube (parallel transport, turned corners), loft; kit.py's UVs and wear |
| Finishing | `finish.rs`, `hull.rs` | `done()`: weld 1e-6, sharp edges, weighted normals (weight 60, keep sharp), AO from kit.py's 14 rays on all cores with no vertex cap, one linear colour (R wear, G dirt, B part), UCX_ hulls thinned at 4.5% or hull() boxes |
| Cache | `cache.rs`, `engine.rs` | BLAKE3 keys per part and per asset from what they are made of (not their line); memory LRU under a byte cap; finished `.glb` on disk in `~/.cache/relay-art` |
| glTF | `gltf.rs` | `.glb` for UE5: a primitive per material slot, COLOR_0 linear, UCX_ siblings, Y up; same recipe, same bytes. `import` reads any `.glb` for the checks |
| Checks | `check.rs` | Rules per asset class from the worktree's `art.toml` |
| Queries | `query.rs` | bbox, clearance and contact, section, ray, at (with the recipe line), layout faults |
| Pictures | `view.rs` | A 2x2 sheet (front, side, top, three-quarter) coloured by material, wear, dirt or part; before/after compare |
| Daemon | `daemon.rs`, `service.rs` | One per user at `$XDG_RUNTIME_DIR/relay-art.sock`, JSON lines; started by the first call, gone after 10 idle minutes; every path confined to the request's worktree |
| Faces | `main.rs`, `mcp.rs`, `plugins/art` | `relay-art <call>` and `relay art <call>`; `relay art-mcp` (the Art plugin's MCP server) with art_spec, art_build, art_check, art_query, art_where, art_view, art_diff, art_export |

relay-art is its own Cargo workspace: Starlark turns on serde_json's `arbitrary_precision`, which
changed how relay-bus, relay-chat and relay-arbiter read numbers when it was unified with them (it
broke 14 of their tests). CI: `.github/workflows/relay-art.yml`.

## Using it

```fish
cargo install --path crates/relay-art --locked     # puts relay-art on PATH; `relay art` finds it there
cd <your worktree>
relay-art spec                                     # the recipe API, for an agent to read once
relay-art build art/home.star                      # one line per asset: ok, tris, cached, ms
relay-art query art/home.star '{"clearance": ["SM_Tap", "SM_Kitchen"]}'
relay-art where art/home.star 2.02 0.3 0.95        # which recipe line made the nearest surface
relay-art view art/home.star SM_Tap --overlay parts  # writes .relay-art/views/SM_Tap.parts.png
relay-art export art/home.star Content/Art/Home     # .glb files + manifest.json, all or nothing
relay-art stop
```

`--local` runs a call in the CLI's own process instead of the daemon; `--pretty` spreads the JSON
out. Recipes go in git; `.relay-art/` (pictures) and exported files do not.

Threads: a request uses every thread the machine has, unless `RELAY_ART_THREADS` asks for fewer
(`set -x RELAY_ART_THREADS 4`), or the process's cgroup has a CPU quota. The daemon is started by
an agent, so it sits in that agent's scope under `relay-agents.slice`, which gaming mode caps:
while a game runs, a build uses the cap's threads (2 by default) instead of all of them taking
turns (`threads.rs`). `relay-art stats` shows the width a request would get now.

## Differences from Blender's builds

- A sheet's rims (top and bottom) are rounded; the corners of its outline stay sharp. Blender's
  bevel also rounds outline corners sharper than 57°, so a `rect()` sheet has a few fewer triangles.
- An odd `seg` on a box bevel is rounded up to even (the cube edge lands on a vertex); with an even
  `seg` the triangle count is Blender's, 12 (seg + 1)^2.
- Random values per part (the B channel, UV offsets) come from the asset's name and the part's
  index, not from Python's random sequence, so a part keeps them when others change. Means match
  in distribution, not value by value.
- A thin asset whose thinned hull would be flat keeps a usable hull (Blender makes a flat one).
- Not built yet: `mesh()` of a Blender object, cloth (`simulate`), `shatter`, `ply`, `thicken`,
  `smooth`, 3D booleans. The report's foreign-op plan (brief AB: Blender as a cached step) covers
  cloth; the rest are small ports.
- Parity against Blender (triangles within 2%, bbox within 0.5 mm, colour means within 0.02) is
  brief AA and needs Blender: run it on a machine that has it.

## Measuring

`scripts/perf/art-bench.fish` builds in release and writes one JSON line per step to
`docs/perf/art-runs/<date>-<host>.jsonl`: the kernel at 1M triangles, every Home asset step by
step (assemble, weld, normals, AO, collision, glTF), the cache (cold, warm, one edit), and warm
calls through the daemon's socket (median and p95 of 50). First readings: `docs/perf/ART-2026-12-20.md`.

Leads for tuning, largest first (after the second round, `docs/perf/ART-2026-12-20.md`):

1. **AO in dense assets.** The Radiator's AO is 48 of its 52 ms: its vertices have more than 128
   triangles within reach, so they still fire one ray at a time down the 4-wide tree. Splitting
   long thin triangles in the tree (spatial splits), or fewer rays where the reach is crowded.
2. **The BVH build** bins the top levels on one thread (173 ms for 1M triangles here); parallel
   binning of the first splits. Matters for big imports, not the Home assets.
3. **Starlark evaluation** is now paid only when a recipe's text changes (2.3 ms for Home): an edit
   could evaluate only the assets it touches.
4. **Picture sheets** write a preview .glb and read it back, then draw their four views one after
   another (17 ms for 768 px): draw from the mesh, and the views in parallel.
