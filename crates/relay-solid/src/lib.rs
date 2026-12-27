//! A design's 3D models (`relay_bus::design::model`) drawn with no window and no graphics card.
//!
//! [`Mesh::new`] makes a model's solids, and the `.glb` or `.stl` file it names, into triangles;
//! [`draw`] pictures them from a [`Sight`]: in depth, turned as the person turns it, or flat
//! from the front, the side, the top, or the three on one sheet ([`panes`] says where each is,
//! for whoever writes its sizes beside it). [`pick`] says which part is under a point.
//!
//! A `.glb` that has clips is seen at any time of one ([`Mesh::posed`]). [`join`] puts clips
//! that were exported apart into the file of what they move, and [`write()`] is a drawn model as
//! a `.glb`, for a game.
//!
//! The toolkit of the v5 window gives an app no way to the graphics card's own 3D, so this is
//! a rasterizer on the processor, made for that: a picture is drawn in bands of rows by several
//! threads, each holding the depths of its own band and no more, and where the four samples of a
//! pixel fall on one triangle they are lit once. Shadows come from a map made once for a mesh.
//! Nothing here keeps a thread or a picture between two calls.

mod draw;
// Read by tests/c_file.rs of relay-art, which holds the C of the same against them.
#[doc(hidden)]
pub mod file;
#[doc(hidden)]
pub mod mesh;
mod pack;
#[doc(hidden)]
pub mod rig;
mod shapes;
mod shadow;
pub mod studio;

pub use draw::{draw, panes, pick, Camera, Pane, Picture, Shot, Sight};
pub use file::{read, Decode, File};
pub use mesh::{Mesh, PartOf};
pub use pack::{join, write};
pub use rig::Clip;

type V3 = [f32; 3];

fn add(a: V3, b: V3) -> V3 {
    [a[0] + b[0], a[1] + b[1], a[2] + b[2]]
}

fn sub(a: V3, b: V3) -> V3 {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

fn mul(a: V3, by: f32) -> V3 {
    [a[0] * by, a[1] * by, a[2] * by]
}

fn dot(a: V3, b: V3) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

fn cross(a: V3, b: V3) -> V3 {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}

fn unit(a: V3) -> V3 {
    let long = dot(a, a).sqrt();
    if long > 1e-20 { mul(a, 1. / long) } else { [0., 1., 0.] }
}

/// The whole number at or under `n`, and at or over it, for what fits in 32 bits: the processors
/// this is built for round by a call into the maths library, and a picture asks millions of times.
/// Past 32 bits `ceil`, which rows are cut by, stops at their end. `floor`, which every sample of
/// a texture or a shadow is looked up by, wraps there as a release build always did: a saturating
/// one is five instructions more. A texture's places are kept far inside 32 bits when its file is
/// read, and a shadow's map takes what wrapped as past its edge, which it is.
fn floor(n: f32) -> i32 {
    let whole = n as i32;
    whole.wrapping_sub(i32::from(whole as f32 > n))
}

fn ceil(n: f32) -> i32 {
    let whole = n as i32;
    whole.saturating_add(i32::from((whole as f32) < n))
}

/// How many threads a picture is drawn with: half the machine's, eight at most, so a model that
/// is being turned leaves the rest to whatever else runs.
fn threads() -> usize {
    static COUNT: std::sync::OnceLock<usize> = std::sync::OnceLock::new();
    *COUNT.get_or_init(|| std::thread::available_parallelism().map_or(1, |n| (n.get() / 2).clamp(1, 8)))
}

/// Does `work` on each of `jobs`, several at a time. Each thread makes itself what it works in
/// (`own`) once, and keeps it from job to job.
fn share<T: Send, S>(jobs: Vec<T>, own: impl Fn() -> S + Sync, work: impl Fn(&mut S, T) + Sync) {
    let count = threads().min(jobs.len());
    let left = std::sync::Mutex::new(jobs.into_iter());
    let next = || left.lock().unwrap_or_else(|held| held.into_inner()).next();
    let one = || {
        let mut held = own();
        while let Some(job) = next() {
            work(&mut held, job);
        }
    };
    if count <= 1 {
        return one();
    }
    std::thread::scope(|scope| {
        for _ in 1..count {
            scope.spawn(one);
        }
        one();
    });
}
