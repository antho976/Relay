//! A sky and its air told to an engine: the picture of it, its sun, and what its fog has to be for things to
//! fade there as they do here. All in Unreal's own numbers (centimetres, Y the other way), and in its own
//! light: what is 1 bright here is a candela a square metre there, so nothing has to be weighed by eye.

use super::light::way_of;
use super::sample::hash;
use super::sky::Weather;
use rayon::prelude::*;
use relay_mesh::math::{add, mul, unit, V3};
use serde_json::{json, Value};
use std::f32::consts::{LN_2, PI, TAU};

/// How a mist throws light on, on the whole and towards the sun: as [`super::far`] has it.
const AHEAD: f32 = 0.55;

fn round(x: f32) -> f64 {
    // Five places of it, whatever its size.
    if x == 0. || !x.is_finite() { return 0. }
    let by = 10f64.powi(4 - (x.abs() as f64).log10().floor() as i32);
    (x as f64 * by).round() / by
}

fn three(c: V3) -> [f64; 3] {
    c.map(round)
}

impl Weather {
    /// All of it round about as an OpenEXR picture, `wide` across, the middle column +Y, without the sun's disc.
    pub fn picture(&self, wide: usize) -> Vec<u8> {
        let fine = TAU / wide as f32;
        let px: Vec<V3> = (0..wide * wide / 2).into_par_iter().with_min_len(64).map(|i| {
            let (x, y) = (i % wide, i / wide);
            let u = crate::tex::noise::unit(hash(i as u32 ^ 0x51));
            self.seen(way_of((x as f32 + 0.5) / wide as f32, (y as f32 + 0.5) / (wide / 2) as f32), fine, u, true, false)
        }).collect();
        super::exr::write(wide, wide / 2, &px)
    }

    /// What an engine has to know of it. `low`: the lowest ground, where mist lies when nobody said how high.
    pub fn told(&self, low: f32, sunlit: [f32; 2]) -> Value {
        let hid = self.hid();
        // Over the disc, since a cloud's edge may cross it.
        let open = (0..16).map(|i| {
            let (s, c) = (i as f32 * 2.399_963).sin_cos();
            let r = (i as f32 / 16.).sqrt() * 0.0045;
            self.clouds(unit(add(self.way, [s * r, c * r, c * s * r])), 1e-3, 0.5).1
        }).sum::<f32>() / 16.;
        let sun = mul(self.sun, 1. - hid);
        let mut v = json!({
            "sun": {
                // The way its light goes, Y the other way round.
                "way": three([-self.way[0], self.way[1], -self.way[2]]), "lux": three(sun), "angle": round(0.6 + 6. * hid),
                "disc": three(mul(self.disc(), open * (1. - hid))),
            },
            "shade": three(self.shade),
        });
        let Some(a) = &self.ask.air else { return v };
        // Round about: what far things fade to, and what near air has before it.
        const WAYS: usize = 32;
        let (mut edge, mut blue) = ([0f32; 3], [0f32; 3]);
        for i in 0..WAYS {
            let (s, c) = ((i as f32 + 0.5) / WAYS as f32 * TAU).sin_cos();
            edge = add(edge, mul(self.edge([s, c, 0.]), 1. / WAYS as f32));
            blue = add(blue, mul(self.open(unit([s, c, 0.45])), 1. / WAYS as f32));
        }
        let hg = |g: f32, cos: f32| { let d = 1. + g * g - 2. * g * cos; (1. - g * g) / (4. * PI * d * d.sqrt()) };
        let tint = a.color.unwrap_or([1.; 3]);
        // What a hill shades is lit by the sky alone, as [`super::far`] has it.
        let [lit, toward_it] = sunlit.map(|o| 1. - a.rays * (1. - o));
        let mist: V3 = std::array::from_fn(|k| (self.sun[k] * lit * 0.92 / (4. * PI) + self.shade[k] * 0.86) * tint[k]);
        let toward: V3 = std::array::from_fn(|k| self.sun[k] * toward_it * 0.92 * AHEAD * (hg(0.72, 0.93) - 1. / (4. * PI)).max(0.) * tint[k]);
        let far: V3 = std::array::from_fn(|k| (blue[k] * (1. - 0.65 * lit) + edge[k] * 0.65 * lit) * (0.42 + 0.58 * lit));
        // Its fog halves by powers of two over thousandths of a centimetre: what a metre stops, and in how many
        // metres up it is e times thinner, in those.
        let (thick, falls) = (|stops: f32| 10. * stops / LN_2, |by: f32| 10. / (by * LN_2));
        let level = a.level.unwrap_or(low);
        let haze = thick(1.07 / a.far);
        let mut fog = json!({"height": round(low * 100.), "density": round(haze), "falloff": round(falls(1400.)), "light": three(far), "sunward": three(mul(self.sun, 0.05)), "narrow": 4., "rays": round(a.rays)});
        if a.mist > 0. {
            // One that lies flat has its top where the other is half gone.
            let (up, by, much) = if a.flat > 0.5 { (level + a.mist, a.mist * 0.12, 0.5) } else { (level, a.mist / (LN_2 * 1.6), 1.) };
            fog["mist"] = json!({"density": round(thick(much / a.thick)), "falloff": round(falls(by.max(0.2))), "offset": round((up - low) * 100.)});
            // One colour has to do for both: each counts for as much of it as it is thick, and over the mist, where hills
            // stand before the sun, nothing glows towards it.
            let share = thick(much / a.thick) / (thick(much / a.thick) + haze);
            fog["light"] = json!(three(std::array::from_fn(|k| far[k] * (1. - share) + mist[k] * share)));
            fog["sunward"] = json!(three(mul(toward, share * share)));
            fog["narrow"] = json!(10.);
        }
        v["fog"] = fog;
        v
    }
}

#[cfg(test)]
mod tests {
    use super::super::sky::SkyAsk;
    use super::*;

    #[test]
    fn a_fog_told_to_the_engine_hides_as_much_as_here() {
        let w = Weather::new(&SkyAsk::read(&json!({"kind": "clear", "sun": [90, 30], "air": {"far": 1000, "mist": 40, "thick": 100}})).unwrap());
        let v = w.told(5., [1.; 2]);
        let f = |a: &Value| a.as_f64().unwrap();
        // The engine's own arithmetic (HeightFogCommon.ush): a way of 1000 m along the ground, at the fog's own height.
        let left = |density: f64, metres: f64| 2f64.powf(-(density / 1000.) * metres * 100.);
        assert!((left(f(&v["fog"]["density"]), 1000.) - (-1.07f64).exp()).abs() < 1e-3, "{v}");
        assert!((left(f(&v["fog"]["mist"]["density"]), 100.) - (-1f64).exp()).abs() < 1e-3, "{v}");
        // Half as high as it is told it lies, its mist has the density the picture's has there.
        let up = 2f64.powf(-(f(&v["fog"]["mist"]["falloff"]) / 1000.) * 20. * 100.);
        assert!((up - (-(20. / 40.) * std::f64::consts::LN_2 * 1.6).exp()).abs() < 1e-3, "{v}");
        // The sun stands to the right and shines to the left; Y goes the other way there.
        let way = v["sun"]["way"].as_array().unwrap().iter().map(f).collect::<Vec<_>>();
        assert!(way[0] < -0.85 && way[1].abs() < 1e-3 && (way[2] + 0.5).abs() < 1e-3, "{way:?}");
        assert!(v["sun"]["disc"][0].as_f64().unwrap() > 40.);
    }
}
