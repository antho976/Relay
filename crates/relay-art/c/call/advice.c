// What to write instead. A mistake is told by who meets it, in words that say what was wrong; here those words and the recipe's own line are
// read again for what would have been right: another name for the option, the call written whole, the number that was meant.
#include <stdlib.h>
#include "call/in.h"
#include "file/bytes.h"

static bool begins(Text t, const char *with) { const size_t n = strlen(with); return t.n >= n && !memcmp(t.p, with, n); }
static const char *seek(Text t, const char *what) { return memmem(t.p, t.n, what, strlen(what)); }
static bool in_name(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static Text from(Text t, const char *p) { return (Text){p, (size_t)(t.p + t.n - p)}; }
#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define TX(t) (int)(t).n, (t).p

// ---- options that others call otherwise
/// `of`: the call, or "" for any; then the first of `is` that the call takes is the one meant. `say`: what to write, where a name is not enough.
typedef struct { const char *of, *option, *is, *say; } Other;
#define ANY(option, ...) {"", option, __VA_ARGS__, NULL}
static const Other OTHERS[] = {
    // one call's own
    {"solid.box", "w", "size", "size=(w, d, h)"}, {"solid.box", "d", "size", "size=(w, d, h)"}, {"solid.box", "h", "size", "size=(w, d, h)"}, {"solid.box", "width", "size", "size=(width, depth, height)"}, {"solid.box", "depth", "size", "size=(width, depth, height)"},
    {"solid.box", "height", "size", "size=(width, depth, height)"}, {"solid.box", "length", "size", "size=(width, depth, height)"}, {"box", "width", "size", "size=(width, depth, height)"}, {"box", "depth", "size", "size=(width, depth, height)"}, {"box", "height", "size", "size=(width, depth, height)"},
    {"solid.box", "center", "at", "its middle is at at= as it is"}, {"solid.cyl", "center", "at", "its middle is at at= as it is"}, {"solid.ball", "center", "at", NULL}, {"solid.cyl", "axis", "rot", "rot=(0, 90, 0) lays it along x, (90, 0, 0) along y"}, {"solid.ball", "d", "r", "r= is half of it"},
    {"solid.cyl", "d", "r", "r= is half of it"}, {"solid.cyl", "r1", "r", "r= below, r2= above"}, {"solid.cyl", "bev", "", "solid.cyl(..).bevel(.004)"}, {"solid.cyl", "bevel", "", "solid.cyl(..).bevel(.004)"}, {"solid.lathe", "bev", "", "solid.lathe(..).bevel(.004)"}, {"solid.lathe", "bevel", "", "solid.lathe(..).bevel(.004)"},
    {"solid.gear", "r", "module", "its radius is teeth * module / 2"}, {"solid.gear", "radius", "module", "its radius is teeth * module / 2"}, {"solid.file", "scale", "", "solid.file(..).move(scale=2), or .fit(height=1.8)"}, {"solid.text", "font_size", "size", NULL},
    {"path.spline", "steps", "n", NULL}, {"path.arc", "start", "a0", NULL}, {"path.arc", "end", "a1", NULL}, {"path.arc", "center", "at", NULL}, {"solid.sweep", "radius", "size", NULL}, {"solid.sweep", "r", "size", NULL}, {"solid.sweep", "profile", "section", NULL},
    {"solid.chain", "r", "wire", NULL}, {"solid.chain", "radius", "wire", NULL}, {"solid.spring", "r_wire", "wire", NULL}, {"solid.rope", "wire", "r", NULL},
    {"add", "scale", "", "scale the solid itself: solid.box(..).move(scale=2)"}, {"add", "color", "", "the material has the colour: a.texture({\"Steel\": tex.like(\"steel\", color=\"#8a6b4f\")})"}, {"add", "colour", "", "the material has the colour: a.texture({\"Steel\": tex.like(\"steel\", color=\"#8a6b4f\")})"},
    {"add", "velocity", "push", NULL}, {"add", "density", "mass", "mass= in kg, or made_of=\"wood\""}, {"add", "bone_name", "bone", NULL}, {"cut", "at", "", "the other is put there first: s.cut(other.move(at=(0, 0, 1)))"}, {"join", "at", "", "the other is put there first: s.join(other.move(at=(0, 0, 1)))"},
    {"move", "x", "at", "at=(x, y, z)"}, {"move", "y", "at", "at=(x, y, z)"}, {"move", "z", "at", "at=(x, y, z)"}, {"fewer", "ratio", "tris", "tris= is how many are left"}, {"fewer", "percent", "tris", "tris= is how many are left"}, {"push", "mask", "", "times the mask: s.push(tex.noise(\"fbm\", .1) * .002 * mask)"},
    {"push", "amount", "by", "times the amount: s.push(field * .002)"}, {"worn", "amount", "r", NULL}, {"smooth", "iterations", "steps", NULL}, {"inset", "axis", "side", NULL}, {"extrude", "axis", "side", NULL}, {"extrude", "height", "by", NULL}, {"bevel", "angle", "sharp", NULL}, {"bend", "angle", "amount", NULL}, {"twist", "angle", "amount", NULL},
    {"array", "count", "n", NULL}, {"array", "offset", "step", NULL}, {"array", "spacing", "step", NULL}, {"around", "angle", "turn", NULL}, {"around", "center", "", "it goes round the origin: .move(at=..) after it"}, {"fit", "width", "size", "size= its longest side, or height="}, {"fit", "scale", "", "s.move(scale=2)"},
    {"done", "collision", "collide", NULL}, {"done", "nanite", "", "Unreal's import turns it on"},
    {"noise", "scale", "size", "size= metres of its largest feature"}, {"noise", "frequency", "size", "size= metres of its largest feature"}, {"noise", "amplitude", "", "times it: tex.noise(\"fbm\", .1) * .002"}, {"noise", "strength", "", "times it: tex.noise(\"fbm\", .1) * .002"}, {"noise", "detail", "octaves", NULL},
    {"layer", "normal", "height", "height= a field in metres: tex.noise(\"fbm\", .02) * .0003"}, {"layer", "bump", "height", "height= a field in metres: tex.noise(\"fbm\", .02) * .0003"}, {"layer", "displacement", "height", "height= a field in metres: tex.noise(\"fbm\", .02) * .0003"}, {"layer", "opacity", "mask", NULL}, {"layer", "kind", "", "tex.like(\"steel\") is the ready one"},
    {"layer", "like", "", "tex.like(\"steel\") is the ready one"}, {"like", "metal", "", "the ready one has its own; a coat over it: tex.like(\"steel\").add(tex.layer(metal=1))"}, {"like", "size", "scale", NULL}, {"like", "glow", "", "a coat over it: tex.like(\"steel\").add(tex.layer(glow=\"#ff6a1a\", mask=field))"},
    {"like", "height", "", "a coat over it: tex.like(\"steel\").add(tex.layer(height=field * .0003))"}, {"like", "mask", "", "a coat over it: tex.like(\"steel\").add(tex.layer(color=\"#8a6b4f\", mask=field))"}, {"tex.cover", "moss", "green", "green=.5, or over=[tex.over(\"moss\")]"}, {"tex.cover", "scale", "metres", NULL}, {"tex.cover", "snow", "", "over=[tex.over(\"snowfield\")]"},
    {"tex.water", "waves", "ripple", NULL}, {"tex.water", "depth", "clear", "clear= how many metres deep one sees"}, {"tex.water", "opacity", "clear", "clear= how many metres deep one sees"}, {"tile", "scale", "metres", NULL}, {"age", "rust", "", "tex.like(\"iron\", rust=.6)"},
    {"material", "alpha", "sheer", "sheer=.5 for cloth, glass=1 for glass; holes: tex.layer(alpha=field)"}, {"material", "opacity", "sheer", "sheer=.5 for cloth, glass=1 for glass"}, {"material", "transparent", "glass", "glass=1, or sheer=.5 for cloth"}, {"material", "transmission", "glass", NULL}, {"material", "emissive", "glow", NULL}, {"material", "emission", "glow", NULL},
    {"material", "pulse", "live", "live=\"pulse\", every=2"}, {"material", "blink", "live", "live=\"blink\", every=1"}, {"material", "flicker", "live", "live=\"flicker\", every=2"}, {"material", "animate", "live", "live=\"pulse\", or [(0, 1), (.5, 3), (1, 0)] with every= seconds"},
    {"material", "strength", "power", NULL}, {"material", "intensity", "power", NULL}, {"material", "clearcoat", "coat", NULL}, {"material", "subsurface", "soft", NULL}, {"material", "wear", "", "tex.like(\"steel\", wear=.5), in texture()"},
    {"camera", "yaw", "turn", NULL}, {"camera", "azimuth", "turn", NULL}, {"camera", "pitch", "tilt", NULL}, {"camera", "elevation", "tilt", NULL}, {"camera", "distance", "near", NULL}, {"camera", "dist", "near", NULL}, {"camera", "at", "to", NULL}, {"camera", "target", "to", NULL}, {"camera", "look", "to", NULL}, {"camera", "pos", "from", NULL}, {"camera", "position", "from", NULL}, {"camera", "eye", "from", NULL},
    {"render", "asset", "of", NULL}, {"render", "target", "of", NULL}, {"render", "file", "out", NULL}, {"render", "width", "size", "size=(wide, high) in pixels"}, {"render", "height", "size", "size=(wide, high) in pixels"}, {"render", "transparent", "background", "background=\"clear\""}, {"render", "clip", "", "of=[{\"of\": \"SK_Guard\", \"clip\": \"Walk\"}]"}, {"render", "angle", "camera", "camera={\"turn\": 30, \"tilt\": 15}"},
    {"world.rock", "detail", "fine", NULL}, {"world.rock", "height", "size", NULL}, {"world.rock", "material", "", "a.add(world.rock(2), \"Rock\") names it"}, {"world.terrain", "resolution", "res", NULL}, {"world.terrain", "width", "size", NULL}, {"world.terrain", "rivers", "streams", NULL}, {"world.terrain", "roads", "paths", NULL}, {"world.tree", "size", "height", NULL}, {"world.tree", "species", "kind", NULL},
    {"world.house", "floors", "storeys", NULL}, {"world.house", "stories", "storeys", NULL}, {"world.house", "length", "depth", NULL}, {"world.tower", "floors", "storeys", NULL}, {"world.sign", "color", "", "its letters are \"Neon\": material(\"Neon\", glow=\"#ff3020\", power=8)"}, {"world.sign", "text", "word", NULL}, {"world.window", "kind", "point", "lights=1, ring=True: a round one"},
    {"world.wall", "width", "length", NULL}, {"physics.drop", "density", "mass", "mass= in kg, or made_of=\"wood\""}, {"render", "from", "camera", "camera={\"from\": [x, y, z], \"to\": [x, y, z]}"}, {"render", "to", "camera", "camera={\"from\": [x, y, z], \"to\": [x, y, z]}"}, {"render", "engine", "samples", "there is one: samples= says how fine"}, {"world.falls", "x", "at", "at=(x, y, z)"}, {"world.stairs", "length", "run", NULL}, {"world.stairs", "count", "steps", NULL}, {"world.fence", "posts", "", "its posts follow from length="}, {"world.place", "camera", "eye", "eye=(x, y), look=(x, y)"}, {"p.strew", "count", "n", NULL}, {"p.strew", "density", "per_m2", NULL}, {"p.strew", "spacing", "keep", NULL}, {"p.strew", "area", "", "slope=, height=, near= and off= say where"},
    {"p.put", "scale", "", "a copy is as large as its mesh: .move(scale=2) on what is added to it"}, {"p.sky", "time", "sun", "sun=(turn, height) in degrees"}, {"table", "chairs", "n", "room.chair(..) is a piece of its own"}, {"physics.drop", "height", "at", "at=(0, 0, 3)"},
    {"sword", "length", "long", NULL}, {"axe", "handle", "haft", "haft= what it is of, long= how long"}, {"axe", "length", "long", NULL}, {"shield", "radius", "wide", "wide= all across"}, {"shield", "size", "wide", "wide= all across"}, {"shield", "color", "", "forge.paint(shield, color=\"#7a1f1f\") paints it, in texture()"}, {"gun", "scope", "fit", "fit=[\"scope\"]"},
    {"gun", "silencer", "fit", "fit=[\"silencer\"]"}, {"gun", "color", "finish", "finish=\"black\", or tex.like(\"steel\", color=..) for a part"}, {"paint", "colour", "color", NULL}, {"strap", "width", "wide", NULL},
    {"human", "gender", "masc", "masc=0 a woman's frame, 1 a man's"}, {"human", "sex", "masc", "masc=0 a woman's frame, 1 a man's"}, {"human", "skin", "", "f.texture(tex.body(f, skin=\"#c98f6d\"))"}, {"human", "eyes", "", "f.texture(tex.body(f, eyes=\"#5d6b3f\"))"}, {"human", "hair", "", "f.hair(\"short\", \"#4a3020\")"}, {"human", "build", "muscle", NULL}, {"human", "fat", "weight", NULL}, {"human", "beard", "", "f.hair(\"short\", \"brown\", beard=.6)"},
    {"human", "scale", "height", NULL}, {"beast", "color", "", "f.texture(tex.body(f, coat=\"grey\"))"}, {"beast", "colour", "", "f.texture(tex.body(f, coat=\"grey\"))"}, {"beast", "coat", "", "f.texture(tex.body(f, coat=\"grey\"))"}, {"beast", "size", "height", "height= at its withers"}, {"beast", "fangs", "", "its teeth are the kind's own"}, {"beast", "teeth", "", "its teeth are the kind's own"}, {"beast", "beak", "", "f.add(solid.cyl(r=.05, h=.15, r2=.01), \"Beak\", at=\"head\")"}, {"beast", "feelers", "", "f.cap(\"head\", \"head+0,-.3,.2\", .01)"}, {"beast", "length", "bulk", "height= at its withers; the rest goes with it"}, {"hair", "length", "length", NULL},
    {"shoes", "color", "", "its material has it: f.texture({\"Boot\": tex.like(\"leather\", color=\"#3a2618\")})"}, {"shoes", "height", "high", NULL}, {"gloves", "color", "", "its material has it: f.texture({\"Glove\": tex.like(\"leather\", color=\"#3a2618\")})"}, {"hat", "color", "", "its material has it: f.texture({\"Felt\": tex.like(\"felt\", color=\"#3a2618\")})"}, {"armor", "colour", "", "its material has it: f.texture({\"Plate\": tex.like(\"steel\", kind=\"plate\")})"},
    {"armor", "color", "", "its material has it: f.texture({\"Plate\": tex.like(\"steel\", kind=\"plate\")})"}, {"wear", "thick", "out", "out= how far it stands off the skin"}, {"wear", "thickness", "out", "out= how far it stands off the skin"}, {"wear", "color", "", "its material has it: f.texture({\"Wool\": tex.like(\"wool\", color=\"#3a2618\")})"},
    {"walk", "seconds", "cycles", "its length follows from speed= and cycles="}, {"walk", "duration", "cycles", "its length follows from speed= and cycles="}, {"walk", "distance", "path", "path=[(0, 0), (0, -4)]"}, {"walk", "direction", "way", NULL}, {"clip", "length", "seconds", NULL}, {"clip", "duration", "seconds", NULL}, {"idle", "duration", "seconds", NULL}, {"jump", "height", "high", NULL}, {"jump", "distance", "far", NULL},
    {"strike", "target", "at", NULL}, {"reach", "at", "to", NULL}, {"reach", "target", "to", NULL}, {"aim", "at", "to", NULL}, {"key", "time", "t", NULL}, {"key", "pos", "at", NULL}, {"pose", "time", "t", NULL}, {"climb", "height", "high", NULL}, {"ragdoll", "force", "push", NULL}, {"egg", "size", "r", NULL}, {"chain", "to_bone", "to", NULL},
    // any call's
    ANY("height", "high h tall long rise"), ANY("width", "wide w across"), ANY("depth", "deep d t"), ANY("length", "long l h depth"), ANY("thickness", "thick t wall"), ANY("tall", "height high h"), ANY("wide", "width w"), ANY("deep", "depth d"), ANY("long", "length l"), ANY("high", "height h tall"), ANY("thick", "t wall"),
    ANY("radius", "r wide size"), {"", "diameter", "r", "r= is half of it"}, ANY("radius2", "r2"), ANY("top_radius", "r2"), ANY("r_top", "r2"),
    ANY("count", "n many"), ANY("number", "n many"), ANY("num", "n many"), ANY("copies", "n many"), ANY("quantity", "n many"), ANY("amount", "much by r"), ANY("strength", "much power by"), ANY("intensity", "power much"), ANY("brightness", "power"), ANY("force", "power push"),
    ANY("pos", "at"), ANY("position", "at"), ANY("location", "at"), ANY("loc", "at"), ANY("origin", "at"), ANY("center", "at"), ANY("centre", "at"), ANY("translate", "at"), ANY("translation", "at"), {"", "x", "at", "at=(x, y, z)"}, {"", "y", "at", "at=(x, y, z)"}, {"", "z", "at", "at=(x, y, z)"},
    ANY("rotation", "rot turn"), ANY("rotate", "rot turn"), ANY("angle", "turn rot"), ANY("yaw", "turn rot"), ANY("orientation", "rot"), ANY("direction", "way up dir axis"), ANY("dir", "way up axis"), ANY("rotation_z", "yaw"),
    ANY("color", "colour"), ANY("colour", "color"), ANY("tint", "color"), ANY("albedo", "color"), ANY("base_color", "color"), ANY("diffuse", "color"), ANY("roughness", "rough"), ANY("metallic", "metal"), ANY("metalness", "metal"), ANY("emissive", "glow"), ANY("emission", "glow"), ANY("opacity", "alpha"),
    ANY("segments", "seg n"), ANY("sides", "seg"), ANY("segs", "seg"), ANY("steps", "n seg"), ANY("subdivisions", "seg n fine"), ANY("divisions", "seg n"), ANY("resolution", "res size fine seg n"), ANY("detail", "fine tris"), ANY("triangles", "tris"), ANY("polycount", "tris"), ANY("max_tris", "tris"), ANY("faces", "tris"),
    ANY("bevel", "bev"), ANY("chamfer", "bev"), ANY("fillet", "bev"), ANY("bevel_radius", "bev"), ANY("material", "mat mats"), ANY("materials", "mats"), ANY("texture", "mat"), ANY("type", "kind how style"), ANY("kind", "how style shape like"), ANY("style", "kind how"), ANY("shape", "kind how"), ANY("mode", "how kind"), ANY("name", "kind"),
    ANY("speed", "push"), ANY("velocity", "push speed"), ANY("impulse", "push"), ANY("seconds", "time end cycles"), ANY("duration", "seconds time end"), ANY("time", "t seconds"), ANY("start_time", "start"), ANY("loop", "closed"), ANY("close", "closed"), ANY("caps", "cap"), ANY("capped", "cap"),
    ANY("spacing", "every gap step keep"), ANY("distance", "every far gap"), ANY("gap", "every"), ANY("points", "pts path places"), ANY("path", "pts along"), ANY("pts", "path points outline"), ANY("profile", "prof section"), ANY("outline", "outer pts"), ANY("holes", "hole"),
    ANY("file", "path"), ANY("filename", "path"), ANY("text", "name word"), ANY("label", "name"), ANY("target", "to on"), ANY("parent", "bone"), ANY("side", "both hand way"), ANY("mirror", "both"), ANY("symmetric", "both"), ANY("friction", "made_of"), ANY("restitution", "made_of"), ANY("weight", "mass"),
    ANY("random_seed", "seed"), ANY("rng", "seed"), ANY("look_at", "look to at"), ANY("fov", "lens"), ANY("collision", "collide"), ANY("lod", "lods"), ANY("blend", "melt r"), ANY("smooth", "soft"), ANY("damage", "wear"), ANY("rust", "wear"), ANY("weathering", "age wear"), ANY("open_angle", "open"), ANY("scale", "size"), ANY("axis", "side way up"),
};
#undef ANY

// ---- names that others use
/// `of`: the kind of thing, or a space with its dot; the fix is written whole.
static const char *const NAMES[][3] = {
    {"solid", "translate", "s.move(at=(0, 0, 1))"}, {"solid", "at", "s.move(at=(0, 0, 1))"}, {"solid", "moved", "s.move(at=(0, 0, 1))"}, {"solid", "position", "s.move(at=(0, 0, 1))"}, {"solid", "rotate", "s.move(rot=(0, 0, 90))"}, {"solid", "rot", "s.move(rot=(0, 0, 90))"}, {"solid", "turn", "s.move(rot=(0, 0, 90))"}, {"solid", "scale", "s.move(scale=2)"}, {"solid", "resize", "s.move(scale=2), or s.fit(height=1.8)"},
    {"solid", "fillet", "s.bevel(.004)"}, {"solid", "chamfer", "s.bevel(.004)"}, {"solid", "round", "s.bevel(.004)"}, {"solid", "shell", "s.thicken(.01): walls so thick"}, {"solid", "hollow", "s.thicken(.01): walls so thick"}, {"solid", "copy", "s itself: no call changes a solid, each gives a new one"}, {"solid", "clone", "s itself: no call changes a solid, each gives a new one"},
    {"solid", "repeat", "s.array(5, step=(.2, 0, 0)), or .around(6, r=.2)"}, {"solid", "pattern", "s.array(5, step=(.2, 0, 0)), or .around(6, r=.2)"}, {"solid", "radial", "s.around(6, r=.2)"}, {"solid", "subdivide", "s.dense(.02)"}, {"solid", "simplify", "s.fewer(tris=2000)"}, {"solid", "quads", "s.retopo(4000)"}, {"solid", "quad_remesh", "s.retopo(4000)"}, {"solid", "retopology", "s.retopo(4000)"}, {"solid", "retopologize", "s.retopo(4000)"}, {"solid", "decimate", "s.fewer(tris=2000)"}, {"solid", "reduce", "s.fewer(tris=2000)"},
    {"solid", "displace", "s.push(tex.noise(\"fbm\", .1) * .002)"}, {"solid", "noise", "s.push(tex.noise(\"fbm\", .1) * .002)"}, {"solid", "center", "s.fit(pivot=\"center\")"}, {"solid", "centre", "s.fit(pivot=\"centre\")"}, {"solid", "bbox", "s.bounds()"}, {"solid", "size", "s.bounds()"}, {"solid", "color", "the material has it: a.texture({\"Steel\": tex.like(\"steel\", color=\"#8a6b4f\")})"},
    {"solid", "material", "it is said where it is put on: a.add(s, \"Steel\")"}, {"solid", "mat", "it is said where it is put on: a.add(s, \"Steel\")"}, {"solid", "split", "s.cut(half), s.keep(half)"}, {"solid", "slice", "s.cut(half), s.keep(half)"}, {"solid", "sweep", "solid.sweep(\"round\", path, size=.02)"}, {"solid", "decal", "tex.stamp((0, 0, .1), .05, \"star\"), in a layer's mask="}, {"solid", "emboss", "s.push(tex.stamp((0, 0, .1), .05, \"star\") * .002)"},
    {"list", "bevel", "a list is made one first: one.join(two, three).bevel(.004)"}, {"list", "move", "[x.move(at=(0, 0, 1)) for x in l]"}, {"list", "cut", "a list is made one first: one.join(two, three).cut(other)"}, {"list", "join", "one.join(two, three)"}, {"tuple", "size", "lo, hi = s.bounds(); hi[2] - lo[2] is its height"}, {"tuple", "x", "it is a tuple: p[0]"}, {"tuple", "y", "it is a tuple: p[1]"}, {"tuple", "z", "it is a tuple: p[2]"},
    {"solid.", "cone", "solid.cyl(r=.1, h=.2, r2=0)"}, {"solid.", "torus", "solid.tube(path.circle(.1), r=.02, closed=True)"}, {"solid.", "ring", "solid.tube(path.circle(.1), r=.02, closed=True)"}, {"solid.", "pyramid", "solid.cyl(r=.1, h=.2, r2=0, seg=4)"}, {"solid.", "prism", "solid.cyl(r=.1, h=.2, seg=6)"}, {"solid.", "capsule", "solid.cyl(.05, .2).join(solid.ball(.05, at=(0, 0, .1)), solid.ball(.05, at=(0, 0, -.1)))"}, {"solid.", "wedge", "solid.sheet([(0, 0), (1, 0), (0, 1)], holes=[], t=.1)"},
    {"solid.", "polygon", "solid.sheet([(0, 0), (1, 0), (0, 1)], holes=[], t=.1)"}, {"solid.", "union", "one.join(other)"}, {"solid.", "join", "one.join(other)"}, {"solid.", "difference", "one.cut(other)"}, {"solid.", "subtract", "one.cut(other)"}, {"solid.", "cut", "one.cut(other)"}, {"solid.", "intersection", "one.keep(other)"}, {"solid.", "intersect", "one.keep(other)"}, {"solid.", "screw", "solid.bolt(r=.006, l=.05)"}, {"solid.", "pipe", "solid.tube([(0, 0, 0), (0, 0, 1)], r=.02).thicken(.003)"},
    {"solid.", "rounded_box", "solid.box((.6, .4, .3), bev=.02)"}, {"solid.", "import", "solid.file(\"art/in/rock.glb\")"}, {"solid.", "load", "solid.file(\"art/in/rock.glb\")"}, {"solid.", "wheel", "solid.lathe([(0, 0), (.3, 0), (.3, .1), (0, .1)])"},
    {"math.", "round", "round(x)"}, {"math.", "abs", "abs(x)"}, {"math.", "min", "min(a, b)"}, {"math.", "max", "max(a, b)"}, {"math.", "clamp", "min(max(x, lo), hi)"}, {"math.", "random", "Rng(\"seed\").random()"}, {"math.", "fmod", "a % b"}, {"math.", "mod", "a % b"}, {"math.", "sign", "math.copysign(1, x)"}, {"math.", "trunc", "int(x)"}, {"math.", "lerp", "a + (b - a) * t"},
    {"vec.", "scale", "vec.mul((0, 0, 1), 2)"}, {"vec.", "normalize", "vec.norm((0, 0, 2))"}, {"vec.", "distance", "vec.length(vec.sub(a, b))"}, {"vec.", "rotate", "xf(rot=(0, 0, 90)).point((1, 0, 0))"},
    {"path.", "line", "its points: [(0, 0, 0), (1, 0, 0)]"}, {"path.", "polyline", "its points: [(0, 0, 0), (1, 0, 0)]"}, {"path.", "bezier", "path.spline([(0, 0, 0), (.5, .2, 0), (1, 0, 0)])"}, {"path.", "curve", "path.spline([(0, 0, 0), (.5, .2, 0), (1, 0, 0)])"}, {"path.", "catenary", "path.hang((0, 0, 1), (1, 0, 1), slack=.1)"}, {"path.", "spiral", "path.helix(r=.1, h=.5, turns=3)"}, {"path.", "square", "rr(1, 1, .1)"}, {"path.", "rect", "rect(0, 0, 1, 1)"},
    {"tex.", "color", "tex.layer(color=\"#8a6b4f\")"}, {"tex.", "solid", "tex.layer(color=\"#8a6b4f\")"}, {"tex.", "material", "tex.layer(color=\"#8a6b4f\", rough=.6), or tex.like(\"wood\")"}, {"tex.", "gradient", "tex.ramp(tex.axis(\"z\"), [\"#3a2a1e\", \"#c9a26b\"]), or from place to place tex.between([((0, 0, 0), \"#3a2a1e\"), ((0, 0, 1), \"#c9a26b\")])"}, {"tex.", "stroke", "tex.strokes([(0, 0, 0), (.1, 0, 0)], wide=.01)"}, {"tex.", "brush", "tex.paint(tex.strokes([(0, 0, 0), (.1, 0, 0)], wide=.01), \"#8a3b20\")"}, {"tex.", "drips", "tex.strokes(at=[(0, 0, 1)], run=.2, wide=.005)"}, {"tex.", "stencil", "tex.picture(\"art/in/x.png\", at=(0, 0, 1), size=.2, what=\"dark\")"}, {"tex.", "image", "the pictures of a file: tex.adopt(\"art/in/rock.glb\")"}, {"tex.", "curvature", "tex.edge(.004), or tex.cavity(.004)"}, {"tex.", "grunge", "tex.age(dirt=.6)"},
    {"tex.", "dirt", "tex.age(dirt=.6)"}, {"tex.", "wear", "tex.age(wear=.6)"}, {"tex.", "mix", "tex.mat(under, tex.layer(color=\"#8a6b4f\", mask=field))"}, {"tex.", "blend", "tex.mat(under, tex.layer(color=\"#8a6b4f\", mask=field))"}, {"tex.", "stripes", "tex.axis(\"z\").wave(.1).step(.45, .55)"}, {"tex.", "text", "solid.text(\"Inn\", size=.1, t=.002), a part of its own"},
    {"world.", "cloud", "a sky has them: p.sky(\"cumulus\")"}, {"world.", "sky", "render(.., sky=\"cumulus\"), or p.sky(\"cumulus\") of a place"}, {"world.", "bush", "world.tree(\"bush\")"}, {"world.", "grass", "world.plant(\"grass\")"}, {"world.", "flower", "world.plant(\"flowers\")"}, {"world.", "mountain", "world.terrain(4000, 1200, \"mountains\")"}, {"world.", "land", "world.terrain(200, 40, \"valley\")"}, {"world.", "mud", "world.ground(\"mud\")"}, {"world.", "footprints", "world.ground(\"mud\", pressed=[{\"boot\": [(-1, 0), (1, 0)]}])"}, {"world.", "tracks", "world.ground(\"mud\", pressed=[{\"cart\": [(-1, 0), (1, 0)]}])"}, {"world.", "puddle", "world.ground(\"mud\", wet=.9)"},
    {"world.", "barrel", "world.prop(\"barrel\")"}, {"world.", "crate", "world.prop(\"crate\")"}, {"world.", "lamp", "world.prop(\"lamp\")"}, {"world.", "door", "world.wall(\"brick\", door=True), or room.door(\"medieval\")"}, {"world.", "river", "world.terrain(200, 40, \"valley\", streams=[[(-90, 0), (90, 0)]])"}, {"world.", "bridge", "world.roads(land) has those of world.terrain(200, 9, \"hills\", streams=[[(-90, 0), (90, 0)]], roads=[{\"at\": [(0, -90), (0, 90)], \"bridge\": \"stone\"}])"}, {"world.", "road", "world.roads(world.terrain(200, 9, \"hills\", roads=[[(-90, 0), (90, 20)]]))"}, {"world.", "street", "world.roads(world.terrain(200, 9, \"hills\", roads=[{\"at\": [(-90, 0), (90, 20)], \"kind\": \"street\"}]))"}, {"world.", "town", "world.roads(world.terrain(300, 9, \"hills\", roads=[{\"at\": (0, 0), \"kind\": \"town\", \"size\": 150}])), its houses by p.town([a, b])"}, {"world.", "build", "a = Asset(\"SM_Tower\"); a.add(world.tower()); a.done()"},
    {"world.", "web", "room.things(\"worn\", \"web\"), or \"cobweb\" in a corner"}, {"world.", "cobweb", "room.things(\"worn\", \"cobweb\")"}, {"room.", "cobweb", "room.things(\"worn\", \"cobweb\")"}, {"room.", "fridge", "room.kitchen(\"worn\", units=[\"fridge\"], open=.8)"},
    {"room.", "stool", "room.chair(\"medieval\", \"stool\")"}, {"room.", "bench", "room.chair(\"medieval\", \"bench\")"}, {"room.", "wardrobe", "room.cupboard(\"medieval\", \"wardrobe\")"}, {"room.", "tavern", "room.whole(\"tavern\")"}, {"room.", "bedroom", "room.whole(\"bedroom\")"}, {"room.", "candle", "room.lamp(\"medieval\", \"candle\")"}, {"room.", "bottle", "room.things(\"medieval\", \"bottles\")"},
    {"physics.", "simulate", "physics.sim(\"Crate_Falls\")"}, {"physics.", "run", "physics.sim(\"Crate_Falls\")"}, {"physics.", "explode", "m = physics.sim(\"Blast\"); m.blast((0, 0, 0))"}, {"forge.", "rifle", "forge.gun(\"rifle\")"}, {"forge.", "pistol", "forge.gun(\"pistol\")"}, {"forge.", "armor", "f.armor(\"full\", \"Plate\")"}, {"forge.", "helmet", "f.helmet(\"armet\", \"Plate\")"}, {"forge.", "nails", "forge.fasten(a, b, \"nails\")"}, {"forge.", "rivets", "forge.fasten(a, b, \"rivets\")"}, {"forge.", "car", "forge.vehicle(\"car\")"},
    {"Asset", "material", "a.texture({\"Steel\": tex.like(\"steel\")})"}, {"Asset", "color", "a.texture({\"Steel\": tex.like(\"steel\", color=\"#8a6b4f\")})"}, {"Asset", "paint", "a.texture({\"Steel\": tex.like(\"steel\")})"}, {"Asset", "export", "art_export(recipe, dir) writes files, no call of a recipe"}, {"Asset", "save", "art_export(recipe, dir) writes files, no call of a recipe"}, {"Asset", "write", "art_export(recipe, dir) writes files, no call of a recipe"},
    {"Asset", "build", "a.done()"}, {"Asset", "finish", "a.done()"}, {"Asset", "collision", "a.done(collide=\"hull\")"}, {"Asset", "collide", "a.done(collide=\"hull\")"}, {"Asset", "lods", "a.done(lods=[.5, .2])"}, {"Asset", "lod", "a.done(lods=[.5, .2])"}, {"Asset", "place", "put(a, (0, 0, 0))"}, {"Asset", "put", "put(a, (0, 0, 0))"}, {"Asset", "solid", "a.add(solid.box((1, 1, 1)), \"Steel\")"}, {"Asset", "bounds", "of the solid, before it is added: s.bounds()"},
    {"Asset", "extrude", "a.sheet([(0, 0), (1, 0), (1, 1)], holes=[], t=.02, mat=\"Steel\")"}, {"Asset", "clip", "a Figure has clips: f = Figure(\"SK_Name\"); f.clip(\"Walk\")"},
    {"Figure", "export", "art_export(recipe, dir) writes files, no call of a recipe"}, {"Figure", "wears", "f.add(cloth.wear(\"shirt\", on=f), \"Linen\")"}, {"Figure", "clothes", "f.add(cloth.wear(\"shirt\", on=f), \"Linen\")"}, {"Figure", "shirt", "f.add(cloth.wear(\"shirt\", on=f), \"Linen\")"}, {"Figure", "pants", "f.add(cloth.wear(\"trousers\", on=f), \"Denim\")"}, {"Figure", "trousers", "f.add(cloth.wear(\"trousers\", on=f), \"Denim\")"}, {"Figure", "boots", "f.shoes(\"riding\", \"Boot\")"},
    {"Figure", "hold", "forge.hold(f, forge.axe(\"bearded\"))"}, {"Figure", "weapon", "forge.hold(f, forge.axe(\"bearded\"))"}, {"Figure", "anim", "f.clip(\"Walk\").walk(1.4)"}, {"Figure", "animation", "f.clip(\"Walk\").walk(1.4)"}, {"Figure", "animate", "f.clip(\"Walk\").walk(1.4)"}, {"Figure", "bones", "f.bone(\"root\"), one call a bone; f.skeleton(\"biped\") has them all; f.rig() finds them in any shape"}, {"Figure", "autorig", "f.rig()"}, {"Figure", "color", "f.texture(tex.body(f, skin=\"#c98f6d\"))"},
    {"Figure", "horns", "f.horn(\"temples\")"}, {"Figure", "tattoo", "f.ink(\"skull\", at=\"back\")"}, {"Figure", "beard", "f.hair(\"short\", \"brown\", beard=.6)"}, {"Figure", "wings", "f.beast(\"dragon\") has them; else f.add(forge.wing(1, pair=True), at=\"spine_04\")"}, {"Figure", "tail", "f.skeleton(\"biped\", tail=5)"},
    {"clip", "swing", "c.strike(\"slash\")"}, {"clip", "hit", "c.strike(\"slash\"), or c.hurt(\"front\") for who is hit"}, {"clip", "punch", "c.strike(\"punch\")"}, {"clip", "kick", "c.strike(\"kick\")"}, {"clip", "die", "c.fall(\"back\")"}, {"clip", "death", "c.fall(\"back\")"}, {"clip", "reload", "c.wield(\"reload\")"}, {"clip", "shoot", "c.wield(\"fire\"), or c.gesture(\"loose\") with a bow"}, {"clip", "fire", "c.wield(\"fire\")"}, {"clip", "sit", "c.go(\"sit\")"}, {"clip", "kneel", "c.go(\"kneel\")"}, {"clip", "crawl", "c.go(\"crawl\")"},
    {"clip", "wave", "c.gesture(\"wave\")"}, {"clip", "bow", "c.gesture(\"bow\")"}, {"clip", "point", "c.gesture(\"point\")"}, {"clip", "nod", "c.gesture(\"nod\")"}, {"clip", "dance", "c.key(0, \"upperarm_l\", (0, 40, 0)) and so on: there is no dance"}, {"clip", "rotate", "c.key(0, \"upperarm_l\", (0, 40, 0))"}, {"clip", "move", "c.key(0, \"pelvis\", at=(0, 0, .1))"}, {"clip", "add", "c.key(0, \"upperarm_l\", (0, 40, 0))"}, {"clip", "ladder", "c.climb(\"ladder\")"}, {"clip", "done", "nothing ends a clip: f.done() ends the figure"},
    {"Sim", "run", "nothing starts it: its clip is made with the build"}, {"Sim", "start", "nothing starts it: its clip is made with the build"}, {"Sim", "done", "nothing ends it: its clip is made with the build"}, {"Sim", "drop", "m.add(a, at=(0, 0, 2))"}, {"Sim", "gravity", "it is the earth's; m.thrust(\"SM_A\", (0, 0, 50)) pushes against it"}, {"Sim", "floor", "physics.sim(\"Falls\", floor=0)"}, {"Sim", "explode", "m.blast((0, 0, 0))"}, {"Sim", "force", "m.thrust(\"SM_A\", (0, 0, 50))"}, {"Sim", "joint", "m.hinge(\"SM_A\", at=(0, 0, 1)), or slide, ball, weld"},
    {"place", "scatter", "p.strew(a, n=100)"}, {"place", "plant", "p.strew(a, n=100)"}, {"place", "add", "p.put(a, at=(0, 0))"}, {"place", "place", "p.put(a, at=(0, 0))"}, {"place", "light", "p.sky(\"cumulus\", sun=(40, 25))"}, {"place", "sun", "p.sky(\"cumulus\", sun=(40, 25))"}, {"place", "fog", "p.mist((0, 0), r=12), or p.sky(\"cumulus\", air=\"misty\")"}, {"place", "water", "p.put(water), an asset with world.water(land) in it"}, {"place", "ivy", "world.ivy(on=s), in the asset it grows on"},
    {"place", "done", "nothing ends a place"}, {"place", "render", "render(\"valley\") sees the place by its eye"}, {"place", "camera", "world.place(land, eye=(0, -90), look=(0, 0))"},
    {"field", "smoothstep", "field.step(.4, .6)"}, {"field", "threshold", "field.step(.5, .52)"}, {"field", "contrast", "field.step(.3, .7)"}, {"field", "ramp", "tex.ramp(field, [\"#3a2a1e\", \"#c9a26b\"])"}, {"field", "colorize", "tex.ramp(field, [\"#3a2a1e\", \"#c9a26b\"])"}, {"field", "remap", "field.curve([(0, .2), (1, .8)])"}, {"field", "scale", "field * .5"}, {"field", "mul", "field * .5"}, {"field", "add", "field + other"}, {"field", "mask", "field * other"}, {"field", "min", "tex.min(field, other)"},
    {"field", "max", "tex.max(field, other)"}, {"field", "power", "field.pow(2)"}, {"field", "sin", "field.wave(.1)"}, {"material", "mask", "tex.like(\"clay\").where(field)"}, {"material", "mix", "tex.like(\"steel\").add(tex.layer(color=\"#8a6b4f\", mask=field))"}, {"material", "layer", "tex.like(\"steel\").add(tex.layer(color=\"#8a6b4f\", mask=field))"},
    {"Rng", "shuffle", "rng.choice(items), one at a time"}, {"Rng", "sample", "rng.choice(items), one at a time"}, {"Rng", "normal", "rng.gauss(0, 1)"}, {"Rng", "chance", "rng.random() < .3"}, {"Rng", "bool", "rng.random() < .5"}, {"Rng", "range", "rng.uniform(0, 1)"}, {"Rng", "int", "rng.randint(1, 6)"}, {"Rng", "integer", "rng.randint(1, 6)"}, {"Rng", "float", "rng.uniform(0, 1)"},
    {"string", "format_map", "\"%s_%d\" % (a, b)"}, {"string", "zfill", "\"%03d\" % n"}, {"string", "rjust", "\"%8s\" % s"}, {"string", "ljust", "\"%-8s\" % s"}, {"Figure", "banner", "f.flag(\"Silk\", at=(0, 0, 3), hang=\"top\")"}, {"dict", "add", "{} | {}, or d[\"key\"] = value"},
    {"", "random", "Rng(\"seed\").random()"}, {"", "open", "a recipe opens no file: tex.picture(\"in/a.png\", ..), tex.own(\"w/paint.npz\") and solid.file(\"in/a.glb\") read theirs"}, {"", "Vector", "a tuple: (0, 0, 1)"}, {"", "Vec3", "a tuple: (0, 0, 1)"}, {"", "vec3", "a tuple: (0, 0, 1)"}, {"", "np", "math.sin and the rest, vec.add, vec.mul"}, {"", "null", "None"}, {"", "none", "None"}, {"", "pow", "math.pow(a, b)"}, {"", "map", "[f(x) for x in l]"}, {"", "filter", "[x for x in l if f(x)]"}, {"", "isinstance", "type(x) == \"list\""},
    {"", "scene", "put(a, (0, 0, 0)) puts an asset into the level"}, {"", "export", "art_export(recipe, dir) writes files, no call of a recipe"}, {"", "Material", "material(\"Veil\", like=\"veil\"), or tex.like(\"steel\") for a painted one"}, {"", "Texture", "a.texture({\"Steel\": tex.like(\"steel\")})"}, {"", "Solid", "solid.box((.6, .4, .3))"}, {"", "Character", "f = Figure(\"SK_Guard\"); f.human()"}, {"", "Skeleton", "f = Figure(\"SK_Guard\"); f.skeleton(\"biped\")"}, {"", "Clip", "f.clip(\"Walk\").walk(1.4)"},
};

/// What there is to be called on a solid, an edit, an asset, and of each space that Python has, and what is meant by names that others use, as two lines of Python: by
/// these relay_art.py knows a call that is not there before anything is made (door/relay_art.py, `_missing`).
Text call_for_python(Mem *m) {
    static const char *const OF[][2] = {{"solid", "m"}, {"edit", "edit"}, {"Asset", "asset"}, {"solid.", "solid"}, {"cloth.", "cloth"}, {"forge.", "forge"}, {"world.", "world"}, {"tex.", "tex"}};
    Bytes o = {0};
#define PUT_(t) bytes_put(m, &o, (t), strlen(t))
    for (int meant = 0; meant < 2; meant++) {
        PUT_(meant ? "\n_MEANT = {" : "_CALLS = {");
        for (size_t i = 0; i < COUNT(OF); i++) {
            const size_t n = strlen(OF[i][0]);
            const bool space = OF[i][0][n - 1] == '.';
            const CallNames *all = space ? call_SPACES : call_KINDS;
            PUT_(i ? ",\n          \"" : "\""); PUT_(OF[i][1]); PUT_(meant ? "\": {" : "\": \"");
            for (size_t k = 0; !meant && k < (space ? call_N_SPACES : call_N_KINDS); k++) {
                if (strlen(all[k].name) != n - space || memcmp(all[k].name, OF[i][0], n - space)) continue;
                for (size_t q = 0; q < all[k].n; q++) { if (q) PUT_(" "); PUT_(all[k].of[q]); }
            }
            bool any = false;
            for (size_t k = 0; meant && k < COUNT(NAMES); k++) {
                if (strcmp(NAMES[k][0], OF[i][0])) continue;
                PUT_(any ? ", \"" : "\""); PUT_(NAMES[k][1]); PUT_("\": \"");
                for (const char *c = NAMES[k][2]; *c; c++) { if (*c == '"' || *c == '\\') PUT_("\\"); bytes_put(m, &o, c, 1); }
                PUT_("\"");
                any = true;
            }
            PUT_(meant ? "}" : "\"");
        }
        PUT_("}");
    }
#undef PUT_
    return (Text){(const char *)o.p, o.n};
}

// ---- calls written whole
/// One of each call that something must be said to; the name before the bracket is how it is found. s a solid, a an Asset, f a Figure, c its clip, m a sim, p a place.
const char *const call_EXAMPLES[] = {
    "solid.box((.6, .4, .3), at=(0, 0, .15))", "solid.cyl(r=.1, h=.3)", "solid.ball(.1, at=(0, 0, 1))", "solid.form(\"hound\")", "solid.sheet([(0, 0), (1, 0), (1, 1)], holes=[], t=.02)", "solid.lathe([(0, 0), (.1, 0), (0, .2)])", "solid.tube([(0, 0, 0), (0, 0, 1)], r=.02)",
    "solid.loft([[(0, 0, 0), (1, 0, 0), (0, 1, 0)], [(0, 0, 1), (1, 0, 1), (0, 1, 1)]])", "solid.surface(lambda u, v: (u, v, 0))", "solid.mesh([(0, 0, 0), (1, 0, 0), (0, 1, 0)], [(0, 1, 2)])", "solid.file(\"art/in/rock.glb\")", "solid.settled(\"w/sack.npz\", on=[\"w/arm.glb\"], floor=0)", "solid.adopt(\"art/in/rock.glb\")", "solid.thread(r=.01, h=.05)", "solid.blend([one, other], r=.02)",
    "solid.sweep(\"round\", [(0, 0, 0), (1, 0, 0)], size=.02)", "solid.bolt(r=.006, l=.05)", "solid.nut(r=.006)", "solid.rivet(r=.005)", "solid.spring(r=.03, h=.2, turns=6)", "solid.rope([(0, 0, 0), (1, 0, 0)], r=.01)", "solid.braid([(0, 0, 0), (1, 0, 0)], r=.01)", "solid.chain([(0, 0, 0), (1, 0, 0)], wire=.004)", "solid.gear(teeth=24, module=.004)",
    "solid.grille(w=.4, h=.3, cell=.05)", "solid.text(\"Inn\", size=.1, t=.01)", "solid.svg(\"M0 0L1 0L1 1Z\", size=.1, t=.01)", "solid.scatter([s], on=ground, n=20)", "solid.openwork(.3, t=.02)", "solid.comb(f, \"hair\", .01)",
    "s.cut(solid.ball(.1))", "s.join(solid.ball(.1))", "s.keep(solid.ball(.1))", "s.add(solid.ball(.1))", "s.move(at=(0, 0, 1), rot=(0, 0, 90))", "s.bevel(.004)", "s.fewer(tris=2000)", "s.retopo(4000)", "s.dense(.05)", "s.thicken(.004)", "s.bend(90, axis=\"x\")", "s.twist(90, axis=\"z\")", "s.taper(.5, axis=\"z\")", "s.rough(.01, size=.1)", "s.weather(\"stone\")", "s.comb(\"fur\", .03)",
    "s.snap((0, 0, .4), way=(0, 0, 1))", "s.sculpt(\"crease\", [(-.1, -.2, .5), (.1, -.2, .5)], r=.02, by=-.008)", "s.set(solid.form(\"hound\", part=\"paw\"), (0, 0, .1), (0, -.1, 0))", "s.push(tex.noise(\"fbm\", .1) * .002)", "s.mark(\"low\", tex.cavity(.01))", "s.array(5, step=(.2, 0, 0))", "s.around(6, r=.2)", "s.along([(0, 0, 0), (1, 0, 0)], n=5)", "s.scatter(on=ground, n=20)", "s.rivets(.05)", "s.lattice(lambda x, y, z: (0, 0, .1 * x))", "s.follow([(0, 0, 0), (1, 0, 0)])", "s.wrap(on=body)",
    "s.inset(.02, deep=.01, side=\"top\")", "s.extrude(.02, side=\"top\")", "s.grooves(every=.1, axis=\"z\")", "s.greeble(.1, side=\"top\")", "s.blend(solid.ball(.1), r=.02)", "s.offset(.01)", "s.trim(0, .25)", "s.fit(height=1.8)", "s.mirror(\"x\")", "s.dents(size=.05, share=.3)", "s.dents(at=(0, 0, .3), of=\"stone\", size=.08)", "s.ball((0, 0, .5), .1)", "s.limb([(0, 0, 0, .1), (0, 0, 1, .05)])", "s.meld(other)", "s.draw([(0, 0, .5), (.2, 0, .5)], wide=.02, high=.01)", "s.swell([(.06, .02, [(0, 0, .5), (.2, 0, .5)])])", "s.on((0, 0, 9), way=(0, 0, -1))", "s.strokes(.02, .01, .1)", "s.tufts(.02, .01, .2)", "s.flap([(0, 0, 0), (1, 0, 0), (1, 0, 1)], t=.01)", "s.soften([(0, 0, .5, .1)], by=.5)", "s.pull([((0, 0, .5), (0, 0, .6))])", "s.chips(n=12, size=.02)",
    "s.edit()", "e.pick(\"top\", \"lid\")", "e.extrude(\"top\", by=.1, name=\"neck\")", "e.inset(\"top\", .1, deep=.05)", "e.bevel(\"sharp\", .02, near=(.5, 0, .5))", "e.loop(near=(.5, .5, 0), at=.3)", "e.slice([-.2, .2], way=\"x\")", "e.bridge(\"x\", \"-x\")",
    "e.slide(\"top.rim\", way=\"down\", by=.1)", "e.move(\"top\", at=(0, 0, .1), soft=.5)", "e.flatten(\"top\")", "e.round(\"top\", r=.4)", "e.bend(\"all\", 30)", "e.twist(\"all\", 30)", "e.taper(\"all\", .5)", "e.dissolve(\"last.edges\")", "e.delete(\"top\")", "e.take(\"top\")", "e.fill(\"open\")",
    "e.merge(\"top\")", "e.weld(.001)", "e.crease(\"top.rim\")", "e.smooth(2)", "e.split(\"top\", n=3)", "e.mirror(\"x\")", "e.array(\"all\", 3, at=(1.2, 0, 0))", "e.add(solid.ball(.1), at=(0, 0, .6))", "e.inside(\"top\")", "e.mark(\"top\", \"lid\")", "e.list(\"top\")", "e.at(\"top\")",
    "far.impostor(a)", "far.cards(a)", "far.turning(a)", "far.whole(\"SM_Row_Far\", [(a, (0, 0, 0)), (a, (8, 0, 0), 90)])",
    "a.add(solid.box((.6, .4, .3)), \"Steel\")", "a.stages(\"damage\", clip=True)", "a.box((.6, .4, .3), at=(0, 0, .15), mat=\"Steel\")", "a.span((0, 0, 0), (.6, .4, .3), \"Steel\")", "a.sheet([(0, 0), (1, 0), (1, 1)], holes=[], t=.02, mat=\"Steel\")", "a.lathe([(0, 0), (.1, 0), (0, .2)], \"Steel\")", "a.tube([(0, 0, 0), (0, 0, 1)], r=.02, mat=\"Steel\")",
    "a.loft([[(0, 0, 0), (1, 0, 0), (0, 1, 0)], [(0, 0, 1), (1, 0, 1), (0, 1, 1)]], \"Steel\")", "a.bolt((0, 0, .1), r=.004)", "a.hull((.6, .4, .3), at=(0, 0, .15))", "a.ply(.4, .5, .012, \"Oak\", bend=lambda x, y: x * x)", "a.spill(\"Blood\", at=(0, 0, 1))", "a.used((0, 0, .5), r=.04)", "a.texture({\"Steel\": tex.like(\"steel\")})", "a.done(lods=[.5, .2])",
    "Asset(\"SM_Crate\")", "Figure(\"SK_Guard\")", "Rng(\"seed\")", "look(\"toon\", palette=\"autumn\")", "rr(1, .5, .1)", "rect(0, 0, 1, .5)", "arc(0, 0, .5, 0, 90)", "flat([(0, 0), (1, 0), (1, 1)], 0)", "xf(at=(0, 0, 1), rot=(0, 0, 90))", "x.point((1, 0, 0))", "x.then_after(xf(at=(0, 0, 1)))", "shatter(8)", "put(a, (0, 0, 0), yaw=90)", "render(\"crate\", of=\"SM_Crate\")", "effect(\"Orb\", \"orb\")", "material(\"Veil\", like=\"veil\")",
    "rng.uniform(0, 1)", "rng.gauss(0, 1)", "rng.randint(1, 6)", "rng.choice([1, 2, 3])", "math.atan2(y, x)", "math.pow(x, 2)", "math.copysign(1, x)", "math.hypot(x, y)", "vec.add((0, 0, 1), (1, 0, 0))", "vec.sub((0, 0, 1), (1, 0, 0))", "vec.mul((0, 0, 1), 2)", "vec.dot((0, 0, 1), (1, 0, 0))", "vec.cross((0, 0, 1), (1, 0, 0))", "vec.length((0, 0, 1))", "vec.norm((0, 0, 2))",
    "vec.lerp((0, 0, 0), (1, 0, 0), .5)", "path.spline([(0, 0, 0), (.5, .2, 0), (1, 0, 0)])", "path.arc(1, 0, 90)", "path.circle(.5)", "path.helix(r=.1, h=.5, turns=3)", "path.hang((0, 0, 1), (1, 0, 1), slack=.1)", "path.taut([(-.5, 0, 0), (0, 0, .3), (.5, 0, 0)], on=solid.ball(.2))", "path.even([(0, 0, 0), (1, 0, 0)], n=5)", "path.round([(0, 0, 0), (1, 0, 0), (1, 1, 0)], r=.1)", "path.length([(0, 0, 0), (1, 0, 0)])", "path.svg(\"M0 0L1 0L1 1Z\", size=.1)",
    "tex.like(\"wood\", kind=\"oak\")", "tex.layer(color=\"#8a6b4f\", rough=.6)", "tex.noise(\"fbm\", size=.1)", "tex.coat(\"#b8422e\", on=\"steel\")", "tex.margin(tex.axis(\"z\"))", "tex.edge(.004)", "tex.ramp(tex.axis(\"z\"), [\"#3a2a1e\", \"#c9a26b\"])", "tex.stamp((0, 0, .1), .05, \"star\")", "tex.ball((0, 0, .5), .2)", "tex.facing((0, 0, 1))", "tex.axis(\"z\")", "tex.toward((0, 0, 0), (0, 0, 1))", "tex.room((0, 0, 0), (1, 1, 1))", "tex.mark(\"low\")", "tex.part()",
    "tex.marks([(0, 0, .1), (.02, 0, .1)], \"ring\", size=.003)", "tex.strokes([(0, 0, .1), (.1, 0, .1)], wide=[0, .01, .004])", "tex.paint(tex.strokes(on=tex.facing((0, 0, 1)), wide=.01), [\"#8a3b20\", \"#a85a34\"])", "tex.between([((0, 0, 0), \"#3a2a1e\"), ((0, 0, 1), \"#c9a26b\")])", "tex.cause(\"edges\", much=.5)", "tex.joint(.01)", "mat.where(tex.cause(\"splash\"), thick=.001)", "tex.punch(tex.marks(along=[(0, 0, 0), (.1, 0, 0)], shape=\"cut\", turn=90), deep=.0002)", "tex.seen(\"photo:1\", [(400, 300), (600, 300), (500, 480)])", "tex.own(\"w/paint.npz\")",
    "tex.coat(\"#2f5d43\", on=\"rust\", by=[\"wet\", \"knocks\"])", "tex.margin(tex.stamp((0, 0, .1), .05, \"star\"), reach=.01)", "tex.runs(tex.stamp((0, 0, .1), .05, \"star\"))", "tex.round(30, .5)",
    "solid.pictures({\"front\": \"art/in/front.png\", \"right\": \"art/in/side.png\"}, height=1.8)", "s.over(\"front\").ball((300, 200, 0), 20)",
    "tex.decal(\"T_Blood\", \"blood\", like=\"splat\")", "tex.line([(0, 0, 0), (1, 0, 0)])", "tex.seam([(0, 0, 0), (1, 0, 0)])", "tex.stitch([(0, 0, 0), (1, 0, 0)])", "tex.inlay([(0, 0, 0), (1, 0, 0)], metal=\"gold\")", "tex.raised(wide=.01, by=.001)", "tex.sunk(wide=.01, by=.001)", "tex.min(tex.ao(), tex.edge(.004))", "tex.max(tex.ao(), tex.edge(.004))", "tex.body(f, skin=\"#c98f6d\")", "tex.suit(f)", "tex.tile(\"T_Brick\", tex.like(\"brick\"))",
    "tex.over(\"turf\", up=(.5, .8))", "tex.cover(\"Cliff\", \"mossy cliff\")", "tex.water(\"Water\", like=\"turquoise\")", "tex.adopt(\"art/in/rock.glb\")", "tex.picture(\"art/in/poster.png\", at=(0, 0, 1), size=.6)", "tex.hologram(\"#4fd8ff\")", "tex.adopted(\"art/in/rock.glb\", \"color\")", "tex.engrave(family=\"rose\")", "field.step(.4, .6)", "field.curve([(0, 0), (.5, .8), (1, 1)])", "field.wave(.1)", "field.pow(2)", "field.clamp(0, 1)",
    "f.take(\"neck_01\", keep=True)", "f.put(f.take(\"neck_01\", keep=True), rot=(0, 0, 38))", "f.change(\"head\", scale=1.4)", "kit.take(\"Oak_1\")", "kit.put(s, mat=\"Oak\")", "kit.change(\"Oak\", by=lambda s: s.bend(20))",
    "world.pieces(\"Keep\", \"castle\")", "k.build([\"##\", \"##\"], doors=[(0, 0, \"s\")])", "k.put(\"Wall\", (0, 0), side=\"s\")", "k.own(\"Shrine\", a, like=\"Wall\")", "k.shape(\"Wall\")", "k.spread()", "a.socket(\"Lamp\", (0, 0, 1))",
    "world.rock(2, \"boulder\")", "world.terrain(200, 40, \"valley\")", "world.ground(\"mud\", pressed=[{\"boot\": [(-1, 0), (1, 0)]}])", "world.tree(\"oak\", height=9)", "world.plant(\"grass\", n=20)", "world.ivy(on=s)", "world.wall(\"brick\", length=4, height=3)", "world.sign(\"BAR\")", "world.prop(\"barrel\")", "world.fish(\"shark\")", "world.shoal(\"sardine\", many=200)", "world.kit({\"Stone\": s})", "world.ruin(world.arch(), gone=.35)", "world.water(land)", "world.roads(world.terrain(120, 5, \"hills\", roads=[[(-50, 0), (50, 20)]]))", "world.place(land, eye=(0, -90), look=(20, 300))", "world.falls(40, 6)",
    "p.put(a, at=(30, 20))", "p.row([a, a], [(0, 0), (0, 80)])", "p.town([a], lamps=a, trees=a, signs=a)", "p.strew(a, n=100)", "p.mist((0, 0), r=12)", "p.sky(\"cumulus\", sun=(40, 25))", "p.rain(.8)",
    "room.build(\"Chair\", room.chair(\"medieval\"), at=(0, 0, 0, 90))", "room.whole(\"tavern\", size=(8, 6))", "room.chair(\"medieval\", \"chair\", size=(.48, .46, 1.06))", "room.floor(\"medieval\", size=(4, 3))", "room.ceiling(\"medieval\", size=(4, 3))", "room.kitchen(\"modern\", units=[\"base\", \"sink\", \"stove\"])",
    "room.goods(\"loaf\", \"cut\")", "room.stock(\"Grocer\", room.shelf(\"modern\", \"rack\"), \"grocer\", at=(0, 0, 0))", "solid.label((.23, .1), r=.037)", "tex.print(\"can\", words=[\"PEACHES\"], size=(.23, .1))", "tex.printed(\"poison\", size=(.05, .06))",
    "cave.natural(\"Grotto\", ways=[[(0, 0, 0), (2, 8, -.5), cave.room((0, 18, -1.5), 12)]])", "cave.mine(\"Pit\", seed=4)", "cave.dungeon(\"Keep\", plan=[\"#C..#\", \"#.D.#\", \"#E###\"])", "cave.room((0, 18, -1.5), 12, high=7, name=\"hall\")",
    "physics.drop(a, at=(0, 0, 3))", "physics.pile(a, 24, at=(0, 0, 0))", "physics.scatter(a, 12, at=(0, 0, 0), wide=2)", "physics.settle([a], push={a: (2, 0, 0)})", "physics.sim(\"Crate_Falls\")", "m.add(a, at=(0, 0, 2))", "m.ground(a)", "m.push(\"SM_A\", (1, 0, 0))", "m.blast((0, 0, 0), speed=9)", "m.thrust(\"SM_A\", (0, 0, 50))", "m.rope(\"SM_A\", (0, 0, 1), (0, 0, 3))",
    "m.hinge(\"SM_A\", at=(0, 0, 1), axis=\"y\", limits=(0, 90))", "m.slide(\"SM_A\", at=(0, 0, 1), axis=\"z\")", "m.ball(\"SM_A\", at=(0, 0, 1))", "m.weld(\"SM_A\", at=(0, 0, 1))",
    "folk.crowd(\"Village\", 50)", "folk.piece(\"short hair\", lambda f: f.hair(\"short\", \"white\"))", "folk.kind(\"smith\", like=\"man\")",
    "forge.sword(\"arming\", long=.9)", "forge.scabbard(forge.sword(\"arming\"))", "forge.boards((1, 2))", "forge.chest((.8, .5, .4))", "forge.fitting(\"scope\", on=\"rifle\")", "forge.nameplate(\"ACME\", wide=.08)", "forge.strap([(0, 0, 0), (.3, 0, 0)])", "forge.wire([(0, 0, .6), (.1, 0, .6)], on=s)", "forge.fasten(band, wood, \"nails\")", "forge.dial(.05, \"PSI\", scale=(0, 100, 10))", "forge.clock(.08, time=(10, 9))",
    "forge.blade(\"horn\", 1, bend=30)", "forge.moving(forge.bow(\"recurve\"))", "forge.hold(f, forge.axe(\"bearded\"))", "forge.grips(forge.axe(\"bearded\"))", "forge.paint(forge.axe(\"bearded\"), wear=.4)", "forge.rig(f, forge.bow(\"recurve\"))", "forge.robot(\"mech\")", "forge.insect(\"beetle\")", "forge.vehicle(\"car\")", "forge.rails([(0, 0, 0), (0, 20, 0)])", "forge.on_rails([(0, 0, 0), (0, 20, 0)], at=9)", "forge.gun(\"rifle\", fit=[\"scope\"])", "forge.shield(\"round\", wide=.8)",
    "f.rig(bones={\"tail\": 8}, hard=[\"Metal\"])", "f.skeleton(\"biped\", height=1.8)", "f.bone(\"lid\", \"root\", at=(0, 0, 1))", "f.socket(\"grip_r\", \"hand_r\")", "f.base(\"art/in/body.glb\")", "f.base(\"art/in/scan.glb\", bones=\"fit\")", "f.human(height=1.8, masc=1)", "f.beast(\"wolf\", height=.8)", "f.bird(\"crow\", height=.4)", "f.saddle(\"riding\")", "f.hair(\"short\", \"#4a3020\")", "f.groom(\"moustache\", \"brown\")", "f.cap(\"pelvis\", \"spine_02\", .12)", "f.egg(\"head\", .1)", "f.eye(\"spine_03:.9@70\", size=.05)",
    "f.maw(\"spine_03:.35@0\")", "f.mimic(at={\"mouth\": [(-.03, -.1, 1.55), (.03, -.1, 1.55)]})", "f.horn(\"temples\", \"horn\")", "f.crust(\"shoulders\")", "f.bandage(\"head\")", "f.skin(\"scar\", at=\"spine_03:.5@30\")", "f.stain(\"mud\", at=\"feet\")", "f.ink(\"skull\", at=\"back\")", "f.fat(\"belly\")", "f.face(\"smile\")", "f.hand(\"hand_l\", \"fist\")", "f.add(solid.ball(.05), \"Steel\", at=\"hand_r\")", "f.texture(tex.body(f))", "f.clip(\"Walk\", loop=True)", "f.at(\"spine_05@30\")", "f.weights(\"art/in/body.glb\")",
    "f.bones(\"Bone\", jaw=.1)", "f.chain(\"hand_r\")", "f.robot(\"mech\")", "f.serpent(\"viper\")", "f.row(\"tail\", [(0, .1, .9), (0, .6, .5)], r=(.05, .01), melt=.04)", "f.fish(\"trout\")", "f.insect(\"spider\")", "f.flag(\"Silk\", at=(0, 0, 3))", "f.vehicle(\"car\")", "f.gun(\"rifle\")", "f.armor(\"full\", \"Plate\")", "f.helmet(\"armet\", \"Plate\")", "f.plate(\"breastplate\", \"Plate\")", "f.hat(\"toque\", \"Felt\")", "f.shoes(\"ankle\", \"Boot\")", "f.gloves(\"fitted\", \"Glove\")", "f.wear(\"Wool\", [\"spine_03\", \"upperarm\"])", "f.line([\"spine_05@50\", \"spine_02@34\"])", "f.ring(\"spine_01\")", "f.seams(\"waist\")",
    "f.cord(\"Gold\", f.seams(\"waist\"))", "f.panel(\"Bodice\", \"White\", [\"spine_04@0\", \"spine_02@40\", \"spine_02@-40\"])", "f.strap([\"spine_05@50\", \"spine_01@-50\"], \"Leather\")", "f.done(tris=60000)", "f.moves(only=[\"go\", \"fight\"])",
    "c.walk(1.4)", "c.turn(90)", "c.key(.5, \"upperarm_l\", (0, 40, 0))", "c.keys(\"upperarm_l\", [(0, (0, 0, 0)), (1, (0, 40, 0))])", "c.pose(.5, {\"tail\": \"curl up 60\"}, at={\"leg_1_l\": (.3, -.6, .4)})", "c.pose(.5, {\"upperarm_l\": (0, 40, 0)})", "c.plant(weight=1)", "c.reach(\"hand_r\", (0, -.4, 1.2))", "c.aim(\"head\", (0, -2, 1.5))", "c.go(\"kneel\")", "c.scene({\"cup\": s})", "c.layer(\"Wave\", [\"clavicle_r\"])", "c.spring(\"head\")", "c.speed(1.5)", "c.trim(.2, .8)",
    "c.face(\"smile\", [(0, 0), (1, 1)])", "c.expect(\"hand_r\", still=True)", "c.robot(\"walk\")", "c.serpent(\"slide\")", "c.insect(\"walk\")", "c.strike(\"slash\")", "c.gesture(\"wave\")", "c.stance(\"fists\")", "c.express(\"joy\")", "c.say(\"Hold the gate!\")", "c.hears(\"Hold the gate!\", at=(0, -1.2, 1.6))", "c.capture(\"art/in/take.csv\")", "c.look(way=40)", "c.grip(\"hand_r\", \"cup\", start=.2)", "c.hand(\"hand_r\", \"fist\")", "c.cue(\"whoosh\", .3)", "c.exaggerate(1.3)", "c.copy(\"Guard\")", "c.then(\"Idle\")",
    "c.jerk(1, every=.3)", "c.blend(\"Walk\", \"Run\", .5)", "c.climb(\"ladder\")", "c.swim(\"crawl\")", "c.fly(\"hover\")", "c.bird(\"glide\", bank=20)", "c.stairs(6, rise=.17)", "c.idle(6)", "c.wield(\"aim\")", "c.crouch(.3)", "c.beat(.5)", "c.ragdoll(start=.5, push=(0, 1.5, 0))", "c.jump(high=.5, far=2)",
};
const size_t call_N_EXAMPLES = COUNT(call_EXAMPLES);

// ---- two things no sign joins
static const char *const SIGNS[][4] = {
    {"-", "solid", "solid", "one.cut(other)"}, {"+", "solid", "solid", "one.join(other), or one.add(other) where they do not touch"}, {"|", "solid", "solid", "one.join(other)"}, {"&", "solid", "solid", "one.keep(other)"}, {"*", "solid", "", "s.move(scale=2)"}, {"+", "Asset", "solid", "a.add(s, \"Steel\")"}, {"+", "solid", "tuple", "s.move(at=(0, 0, 1))"},
    {"-", "tuple", "tuple", "vec.sub(a, b)"}, {"*", "tuple", "", "vec.mul(a, 2)"}, {"*", "", "tuple", "vec.mul(a, 2)"}, {"/", "tuple", "", "vec.mul(a, 1 / 2)"}, {"compare", "field", "", "field.step(.5, .52): 0 below, 1 above"}, {"compare", "", "field", "field.step(.5, .52): 0 below, 1 above"}, {"*", "field", "layer", "tex.layer(.., mask=field)"}, {"*", "layer", "field", "tex.layer(.., mask=field)"},
    {"*", "material", "", "tex.like(..).add(tex.layer(.., mask=field))"}, {"+", "material", "", "tex.like(..).add(tex.layer(..))"}, {"+", "layer", "layer", "tex.mat(under, over)"}, {"|", "material", "", "tex.like(..).add(tex.layer(..))"}, {"+", "string", "int", "\"SM_\" + str(n), or \"SM_%d\" % n"}, {"+", "string", "float", "\"SM_\" + str(x), or \"SM_%s\" % x"},
    {"+", "dict", "dict", "a | b"}, {"/", "field", "field", "a field is divided by a number: field * 2"}, {"/", "int", "field", "field.pow(-1) is 1 / field, above 0"}, {"/", "float", "field", "field.pow(-1) is 1 / field, above 0"},
};

// ---- words for a kind that are none
/// `of`: the call, or how its message begins where that names no call.
#define OWN "bones of its own, f.bone(\"root\").bone(\"body\", \"root\", at=(0, 0, .3)), and flesh on them, f.egg(\"body\", .1), f.cap(\"root\", \"body\", .05)"
static const char *const KINDS[][3] = {
    {"things", "casks", "\"barrel\""}, {"things", "spiderweb", "\"web\""}, {"wall", "wallpaper", "\"papered\""}, {"wall", "paper", "\"papered\""}, {"beast", "spider", "f.insect(\"spider\")"}, {"beast", "insect", "f.insect(\"beetle\")"}, {"beast", "crab", "f.insect(\"crab\")"}, {"beast", "scorpion", "f.insect(\"scorpion\")"}, {"beast", "ant", "f.insect(\"ant\")"}, {"beast", "bee", "f.insect(\"bee\")"}, {"beast", "bird", OWN}, {"beast", "eagle", OWN}, {"beast", "crow", OWN}, {"beast", "fish", "f.fish(\"trout\")"}, {"beast", "shark", "f.fish(\"shark\")"}, {"beast", "snake", OWN}, {"beast", "skeleton", "f.human(), then f.bones(): a person's"}, {"human", "skeleton", "f.human(), then f.bones()"}, {"human", "undead", "f.human(), then f.bones()"}, {"beast", "whale", "f.fish(\"whale\")"}, {"beast", "dolphin", "f.fish(\"dolphin\")"}, {"beast", "octopus", "f.fish(\"octopus\")"}, {"beast", "hound", "\"dog\""}, {"beast", "bull", "\"ox\""}, {"beast", "buffalo", "\"ox\""}, {"beast", "bison", "\"ox\""}, {"beast", "calf", "\"cow\""}, {"beast", "lamb", "\"sheep\""}, {"beast", "hare", "\"rabbit\""}, {"beast", "bunny", "\"rabbit\""}, {"beast", "hog", "\"pig\""}, {"beast", "gorilla", "\"ape\""}, {"beast", "monkey", "\"ape\""}, {"beast", "toad", "\"frog\""}, {"beast", "tortoise", "\"turtle\""}, {"beast", "alligator", "\"crocodile\""}, {"beast", "mammoth", "\"elephant\""}, {"beast", "dromedary", "\"camel\""}, {"beast", "llama", "\"camel\""}, {"beast", "elk", "\"deer\""}, {"beast", "stag", "\"deer\""}, {"beast", "tiger", "\"lion\""}, {"beast", "panther", "\"cat\""}, {"beast", "pony", "\"horse\""}, {"beast", "donkey", "\"horse\""}, {"beast", "unicorn", "\"horse\""}, {"beast", "mouse", "\"rat\""}, {"beast", "dinosaur", "\"raptor\""}, {"beast", "drake", "\"dragon\""}, {"beast", "human", "f.human()"},
    {"solid.sweep", "circle", "\"round\""}, {"solid.sweep", "rect", "\"square\""}, {"solid.bolt", "allen", "\"socket\""}, {"solid.bolt", "hexagon", "\"hex\""},
    {"no noise", "perlin", "\"fbm\""}, {"no noise", "simplex", "\"fbm\""}, {"no noise", "voronoi", "\"cells\""}, {"no noise", "worley", "\"cells\""}, {"no noise", "turbulence", "\"ridge\""}, {"no noise", "clouds", "\"fbm\""}, {"no sky", "sunset", "\"dusk\""}, {"no sky", "sunrise", "\"dawn\""}, {"no sky", "cloudy", "\"cumulus\", or \"overcast\""}, {"p.sky", "sunset", "\"dusk\""}, {"p.sky", "fog", "air=\"misty\", or \"valley\" where it lies low"}, {"no light", "sunny", "\"day\""}, {"tone", "filmic", "\"agx\", or \"aces\""}, {"camera", "iso", "{\"turn\": 45, \"tilt\": 35, \"flat\": True}"}, {"camera", "perspective", "{\"turn\": 30, \"tilt\": 15}"},
    {"world.wall", "stone", "\"rubble\", or \"ashlar\" for cut blocks"}, {"world.wall", "wood", "\"planks\", or \"timber\" for a frame"}, {"world.floor", "wood", "\"planks\""}, {"world.floor", "stone", "\"flagstone\""}, {"world.fence", "wood", "\"picket\", or \"rail\""}, {"world.house", "wood", "\"timber\""}, {"world.terrain", "flat", "world.terrain(200, 2, \"hills\"): flat but for 2 m"}, {"world.terrain", "plains", "world.terrain(200, 6, \"hills\")"},
    {"world.terrain", "desert", "\"dunes\""}, {"world.terrain", "mountain", "\"mountains\""}, {"world.plant", "rose", "\"flowers\""}, {"world.plant", "bush", "world.tree(\"bush\")"}, {"world.plant", "tree", "world.tree(\"oak\")"}, {"world.plant", "ivy", "world.ivy(on=s)"}, {"world.prop", "vase", "world.prop(\"pot\", style=\"vase\")"}, {"world.prop", "table", "room.table(\"medieval\")"}, {"world.prop", "chair", "room.chair(\"medieval\")"},
    {"wall", "wood", "\"timber\", or \"panelled\""}, {"floor", "wood", "\"planks\""}, {"floor", "stone", "\"flagstone\""}, {"door", "wooden", "\"plank\""}, {"door", "wood", "\"plank\""}, {"human", "woman", "f.human(masc=0)"}, {"human", "female", "f.human(masc=0)"}, {"human", "man", "f.human(masc=1)"}, {"human", "male", "f.human(masc=1)"}, {"skin", "tattoo", "f.ink(\"skull\", at=\"back\")"},
    {"stain", "shirt", "\"chest\": clothes over a place take it too"}, {"stain", "clothes", "\"chest\": clothes over a place take it too"}, {"hat", "fedora", "\"brimmed\""}, {"go", "sleep", "\"lie\""}, {"go", "crouch", "c.crouch(.3)"}, {"go", "lay", "\"lie\""}, {"swim", "freestyle", "\"crawl\""}, {"swim", "breaststroke", "\"breast\""}, {"fly", "up", "\"take_off\""}, {"express", "happy", "\"joy\""}, {"express", "angry", "\"anger\""},
    {"fall", "forward", "\"front\""}, {"fall", "backward", "\"back\""}, {"block", "up", "\"high\""}, {"dodge", "jump", "\"hop\""}, {"stance", "gun", "\"rifle\", or \"pistol\""}, {"stance", "combat", "\"fists\", or \"sword\""}, {"walk", "gun", "\"aim\""}, {"climb", "wall", "\"mantle\", or \"cliff\""}, {"climb", "ledge", "\"mantle\""}, {"strike", "slice", "\"slash\""}, {"strike", "stab", "\"thrust\""}, {"gun", "ak47", "\"rifle\""}, {"robot", "tank", "forge.vehicle(\"tank\")"},
    {"tex.over", "lawn", "\"turf\""}, {"tex.over", "grass", "\"turf\""},
    {"no kind of shoe", "sneaker", "\"shoe\""}, {"no piece of armour", "plate", "\"full\""}, {"no piece of armour", "chest", "\"breastplate\""}, {"no piece of armour", "chestplate", "\"breastplate\""}, {"no piece of armour", "shoulder", "\"pauldron\""}, {"no piece of armour", "shoulders", "\"pauldron\""}, {"no piece of armour", "helmet", "f.helmet(\"armet\", \"Plate\")"}, {"no piece of armour", "boots", "\"sabaton\""}, {"no piece of armour", "gloves", "\"gauntlet\""}, {"no kind of helmet", "knight", "\"armet\""}, {"no kind of vehicle", "van", "\"truck\""}, {"no kind of vehicle", "boat", "\"rowboat\""},
    {"skeleton", "human", "\"biped\""}, {"skeleton", "humanoid", "\"biped\""},
};

// ---- bones by other names
/// `both`: there is one on each side, with _l and _r after its name.
static const struct { const char *said, *is; bool both; } BONES[] = {
    {"hand", "hand", true}, {"palm", "hand", true}, {"wrist", "hand", true}, {"fist", "hand", true}, {"elbow", "lowerarm", true}, {"forearm", "lowerarm", true}, {"fore_arm", "lowerarm", true}, {"lower_arm", "lowerarm", true}, {"arm", "upperarm", true}, {"upper_arm", "upperarm", true}, {"shoulder", "upperarm", true}, {"biceps", "upperarm", true},
    {"leg", "thigh", true}, {"upper_leg", "thigh", true}, {"upperleg", "thigh", true}, {"knee", "calf", true}, {"shin", "calf", true}, {"lower_leg", "calf", true}, {"lowerleg", "calf", true}, {"foot", "foot", true}, {"ankle", "foot", true}, {"heel", "foot", true}, {"toe", "ball", true}, {"toes", "ball", true}, {"collar", "clavicle", true}, {"collarbone", "clavicle", true},
    {"thumb", "thumb_01", true}, {"upperarm", "upperarm", true}, {"lowerarm", "lowerarm", true}, {"thigh", "thigh", true}, {"calf", "calf", true}, {"clavicle", "clavicle", true}, {"arms", "upperarm", true}, {"legs", "thigh", true}, {"hands", "hand", true}, {"feet", "foot", true},
    {"chest", "spine_04", false}, {"torso", "spine_03", false}, {"body", "spine_03", false}, {"spine", "spine_03", false}, {"back", "spine_04", false}, {"belly", "spine_02", false}, {"stomach", "spine_02", false}, {"abdomen", "spine_02", false}, {"waist", "spine_01", false}, {"hips", "pelvis", false}, {"hip", "pelvis", false}, {"neck", "neck_01", false}, {"skull", "head", false}, {"face", "head", false},
};
/// "left hand", "hand.R", "l_foot": the name without its side, and the side or 0.
static char sided(Star *s, Text name, Text *out) {
    static const struct { const char *of; char is; bool first; } SIDES[] = {{"left_", 'l', true}, {"right_", 'r', true}, {"l_", 'l', true}, {"r_", 'r', true}, {"_left", 'l', false}, {"_right", 'r', false}, {"_l", 'l', false}, {"_r", 'r', false}};
    Text t = star_lower(s, name); char *p = star_room(s, t.n + 1);
    for (size_t i = 0; i < t.n; i++) p[i] = t.p[i] == ' ' || t.p[i] == '.' || t.p[i] == '-' ? '_' : t.p[i];
    t.p = p;
    for (size_t i = 0; i < COUNT(SIDES); i++) {
        const size_t n = strlen(SIDES[i].of);
        if (t.n <= n || memcmp(SIDES[i].first ? t.p : t.p + t.n - n, SIDES[i].of, n)) continue;
        *out = SIDES[i].first ? (Text){t.p + n, t.n - n} : (Text){t.p, t.n - n};
        return SIDES[i].is;
    }
    *out = t;
    return 0;
}
/// What to write for a bone no body has: `hand_r` for right_hand. Empty: nobody knows.
static Text bone_meant(Star *s, Text name) {
    Text plain; const char side = sided(s, name, &plain);
    for (size_t i = 0; i < COUNT(BONES); i++) if (recipe_is(plain, BONES[i].said)) {
        const char *is = BONES[i].is;
        return recipe_words(!BONES[i].both ? call_say(s, "\"%s\"", is) : side ? call_say(s, "\"%s_%c\"", is, side) : call_say(s, "\"%s_l\" or \"%s_r\"", is, is));
    }
    return (Text){0};
}
typedef struct { Star *s; const RFigureRecipe *f; CallWrong *wrong; } Looked;
/// Whether a body of the usual bones has it; where it surely has not, that is told before anything is built. `place`: "hand_r+0,0,.1", "spine_03:.5@30".
static bool has_bone(const Looked *l, Text place, RSpan at) {
    Star *s = l->s; Text name = {place.p, 0};
    while (name.n < place.n && !strchr("+:@!", place.p[name.n])) name.n++;
    while (name.n && name.p[name.n - 1] == ' ') name.n--;
    for (size_t i = 0; i < l->f->bones.n; i++) if (recipe_alike(l->f->bones.p[i].name, name)) return true;
    if (begins(name, "grip_")) { *l->wrong = (CallWrong){at, SAY("no socket named %.*s", TX(name)), {true, SAY("f.socket(\"%.*s\", \"hand_%s\") first, or at=\"hand_%s\"", TX(name), name.p[name.n - 1] == 'l' ? "l" : "r", name.p[name.n - 1] == 'l' ? "l" : "r")}}; return false; }
    const Text is = bone_meant(s, name);
    if (!is.n) return true;                                             // what only the build knows: a chain's, a visor's, a twist's
    *l->wrong = (CallWrong){at, SAY("no bone named %.*s", TX(name)), {true, SAY("use %.*s", TX(is))}};
    return false;
}
bool call_bones_there(Star *s, CallWrong *wrong) {
    const RFigureRecipes *all = &store(s)->recipe.figures;
    for (size_t i = 0; i < all->n; i++) {
        const RFigureRecipe *f = &all->p[i]; bool usual = false;
        for (size_t k = 0; k < f->bones.n; k++) usual |= recipe_is(f->bones.p[k].name, "upperarm_l");
        if (!usual || f->base || f->beast) continue;
        const Looked l = {s, f, wrong};
        for (size_t k = 0; k < f->bones.n; k++) if (f->bones.p[k].parent.is && !has_bone(&l, f->bones.p[k].parent.v, f->bones.p[k].span)) return false;
        for (size_t k = 0; k < f->lumps.n; k++) {
            const RLumpRecipe *o = &f->lumps.p[k];
            if ((o->bone.is && !has_bone(&l, o->bone.v, o->span)) || (o->a.is == SPOT_ON && !has_bone(&l, o->a.on, o->span)) || (o->b && o->b->is == SPOT_ON && !has_bone(&l, o->b->on, o->span))) return false;
        }
        for (size_t k = 0; k < f->parts.n; k++) {
            const RWorn *o = &f->parts.p[k];
            if (o->bone.is && !recipe_is(o->bone.v, "body") && !recipe_is(o->bone.v, "auto") && !has_bone(&l, o->bone.v, o->part.span)) return false;
            if (o->on && o->on->is == SPOT_ON && !has_bone(&l, o->on->on, o->part.span)) return false;
        }
        // Clothes name whole kinds: "upperarm" is both of them.
        for (size_t k = 0; k < f->clothes.n; k++) for (size_t j = 0; j < f->clothes.p[k].bones.n; j++) {
            Text n = f->clothes.p[k].bones.p[j], plain; bool is = false;
            for (size_t b = 0; b < n.n; b++) if (strchr("+:@", n.p[b])) n.n = b;
            for (size_t b = 0; b < f->bones.n; b++) is |= f->bones.p[b].name.n >= n.n && !memcmp(f->bones.p[b].name.p, n.p, n.n);
            if (is) continue;
            sided(s, n, &plain);
            for (size_t b = 0; b < COUNT(BONES); b++) if (recipe_is(plain, BONES[b].said)) {
                *wrong = (CallWrong){f->clothes.p[k].span, SAY("no bone named %.*s", TX(n)), {true, recipe_is(plain, "arms") ? T("use \"upperarm\", \"lowerarm\"") : recipe_is(plain, "legs") ? T("use \"thigh\", \"calf\"") : SAY("use \"%s\"", BONES[b].is)}};
                return false;
            }
        }
        for (size_t k = 0; k < f->clips.n; k++) for (size_t j = 0; j < f->clips.p[k].acts.n; j++) {
            const RAct *o = &f->clips.p[k].acts.p[j].a; const RSpan at = f->clips.p[k].acts.p[j].b.a; const RTexts *more = NULL; Text one = {0};
            switch (o->is) {
                case ACT_KEY: one = o->key.bone; break;
                case ACT_REACH: one = o->reach.bone; break;
                case ACT_AIM: one = o->aim.bone; break;
                case ACT_SPRING: one = o->spring.bone; break;
                case ACT_PLANT: more = &o->plant.bones; break;
                case ACT_LAYER: more = &o->layer.bones; break;
                default: break;
            }
            if (one.n && !has_bone(&l, one, at)) return false;
            for (size_t n = 0; more && n < more->n; n++) if (!has_bone(&l, more->p[n], at)) return false;
        }
    }
    return true;
}

// ---- reading what was told
/// What stands in the `one`th pair of ticks, from 0; empty where there is none.
static Text ticked(Text t, size_t one) {
    for (size_t k = 0;; k++) {
        const char *a = t.n ? memchr(t.p, '`', t.n) : NULL;
        if (!a) return (Text){0};
        t = from(t, a + 1);
        const char *b = t.n ? memchr(t.p, '`', t.n) : NULL;
        if (!b) return (Text){0};
        if (k == one) return (Text){t.p, (size_t)(b - t.p)};
        t = from(t, b + 1);
    }
}
/// "solid.cyl", of "solid.cyl() needs `h`" and the like; empty where it begins with no call.
static Text called(Text t) {
    size_t n = 0;
    while (n < t.n && (in_name(t.p[n]) || t.p[n] == '.')) n++;
    return n && n + 1 < t.n && t.p[n] == '(' ? (Text){t.p, n} : (Text){0};
}
static Text tail(Text t) { for (size_t i = t.n; i-- > 0;) if (t.p[i] == '.') return from(t, t.p + i + 1); return t; }
static bool listed_in(const char *all, Text name) {
    const char *end = name.p + name.n;
    for (const char *p = all; *p;) { const size_t n = strcspn(p, " "); if (n == (size_t)(end - name.p) && !memcmp(p, name.p, n)) return true; p += n; p += strspn(p, " "); }
    return false;
}
/// Whether "it takes a, b, c" has it.
static bool takes(Text list, const char *name, size_t n) {
    for (size_t i = 0; i < list.n;) {
        size_t k = 0;
        while (i + k < list.n && list.p[i + k] != ',') k++;
        if (k == n && !memcmp(list.p + i, name, n)) return true;
        i += k + 1;
        while (i < list.n && list.p[i] == ' ') i++;
    }
    return false;
}
static void fix(CallWrong *o, Text t) { o->fix = (RTextOpt){true, t}; }
/// The message up to there, and a guess after it as the binder words one: who prints it leaves the fix out then.
static void guess(Star *s, CallWrong *o, size_t keep, const char *name, size_t n) {
    o->message = SAY("%.*s; did you mean `%.*s`?", (int)keep, o->message.p, (int)n, name);
    fix(o, SAY("use `%.*s`", (int)n, name));
}

/// An option that is none.
static bool option(Star *s, CallWrong *o) {
    Text m = o->message, call = called(m), name, list = {0}; const char *p; size_t keep = m.n;
    if ((p = seek(m, " has no option `"))) {
        if (!call.n) call = (Text){m.p, (size_t)(p - m.p)};             // "camera has no option"
        name = ticked(from(m, p), 0);
        if ((p = seek(m, "; it takes "))) { list = from(m, p + 11); if ((p = seek(list, ";"))) list.n = (size_t)(p - list.p); keep = (size_t)(list.p + list.n - m.p); }
        else if ((p = seek(m, "; did you mean "))) keep = (size_t)(p - m.p);
    }
    else return false;
    for (int own = 1; own >= 0; own--) for (size_t i = 0; i < COUNT(OTHERS); i++) {
        const Other *x = &OTHERS[i];
        if ((own ? !*x->of || !(recipe_is(call, x->of) || recipe_is(tail(call), x->of)) : *x->of) || !recipe_is(name, x->option)) continue;
        if (x->say && (!*x->is || !list.n || takes(list, x->is, strlen(x->is)))) { o->message.n = keep; fix(o, recipe_words(x->say)); return true; }
        if (x->say) continue;
        for (const char *w = x->is; *w; w += strspn(w, " ")) { const size_t n = strcspn(w, " "); if (takes(list, w, n) && !recipe_is(name, w)) { guess(s, o, keep, w, n); return true; } w += n; }
    }
    // Of one letter any other is near: `m` for `d`.
    if ((p = seek(m, "; did you mean `"))) { Text near = ticked(from(m, p), 0); if (near.n == 1 && name.n && (near.p[0] | 32) != (name.p[0] | 32) && !listed_in("radius diameter", name)) { o->message.n = keep; return true; } }
    return false;
}

/// Where on its line the call begins that is wrong: `solid.` of `solid.cone(`, up to what is asked of it.
static Text line_of(Text source, uint32_t line, uint32_t col) {
    const char *p = source.p, *end = source.p + source.n;
    for (uint32_t i = 1; line && i < line; i++) { const char *nl = p < end ? memchr(p, '\n', (size_t)(end - p)) : NULL; if (!nl) return (Text){0}; p = nl + 1; }
    if (!line || p >= end) return (Text){0};
    for (uint32_t i = 1; i < col && p < end && *p != '\n'; i++) do p++; while (p < end && ((uint8_t)*p & 0xc0) == 0x80);
    return from(source, p);
}
/// `name(` or `name` after a dot, from there on: what stands before its dot, "" for nothing and ")" for a call. False: it is not said there.
static bool before_dot(Text at, Text name, Text *out) {
    for (const char *p = at.p, *end = at.p + at.n; name.n && p < end && (p = memmem(p, (size_t)(end - p), name.p, name.n)); p++) {
        const char *to = p + name.n;
        if ((to < end && in_name(*to)) || (p > at.p && in_name(p[-1]))) continue;
        if (p == at.p || p[-1] != '.') { *out = (Text){0}; return true; }
        const char *q = p - 1;
        while (q > at.p && in_name(q[-1])) q--;
        *out = q < p - 1 ? (Text){q, (size_t)(p - 1 - q)} : (Text){")", 1};
        return true;
    }
    return false;
}
/// What a name in the recipe stands for, by what it was last given: one of the letters of the examples. 0: who knows.
static char stands_for(Text source, Text name) {
    static const struct { const char *made; char is; } BY[] = {{".edit(", 'e'}, {"Asset(", 'a'}, {".clip(", 'c'}, {"Figure(", 'f'}, {"physics.sim(", 'm'}, {"world.place(", 'p'}, {"Rng(", 'r'}, {"xf(", 'x'}, {"tex.", 't'}, {"solid.", 's'}, {"cloth.", 's'}, {"world.", 'k'}, {"forge.", 'k'}, {"room.", 'k'}};
    char is = 0;
    for (const char *p = source.p, *end = source.p + source.n; name.n && p < end && (p = memmem(p, (size_t)(end - p), name.p, name.n)); p++) {
        const char *q = p + name.n, *nl;
        if ((p > source.p && (in_name(p[-1]) || p[-1] == '.')) || (q < end && in_name(*q))) continue;
        while (q < end && *q == ' ') q++;
        if (q + 1 >= end || *q != '=' || q[1] == '=') continue;
        nl = memchr(q, '\n', (size_t)(end - q));
        const Text value = {q, (size_t)((nl ? nl : end) - q)};
        for (size_t i = 0; i < COUNT(BY); i++) if (seek(value, BY[i].made)) { is = BY[i].is; break; }
    }
    return is;
}
/// The call written whole. `call`: as the message has it, with its space or without.
static const char *example(Text source, Text at, Text call) {
    const char *only = NULL; size_t many = 0; Text name = tail(call), who = {0};
    for (size_t i = 0; i < call_N_EXAMPLES; i++) {
        const char *e = call_EXAMPLES[i]; const Text its = {e, strcspn(e, "(")};
        if (call.n > name.n ? recipe_alike(its, call) : recipe_alike(tail(its), name)) { only = e; many++; }
    }
    if (many == 1 && call.n > name.n) return only;
    if (!many || !before_dot(at, name, &who)) return many == 1 ? only : NULL;
    char is = who.n == 1 && *who.p == ')' ? 0 : stands_for(source, who); bool found = false;
    for (size_t i = 0; i < call_N_EXAMPLES; i++) {
        const char *e = call_EXAMPLES[i]; const Text its = {e, strcspn(e, "(")}, of = {e, its.n > tail(its).n ? its.n - tail(its).n - 1 : 0};
        if (!recipe_alike(tail(its), name)) continue;
        if (of.n == who.n && (!who.n || recipe_alike(of, who)) && of.n != 1) return e;                                            // solid.box( is solid.box(
        if (is && of.n && ((of.n == 1 && *of.p == is) || (is == 'r' && recipe_is(of, "rng")) || (is == 't' && recipe_is(of, "field")))) { only = e; found = true; }
    }
    return found || many == 1 ? only : NULL;
}
/// The number that begins there. False: none does.
static bool number(Text t, double *out) {
    char room[32]; size_t n = 0;
    while (n < t.n && n < sizeof room - 1 && ((t.p[n] >= '0' && t.p[n] <= '9') || t.p[n] == '.' || t.p[n] == '-' || t.p[n] == 'e')) { room[n] = t.p[n]; n++; }
    if (n > 1 && room[n - 1] == '.') n--;
    room[n] = 0;
    char *end = room; *out = strtod(room, &end);
    return n && end == room + n;
}
/// "from .02 to 2, not 90": what was meant in centimetres or in hundredths, where that lies between.
static bool meant(Star *s, CallWrong *o) {
    Text m = o->message; const char *p, *q; double lo = 0., hi, had;
    if (!((p = seek(m, ", not ")) && number(from(m, p + 6), &had)) && !((p = seek(m, ", is ")) && number(from(m, p + 5), &had)) && !((p = seek(m, "is in metres: ")) && number(from(m, p + 14), &had))) return false;
    if ((q = seek(m, " from ")) && q < p && !number(from(m, q + 6), &lo)) return false;
    if (!q && !seek(m, "metres")) return false;
    const bool person = seek(m, "is not a height") != NULL;
    if (person) hi = 3.; else { while (q && (q = seek(from(m, q), " to ")) && !number(from(m, q + 4), &hi)) q++; if (!q && !((q = seek(m, " up to ")) && number(from(m, q + 7), &hi))) return false; }
    if (!(had > hi) || !(had / 100. >= lo && had / 100. <= hi) || seek(m, "whole number") || seek(m, "triangles") || seek(m, "pixels") || lo < 0.) return false;
    const bool share = lo == 0. && hi <= 2. && !seek(m, "metres"), either = !share && hi >= 0.9 && hi <= 2. && !seek(m, "metres");
    if (share && had < 10.) return false;                               // 5 of 1 may be anything
    if (either) { fix(o, SAY("%g cm is %g, and so is %g %%", had, had / 100., had)); return true; }
    fix(o, share ? SAY("%g %% is %g", had, had / 100.) : SAY("%g cm is %g", had, had / 100.));
    return true;
}
/// The last that is called of `f.clip("A").ragdoll(..)`: `ragdoll`, or with its space where there is one.
static Text last_call(Text t) {
    Text call = {0}; size_t from_ = 0, deep = 0; char in = 0;
    for (size_t i = 0; i < t.n && t.p[i] != '\n'; i++) {
        const char c = t.p[i];
        if (in) { if (c == '\\') i++; else if (c == in) in = 0; continue; }
        if (c == '"' || c == '\'') in = c;
        else if (strchr("([{", c)) { if (!deep++ && c == '(' && i > from_) call = (Text){t.p + from_, i - from_}; }
        else if (strchr(")]}", c)) { if (!deep) break; if (!--deep) from_ = i + 1; }
        else if (!deep && !in_name(c) && c != '.') break;
    }
    return call.n && *call.p == '.' ? (Text){call.p + 1, call.n - 1} : call;
}
void call_shown(Star *s, Text source, CallWrong *o) {
    Text m = o->message, call = called(m); const char *p; Text at = line_of(source, o->at.line, o->at.col);
    // Three numbers and three are six: `+` joins two tuples.
    if ((p = seek(m, " should have 3 numbers, has 6: `"))) { fix(o, T("+ joins two tuples; vec.add(a, b) adds them")); return; }
    if ((p = seek(m, "rot` should be a list or tuple, not int `")) || (p = seek(m, "rot should be a list or tuple, not int `")) || (p = seek(m, "rot` should be a list or tuple, not float `")) || (p = seek(m, "rot should be a list or tuple, not float `"))) {
        Text n = ticked(from(m, p + 4), 0);
        fix(o, SAY("rot=(0, 0, %.*s): degrees about x, y and z", TX(n)));
        return;
    }
    if (seek(m, " places should be places (x, y, z), not `(") && seek(source, "seen=")) { fix(o, T("after cut(), join() or keep() a clay's places are metres, (x, y, z); to stay in the picture's pixels: c.meld(body, keep=True), or cut=True")); return; }
    if (meant(s, o)) return;
    if (begins(m, "no ready material \"#")) { const char *a = seek(m, "\""), *b = seek(from(m, a + 1), "\""); if (b) { fix(o, SAY("tex.layer(color=%.*s, rough=.6)", (int)(b + 1 - a), a)); return; } }
    if ((p = seek(m, " only bones the recipe made, not "))) { Text n = from(m, p + 33); const char *to = memchr(n.p, ';', n.n); if (to) n.n = (size_t)(to - n.p); n = bone_meant(s, n); if (n.n) fix(o, SAY("use %.*s", TX(n))); return; }
    if (seek(m, "`style` is one of medieval, ")) { const Text n = tail(call); fix(o, SAY("the style comes first: room.%.*s(\"medieval\")", TX(n))); return; }
    if (seek(m, "not {\"point\"")) { fix(o, T("{\"ball\": [0, 0, 1], \"power\": 100}")); return; }
    if (begins(m, "camera[0] should be a dict")) { fix(o, T("camera={\"from\": (1, -2, 1), \"to\": (0, 0, .5)}")); return; }
    if (seek(m, "] is one place") || seek(m, ") is one place")) { fix(o, T("a list of paths: [[(0, 0), (10, 10)]]")); return; }
    if (seek(m, "hole should be a list or tuple")) { fix(o, T("holes=[[(.1, .1), (.2, .1), (.2, .2)]]: a list of outlines")); return; }
    if ((p = seek(m, " an asset or its name, not solid"))) { fix(o, T("a = Asset(\"SM_Crate\"); a.add(solid, \"Pine\"); a.done(), then a")); return; }
    if ((p = seek(m, " should be a solid, such as solid.box((1, 1, 1)), not Asset"))) { fix(o, T("the solid that was added to it")); return; }
    if ((p = seek(m, " should be a solid, such as solid.box((1, 1, 1)), not list"))) { fix(o, T("one solid of them: first.join(second)")); return; }
    if (begins(m, "Missing parameter `") && (p = seek(m, " for call to `"))) call = ticked(from(m, p), 0);
    else if (begins(m, "Found ") && (p = seek(m, " for call to "))) call = from(m, p + 13);
    else if (begins(m, "Type of parameter `")) { size_t n = 0; while (n < at.n && (in_name(at.p[n]) || at.p[n] == '.')) n++; call = (Text){at.p, n}; }
    else if (!call.n || !(seek(m, "() needs ") || seek(m, " needs `") || seek(m, " should be a list or tuple") || seek(m, " should have ") || seek(m, " should be a number, ") || seek(m, " should be text, ") || seek(m, "` twice") || seek(m, "() takes at most ") || seek(m, " needs three points") || seek(m, " needs two ") || seek(m, " two points or more") || seek(m, " two places or more") || seek(m, " three places or more") || seek(m, "`fn`: ") || (m.n > 20 && !memcmp(m.p + m.n - 20, "should be above zero", 20)) || seek(m, "() has (seconds, "))) {
        // "at should be a list": of the one call there.
        if (call.n || !(seek(m, " should be a list or tuple") || seek(m, " should have "))) return;
        call = last_call(at);
    }
    if (seek(m, "such as ") || seek(m, "mat=\"")) return;
    const char *e = example(source, at, call);
    if (e) fix(o, SAY("such as %s", e));
}

bool call_advised(Star *s, Text source, CallWrong *o) {
    Text m = o->message; const char *p;
    if (option(s, o)) return true;
    if (begins(m, "Your Starlark dialect must enable f-strings")) { o->message = T("there are no f-strings"); fix(o, T("\"SM_%s_%d\" % (name, n), or \"SM_\" + str(n)")); return true; }
    if (begins(m, "Operation `") && (p = seek(m, "` not supported for types `"))) {
        const Text sign = ticked(m, 0), a = ticked(m, 1), b = ticked(m, 2);
        for (size_t i = 0; i < COUNT(SIGNS); i++) if (recipe_is(sign, SIGNS[i][0]) && (!*SIGNS[i][1] || recipe_is(a, SIGNS[i][1])) && (!*SIGNS[i][2] || recipe_is(b, SIGNS[i][2]))) { fix(o, recipe_words(SIGNS[i][3])); return true; }
        return false;
    }
    const bool attr = begins(m, "Object of type `") && seek(m, "` has no attribute `"), alone = begins(m, "Variable `") && seek(m, "` not found");
    if (attr || alone) {
        Text of = attr ? ticked(m, 0) : T(""), name = ticked(m, attr ? 1 : 0), who = {0}; size_t keep = (size_t)(name.p + name.n + 1 - m.p);
        const CallNames *space = NULL;
        if (alone) keep = (size_t)(seek(m, "` not found") + 11 - m.p);
        if (recipe_is(of, "namespace")) {
            if (!before_dot(line_of(source, o->at.line, o->at.col), name, &who)) return false;
            for (size_t i = 0; i < call_N_SPACES; i++) if (recipe_is(who, call_SPACES[i].name)) space = &call_SPACES[i];
            if (!space) return false;
            of = SAY("%s.", space->name);
        }
        for (size_t i = 0; i < COUNT(NAMES); i++) if (recipe_is(of, NAMES[i][0]) && recipe_is(name, NAMES[i][1])) { o->message.n = keep; fix(o, recipe_words(NAMES[i][2])); return true; }
        if (space && recipe_is(of, "tex.")) for (size_t i = 0; i < call_PAINTS.n; i++) if (recipe_is(name, call_PAINTS.of[i])) { o->message.n = keep; fix(o, SAY("tex.like(\"%.*s\")", TX(name))); return true; }
        // What another space has is told by its name there; with that not so either, what this one has.
        if (space && !seek(m, "did you mean")) {
            const CallInstead i = call_instead(s, m);
            if (!i.fix.is) { const Text all = call_listed(s, space->of, space->n); o->message = SAY("%.*s; %s has %.*s", (int)keep, m.p, space->name, TX(all)); return true; }
        }
        return false;
    }
    // A word that is no kind, where the words there are were told: which of them is meant.
    const Text call = called(m);
    for (size_t i = 0; i < COUNT(KINDS); i++) {
        const bool here = call.n ? recipe_is(call, KINDS[i][0]) || recipe_is(tail(call), KINDS[i][0]) : begins(m, KINDS[i][0]);
        if (!here || !seek(m, call_say(s, "\"%s\"", KINDS[i][1]))) continue;
        if ((p = seek(m, "; did you mean "))) { const char *to = seek(from(m, p), "?"); if (to) o->message = SAY("%.*s%.*s", (int)(p - m.p), m.p, TX(from(m, to + 1))); }
        fix(o, *KINDS[i][2] == '"' ? SAY("use %s", KINDS[i][2]) : recipe_words(KINDS[i][2]));
        return true;
    }
    return false;
}
