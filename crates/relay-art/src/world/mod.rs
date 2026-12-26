//! What a world is full of, each grown from a few knobs and a seed: rocks and cliffs (`rock`), land
//! worn by water (`land`), trees, bushes, grass, ferns, ivy and roots (`tree`, `plant`), and the kit
//! pieces of buildings with the things that stand in them (`kit`). `star_world` is how a recipe asks.
//!
//! One that is thinner far away grows anew for each distance ([`Grown::level`]): a tree with every
//! third leaf, larger, is still a tree, where one with its triangles taken away is a heap of them.

/// `art_spec("generators")`.
pub const GENERATORS: &str = r##"One call each, seeded: the same seed is the same thing, the next seed its brother. All stand on z = 0. A thing of several
materials is a kit: a.add(kit, at, rot, mats={"Bark": "OakBark"}) adds every part under its material's name; kit.solid("Wood") is one part.

world.rock(size, kind="crag", seed, rough=.5)   boulder crag layered slab pebble cliff; size its longest side or (x, y, z). a.add(it, "Rock"), then
  a.texture({"Rock": tex.like("limestone", moss=.3)}) bakes the fine stone into its 6,000 triangles
world.rock(200, "tower")   as large as a hill, a number its height: tower pillar (karst) spire wall butte arch columns (basalt) splinters plateau
  mount (buttresses and gullies in steps, ledges for trees: what a castle stands on)
  rough, beds=1 how far its layers stand out, bed= metres each, scree=0..1 how high what fell lies, fine=260 places along its longest side (900 most)
  hollow={"face": 0, "floor": 0, "width": 14, "height": 24, "depth": 12} a room to build in, face degrees round from -y; a list for several.
  It goes on under z = 0, to stand on a slope. 160,000 triangles, for Nanite: done(tris=) says other. Paint it with tex.cover(): art_spec("covers")
world.terrain(size, height, kind="mountains", seed, erode=1, plan, pads=[(x, y, r)], name)   mountains hills valley canyon island volcano
  dunes, cut by its own rivers. A valley and a canyon run along x: an eye at (-300, 0) that looks to (300, 0) sees down them. streams= pools= lake= paths= falls and terraces: art_spec("water"). pads: level places to build on. plan: lambda u, v: 0 to 1, or rows, where it should be high.
  name="Vale": export also writes Vale_Height.png (16 bits) and masks Rock Soil Flow Grass for Unreal's Landscape, whose scale and
  place are in the answer; ue_model {art, landscape: true} makes it one. Paint the mesh with tex.like("land", kind="temperate"|"alpine"|"desert"|"coast"|"volcanic", snow=0)
world.tree(kind="oak", height, width, seed, leaves=1, lean, tris)   oak birch maple poplar willow pine spruce palm dead bush: Bark, Leaves
  tris= at most: 110000 by itself; as many as it grows (100,000 to 700,000, for Nanite) over 20 m or with a tex.cover() on it
  umbrella (twisted trunk, one flat dome of needles) cloud (pads of needles) giant (bare forks, 300 m). Any of them otherwise:
  crown= round umbrella cone layers column weeping spread   leaf= oval maple narrow needles none   clear=0..1 bare trunk, of its height
  twist= turns it winds   roots=0..1.5 how far they run over the ground   gnarl= thick= times its own
  heart=0..1: its trunk is split so wide, and in the split is "Heart", molten gold unless material("Heart", glow=..) says other.
  Paint: tex.cover("Bark", "bark"); material("Leaves", like="foliage"|"needles", color="#a3180f"), and mats={"Leaves": "Red"} in a.add()
world.plant(kind="grass", height, width, n, seed)   grass reed fern: Grass or Leaves; meadow (blades, leaves and dry stalks in seed grown together: Grass, Straw); roots stump: Bark; mushroom crystal
  flowers (a bed: Leaves, Petals) moss (a cushion: Moss) litter (fallen leaves and twigs: Leaves, Bark) log (a fallen trunk, height= thick, width= long: Bark, Wood)
  snag (what still stands of one, broken off at height=, width= thick: Bark, Wood); over an edge along x, down its face to -y: vines (Bark, Leaves) rootfall (dead roots: Bark)
world.ivy(on, height, width, n, seed, at)   climbs a solid
  How much the wind moves a point is in the vertex colour's alpha, 0 where it is rooted; 1 on what no wind moves in other assets.
