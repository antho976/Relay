//! What a recipe says, once its Starlark has run: assets as lists of parts (each one shape call
//! with its options and the line that made it), collision boxes, how each asset is finished, and
//! where things go in the level. No geometry yet: [`crate::build`] makes that, part by part, so
//! a part whose options did not change comes from the cache.

use relay_mesh::math::Xf;
use serde::Serialize;

/// Where in a recipe something was written. Lines and columns count from 1.
#[derive(Debug, Clone, PartialEq, Eq, Hash, Serialize, Default)]
pub struct Span {
    pub file: String,
    pub line: u32,
    pub col: u32,
}

impl std::fmt::Display for Span {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}:{}:{}", self.file, self.line, self.col)
    }
}

/// How a part's UVs are laid.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Uv {
    /// Projected on each face's dominant axis, in metres, grain first (kit.py's `uv="box"`).
    Box,
    /// As the shape lays them (lathe's `uv="wrap"`, tube, imported meshes).
    Kept,
}

/// One shape call, with the options that decide its geometry.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(tag = "op", rename_all = "lowercase")]
pub enum Shape {
    /// A box `size` long, centred on its origin, its edges rounded by `bev` in `seg` steps.
    Box { size: [f64; 3], bev: f64, seg: u32 },
    /// A flat outline in XY with holes, `t` thick from z = 0 up, its rims rounded by `bev`.
    Sheet { outer: Vec<[f64; 2]>, holes: Vec<Vec<[f64; 2]>>, t: f64, bev: f64, seg: u32 },
    /// An (r, z) outline turned round Z in `seg` steps. `rim`: profile bands that are worn.
    Lathe { prof: Vec<[f64; 2]>, seg: u32, rim: Vec<u32>, inside: bool },
    /// A round bar through `pts` (corners already turned), `radii` one a point.
    Tube { pts: Vec<[f64; 3]>, radii: Vec<f64>, seg: u32, cap: bool, closed: bool },
    /// Skinned between loops of equal length. `wear`: worn bands.
    Loft { loops: Vec<Vec<[f64; 3]>>, cap: [bool; 2], wear: Vec<u32> },
    /// Triangles given as they are (an imported or computed mesh), with UVs if it has them.
    Mesh { positions: Vec<[f32; 3]>, tris: Vec<[u32; 3]>, uvs: Option<Vec<[f32; 2]>> },
    /// Another shape worked on: cut, joined, bevelled, bent ([`crate::solid`]).
    Solid(Box<Solid>),
}

/// One step of a `solid` expression.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Solid {
    /// `how`: cut, join or keep.
    Mix { of: Shape, how: String, with: Vec<Shape> },
    Moved {
        of: Shape,
        #[serde(serialize_with = "ser_xf")]
        xf: Xf,
    },
    /// Edges sharper than `sharp` degrees rounded `r` wide; only those in the box `within`.
    Bevel { of: Shape, r: f64, seg: u32, sharp: f64, within: Option<[[f64; 3]; 2]> },
    Thicken { of: Shape, t: f64 },
    Smooth { of: Shape, steps: u32, sharp: f64 },
    Fewer { of: Shape, tris: u32, error: f64 },
    /// No edge longer than this.
    Dense { of: Shape, edge: f64 },
    /// `how`: bend (degrees), twist (degrees) or taper (size at the far end), along `axis`.
    Warp { of: Shape, how: String, amount: f64, axis: u8, from: Option<f64>, to: Option<f64> },
    /// Pushed in and out by up to `amount`, in lumps about `size` across.
    Rough { of: Shape, amount: f64, size: f64, seed: u64 },
    /// Blown open from within ([`crate::burst`]).
    Burst { of: Shape, torn: crate::burst::Torn },
    /// Something wet on these ([`crate::spill`]): only that, where it lies.
    Spill { on: Vec<Shape>, how: crate::spill::Spill },
    /// Worked over at millions of points: worn, chipped, pitted, dripped on ([`crate::sculpt`]).
    Sculpt(Box<Sculpt>),
    /// A model from the worktree; only the faces of one of its materials when `only` says so.
    File { path: String, only: Option<String> },
    /// Cloth fallen, hung, blown up or worn ([`crate::cloth`]).
    Cloth(Box<Cloth>),
    /// A figure as far as the recipe had made it: what its clothes go on.
    Body(Box<FigureRecipe>),
    /// Ornament one can see through, in one piece ([`crate::ornament::open`]).
    Openwork(Box<Openwork>),
    /// Copies, sweeps, rope, cages, panels and all else [`crate::model`] makes.
    Model(Box<crate::model::Op>),
}

/// The lines of a design as a solid lying flat between outlines (one in another is a hole).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Openwork {
    pub loops: Vec<Vec<[f64; 2]>>,
    pub design: crate::ornament::Design,
    pub t: f64,
    /// At most about this many triangles.
    pub tris: u32,
}

/// Sculpting on a solid: what is done to its surface, in order, at points about `fine` apart.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Sculpt {
    pub of: Shape,
    /// Metres between points; by the size of the surface when left out.
    pub fine: Option<f64>,
    /// How many parts of the asset are sculpted: they share its points out.
    pub share: u32,
    pub steps: Vec<Step>,
}

