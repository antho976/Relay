# Art

relay-art builds game assets from Starlark recipes that read like game-test's `Art/Home/kit.py`
(box, span, sheet, lathe, tube, loft, bolt, hull, done), natively and through a content cache, so a
changed number rebuilds one part of one asset in milliseconds. It finishes each asset as the kit
does (weld, weighted normals, AO, wear/dirt/part colour, UCX_ collision), checks it as a game asset
against `art.toml`, answers spatial questions with numbers and the recipe line that made a
surface, draws a 2x2 picture sheet on the processor, and writes `.glb` files for UE5.

The `art` MCP server is `relay art-mcp`; the same calls are `relay-art build|check|query|where|view|diff|export`
on the command line. Both talk to one daemon per user (`$XDG_RUNTIME_DIR/relay-art.sock`), started
by the first call and gone after ten idle minutes. Design and measurements: `docs/ART.md`.