Kit pieces run from x = 0 to their length, so the next stands at x = length; age 0 new, .5 worn, .8 a ruin with its stones at its foot.
world.wall(kind="ashlar", length=4, height=3, thick, door, window, arch=False, gable=0, age, seed)   ashlar rubble brick timber planks plaster
  door=True or (x, width, height); window= the same and a sill height; a list for several. gable= a roof's height over it
world.arch(width, height, thick)   world.column(kind="doric"|"tuscan"|"square"|"twisted", height, width)
world.stairs(kind="stone"|"wood"|"spiral", height, width, run, steps)   up along +y
world.roof(kind="slate"|"shingle"|"clay", length, span, height)   its ridge along x over y = 0
world.floor(kind="flagstone"|"cobble"|"planks", length, width)   world.fence(kind="picket"|"rail"|"iron", length, height, end=True)
world.portal .window .temple .paving, and world.ruin(any kit or solid): art_spec("buildings")
world.goods(width=2.4, height=1.6, seed)   barrels, crates, sacks, jars put down before a wall that is y = 0: Wood, Iron, Sack, Rope, Clay
world.prop(kind, size, style, age, seed)   barrel crate chest bucket book ladder sack cart tent (pitched, its door to -y: Canvas, Rope, Wood); bottle style wine potion flask jug;
  pot style jar amphora bowl vase urn;  world.sign("BAR", width=1.3, height=.62) a word in glass tubes on both sides of a box, its middle the origin: Board Iron Neon;  lamp a cast-iron street lamp, 3.9 m, its flame lit behind six panes: Iron Glass Lamp

Materials come named for what they are: Bark Leaves Grass Stone Mortar Brick Plaster Wood Beams Shingle Slate Clay Iron Glass Cork Leather Paper (a lit house: Lamp Room Curtain). Paint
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

mod tent;
pub mod bed;
pub mod castle;
pub mod course;
pub mod gothic;
pub mod grime;
pub mod house;
pub mod kit;
pub mod land;
mod last;
pub(crate) mod leaf;
pub mod massif;
pub mod meadow;
pub mod paving;
pub mod plant;
pub mod prop;
pub mod rock;
pub mod room;
pub mod ruin;
mod sparse;
pub mod sign;
pub mod spill;
pub mod tree;
pub mod water;
pub mod yard;

use relay_mesh::Mesh;
use serde::Serialize;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Kind {
    Rock(rock::Rock),
    Massif(massif::Massif),
    Land(land::Land),
    Tree(tree::Tree),
    Plant(plant::Plant),
    Kit(kit::Kit),
    Gothic(gothic::Gothic),
    Castle(Box<castle::Castle>),
    House(house::House),
    Paving(paving::Paving),
    Ruin(ruin::Ruin),
    Prop(prop::Prop),
    Water(Box<water::Water>),
    Room(Box<room::Piece>),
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
        !matches!(self.what, Kind::Rock(_) | Kind::Massif(_))
    }

    /// How many triangles are enough for a stone of its kind.
    pub fn tris(&self) -> Option<u32> {
        // A tower is seen from its foot too, and no picture is painted over all of it: it keeps what it is made of.
        if matches!(self.what, Kind::Massif(_)) { return Some(160_000) }
        let Kind::Rock(r) = &self.what else { return None };
        Some(match r.kind.as_str() { "pebble" => 1200, "cliff" => 18000, "layered" => 8000, "boulder" => 12000, _ => 6000 })
    }

    /// Whether it is made far finer than a game wants, to be thinned and to have its pictures painted from.
    pub fn fine(&self) -> bool {
        matches!(self.what, Kind::Rock(_) | Kind::Massif(_))
    }
}

