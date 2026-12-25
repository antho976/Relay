//! What is laid on surfaces by the world's metres ([`crate::render::cover`]) and water ([`crate::render::water`]) on the
//! card: their tiles with each smaller copy, and the numbers they are laid by (`wgsl/cover.wgsl`).

use super::store::Store;
use crate::render::cover::{Cover, Tile};
use crate::render::water::Water;
use std::any::Any;
use std::sync::{Arc, Weak};

type Card<'a> = (&'a wgpu::Device, &'a wgpu::Queue);

/// Where it is said how many copies a tile has, and of each where it lies and how large it is.
fn tile(store: &mut Store, card: Card, t: &Arc<Tile>) -> Result<u32, String> {
    let mut words = vec![t.levels().len() as u32];
    for (side, px) in t.levels() {
        let owner: Weak<dyn Any + Send + Sync> = Arc::<Tile>::downgrade(t);
        words.extend([store.known(card.0, card.1, owner, px.as_flattened())?.0, *side as u32]);
    }
    store.own(card.0, card.1, &words)
}

pub(super) fn cover(store: &mut Store, card: Card, c: &Cover) -> Result<u32, String> {
    let (of, tiles, open, wide) = c.parts();
    let bits = |x: f64| (x as f32).to_bits();
    let mut words = vec![of.seed, of.coats.len() as u32, of.along as u32, wide.to_bits()];
    words.extend([of.bands, of.band, of.streaks, of.uneven, of.wear, of.dirt, of.wet.unwrap_or(0.)].map(bits));
    words.push(of.wet.is_some() as u32);
    words.extend(of.stain.iter().map(|x| bits(*x)));
    words.push(bits(of.rain.unwrap_or(0.)));
    for ((k, t), open) in of.coats.iter().zip(tiles).zip(open) {
        let h = k.height.unwrap_or_default();
        words.push(tile(store, card, t)?);
        words.extend([k.metres, k.up[0], k.up[1]].map(bits));
        words.push(k.height.is_some() as u32);
        words.extend([h[0], h[1], k.share, k.patch, k.ragged, k.low, k.bed, k.path, k.mean[0], k.mean[1], k.mean[2], k.mean[3]].map(bits));
        words.extend([open.to_bits(), bits(k.dry), bits(k.far)]);
        words.resize(words.len().next_multiple_of(8), 0);
    }
    store.own(card.0, card.1, &words)
}

pub(super) fn water(store: &mut Store, card: Card, w: &Water) -> Result<u32, String> {
    let (ripples, white, by) = w.parts();
    let mut words = vec![w.falls as u32, tile(store, card, ripples)?, tile(store, card, white)?];
    words.extend(by.map(f32::to_bits));
    let (own, per) = w.murk.unwrap_or_default();
    words.extend(own.iter().chain([&per]).map(|x| x.to_bits()));
    store.own(card.0, card.1, &words)
}