/// One thing sculpted. Sizes in metres; what is left out follows the size of the body.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Step {
    /// Moved along the normals by a field; `marks` are written where it was (the larger stays).
    Push { by: crate::tex::field::Field, marks: Vec<(String, crate::tex::field::Field)> },
    /// A number written at every point.
    Mark { name: String, by: crate::tex::field::Field },
    /// Outward edges worn round by about `r`, here more and there less.
    Worn { r: Option<f64>, uneven: f64, seed: u32 },
    /// Pieces broken off edges and corners.
    Chips { n: Option<u32>, size: Option<f64>, seed: u32 },
    /// Broken off past a rough plane; with `grain`, in splinters along that axis.
    Snap { at: [f64; 3], way: [f64; 3], rough: Option<f64>, grain: Option<u8>, seed: u32 },
    /// Runs down the outside from the top edges, `n` of them, and the puddle they stand in.
    Drips { n: Option<u32>, r: Option<f64>, long: f64, pool: f64, seed: u32 },
    /// The marks a tool left, slanting over each face.
    Tooled { deep: Option<f64>, wide: Option<f64>, seed: u32 },
    Pits { size: Option<f64>, deep: Option<f64>, share: f64, seed: u32 },
    Cracks { size: Option<f64>, deep: Option<f64>, share: f64, grain: Option<u8>, seed: u32 },
    Dents { size: Option<f64>, deep: Option<f64>, share: f64, seed: u32 },
    /// All that years do to a stuff: `stone`, `wood`, `metal` or `clay`.
    Weather { what: String, age: f64, scale: f64, grain: Option<u8>, seed: u32 },
}

/// What a cord on a cloth goes along: a line it has by name, or one drawn on it as it was cut, in metres.
#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(untagged)]
pub enum CordOn {
    Named(String),
    Drawn(Vec<[f64; 2]>),
}

/// Cloth: what decides how it falls, and what is made of it once it has.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Cloth {
    pub fall: Fall,
    /// Its thickness; 0 leaves one sheet of triangles.
    pub t: f64,
    /// How wide its border is folded over.
    pub hem: f64,
    /// At most about this many triangles; 0 keeps them all.
    pub tris: u32,
    /// Not the cloth but a round cord along one of its lines (`seam`, `hem`, `top`), this thick.
    pub cord: Option<(CordOn, f64)>,
    /// Not the cloth but what goes on it, of stuff of its own.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub extra: Option<Extra>,
    /// What is sewn on a garment once it lies.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub trim: Option<Box<Trim>>,
    /// Its triangles below a height are no longer than so much, for what folds as it swings.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fine: Option<[f64; 2]>,
    /// Holes in its other edge for the buttons put on it: how many, and how large those are. A figure says it as it is dressed.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub holes: Option<(u32, f64)>,
    /// Where its points lie under what is worn over it, when that is not where they fell. A figure says it as it is dressed.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub under: Option<std::sync::Arc<Vec<[f32; 3]>>>,
}

/// What is sewn on a garment: how wide, in metres, 0 for none ([`crate::cloth::trim`]).
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Trim {
    /// A collar folded over.
    pub collar: f64,
    /// A hood that is down.
    pub hood: bool,
    /// Bands at the ends of the sleeves or legs, and at the waist, or round the hem of what has none.
    pub cuffs: f64,
    pub band: f64,
    /// The strip down the front that buttons are on.
    pub placket: f64,
    pub pockets: Vec<String>,
    pub flaps: bool,
    /// Lapels folded back from an open front, this wide at the top.
    #[serde(skip_serializing_if = "none")]
    pub lapels: f64,
    /// Of trousers: the flap over the zip, a seam across the back, and loops for a belt.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub fly: bool,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub yoke: bool,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub loops: bool,
    /// Its cuffs are a sleeve rolled up.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub rolled: bool,
    /// Its collar, lapels and cuffs are of another stuff, put on beside it.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub faced: bool,
    /// What else tells who wears it, and of what stuff each is ([`crate::cloth::trim::dress`]).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub outfit: Vec<(String, String)>,
    /// Something else is to lie on it: its edges are ramps and not steps.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub under: bool,
}

/// What is worn on a garment and is not of its cloth.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Extra {
    Buttons { n: u32, r: f64 },
    /// A zip down its front, its teeth `w` wide: open down an open front, closed down a closed one.
    Zip { w: f64 },
    Belt { w: f64, t: f64 },
    Buckle { w: f64 },
    /// Things sewn on in a row along an edge.
    Row(Box<Row>),
    /// A ribbon along an edge.
    Ribbon(Edging),
    /// One thing of an outfit, by name, `w` wide.
    Dress { what: String, w: f64 },
    /// A strap down its middle, instead of the cloth itself.
    Strap(Girth),
}

/// One stuff of a strap: 0 what it is of, 1 its buckle and rivets, 2 its thread.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Girth {
    pub part: u8,
    pub w: f64,
    pub thick: f64,
    /// Where round it its buckle is, degrees from the front to its left; none has none.
    pub buckle: Option<f64>,
    pub sewn: bool,
}

/// A row of flat shapes or of solids along an edge of a cloth.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Row {
    /// A flat shape's outline, from -1 to 1; or a solid, its z out of the cloth and its y up it.
    pub outline: Vec<[f64; 2]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub solid: Option<Shape>,
    pub along: String,
    /// How large, how many in all, how far apart: one for each pleat when neither is said, and side by side with room between where there are none.
    pub size: f64,
    pub n: u32,
    pub every: f64,
    /// From the edge to its foot, and how many degrees it is turned.
    pub up: f64,
    pub turn: f64,
    /// As thick as the cloth when 0.
    pub t: f64,
}

/// A ribbon `w` wide, `up` from the edge.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Edging {
    pub along: String,
    pub w: f64,
    pub up: f64,
    pub t: f64,
}

/// Everything the simulation depends on, and so its key.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fall {
    pub cut: Cut,
    pub fabric: Fabric,
    pub step: f64,
    /// Where it starts; just above what it falls on when left out.
    #[serde(serialize_with = "ser_some_xf")]
    pub at: Option<Xf>,
    pub on: Vec<Shape>,
    pub floor: Option<f64>,
    pub pin: Vec<Pin>,
    /// How much longer the cloth is than the way it is laid, a share.
    pub slack: f64,
    /// How untidily it was thrown, 0 to 1 or so, and which way that came out.
    pub rumple: f64,
    pub seed: u64,
    pub friction: f64,
    pub gravity: f64,
    pub wind: [f64; 3],
    pub time: f64,
    /// How near the middle of the cloth comes to things; from its thickness.
    pub gap: f64,
    /// The same between its points.
    pub least: f64,
    /// It does not pass through itself.
    pub layers: bool,
    /// For a quick look: it is let be as soon as it nearly lies still.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub quick: bool,
}

