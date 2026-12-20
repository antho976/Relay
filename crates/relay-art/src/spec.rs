//! `art_spec`: what an agent reads once to write recipes. The core stays under 1,500 tokens (a
//! test counts); deeper topics come on request.

pub const CORE: &str = r#"relay-art recipes: Starlark (Python syntax, no imports/files/clock). Metres, +Z up. kit.py's API.

a = Asset("SM_Name")                     # one mesh in the game; name starts SM_
a.box(size, at=(0,0,0), mat="BlackSteel", bev=.0015, seg=2, rot=(0,0,0), grain="x")
a.span(corner_a, corner_b, mat, bev=.0015)          # a box between two corners
a.sheet(outer, holes, t, mat, at, rot, bev=.0015, seg=2)  # 2D outline (+holes) in XY, t thick up from z=0
a.lathe(prof, mat, at, rot, seg=40, rim=(), uv="box"|"wrap", inside=False)  # (r, z) points turned round Z
a.tube(pts, r, mat, seg=12, bend=0, at, rot, cap=True, closed=False)  # bar through 3D points; r a number or lambda t: ...
a.loft(loops, mat, cap=(True, True), wear=(), at, rot, m=xf(...))     # skin between equal-length 3D loops
a.bolt(at, rot=(0,0,0), r=.004, mat="Steel")
a.hull(size, at, rot)                     # a collision box, for done("boxes")
a.done(collide="hull"|"boxes"|"mesh", ao=.10, sharp=50)   # finish: normals, AO, wear/dirt/part colour, UCX_
Every shape also takes uv="box", uvscale=1.0, wear_all=0.0, offset=True; rot is degrees X then Y then Z.
Bevelled faces are painted worn (R). Dirt (G) is AO. B is a per-part random value.

Helpers: rr(w, h, r, seg=8, cx=0, cy=0) rounded rect; rect(x1, y1, x2, y2); arc(cx, cy, r, a0, a1, n=8);
flat(outline, z); xf(at, rot) with .point(p); Rng("seed").random()/uniform/gauss/randint/choice;
math.sin cos tan atan2 sqrt hypot radians degrees floor ceil copysign pi; vec.add sub mul dot cross length norm lerp;
put(mesh, at, yaw=0, kind="Static", rot=None, **props) places a mesh in the level.

Tools (MCP and `relay-art <cmd>` are the same calls; paths are inside your worktree):
art_build(recipe, assets?)   builds through the cache; one line per asset: ok, tris, cached, ms, failures
art_check(path)              the same checks on a recipe or any .glb
art_query(recipe, q)         numbers instead of pictures, q one of:
  {"bbox": "SM_X"} {"clearance": ["SM_A", "SM_B"]} {"section": ["SM_X", z]}
  {"ray": {"from": [x,y,z], "dir": [x,y,z]}} {"at": [x,y,z]} {"layout": true}
art_where(recipe, point)     which recipe line made the surface nearest a point
art_view(recipe, asset, overlay="materials"|"wear"|"dirt"|"parts", views="sheet"|"front"|"side"|"top"|"solid", size=768)
art_diff(a, b)               two recipe files: what changed per asset, numbers first; picture=true adds a compare sheet
art_export(recipe, dir, assets?)  writes .glb for UE5 (UCX_ included) + manifest.json, all or nothing

Loop: write recipe -> art_build -> fix failures by their recipe line -> art_query for fit and contact ->
one art_view to look -> art_export. Errors give file:line:col and the fix; unknown options are errors.
Topics: art_spec("checks"), art_spec("layout"), art_spec("perf").
"#;

pub fn topic(name: &str) -> Option<&'static str> {
    Some(match name {
        "" | "core" => CORE,
        "checks" => r#"Checks come from art.toml at the worktree root (all optional):
[defaults]
budget = 60000        # triangles
max_materials = 12
max_hull_verts = 255
closed = false        # every edge two faces
size_min = [0.0005, 0.0005, 0.0005]
size_max = [50, 50, 20]
pivot = "any"         # "base": bottom at z=0; "center": centred on the origin
name_prefix = "SM_"
collision = "optional"  # "required" | "none"
texel = 1.0           # UV metres per metre
[[class]]             # first class whose match fits the name wins; unset keys come from [defaults]
name = "prop"
match = ["SM_Knob", "SM_Tap*"]
closed = true
[room]                # for layout checks
min = [0, 0, 0]
max = [7, 5.3, 2.7]
Failures: budget, materials, name, uv, texel, color, degenerate, flipped, inside_out, non_manifold, open, size, pivot, collision, hull."#,
        "layout" => r#"put(mesh, at, yaw) lines are the level. art_query(recipe, {"layout": true}) reports things that float
(more than 2 mm from anything and above the floor), pass through each other, or leave [room]. clearance gives
"intersecting", "touching" (<= 0.5 mm), "near" (<= 1 cm) or "apart" with the gap in metres and the recipe lines.
Measure before you look: a bottle on a table is touching; 2 cm above it is near and floating."#,
        "perf" => r#"Everything is cached by content: a changed number rebuilds one part of one asset. Moving lines or adding
comments rebuilds nothing. Big costs: AO (ao=0 to skip, or smaller ao reach), many lathe/tube segments, and
pictures (each 768x768 sheet is about 790 tokens). Prefer art_query and the build's numbers to pictures."#,
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_core_stays_small() {
        // About four characters a token for code-like English; 1,500 tokens is about 6,000 characters.
        let approx_tokens = super::CORE.len() / 4;
        assert!(approx_tokens < 1500, "the core spec is about {approx_tokens} tokens");
        println!("art_spec core: {} characters, about {approx_tokens} tokens", super::CORE.len());
    }
}
