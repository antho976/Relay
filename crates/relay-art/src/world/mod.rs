//! What a world is full of, each grown from a few knobs and a seed: rocks and cliffs (`rock`), land
//! worn by water (`land`), trees, bushes, grass, ferns, ivy and roots (`tree`, `plant`), and the kit
//! pieces of buildings with the things that stand in them (`kit`). `star_world` is how a recipe asks.
//!
//! One that is thinner far away grows anew for each distance ([`Grown::level`]): a tree with every
//! third leaf, larger, is still a tree, where one with its triangles taken away is a heap of them.

/// `art_spec("generators")`.
pub const GENERATORS: &str = r##"One call each, seeded: the same seed is the same thing, the next seed its brother. All stand on z = 0. A thing of several
materials is a kit: a.add(kit, at, rot, mats={"Bark": "OakBark"}) adds every part under its material's name; kit.solid("Wood") is one part.

world.rock(size, kind="crag", seed, rough=.5)   boulder crag layered slab pebble cliff; size its longest side or (x, y, z). Paint it:
  a.texture({"Rock": tex.like("limestone", moss=.3)}) bakes the fine stone into its 6,000 triangles
world.terrain(size, height, kind="mountains", seed, erode=1, plan, pads=[(x, y, r)], name)   mountains hills valley canyon island volcano
  dunes, cut by its own rivers. pads: level places to build on. plan: lambda u, v: 0 to 1, or rows, where it should be high.
  name="Vale": export also writes Vale_Height.png (16 bits) and masks Rock Soil Flow Grass for Unreal's Landscape, whose scale and
  place are in the answer; ue_model {art, landscape: true} makes it one. Paint the mesh with tex.like("land", kind="temperate"|"alpine"|"desert"|"coast"|"volcanic", snow=0)
world.tree(kind="oak", height, width, seed, leaves=1, lean)   oak birch maple poplar willow pine spruce palm dead bush: Bark, Leaves
world.plant(kind="grass", height, width, n, seed)   grass reed fern: Grass or Leaves; roots stump: Bark; mushroom crystal
world.ivy(on, height, width, n, seed, at)   climbs a solid
  How much the wind moves a point is in the vertex colour's alpha, 0 where it is rooted; 1 on what no wind moves in other assets.
Kit pieces run from x = 0 to their length, so the next stands at x = length; age 0 new, .5 worn, .8 a ruin with its stones at its foot.
world.wall(kind="ashlar", length=4, height=3, thick, door, window, arch=False, gable=0, age, seed)   ashlar rubble brick timber planks plaster
  door=True or (x, width, height); window= the same and a sill height; a list for several. gable= a roof's height over it
world.arch(width, height, thick)   world.column(kind="doric"|"tuscan"|"square"|"twisted", height, width)
world.stairs(kind="stone"|"wood"|"spiral", height, width, run, steps)   up along +y
world.roof(kind="slate"|"shingle"|"clay", length, span, height)   its ridge along x over y = 0
world.floor(kind="flagstone"|"cobble"|"planks", length, width)   world.fence(kind="picket"|"rail"|"iron", length, height, end=True)
world.prop(kind, size, style, age, seed)   barrel crate chest bucket book ladder; bottle style wine potion flask jug;
  pot style jar amphora bowl vase urn

Materials come named for what they are: Bark Leaves Grass Stone Mortar Brick Plaster Wood Beams Slate Clay Iron Glass Cork Leather Paper. Paint
small things with a.texture; for walls, trees and grass make tiles once: tex.tile("T_Bark", tex.like("bark", kind="oak")).
Leaves and grass lie along their picture, one leaf a metre: tex.tile("T_Leaves", tex.like("leaf"), size=256, metres=1).
done(lods="auto") grows it again with less on it for far away: a tree keeps its shape. collide="hull" leaves leaves out.
```
tex.tile("T_Bark", tex.like("bark"), size=512)
oak = Asset("SM_Oak")
oak.add(world.tree("oak", height=9, seed=3))
oak.done(collide="convex", lods="auto")
gate = Asset("SM_Gate")
gate.add(world.wall("rubble", length=3, height=2.4))
gate.add(world.arch(2.4, 3), at=(3, 0, 0))
gate.add(world.wall("rubble", length=3, height=2.4, age=.7, seed=2), at=(5.4, 0, 0))
gate.done(collide="mesh")
```
A valley, trees, painted rocks, a cottage, a ruin: crates/relay-art/recipes/world.star."##;

pub mod kit;
pub mod land;
pub mod plant;
pub mod prop;
pub mod rock;
pub mod tree;

use relay_mesh::Mesh;
use serde::Serialize;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Kind {
    Rock(rock::Rock),
    Land(land::Land),
    Tree(tree::Tree),
    Plant(plant::Plant),
    Kit(kit::Kit),
    Prop(prop::Prop),
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Grown {
    pub what: Kind,
    /// Which of its materials' parts this is.
    pub part: u8,
    /// 0 close to, and one more for each step away.
    pub level: u8,
}

impl Grown {
    pub fn keeps_uv(&self) -> bool {
        !matches!(self.what, Kind::Rock(_))
    }

    /// How many triangles are enough for a stone of its kind.
    pub fn tris(&self) -> Option<u32> {
        let Kind::Rock(r) = &self.what else { return None };
        Some(match r.kind.as_str() { "pebble" => 1200, "cliff" => 18000, "layered" => 8000, _ => 6000 })
    }

    /// Whether it is made far finer than a game wants, to be thinned and to have its pictures painted from.
    pub fn fine(&self) -> bool {
        matches!(self.what, Kind::Rock(_))
    }
}

pub fn grow(g: &Grown) -> Result<Mesh, String> {
    match &g.what {
        Kind::Rock(r) => rock::rock(r),
        Kind::Land(l) => land::mesh(l, g.level),
        Kind::Tree(t) => tree::tree(t, g.part, g.level),
        Kind::Plant(p) => plant::plant(p, g.part, g.level),
        Kind::Kit(k) => kit::kit(k, g.part, g.level),
        Kind::Prop(p) => prop::prop(p, g.part, g.level),
    }
}