/// What the leaves are of which a recipe says nothing: a stuff light comes through.
pub fn leafy(s: &crate::recipe::Shape) -> Option<&'static str> {
    let crate::recipe::Shape::Solid(s) = s else { return None };
    match &**s {
        crate::recipe::Solid::Model(o) => match &**o {
            crate::model::Op::Grown(Grown { what: Kind::Tree(t), part: 1, .. }) => Some(if t.needles() { "needles" } else { "foliage" }),
            crate::model::Op::Grown(Grown { what: Kind::Plant(p), part, .. }) if matches!(p.kind.as_str(), "grass" | "reed") || p.kind == "meadow" && *part == 0 || p.kind == "flowers" && *part == 0 || p.kind == "vines" && *part == 1 => Some("foliage"),
            crate::model::Op::Grown(Grown { what: Kind::Plant(p), part, .. }) if p.kind == "fern" || p.kind == "ivy" && *part == 1 || p.kind == "litter" && *part == 0 => Some(if p.kind == "litter" { "fallen" } else if p.kind == "ivy" { "ivy" } else { "fern" }),
            crate::model::Op::Grown(Grown { what: Kind::Water(w), part, .. }) if w.stuff(*part) == Some("wet") => Some("wet"),
            crate::model::Op::Grown(Grown { what: Kind::Plant(p), .. }) if p.kind == "moss" => Some("cushion"),
            crate::model::Op::Grown(Grown { what: Kind::Plant(p), part: 1, .. }) if p.kind == "flowers" => Some("petals"),
            crate::model::Op::Grown(Grown { what: Kind::Plant(p), part: 1, .. }) if p.kind == "meadow" => Some("straw"),
            crate::model::Op::Grown(Grown { what: Kind::Prop(p), .. }) if p.what == "sack" => Some("hemp"),
            crate::model::Op::Grown(Grown { what: Kind::Prop(p), part, .. }) if p.what == "tent" && *part < 2 => Some(if *part == 0 { "tent cloth" } else { "hemp" }),
            _ => None,
        },
        crate::recipe::Solid::Moved { of, .. } => leafy(of),
        _ => None,
    }
}

/// The picture that is on its leaves, where it has some of a kind there is a picture of.
pub fn leafage(s: &crate::recipe::Shape) -> Option<crate::tex::leafage::Leafage> {
    use crate::tex::leafage::Leafage;
    let g = grown(s)?;
    match &g.what {
        Kind::Tree(t) if g.part == 1 => t.leafage(),
        Kind::Plant(p) if matches!(p.kind.as_str(), "ivy" | "vines") && g.part == 1 => Some(Leafage::Ivy),
        Kind::Plant(p) if p.kind == "fern" && g.part == 0 => Some(Leafage::Fern),
        Kind::Plant(p) if p.kind == "litter" && g.part == 0 => Some(Leafage::Fallen),
        _ => None,
    }
}

/// Whether its joints are there as they are in what is built: each block, brick, step or drum of it is a piece of its own.
pub fn in_blocks(s: &crate::recipe::Shape) -> bool {
    use crate::recipe::Solid::*;
    let crate::recipe::Shape::Solid(s) = s else { return false };
    match &**s {
        Model(o) => match &**o {
            crate::model::Op::Grown(g) => match &g.what { Kind::Kit(_) | Kind::Paving(_) | Kind::House(_) => true, Kind::Ruin(r) => r.of.iter().any(in_blocks), _ => false },
            crate::model::Op::Copies { of, .. } => of.iter().any(in_blocks),
            _ => false,
        },
        Mix { of, .. } | Moved { of, .. } | Bevel { of, .. } | Thicken { of, .. } | Smooth { of, .. } | Fewer { of, .. } | Dense { of, .. } | Warp { of, .. } | Rough { of, .. } => in_blocks(of),
        _ => false,
    }
}

/// Whether it is of a building whose windows may be lit, or what is in a split trunk.
pub fn shines(s: &crate::recipe::Shape) -> bool {
    grown(s).is_some_and(|g| matches!(g.what, Kind::Gothic(_) | Kind::Castle(_)) || matches!(g.what, Kind::Tree(_)) && g.part == 2)
}

/// Whether a part is water, and whether that falls.
pub fn watery(s: &crate::recipe::Shape) -> Option<bool> {
    grown(s).and_then(|g| match &g.what { Kind::Water(w) => w.stuff(g.part).filter(|k| *k != "wet").map(|k| k == "falls"), _ => None })
}

/// The cover a stone is of that came with water, where a recipe says nothing.
pub fn stony(s: &crate::recipe::Shape) -> Option<&'static str> {
    grown(s).and_then(|g| match &g.what {
        Kind::Water(w) if w.mats().get(g.part as usize) == Some(&"Stone") => Some(if matches!(**w, water::Water::Of(_)) { "river rock" } else { "travertine" }),
        _ => None,
    })
}

