//! What a painting leaves for the next one of the same layout. A coat with another colour changes the pixels of its own
//! material and nothing else of them than their colours: where the seams and scratches run, how high the paint stands and
//! what lies in shade is as it was. So those pixels alone are painted again, over the pictures there are.

use super::field::{Field, Scene};
use super::orn::Sheets;
use super::paint::Ask;
use super::{Kind, Layer};
use std::sync::{Arc, Mutex};

/// Of no material that is painted.
pub const NOTHING: u8 = u8::MAX;
/// Larger pictures' painted heights are not kept: each is a number a pixel, for every width anything asks for.
const TALL: usize = 2048;

/// Of a pixel: which, its colour, and its shade, roughness and metal.
pub type Raw = (u32, [u8; 3], [u8; 3]);

/// A painting, and all that it was made with.
pub struct Painted {
    side: usize,
    margin: usize,
    deep: bool,
    grain: Option<f32>,
    layers: Vec<Option<Vec<Layer>>>,
    over: Vec<Layer>,
    shade: Option<Field>,
    /// What was found on the model for it: none while another painting has it.
    found: Mutex<Option<Found>>,
    /// Which material each pixel is of.
    pub kinds: Arc<Vec<u8>>,
    /// The pixels where two stuffs meet, as they were before they were mixed.
    pub raw: Arc<Vec<Raw>>,
    /// The painted pixel nearest to each.
    pub from: Arc<Vec<u32>>,
    pub sums: Vec<Sum>,
    pub files: Vec<(Kind, Arc<Vec<u8>>)>,
    pub notes: Vec<String>,
}

/// Lines and ornament laid on it, its painted heights; and whether anything asks for the points round each place.
pub struct Found { pub scene: Scene, pub sheets: Option<Sheets>, pub marked: bool }

/// Of one material: how many pixels, how bright they are together, how many are all but black and all but white. Whole
/// numbers, so that it is the same in whatever order they are added up.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Sum { all: u64, bright: u64, dark: u64, light: u64 }

impl Sum {
    pub fn add(&mut self, bright: f32) {
        self.all += 1;
        self.bright += (bright as f64 * 4_294_967_296.) as u64;
        self.dark += u64::from(bright < 0.04);
        self.light += u64::from(bright > 0.97);
    }

    pub fn with(&mut self, o: &Sum) {
        *self = Sum { all: self.all + o.all, bright: self.bright + o.bright, dark: self.dark + o.dark, light: self.light + o.light };
    }

    /// How bright it is on average, and the shares that are all but black and all but white.
    pub fn said(&self) -> [f32; 3] {
        let all = self.all.max(1) as f64;
        [self.bright as f64 / 4_294_967_296. / all, self.dark as f64 / all, self.light as f64 / all].map(|x| x as f32)
    }
}

/// What has to be found on the model or was worked out beside it, not only reckoned from numbers.
fn found(f: &Field) -> bool {
    use Field::*;
    !matches!(f, Num(_) | Axis(_) | Flat(_) | Facing(_) | Toward(..) | Ball { .. } | Room(..) | Near { .. } | Part | Op { .. } | Step { .. } | Curve { .. } | Wave { .. } | Pow { .. })
}

/// Whether some coats lie as others do, and differ in no more than colour, gloss and what of metal they are.
fn alike(a: &[Layer], b: &[&Layer]) -> bool {
    let leaves = |l: &Layer| -> Vec<Field> { let mut out = Vec::new(); l.fields().for_each(|f| f.each(&mut |x| if found(x) { out.push(x.clone()) })); out };
    let shapes = |l: &Layer| l.height.is_some() || l.fill > 0. || l.level > 0. || l.alpha.is_some() || l.grain.is_some();
    a.len() == b.len() && a.iter().zip(b).all(|(a, b)| {
        a.height == b.height && a.level == b.level && a.fill == b.fill && a.alpha == b.alpha && a.grain == b.grain && a.glow.is_some() == b.glow.is_some()
            && (a.mask == b.mask || !shapes(a) && a.mask.is_some() == b.mask.is_some()) && leaves(a) == leaves(b)
    })
}

impl Painted {
    #[allow(clippy::too_many_arguments)]
    pub fn new(ask: &Ask, mut found: Found, kinds: Arc<Vec<u8>>, raw: Arc<Vec<Raw>>, from: Arc<Vec<u32>>, sums: Vec<Sum>, files: Vec<(Kind, Arc<Vec<u8>>)>, notes: Vec<String>) -> Painted {
        if ask.side > TALL { found.scene.relief.clear() }
        Painted {
            side: ask.side, margin: ask.margin, deep: ask.deep, grain: ask.grain, layers: ask.layers.iter().map(|l| l.as_ref().map(|l| l.iter().map(|l| (*l).clone()).collect())).collect(),
            over: ask.over.iter().map(|l| (*l).clone()).collect(), shade: ask.shade.clone(), found: Mutex::new(Some(found)), kinds, raw, from, sums, files, notes,
        }
    }

