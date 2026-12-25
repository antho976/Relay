//! The same pictures drawn by the graphics card (docs/ART.md, "On the graphics card"): wgpu over Vulkan, its rays
//! followed by the card's own ray query, with no window. The processor's tracer is what this is held to; what the card
//! cannot do, or not now, is drawn by the processor instead, and the answer says why.
//!
//! `card` finds the card and keeps it, `store` what stays on it between pictures, `load` puts a picture's things there,
//! `air` what hangs in its air and `goes` what goes about, `pipes` readies the shaders of `wgsl/`, and `shoot` runs them;
//! `asks` is what else is asked of the scene then.
//!
//! Something new the processor's tracer can draw comes over like this; until it has, [`load::load`] says no to it in
//! words, so that the processor draws the picture and none is wrong in silence:
//!
//! - **What a material does with light:** its numbers in `Mat` (load.rs, base.wgsl), read in `made_of` (stuff.wgsl) into
//!   `Surface`, and answered for in `shares`, `answer` and `bounce` (surface.wgsl), each the twin of one in surface.rs.
//! - **A kind of thing to meet that is no triangle:** boxes in a tree of their own under a mask of their own, as `hair.rs` grows
//!   them for strands. hair.wgsl finds the nearest of them and what they leave of a light, and says how one is lit; `step`
//!   (walk.wgsl) asks it where a way meets one, and a light is aimed for in the one place all of them are.
//! - **Many of one thing:** they are so already. A mesh lies on the card once, by what is in it, and each place it is put
//!   in is an `Inst` and a place in the tree over all.
//! - **What hangs in the air:** `air.rs` lays it down, and the air of a wide view with it (far.wgsl), `glow.rs` light with a shape of its own (glow.wgsl), `softly` and `along` (air.wgsl) go through it, and mist.wgsl finds the
//!   light in it beforehand. A picture without air has a shader without any of it (`With`).
//! - **Numbers are drawn in the processor's order:** then each path is the same path, and `tests/gpu.rs` finds what is
//!   wrong to a hundredth of a percent, not to the noise. Add the new thing to its lists first.

#[cfg(feature = "gpu")]
mod air;
#[cfg(feature = "gpu")]
mod asks;
#[cfg(feature = "gpu")]
mod card;
#[cfg(feature = "gpu")]
mod clock;
#[cfg(feature = "gpu")]
mod cover;
#[cfg(feature = "gpu")]
mod glow;
#[cfg(feature = "gpu")]
mod goes;
#[cfg(feature = "gpu")]
mod hair;
#[cfg(feature = "gpu")]
mod load;
#[cfg(feature = "gpu")]
mod pipes;
#[cfg(feature = "gpu")]
mod shoot;
#[cfg(feature = "gpu")]
mod store;

use super::eye::Eye;
use super::far::Net;
use super::hair::Comb;
use super::light::{Light, World};
use super::mood::{Hangs, Mote};
use super::relief::Relief;
use super::scene::{Catch, Thing};
use super::shoot::{Film, Shot};
use super::sky::Plate;
use super::volume::Air;
use crate::fx::Glows;
use relay_mesh::math::V3;
use std::sync::Arc;

/// Who drew a picture, when it was the card.
pub const CARD: &str = "graphics card";

/// One picture to be drawn: what [`super::scene::Scene`] is made of, and how it is looked at.
pub struct Job<'a> {
    /// The same things at each of an odd number of moments ([`super::scene::Scene::over`]).
    pub moments: &'a [&'a [Thing<'a>]],
    /// What never gets so many metres from its middle place stands still.
    pub least: f32,
    pub air: &'a Air,
    pub hair: Option<&'a Comb>,
    /// The sky as the eye has it, and what the air of a wide view is worked out from.
    pub sky: Option<(&'a Plate, Option<&'a Net>)>,
    /// Light with a shape; what of it is aimed for is among the lights already.
    pub glows: Option<&'a Glows>,
    pub lights: &'a [Light],
    pub world: &'a Arc<World>,
    pub catch: Option<Catch>,
    pub eye: &'a Eye,
    pub shot: &'a Shot,
    /// The subject's middle and reach, for light that is kept and shared ([`super::pool`]).
    pub pool: Option<(V3, f32)>,
    /// With what gives light by itself.
    pub glow: bool,
    /// Motes that are asked about once it is drawn.
    pub motes: &'a [Hangs],
    /// With its relief: how far off the nearest and the farthest of the subject are.
    pub relief: Option<[f32; 2]>,
    /// The most bytes it may take on the card; without, a share of what is free.
    pub most: Option<u64>,
    /// How large its first pieces are, of what they would be: a card that others keep busy gets small ones, and it does not show.
    pub pieces: f64,
}

/// What came of it.
pub struct Done {
    pub film: Film,
    pub notes: Vec<String>,
    /// Something goes about while the picture is taken.
    pub moves: bool,
    /// Held on the card for it.
    pub bytes: usize,
    /// Of each mote asked about, what light it hangs in; none for one that is hidden.
    pub motes: Vec<Option<Mote>>,
    pub relief: Option<Relief>,
}

/// Draws it on the card; or says why that cannot be, and then nothing is lost but a moment.
#[cfg(feature = "gpu")]
pub fn film(job: &Job) -> Result<Done, String> {
    // Time spent on another picture's turn is none of this one's.
    let from = std::time::Instant::now();
    let mut card = card::hold()?;
    let shot = Shot { until: job.shot.until.map(|u| u + from.elapsed()), ..job.shot.clone() };
    // Whoever has the card takes up no other work while it splits its own: the next frame of a strip would wait for the card.
    let on: &mut card::Card = &mut card;
    let done = crate::threads::apart(crate::threads::allowed().min(6), || shoot::film(on, &Job { shot: &shot, ..*job }))?;
    if card.well().is_err() {
        card.lost();
    } else {
        card.pipes.keep();
    }
    done
}

#[cfg(not(feature = "gpu"))]
pub fn film(_: &Job) -> Result<Done, String> {
    Err("this relay-art was built without it".into())
}

/// Lets no more work to the card, waits for what it is at and lets go of it: what the end of the program begins with
/// ([`crate::jobs::wind_up`]). How it was left.
#[cfg(feature = "gpu")]
pub fn rest() -> &'static str {
    card::rest()
}

#[cfg(not(feature = "gpu"))]
pub fn rest() -> &'static str {
    "not in use"
}

/// The card's name, or why there is none.
#[cfg(feature = "gpu")]
pub fn name() -> Result<String, String> {
    card::hold().map(|c| c.name.clone())
}

#[cfg(not(feature = "gpu"))]
pub fn name() -> Result<String, String> {
    Err("this relay-art was built without it".into())
}