/// How cloth is cut and laid.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Cut {
    /// `lay`: where each point of the grid starts, row by row.
    Rect { w: f64, h: f64, lay: Option<Vec<[f64; 3]>> },
    /// `lay`: where each point of the outline's own grid starts.
    Sheet { outer: Vec<[f64; 2]>, holes: Vec<Vec<[f64; 2]>>, lay: Option<Vec<[f64; 3]>> },
    Pillow { w: f64, h: f64, fill: f64, pucker: f64 },
    Cushion { w: f64, d: f64, h: f64, r: f64, fill: f64, pucker: f64 },
    Curtain { w: f64, h: f64, span: f64, folds: u32 },
    Wear(Box<Wear>),
    Hang(Box<Hang>),
    Scarf(Box<Scarf>),
    Sewn(Box<Sewing>),
}

/// Cloth sewn in folds along a line of a body or an edge of a garment ([`crate::cloth::sew`]). Lengths are in metres.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Sewing {
    /// A seam's name ("waist"), one place it goes round ("thigh_l:.3"), two or more that a line goes through, or the
    /// name of an edge of `edge`.
    pub along: Vec<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub edge: Option<Shape>,
    /// Where its other end is held as well: a puff.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub to: Option<String>,
    /// One of [`crate::cloth::sew::FOLDS`].
    pub folds: String,
    /// How long it is, how far it goes on past its line the other way, and how wide a flat band over its seam is.
    pub h: f64,
    pub head: f64,
    pub band: f64,
    /// How much cloth there is to its line's length; how wide a fold is, 0 as the cloth would; how far down pleats are sewn.
    pub full: f64,
    pub wide: f64,
    pub sewn: f64,
    /// How much wider it gets each metre down, how many degrees it stands off its line at first, how far a puff stands off the arm.
    pub flare: f64,
    pub stand: f64,
    pub bulge: f64,
    /// It goes up from its line.
    pub up: bool,
    /// `straight`, `points` or `scallops`, how many, and how deep they are cut.
    pub hem: String,
    pub points: u32,
    pub deep: f64,
    /// Rows of it one over the other, and what share of each the one above covers.
    pub tiers: u32,
    pub lap: f64,
    /// How much longer it is behind, and at its one side than at its other.
    pub train: f64,
    pub slant: f64,
    /// How far off what is under it.
    pub out: f64,
    /// How unlike each other its folds are, 0 to 1.
    pub uneven: f64,
    /// The flare was not asked for: less of it where the cloth would have none left for folds.
    pub free: bool,
}

/// Cloth hung from a line of places on a body, the first of what it falls on.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Hang {
    /// 0: as wide as its line and a little.
    pub w: f64,
    pub h: f64,
    /// "bone", "bone:0.4", "bone+x,y,z", from its one end to the other.
    pub along: Vec<String>,
    /// Which side of its line it falls to, when not away from the body's middle.
    pub face: Option<[f64; 3]>,
    /// How much wider it is at its foot, a share.
    pub flare: f64,
}

/// Cloth sewn into a ring and put round a neck or a waist, `h` of it bunched up in `folds`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Scarf {
    /// Round it, and from edge to edge laid flat.
    pub w: f64,
    pub h: f64,
    /// What it goes round, as `Hang::along`'s places.
    pub at: String,
    pub folds: u32,
}

/// A garment made from the body it is worn on: a shell round it, cut off where it ends, taken
/// apart into flat pieces and given ease.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Wear {
    pub on: Shape,
    /// `shirt`, `trousers`, ..: where it ends is found by the body's bones. Empty: only by `cuts`.
    pub kind: String,
    /// How far down the arms, the legs and up the neck it goes, shares of each.
    pub sleeve: f64,
    pub leg: f64,
    pub neck: f64,
    /// How far it stands off the body.
    pub ease: f64,
    /// How much longer its pieces are than the way along the body, and how much wider than round it.
    pub long: f64,
    pub wide: f64,
    /// One skirt round both legs, wider by this many metres each metre down.
    pub skirt: Option<f64>,
    /// How far apart the edges of a front left open are.
    pub open: Option<f64>,
    /// It has lapels: the open front is cut away to a V that they turn back from.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub vee: bool,
    pub cuts: Vec<CutOff>,
    /// The edges that keep their place on the body.
    pub hold: Vec<String>,
    /// It goes on over the head, open at the face.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub hood: bool,
    /// Pieces drawn by hand, by name ("front", "back", "sleeve", "hood"): outlines in metres as
    /// each lies flat, up the body or down the arm. The cloth of that piece takes the drawn shape.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub pieces: Vec<(String, Vec<[f64; 2]>)>,
    /// How it hangs from the body where it is widest; None: cut to the body's own shape.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub fit: Option<crate::cloth::fit::Fit>,
    /// How much of the creases that wearing it leaves; 0 none.
    #[serde(skip_serializing_if = "is_none")]
    pub folds: f64,
    /// How ragged its lower edges are, 0 to 1; 0 cut straight.
    #[serde(skip_serializing_if = "is_none")]
    pub torn: f64,
}

fn is_none(x: &f64) -> bool { *x == 0. }

/// Where a garment ends: cut round where a plane meets it nearest `at`, all past it left out.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct CutOff {
    pub name: String,
    pub at: Spot,
    /// The way past it.
    pub way: [f64; 3],
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(untagged)]
pub enum Pin {
    /// `top`, `bottom`, `left`, `right`, `hem` or `corners`.
    Line(String),
    /// A place on the flat cloth.
    Flat([f64; 2]),
    /// The cloth's point nearest a place, where it is laid.
    At([f64; 3]),
}

/// What a fabric weighs (kg a square metre), and how it takes stretching, slanting (N a metre)
/// and bending (N m).
#[derive(Debug, Clone, Copy, PartialEq, Serialize, serde::Deserialize)]
pub struct Fabric {
    pub weight: f64,
    pub stretch: f64,
    pub shear: f64,
    pub bend: f64,
    /// How soon air stops it, a second.
    pub air: f64,
}

