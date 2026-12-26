//! How water is seen ([`crate::tex::water`]): its top leans with ripples that go down its UVs, is white
//! where the mesh says it breaks, and sends some light back from within. The same is in the Unreal
//! material the importer builds (`unreal_py/art_grown.py`).

use super::cover::Tile;
use crate::sculpt::grid::smoothstep;
use crate::tex::water as said;
use relay_mesh::math::V3;
use std::sync::Arc;

#[derive(Debug, Clone)]
pub struct Water {
    pub falls: bool,
    ripples: Arc<Tile>,
    white: Arc<Tile>,
    ripple: f32,
    foam: f32,
    metres: [f32; 2],
    /// What it sends back itself, and how much of what comes a metre meets.
    pub murk: Option<(V3, f32)>,
}

/// What is there on its top.
pub struct Top {
    /// How it leans along u and v.
    pub lean: [f32; 2],
    pub white: f32,
    pub color: V3,
}

/// The colour of foam in white light.
const FOAM: V3 = [0.84, 0.88, 0.90];

impl Water {
    pub fn new(of: &said::Water, ripples: Arc<Tile>, white: Arc<Tile>) -> Water {
        // Light that has gone in and come out again has some of the colour it goes through.
        let own: V3 = std::array::from_fn(|k| (of.color[k] as f32).powf(0.7) * 0.85);
        let murk = (of.murk > 0. && !of.falls).then_some((own, (of.murk * 1.1 / of.clear) as f32));
        Water { falls: of.falls, ripples, white, ripple: of.ripple as f32, foam: of.foam as f32, metres: of.metres.map(|m| m as f32), murk }
    }

    /// Its ripples and its foam, how much of each, and how many metres they go across.
    #[cfg(feature = "gpu")]
    pub(super) fn parts(&self) -> (&Arc<Tile>, &Arc<Tile>, [f32; 4]) {
        (&self.ripples, &self.white, [self.ripple, self.foam, self.metres[0], self.metres[1]])
    }

    /// How much of a fall is there, `marks` red saying how much of it there should be.
    #[inline]
    pub fn there(&self, uv: [f32; 2], marks: V3, foot: f32) -> f32 {
        let k = 1. / self.metres[1];
        let a = self.white.at(uv[0] * k, uv[1] * k, foot * k)[6];
        // What is thick there stays to the end; what is thin goes first. No two breadths of it are alike.
        let some = self.white.at(uv[0] * k * 0.23 + 0.41, uv[1] * k * 0.11 + 0.67, foot * k * 0.23)[6];
        smoothstep(0., 0.55, a * 1.75 + marks[0] * 0.80 * self.foam.min(1.5) - 1.94 + 0.62 * some)
    }

    pub fn top(&self, uv: [f32; 2], marks: V3, foot: f32) -> Top {
        let k = 1. / self.metres[0];
        if self.falls {
            let w = 1. / self.metres[1];
            let t = self.white.at(uv[0] * w, uv[1] * w, foot * w);
            return Top { lean: [t[3] * self.ripple, t[4] * self.ripple], white: 1., color: [t[0], t[1], t[2]] };
        }
        let fast = marks[2];
        // Two trains of them, one across the other; a little longer along the way it flows where it is fast. Four times as long they
        // were a picture drawn out.
        let long = 1. / (1.15 + 0.7 * fast);
        let a = self.ripples.at(uv[0] * k, uv[1] * k * long, foot * k);
        let b = self.ripples.at(uv[1] * k * 2.3 * long + 0.37, uv[0] * k * 2.3 + 0.61, foot * k * 2.3);
        let by = self.ripple * (0.10 + 1.05 * fast);
        let lean = [(a[3] + 0.35 * b[4]) * by, (a[4] + 0.35 * b[3]) * by];
        let w = 1. / self.metres[1];
        let near = self.white.at(uv[0] * w, uv[1] * w * long, foot * w)[0];
        let fine = self.white.at(uv[0] * w * 2.7 + 0.2, uv[1] * w * 2.7 * long + 0.7, foot * w * 2.7)[0];
        let net = near * 0.6 + fine * 0.4;
        // Lines of it go with the current, far drawn out: they say which way it runs.
        let lines = smoothstep(0.52, 0.80, self.white.at(uv[0] * w * 0.9 + 0.31, uv[1] * w * 0.07 + 0.17, foot * w * 0.9)[0]) * smoothstep(0.06, 0.30, fast);
        let much = ((marks[0] + 0.10 * lines) * self.foam).min(1.);
        // Little of it is a net of threads, all of it is white; its edge is bubbles, or it is smoke in the water.
        let white = smoothstep(0., 0.20, net * 0.95 + much * 0.98 - 0.90) * smoothstep(0.02, 0.2, much);
        // Where it falls it is drawn out into threads, dark water between them.
        let falls = smoothstep(0.55, 0.95, fast);
        if falls <= 0. { return Top { lean, white, color: FOAM } }
        let thread = |k: f32, o: f32| self.white.at(uv[0] * w * k + o, uv[1] * w * k * 0.11 + o * 1.7, foot * w * k)[0];
        let thick = thread(0.8, 0.13) * 0.6 + thread(2.3, 0.57) * 0.4;
        let drawn = smoothstep(0.02, 0.42, thick * 1.1 + much * 0.62 - 0.62);
        let k = 0.50 + 0.50 * smoothstep(0.15, 0.75, thick);
        Top { lean, white: white + (drawn - white) * falls, color: std::array::from_fn(|i| FOAM[i] * (1. + (k.powf([1.25, 1.05, 0.95][i]) - 1.) * falls)) }
    }
}