    /// Which materials have to be painted again for what is asked now, and what was found on the model; none when it is
    /// another painting altogether.
    pub fn again(&self, ask: &Ask) -> Option<(Vec<bool>, Found)> {
        let same = self.side == ask.side && self.margin == ask.margin && self.deep == ask.deep && self.grain == ask.grain && self.shade == ask.shade && self.layers.len() == ask.layers.len()
            && self.over.len() == ask.over.len() && self.over.iter().zip(&ask.over).all(|(a, b)| a == *b);
        if !same { return None }
        let some: Vec<bool> = self.layers.iter().zip(&ask.layers).map(|(a, b)| match (a, b) {
            (None, None) => Some(false),
            (Some(a), Some(b)) if a.len() == b.len() && a.iter().zip(b).all(|(a, b)| a == *b) => Some(false),
            (Some(a), Some(b)) if alike(a, b) => Some(true),
            _ => None,
        }).collect::<Option<_>>()?;
        let asks = |l: &Layer| l.fields().any(|f| { let mut any = false; f.each(&mut |x| any |= matches!(x, Field::Raised { .. } | Field::Sunk { .. })); any });
        let relief = ask.layers.iter().zip(&some).filter(|(_, s)| **s).flat_map(|(l, _)| l.iter().flatten()).chain(&ask.over).any(|l| asks(l));
        if relief && self.side > TALL { return None }
        Some((some, self.found.lock().unwrap_or_else(|e| e.into_inner()).take()?))
    }

    pub fn file(&self, k: Kind) -> Option<&Arc<Vec<u8>>> { self.files.iter().find(|f| f.0 == k).map(|f| &f.1) }

    pub fn bytes(&self) -> usize {
        let found = self.found.lock().unwrap_or_else(|e| e.into_inner());
        let of = found.as_ref().map_or(0, |f| f.scene.relief.iter().map(|r| r.1.len() * 4).sum::<usize>() + f.scene.marks.iter().map(|m| m.1.len() * 4).sum::<usize>());
        self.kinds.len() + self.raw.len() * 12 + self.from.len() * 4 + self.files.iter().map(|f| f.1.len()).sum::<usize>() + of
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::engine::Engine;
    use crate::tex::Maps;

    /// A box with a lid: worn, scratched and dirty where that shows, a glowing line and holes in the lid.
    fn made(e: &Engine, lid: &str, wear: &str, glow: &str) -> Arc<Maps> {
        let text = format!(
            "a = Asset('A')\na.add(solid.box((.4, .3, .2), bev=.01), 'Wood')\na.add(solid.box((.3, .3, .05), at=(0, 0, .13), bev=.01), 'Lid')\na.add(solid.ball(.05, at=(0, 0, .2)), 'Lamp')\n\
             a.texture({{'Wood': tex.like('oak'), 'Lid': [tex.layer(color='{lid}', rough=.5, height=tex.noise('fbm', .05) * .003), tex.layer(color='#222222', mask=tex.edge(.01) * {wear}), tex.layer(color='#403020', mask=tex.sunk(.02, .001))],\
             'Lamp': [tex.layer(color='#101010', glow='{glow}')]}}, size=256).done()\n");
        e.build("t.star", &text, &[]).unwrap_or_else(|e| panic!("{e}")).1[0].built.finished.maps.clone().unwrap()
    }

    #[test]
    fn a_colour_is_painted_over_what_was_there() {
        let e = Engine::default();
        let same = |a: &Maps, b: &Maps| a.files.len() == b.files.len() && a.files.iter().zip(&b.files).all(|(a, b)| a.0 == b.0 && a.1 == b.1) && [a.said.mean, a.said.dark, a.said.light] == [b.said.mean, b.said.dark, b.said.light] && a.said.notes == b.said.notes;
        let first = made(&e, "#884422", ".5", "#ffaa00");
        for (k, (lid, wear, glow)) in [("#226688", ".5", "#ffaa00"), ("#226688", ".9", "#ffaa00"), ("#226688", ".9", "#00aaff"), ("#884422", ".5", "#ffaa00")].into_iter().enumerate() {
            let (now, new) = (made(&e, lid, wear, glow), made(&Engine::default(), lid, wear, glow));
            assert!(same(&now, &new), "{k}: another picture than one painted whole");
            // It is the very normal map that was there: nothing of how it stands was painted.
            assert!(Arc::ptr_eq(now.get(Kind::Normal).unwrap(), first.get(Kind::Normal).unwrap()), "{k}: painted whole");
        }
    }
}