fn ser_some_xf<S: serde::Serializer>(xf: &Option<Xf>, s: S) -> Result<S::Ok, S::Error> {
    xf.map(|x| x.0).serialize(s)
}

impl Shape {
    pub fn name(&self) -> &'static str {
        match self {
            Shape::Box { .. } => "box",
            Shape::Sheet { .. } => "sheet",
            Shape::Lathe { .. } => "lathe",
            Shape::Tube { .. } => "tube",
            Shape::Loft { .. } => "loft",
            Shape::Mesh { .. } => "mesh",
            Shape::Solid(_) => "solid",
        }
    }
}

/// A shape in its place in an asset, with how it is painted and unwrapped.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Part {
    pub shape: Shape,
    pub mat: String,
    /// What the faces a cut made are of; `mat` when left out.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub inside: Option<String>,
    #[serde(serialize_with = "ser_xf")]
    pub xf: Xf,
    /// 0, 1 or 2: the axis the grain (U) follows when projected.
    pub grain: u8,
    pub uv: Uv,
    pub uvscale: f64,
    /// Wear painted on every face of the part, 0 to 1.
    pub wear_all: f64,
    /// Shift the projected UVs by a random amount, so like parts do not repeat the texture.
    pub offset: bool,
    /// Which call made it: the recipe line `art_where` answers with.
    pub span: Span,
}

fn ser_xf<S: serde::Serializer>(xf: &Xf, s: S) -> Result<S::Ok, S::Error> {
    xf.0.serialize(s)
}

/// How `done()` finishes an asset.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Done {
    /// `hull` (one convex hull), `boxes` (what `hull()` added) or `mesh` (the triangles themselves).
    pub collide: Collide,
    /// Reach of the occlusion rays in metres; 0 turns ambient occlusion off.
    pub ao: f64,
    /// Edges sharper than this many degrees stay sharp.
    pub sharp: f64,
    /// Sparser versions for far away, each a share of the triangles.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub lods: Vec<f64>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub shatter: Option<Shatter>,
    /// About how many triangles what was sculpted is thinned to.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub tris: Option<u32>,
    /// Every triangle of what is forged, also where pictures could hold its fine shape.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub full: bool,
}

/// An asset broken in pieces, each an asset of its own (`<name>_S00`).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Shatter {
    pub n: u32,
    pub seed: u64,
    /// How much longer pieces are along each axis: wood splits along its grain.
    pub along: [f64; 3],
    pub mat: String,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Collide {
    Hull,
    Boxes,
    Mesh,
    /// One simple body round it all, which costs a game least.
    Box,
    Ball,
    Capsule,
    /// No more than so many convex pieces, cut where that follows it best.
    Convex(u8),
    /// None at all: what is finished on the way to something else, such as a figure's body.
    No,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct HullBox {
    pub size: [f64; 3],
    #[serde(serialize_with = "ser_xf")]
    pub xf: Xf,
}

/// One asset: what `Asset(name)` collected until `done()`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct AssetRecipe {
    pub name: String,
    pub parts: Vec<Part>,
    pub hulls: Vec<HullBox>,
    pub done: Option<Done>,
    /// How it is painted, when `texture()` says so.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub texture: Option<crate::tex::Texture>,
    /// What `material()` says of those it is made of.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub stuffs: Vec<crate::tex::stuff::Stuff>,
    /// Land, water, a rock, a tree, or anything a cover lies on: as large as it is, and never painted by itself.
    #[serde(skip)]
    pub scenic: bool,
    /// Where it is handled, 0 to 1: in its materials once it is done.
    #[serde(skip)]
    pub used: Vec<crate::tex::field::Field>,
    pub span: Span,
}

/// A place on a figure: a point of the model, or from a bone (`hand_r`, `hand_r+0,0.1,0`).
#[derive(Debug, Clone, PartialEq, Serialize, serde::Deserialize)]
#[serde(untagged)]
pub enum Spot {
    At([f64; 3]),
    On(String),
}

/// Helper bones in a figure's arms and legs.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct TwistRecipe {
    /// How many share out the roll of each forearm, upper arm and thigh.
    pub count: u32,
    /// Bones that turn half of what each elbow, knee, wrist, shoulder and hip does.
    pub bend: bool,
    /// Half bones at the knuckles of a person's fingers too.
    pub fingers: bool,
    #[serde(skip)]
    pub span: Span,
}

/// Whether a figure is for a quick look ([`crate::cloth::drafted`]).
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub enum Draft {
    #[default]
    No,
    /// It may be one: what has to be made anew is made coarser, what is there whole is taken.
    May,
    /// It is one: some of its cloth is coarser than it will be. Nothing of it is ever taken for the finished one.
    Is,
}

