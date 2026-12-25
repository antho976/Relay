//! Finished pictures (docs/ART.md, "Renders"): a path tracer for menu art, icons, sprites and
//! promo pictures. [`ask`] is what one is asked for with, [`scene`] what is in it, [`trace`] a path
//! of light through that, [`shoot`] a picture from many, and [`draw`] puts it all together.

pub mod aloft;
pub mod around;
pub mod ask;
pub mod calls;
pub mod cover;
pub mod crowd;
pub mod far;
pub mod sky;
pub mod draw;
mod early;
pub mod exr;
pub mod eye;
mod filed;
pub mod flame;
pub mod gpu;
pub mod hair;
mod keep;
mod lamps;
mod meter;
mod took;
pub mod light;
mod local;
pub mod material;
pub mod pool;
pub mod relief;
pub mod rest;
pub mod sample;
mod shaped;
pub(crate) mod stand;
pub mod scene;
pub mod shoot;
pub mod surface;
pub mod mood;
pub mod trace;
pub mod volume;
pub mod water;
