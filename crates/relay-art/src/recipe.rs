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
        }
    }
}

/// A shape in its place in an asset, with how it is painted and unwrapped.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Part {
    pub shape: Shape,
    pub mat: String,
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
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Collide {
    Hull,
    Boxes,
    Mesh,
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
    pub span: Span,
}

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

/// Everything a recipe file said.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Recipe {
    pub assets: Vec<AssetRecipe>,
    pub placed: Vec<Placed>,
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