/// Something with bones: what `Figure(name)` collected until `done()`, and its clips.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct FigureRecipe {
    pub name: String,
    pub base: Option<Base>,
    pub bones: Vec<BoneRecipe>,
    /// A body made whole (`human()`); `lumps` then melt into it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub human: Option<Box<crate::rig::human::build::HumanRecipe>>,
    /// The same for an animal or a monster (`beast()`).
    #[serde(skip_serializing_if = "Option::is_none")]
    pub beast: Option<Box<crate::rig::beast::build::BeastRecipe>>,
    /// Bones that keep its limbs' shape as they bend (`twist()`).
    #[serde(skip_serializing_if = "Option::is_none")]
    pub twist: Option<TwistRecipe>,
    pub lumps: Vec<LumpRecipe>,
    pub grow: Option<GrowRecipe>,
    pub parts: Vec<Worn>,
    pub clothes: Vec<Garment>,
    /// Pieces laid on it inside an outline or along a line (`panel()`, `cord()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub panels: Vec<PanelRecipe>,
    /// Armour that fits (`plate()`, `armor()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub plates: Vec<PlateRecipe>,
    /// Shoes and boots made on its feet (`shoes()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub shoes: Vec<ShoesRecipe>,
    /// Gloves made on its hands (`gloves()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub gloves: Vec<GlovesRecipe>,
    /// Hair as strands (`groom()`): grown on what is made, so nothing of it is in the body.
    #[serde(skip)]
    pub grooms: Vec<crate::groom::GroomRecipe>,
    /// What `tex.body()` says of its hair: the colour of its brows, and how much stubble it has.
    #[serde(skip)]
    pub hairs: Option<(Option<[f64; 3]>, f64)>,
    pub faces: Vec<FaceShape>,
    /// A body whose weights the skin takes; its own bones' nearness when left out.
    pub weights: Option<String>,
    pub done: Option<Finish>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub texture: Option<crate::tex::Texture>,
    /// What its skin has: lines, pores, scars (`skin()`); painted, so its body does not ask.
    #[serde(skip)]
    pub hides: Vec<crate::hide::HideRecipe>,
    /// What lies on it, skin and clothes: blood, wet, dirt (`stain()`); painted too.
    #[serde(skip)]
    pub stains: Vec<crate::hide::stain::StainRecipe>,
    /// Drawings on its skin (`ink()`), painted.
    #[serde(skip)]
    pub inks: Vec<crate::hide::ink::InkRecipe>,
    /// What is cut into its skin or grows out of it (`maw()`, `eye()`, `horn()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub grafts: Vec<crate::rig::graft::Graft>,
    /// Things simulated (`physics.sim()`): its bones are what moves in it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub sim: Option<Box<crate::physics::bake::Sim>>,
    /// Chains and ropes and what hangs on them (`chain()`).
    #[serde(skip)]
    pub hung: Vec<crate::physics::hang::Hung>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub stuffs: Vec<crate::tex::stuff::Stuff>,
    /// What its eyes are made of, when they have bones of their own (`eyes()`).
    #[serde(skip_serializing_if = "Option::is_none")]
    pub eyes: Option<String>,
    /// What its hands hold, and how they are held (`grip()`, `hand()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub holds: Vec<HoldRecipe>,
    #[serde(skip)]
    pub clips: Vec<ClipRecipe>,
    /// Where the clips of a set lie in a blend space (`locomotion()`): the manifest's.
    #[serde(skip)]
    pub blend: Vec<(String, Vec<crate::rig::set::Sample>)>,
    #[serde(skip)]
    pub draft: Draft,
    #[serde(skip)]
    pub span: Span,
}

/// A hand closed on something, or in a pose of its own, in every clip.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct HoldRecipe {
    pub hand: String,
    /// A bone it hangs on, or its material; what hangs on the hand when left out.
    pub what: Option<String>,
    /// Where on it, from that bone, in its axes; and the way its handle goes.
    pub at: Option<[f64; 3]>,
    pub axis: Option<[f64; 3]>,
    pub kind: Option<crate::rig::grip::Kind>,
    pub roll: f64,
    pub flip: bool,
    /// It is brought into the palm; else it stays where it is.
    pub seat: bool,
    pub pose: Option<String>,
    #[serde(skip)]
    pub span: Span,
}

/// A body from a file, to add to.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Base {
    pub path: String,
    /// Materials whose faces are left out.
    pub drop: Vec<String>,
    pub clips: bool,
    pub turn: f64,
    pub scale: f64,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct BoneRecipe {
    pub name: String,
    pub parent: Option<String>,
    pub at: Spot,
    pub rot: [f64; 3],
    /// A place to hold things: no skin hangs on it.
    pub socket: bool,
    #[serde(skip)]
    pub span: Span,
}

/// A muscle: a bar from `a` to `b`, or an egg at `a` with half sizes `r`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct LumpRecipe {
    pub bone: Option<String>,
    pub a: Spot,
    pub b: Option<Spot>,
    pub r: [f64; 3],
    pub rot: [f64; 3],
    pub melt: f64,
    pub mat: Option<String>,
    pub hollow: bool,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct GrowRecipe {
    pub cell: f64,
    pub soft: u32,
    pub tris: u32,
    #[serde(skip)]
    pub span: Span,
}

/// Clothes cut from the skin over `bones`.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Garment {
    pub mat: String,
    pub bones: Vec<String>,
    pub out: f64,
    pub soft: u32,
    /// The skin under it is left out.
    pub hide: bool,
    /// How it creases; none: it lies as the skin does.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub creases: Option<Creases>,
    /// It ends in a row of rings; none: if it is mail by its name.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub rings: Option<bool>,
    #[serde(skip)]
    pub span: Span,
}

/// How clothes cut to a body crease ([`crate::rig::crease`]).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Creases {
    /// How much cloth there is to spare, 1 a tailored jacket.
    pub much: f64,
    /// How broad one is, metres.
    pub wide: f64,
    /// How often its triangles are cut in four to hold the broad ones.
    pub fine: u32,
    /// Lines it is sewn along: it is held there, and puckers beside them.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub seams: Vec<Vec<([f64; 6], bool)>>,
    /// Lines it is pulled along, each from where it is held.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub pulls: Vec<Vec<([f64; 6], bool)>>,
}

