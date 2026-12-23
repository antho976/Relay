# Art

relay-art builds game assets from Starlark recipes that read like game-test's `Art/Home/kit.py`
(box, span, sheet, lathe, tube, loft, bolt, hull, done), natively and through a content cache, so a
changed number rebuilds one part of one asset in milliseconds. It finishes each asset as the kit
does (weld, weighted normals, AO, wear/dirt/part colour, UCX_ collision), checks it as a game asset
against `art.toml`, answers spatial questions with numbers and the recipe line that made a
surface, draws a 2x2 picture sheet on the processor, writes `.glb` files for UE5,
and draws finished pictures (icons, sprite sheets, promo art) with real light and glass. `art_show`
puts the work in the Viewport tab of Relay's window, where the person turns it, plays it and points at parts.

Characters and anything with bones are recipes too: a body grown over muscles on a skeleton or taken
from a file, clothes, weights, sockets, walks, keyed and layered clips, reaching, and clips moved from
another body. Every clip is measured for sliding feet, jumps and hands inside the body.

Work is judged by the tool too: `match` compares a model with a reference picture (where the outline differs in cm,
colours, detail, light), `review` runs every check there is and answers one verdict with one sheet, `brief`
keeps what a piece must be and holds the export to it, `snap` says what an edit moved.

The `art` MCP server is `relay art-mcp`; the same calls are `relay-art build|check|query|where|view|diff|export|rig|film|convert|render|match|review|brief|snap|show`
on the command line. Both talk to one daemon per user (`$XDG_RUNTIME_DIR/relay-art.sock`), started
by the first call and gone after ten idle minutes. Design and measurements: `docs/ART.md`.