/// The ready cover of a part of a place that nobody painted: the bark of its trees, the stone and the carving of what was built.
pub fn bare(s: &crate::recipe::Shape, mat: &str) -> Option<&'static str> {
    // A house has many walls to one material: what the first is, all are.
    fn first(s: &crate::recipe::Shape) -> Option<&Grown> {
        let crate::recipe::Shape::Solid(o) = s else { return None };
        match &**o {
            crate::recipe::Solid::Model(o) => match &**o { crate::model::Op::Copies { of, .. } => of.first().and_then(first), _ => grown(s) },
            crate::recipe::Solid::Moved { of, .. } => first(of),
            _ => None,
        }
    }
    Some(match (&first(s)?.what, mat) {
        (Kind::Tree(t), "Bark") if !matches!(t.kind.as_str(), "birch" | "palm") => match t.kind.as_str() { "dead" => "dark bark", "spruce" | "pine" => "pine bark", _ => "bark" },
        (Kind::Ruin(_), "Carved" | "Stone") => "mossy ruin",
        (Kind::Gothic(_) | Kind::Castle(_), "Carved") => "carved",
        (Kind::Gothic(_) | Kind::Castle(_), "Stone") => "masonry",
        (Kind::Kit(_) | Kind::House(_), "Mortar" | "Stone") => "paving stone",
        (Kind::Kit(_) | Kind::House(_), "Plaster") => "old plaster",
        (Kind::Kit(_) | Kind::House(_), "Brick") => "old brick",
        (Kind::Kit(_) | Kind::House(_), "Clay") => "old tiles",
        (Kind::Kit(_) | Kind::House(_) | Kind::Prop(_), "Wood" | "Beams") => if mat == "Wood" { "old wood" } else { "old beams" },
        (Kind::Massif(_), "Stone" | "Rock") => "cliff",
        _ => return None,
    })
}

/// Whether a part is as large as the outdoors is, or a building: Nanite draws it as it is.
pub fn large(s: &crate::recipe::Shape) -> bool {
    grown(s).is_some_and(|g| matches!(g.what, Kind::Land(_) | Kind::Water(_) | Kind::Massif(_) | Kind::House(_) | Kind::Gothic(_)) || matches!(&g.what, Kind::Tree(t) if t.high > 20.) || matches!(&g.what, Kind::Castle(k) if k.size[2].max(k.size[0]) > 20.) || matches!(&g.what, Kind::Ruin(r) if r.of.iter().any(large)))
}

/// Whether it is goods, whose cloth and rope are measured by the tool.
pub fn goods(s: &crate::recipe::Shape) -> bool {
    whole(s) && match s {
        crate::recipe::Shape::Solid(s) => match &**s {
            crate::recipe::Solid::Model(o) => match &**o { crate::model::Op::Grown(g) => matches!(g.what, Kind::Prop(_)), crate::model::Op::Copies { of, .. } => of.iter().all(goods), _ => false },
            crate::recipe::Solid::Moved { of, .. } => goods(of),
            _ => false,
        },
        _ => false,
    }
}

/// Whether one may go into it or through it: a hull round it all would shut its doors.
pub fn open(s: &crate::recipe::Shape) -> bool {
    grown(s).is_some_and(|g| matches!(g.what, Kind::House(_) | Kind::Gothic(_) | Kind::Castle(_) | Kind::Ruin(_)))
}

/// How high a rock was asked to be.
pub fn high(s: &crate::recipe::Shape) -> Option<f64> {
    match &grown(s)?.what { Kind::Massif(m) => Some(m.size[2]), Kind::Rock(r) => Some(r.size[2]), _ => None }
}

/// What a shape was grown as, however it was moved since.
pub fn grown(s: &crate::recipe::Shape) -> Option<&Grown> {
    let crate::recipe::Shape::Solid(s) = s else { return None };
    match &**s {
        crate::recipe::Solid::Model(o) => match &**o { crate::model::Op::Grown(g) => Some(g), _ => None },
        crate::recipe::Solid::Moved { of, .. } => grown(of),
        _ => None,
    }
}