/// A pair of shoes, made on the feet that wear them. What is left out is as its kind has it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct ShoesRecipe {
    pub kind: String,
    pub mat: String,
    /// What its cap, counter, bands and welt are of; `mat` when left out.
    pub trim: Option<String>,
    /// What else it has is of: its sole, lining, laces, metal and thread.
    pub under: Option<String>,
    pub lining: Option<String>,
    pub lace: Option<String>,
    pub metal: Option<String>,
    pub thread: Option<String>,
    /// How far up the leg it goes: 0 the ankle, 1 the knee.
    pub high: Option<f64>,
    /// What a high heel is of, how it is shaped, and how thick what is under the ball is besides the sole.
    pub post: Option<String>,
    pub shape: Option<String>,
    pub platform: Option<f64>,
    /// How thick its sole is under the ball, and how high its heel, metres; and how much longer its toe.
    pub sole: Option<f64>,
    pub heel: Option<f64>,
    pub toe: Option<String>,
    pub ahead: Option<f64>,
    /// How much wider than the leg its shaft is, metres, and how deep the folds it sinks into, 0 to 1.
    pub loose: Option<f64>,
    pub slouch: Option<f64>,
    /// How far its top is folded over, metres.
    pub cuff: Option<f64>,
    pub laces: Option<bool>,
    pub straps: Option<u32>,
    pub cap: Option<bool>,
    pub lugs: Option<bool>,
    pub stitch: bool,
    /// How much higher the body stands in them, metres; by its sole and heel when left out.
    pub lift: Option<f64>,
    /// Trousers put on before go into them; by how high they are when left out.
    pub tuck: Option<bool>,
    pub hide: bool,
    /// How many triangles, as shares of the usual.
    pub fine: f64,
    /// How many parts were worn when they were put on: what came later is over them.
    pub after: usize,
    #[serde(skip)]
    pub span: Span,
}

/// A pair of gloves, made on the hands that wear them. What is left out is as its kind has it.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct GlovesRecipe {
    pub kind: String,
    pub mat: String,
    /// What its bands, patches and cuff's edge are of; `mat` when left out.
    pub trim: Option<String>,
    pub lining: Option<String>,
    pub metal: Option<String>,
    pub thread: Option<String>,
    /// How far it goes up the arm from the wrist, and how much wider than the arm it ends, metres.
    pub cuff: Option<f64>,
    pub flare: Option<f64>,
    pub thick: Option<f64>,
    /// How much of each finger it covers, 0 to 1.
    pub fingers: Option<f64>,
    pub straps: Option<u32>,
    /// Patches on the palm and over the knuckles.
    pub pads: Option<bool>,
    pub stitch: bool,
    /// Sleeves put on before go into it; by its kind when left out.
    pub tuck: Option<bool>,
    pub hide: bool,
    pub fine: f64,
    /// How many parts were worn when they were put on: what came later is over them.
    pub after: usize,
    #[serde(skip)]
    pub span: Span,
}

/// A piece raised over what is worn, inside an outline or along a line ([`crate::rig::panel`]).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct PanelRecipe {
    pub name: String,
    pub mat: String,
    /// What its rolled edge is of; `mat` when left out.
    pub trim: Option<String>,
    /// Its lines: places inside the body with the way out, and whether each is a corner.
    pub outline: Vec<Vec<([f64; 6], bool)>>,
    /// A cord along its lines, so wide; none: what is inside them.
    pub along: Option<f64>,
    /// How far in from the outline it begins.
    pub inset: f64,
    pub out: f64,
    pub thick: f64,
    pub rim: f64,
    pub stiff: f64,
    /// How long its triangles' sides are.
    pub fine: f64,
    /// The material of a solid it lies on instead of the skin, a helmet: it goes with the bone that holds that.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub on: Option<String>,
    #[serde(skip)]
    pub span: Span,
}

/// The straps of a plate: of what, how many on one that is not a ready piece, and whether nothing on the other side of the body takes them.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Strapped {
    pub mat: String,
    pub many: u32,
    pub alone: bool,
}

/// A plate of armour: a stiff sheet stood round a line through some bones, over the skin of others.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct PlateRecipe {
    pub name: String,
    pub mat: String,
    /// What its rim and rivets are of; `mat` when left out.
    pub trim: Option<String>,
    /// Places its line goes through, from its upper end: `lowerarm_l`, `thigh_l:0.4+0,0,.01`. One
    /// alone is the middle of a ball, `up` its pole.
    pub along: Vec<String>,
    pub up: [f64; 3],
    /// Which way its middle looks, and how far round it goes, degrees.
    pub face: [f64; 3],
    pub arc: f64,
    /// Where along the line it is, shares of it; round a ball, degrees from the pole.
    pub reach: [f64; 2],
    /// The bones whose skin it goes over, and the plates made before that it lies on.
    pub over: Vec<String>,
    pub above: Vec<String>,
    /// Metres off the skin, thick, and the radius of its rolled rim.
    pub out: f64,
    pub thick: f64,
    pub rim: f64,
    /// Its outline, from the middle to the sides: metres its upper edge is higher, its lower edge
    /// lower; and shares of the arc it goes round, from its upper end to its lower.
    pub top: Vec<f64>,
    pub low: Vec<f64>,
    pub wide: Vec<f64>,
    /// The radius of its corners.
    pub round: f64,
    /// How taut it is over hollows: 0 follows the skin, 1 spans it all.
    pub stiff: f64,
    pub keel: f64,
    pub flutes: u32,
    pub flute: f64,
    /// Metres its upper and lower ends turn out, and its middle swells.
    pub flare: [f64; 2],
    pub bulge: f64,
    /// Where that is fullest, a share of its length from its upper end.
    pub full: f64,
    pub lames: u32,
    /// How much of each lame lies under the one above.
    pub lap: f64,
    /// How much of it all the last lame is, where it is not as long as the others: a gorget's rests on the shoulders under a collar
    /// of narrow ones. 0: all alike.
    pub yoke: f64,
    /// So many degrees of a ball about the first place of its line are its upper end, which stays under the plate before it as the
    /// joint there bends. 0: none.
    pub cap: f64,
    /// The bones its first lame hangs on and those its last does, with their shares.
    pub hold: [Vec<(String, f64)>; 2],
    pub rivets: u32,
    /// What their heads are: dome, flat or rose.
    pub head: String,
    /// A band this broad along its edges, beaten down by `step`; how deep the twist of its rolled edge is,
    /// a share of the roll; and how far a small point stands down from the middle of each lame.
    pub border: f64,
    pub step: f64,
    pub roped: f64,
    /// Every lame has its edge of the trim, not only the great one and the outermost.
    pub every: bool,
    pub cusp: f64,
    /// A fan of plate at the side that looks away from the body: how much taller, how much farther round, how far out.
    pub wing: [f64; 3],
    /// Out at its upper and its lower end as a ball is, metres: what slides under a cop round a joint keeps close to it.
    pub dome: [f64; 2],
    /// It hangs from its upper edge, each lame from the one above, and gives way to the leg under it.
    pub hang: bool,
    /// A helmet's plate is drawn as a helmet, not round a line: its kind, which plate of it, and how far it is open, degrees.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub helm: Option<(String, String, f64)>,
    /// Straps that close what is open of it, with buckles of `trim`.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub straps: Option<Strapped>,
    /// Middle across (-1 to 1) and down (0 to 1), and half sizes in the same.
    pub holes: Vec<[f64; 4]>,
    /// About how long its triangles' sides are.
    pub fine: f64,
    /// Skin well under it is left out.
    pub hide: bool,
    /// How many of the figure's parts were there before it: it goes over those that are worn.
    pub after: usize,
    #[serde(skip)]
    pub span: Span,
}

