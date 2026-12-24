//! The same pictures drawn by the graphics card (docs/ART.md, "On the graphics card"): wgpu over Vulkan, its rays
//! followed by the card's own ray query, with no window. The processor's tracer is what this is held to; what the card
//! cannot do, or not now, is drawn by the processor instead, and the answer says why.
//!
//! `card` finds the card and keeps it, `store` what stays on it between pictures, `load` puts a picture's things there,
//! `air` what hangs in its air and `goes` what goes about, `pipes` readies the shaders of `wgsl/`, and `shoot` runs them;
//! `asks` is what else is asked of the scene then.

#[cfg(feature = "gpu")]
mod air;
#[cfg(feature = "gpu")]
mod asks;
#[cfg(feature = "gpu")]
mod card;
#[cfg(feature = "gpu")]
mod goes;
#[cfg(feature = "gpu")]
mod load;
#[cfg(feature = "gpu")]
mod pipes;
#[cfg(feature = "gpu")]
mod shoot;
#[cfg(feature = "gpu")]
mod store;

use super::eye::Eye;
use super::light::{Light, World};
use super::mood::{Hangs, Mote};
use super::relief::Relief;
use super::scene::{Catch, Thing};
use super::shoot::{Film, Shot};
use super::volume::Air;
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
    let mut card = card::hold()?;
    let done = shoot::film(&mut card, job);
    if card.well().is_err() {
        card.lost();
    }
    done
}

#[cfg(not(feature = "gpu"))]
pub fn film(_: &Job) -> Result<Done, String> {
    Err("this relay-art was built without it".into())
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