/// A land has as many triangles as its `done(tris=)` says: it is made with them, as a mesh once made is only ever thinned.
pub fn asked(a: &mut crate::recipe::AssetRecipe) {
    fn land(s: &mut crate::recipe::Shape) -> Option<&mut land::Land> {
        let crate::recipe::Shape::Solid(s) = s else { return None };
        match &mut **s {
            crate::recipe::Solid::Moved { of, .. } => land(of),
            crate::recipe::Solid::Model(o) => match &mut **o { crate::model::Op::Grown(Grown { what: Kind::Land(l), .. }) => Some(l), _ => None },
            _ => None,
        }
    }
    let Some(most) = a.done.as_ref().and_then(|d| d.tris) else { return };
    for p in &mut a.parts { if let Some(l) = land(&mut p.shape) { l.tris = most.clamp(200, 1_000_000) } }
}

/// Whether the tool made all of it, a house of many pieces too.
pub fn whole(s: &crate::recipe::Shape) -> bool {
    let crate::recipe::Shape::Solid(s) = s else { return false };
    match &**s {
        crate::recipe::Solid::Model(o) => match &**o { crate::model::Op::Grown(_) => true, crate::model::Op::Copies { of, .. } => of.iter().all(whole), _ => false },
        crate::recipe::Solid::Moved { of, .. } => whole(of),
        _ => false,
    }
}

/// The same made coarser by so many steps, where only its large shape counts.
pub fn coarser(s: &crate::recipe::Shape, by: u8) -> crate::recipe::Shape {
    use crate::{model::Op, recipe::{Shape, Solid}};
    let Shape::Solid(o) = s else { return s.clone() };
    match &**o {
        Solid::Model(m) => match &**m { Op::Grown(g) => Shape::Solid(Box::new(Solid::Model(Op::Grown(Grown { level: g.level + by, ..g.clone() }).into()))), _ => s.clone() },
        Solid::Moved { of, xf } => Shape::Solid(Box::new(Solid::Moved { of: coarser(of, by), xf: *xf })),
        _ => s.clone(),
    }
}

/// A tree of which nobody said how many triangles it may have, with no more than any asset may: one that stands alone, not in a
/// place or under a cover, where Nanite draws it as it is.
pub fn modest(s: &crate::recipe::Shape) -> Option<crate::recipe::Shape> {
    use crate::{model::Op, recipe::{Shape, Solid}};
    let Shape::Solid(o) = s else { return None };
    Some(match &**o {
        Solid::Model(m) => match &**m {
            Op::Grown(g) => match &g.what {
                Kind::Tree(t) if t.tris.is_none() => Shape::Solid(Box::new(Solid::Model(Op::Grown(Grown { what: Kind::Tree(tree::Tree { tris: Some(tree::MODEST), ..t.clone() }), ..g.clone() }).into()))),
                _ => return None,
            },
            _ => return None,
        },
        Solid::Moved { of, xf } => Shape::Solid(Box::new(Solid::Moved { of: modest(of)?, xf: *xf })),
        _ => return None,
    })
}

/// How far what lies near darkens it, in metres, where a few centimetres would not show: rock as large as a hill.
pub fn shade(s: &crate::recipe::Shape) -> f64 {
    let crate::recipe::Shape::Solid(s) = s else { return 0. };
    match &**s {
        crate::recipe::Solid::Model(o) => match &**o { crate::model::Op::Grown(Grown { what: Kind::Massif(m), .. }) => m.size[0].min(m.size[1]).min(m.size[2]) * 0.12, _ => 0. },
        crate::recipe::Solid::Moved { of, .. } => shade(of),
        _ => 0.,
    }
}

pub fn grow(g: &Grown) -> Result<Mesh, String> {
    match &g.what {
        Kind::Rock(r) => rock::rock(r),
        Kind::Massif(m) => massif::massif(m, g.level),
        Kind::Land(l) => land::mesh(l, g.level),
        Kind::Tree(t) => tree::tree(t, g.part, g.level),
        Kind::Plant(p) => plant::plant(p, g.part, g.level),
        Kind::Kit(k) => kit::kit(k, g.part, g.level),
        Kind::Gothic(k) => gothic::gothic(k, g.part, g.level),
        Kind::Castle(k) => castle::castle_part(k, g.part, g.level),
        Kind::House(k) => Ok(k.part(g.part as usize, g.level)),
        Kind::Paving(k) => paving::paving(k, g.part, g.level),
        Kind::Ruin(r) => ruin::ruin(r, g.part, g.level),
        Kind::Prop(p) => prop::prop(p, g.part, g.level),
        Kind::Water(w) => water::water(w, g.part, g.level),
        Kind::Room(p) => room::make(p, g.part, g.level),
    }
}