/// A solid on a figure: held whole by `bone`, as the body's skin under it is ("body", and when
/// left out and there is a body), or by the bones nearest each point ("auto").
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Worn {
    pub part: Part,
    pub on: Option<Spot>,
    pub bone: Option<String>,
    /// What it covers is left out, so it does not come through when the body moves.
    pub hide: bool,
    /// It swings as the body moves, on bones put in for it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub swing: Option<Swing>,
    /// Mounted on the surface it is bent to it, and `sink` metres in.
    pub bend: bool,
    pub sink: f64,
    /// One more part of the same thing as the one before it, and mounted where that is.
    pub with: bool,
    /// No bone was named for what is mounted: it goes with what it sits on.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub rides: bool,
    /// It hangs plumb from its place and turns there, on a bone of this name put in for it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub plumb: Option<String>,
}

/// How far something worn swings: 1 as its cloth does, less as if it were stiffer; and the most
/// bones it may take, 0 for as many as it needs.
#[derive(Debug, Clone, Copy, PartialEq, Serialize, serde::Deserialize)]
pub struct Swing {
    pub amount: f64,
    pub bones: u32,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct FaceShape {
    pub name: String,
    /// Centre, reach, and how far the middle moves.
    pub pulls: Vec<(Spot, f64, [f64; 3])>,
    #[serde(skip)]
    pub span: Span,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Finish {
    pub ao: f64,
    pub sharp: f64,
    pub lods: Vec<f64>,
    /// Every triangle of its armour and fittings in the model itself, none only in its pictures.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub full: bool,
    /// The most triangles it may have, all it wears with it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub tris: Option<u32>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct ClipRecipe {
    pub name: String,
    pub seconds: Option<f64>,
    pub fps: f64,
    pub looped: bool,
    pub acts: Vec<(Act, NoSpan)>,
    #[serde(skip)]
    pub span: Span,
}

/// A span that a key does not see.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct NoSpan(pub Span);

impl Serialize for NoSpan {
    fn serialize<S: serde::Serializer>(&self, s: S) -> Result<S::Ok, S::Error> {
        s.serialize_unit()
    }
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct KeyAt {
    pub t: f64,
    pub rot: Option<[f64; 3]>,
    pub at: Option<[f64; 3]>,
    pub ease: Ease,
}

/// How a key is left: `smooth` through it, `stop` at it, or how the way to the next one goes.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Ease {
    Smooth,
    Stop,
    Linear,
    Hold,
    /// Slow, then fast; and the other way.
    In,
    Out,
}

/// One thing done to a clip, in the order written.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Act {
    Key { bone: String, keys: Vec<KeyAt>, add: bool },
    Face { name: String, keys: Vec<(f64, f64)> },
    /// `body`: the rest of the body helps where the limb alone is too short.
    Reach { bone: String, to: Vec<(f64, Spot)>, pole: Option<Spot>, start: f64, end: Option<f64>, fade: f64, rot: Option<[f64; 3]>, held: Option<crate::rig::palm::Held>, chain: u32, body: bool },
    Aim { bone: String, to: Vec<(f64, Spot)>, start: f64, end: Option<f64>, fade: f64, most: f64 },
    /// No bones: every stand found.
    Plant { bones: Vec<String>, start: f64, end: Option<f64>, fade: f64 },
    /// Down on a knee, a seat, the floor, and up again.
    Go(crate::rig::go::Go),
    /// An idle, a blow, a leap, a wave: those that follow each other are one performance.
    Play(Box<crate::rig::acting::Play>),
    /// Stairs, a ladder, a ledge, water, the air: those that follow each other are one after the other.
    Roam(Box<crate::rig::roam::Roam>),
    /// What it is so far made livelier, retimed, or led into another.
    Polish(Box<crate::rig::polish::Polish>),
    /// A feeling, a text said, blinks, or eyes on something.
    Face2(Box<crate::rig::face::Face>),
    /// A hand that takes something, or is in a pose for a while.
    Grab(Box<crate::rig::grab::Grab>),
    /// Hands, knees, elbows, seat and feet put on what they rest on, and kept there. No parts: every rest found.
    Touch { parts: Vec<String>, start: f64, end: Option<f64>, fade: Option<f64> },
    /// What stands round the body through the whole clip, by name, and how high the floor is.
    Scene { things: Vec<(String, Shape)>, floor: Option<f64> },
    Walk(Box<Walk>),
    /// A clip of a file, or of this figure when there is no path.
    Use { path: Option<String>, clip: Option<String>, feet: bool, map: Vec<(String, String)> },
    Layer { clip: String, bones: Vec<String>, weight: f64, start: f64, fade: f64, add: bool },
    Spring { bone: String, stiff: f64, damp: f64, heavy: f64 },
    Clean(crate::rig::clean::Clean),
    Loop { blend: f64 },
    Speed { by: f64 },
    Trim { start: f64, end: f64 },
    Reverse,
    Mirror,
    /// `turn`: the way it faces too.
    RootMotion { turn: bool },
    InPlace { turn: bool },
    /// Turned on the spot by so many degrees to its left, in steps, from and to how that clip begins.
    Turn { by: f64, stand: String },
    /// What must be true of the finished clip: it moves nothing, and is checked with the rest.
    Expect(Expect),
    /// Handed over to weight: a blow, a fall, a stagger.
    Ragdoll(crate::physics::ragdoll::Ragdoll),
}

/// A bone's place over a time that the finished clip must keep: near a place (which may move),
/// still, or above or below a height; within `within` metres.
#[derive(Debug, Clone, PartialEq, Serialize, serde::Deserialize)]
pub struct Expect {
    pub bone: String,
    pub near: Vec<(f64, Spot)>,
    pub still: bool,
    pub above: Option<f64>,
    pub below: Option<f64>,
    pub within: f64,
    pub start: f64,
    pub end: Option<f64>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Walk {
    pub speed: f64,
    pub cycles: u32,
    /// Each foot, and when in the cycle it lands (0 to 1).
    pub legs: Vec<(String, f64)>,
    /// The share of the cycle a foot stands. What is `None` here suits the body and its speed.
    pub stand: Option<f64>,
    pub lift: Option<f64>,
    pub bob: Option<f64>,
    pub sway: Option<f64>,
    pub twist: Option<f64>,
    pub swing: Option<f64>,
    pub lean: Option<f64>,
    pub narrow: f64,
    pub crouch: f64,
    pub travel: bool,
    /// Degrees to its left through the whole clip.
    pub turn: f64,
    /// Where it goes, from the origin and ahead; its own `cycles` follow from that.
    pub path: Vec<[f64; 2]>,
    /// The clip it starts from standing as, and the one it stops as: empty for just standing.
    pub start: Option<String>,
    pub stop: Option<String>,
    /// Degrees to its left that it goes, its chest still ahead.
    #[serde(skip_serializing_if = "ahead")]
    pub way: f64,
    /// A manner, one of [`crate::rig::manner::STYLES`].
    #[serde(skip_serializing_if = "Option::is_none")]
    pub style: Option<String>,
    /// How it holds its chest and arms meanwhile: one of `stance()`.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub stance: Option<String>,
    /// How far the ground rises straight ahead and to its left, in degrees.
    #[serde(skip_serializing_if = "level")]
    pub slope: [f64; 2],
    /// It goes over what the scene holds: these things of it, or all when none is named.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub over: Option<Vec<String>>,
    /// Kilograms of what it carries: before it, on its shoulder or on its back, as its stance has them.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub load: Option<f64>,
}

impl Walk {
    /// A plain loop at a speed.
    pub fn at(speed: f64) -> Walk {
        Walk { speed, cycles: 1, legs: Vec::new(), stand: None, lift: None, bob: None, sway: None, twist: None, swing: None, lean: None, narrow: 0.75, crouch: 0., travel: false, turn: 0., path: Vec::new(), start: None, stop: None, way: 0., style: None, stance: None, slope: [0.; 2], over: None, load: None }
    }
}

fn level(slope: &[f64; 2]) -> bool { *slope == [0.; 2] }

fn ahead(way: &f64) -> bool { *way == 0. }

/// Where a mesh goes in a level (kit.py's `put`).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Placed {
    pub mesh: String,
    pub at: [f64; 3],
    /// Degrees round X, Y and Z.
    pub rot: [f64; 3],
    pub kind: String,
    pub props: serde_json::Map<String, serde_json::Value>,
    pub span: Span,
}

/// A finished picture a recipe describes: what `render/ask.rs` reads.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct RenderRecipe {
    pub name: String,
    pub ask: serde_json::Map<String, serde_json::Value>,
    pub span: Span,
}

/// An effect a recipe makes: what `fx/ask.rs` reads.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct EffectRecipe {
    pub name: String,
    pub ask: serde_json::Map<String, serde_json::Value>,
    pub span: Span,
}

/// Everything a recipe file said.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Recipe {
    pub assets: Vec<AssetRecipe>,
    pub figures: Vec<FigureRecipe>,
    pub placed: Vec<Placed>,
    /// A whole place (`world.place`): it stands before all that `placed` and `falls` put in it.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub place: Option<Box<crate::place::Place>>,
    /// Things let go of in the level (`physics.pile()`), left where they come to rest.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub falls: Vec<crate::physics::place::Fall>,
    /// Pictures that repeat (`tex.tile`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub tiles: Vec<crate::tex::Tile>,
    /// Materials laid on by how a surface faces (`tex.cover`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub covers: Vec<crate::tex::cover::Cover>,
    /// How its water looks (`tex.water`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub waters: Vec<crate::tex::water::Water>,
    /// Land that is written for an engine's own terrain too (`world.terrain(name=)`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub lands: Vec<(String, crate::world::land::Land)>,
    /// Pictures it asks for (`render`), drawn only when asked for by name.
    pub renders: Vec<RenderRecipe>,
    /// Orbs, beams and the rest (`effect`), for its pictures and for the game.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub effects: Vec<EffectRecipe>,
    /// Files the recipe reads (`solid.file`), with where it first says so.
    pub files: Vec<(String, Span)>,
    /// What `print()` wrote.
    pub printed: Vec<String>,
    /// Things that are legal but probably wrong, each with where and a fix.
    pub warnings: Vec<Warning>,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Warning {
    pub at: Span,
    pub message: String,
    pub fix: String,
}

/// A recipe that did not run: where, what, and what to change.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct RecipeError {
    pub at: Span,
    pub message: String,
    pub fix: Option<String>,
}

impl std::fmt::Display for RecipeError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}: {}", self.at, self.message)?;
        if let Some(fix) = &self.fix {
            write!(f, " (fix: {fix})")?;
        }
        Ok(())
    }
}

impl std::error::Error for RecipeError {}

fn none(x: &f64) -> bool {
    *x == 0.
}
