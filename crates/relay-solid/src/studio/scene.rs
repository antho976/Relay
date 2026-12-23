//! What a place of the picture shows: which triangle is there, what it is made of, and what the
//! studio's light does on it.

use super::fill::{cover, fill, Flat, Shade, Tile, HIGH, NONE, PART, SAMPLES, WIDE};
use super::frame::{floor_light, grid_at, turn, Aim, Bins, Corner, Mode, View, CUT, LIT, POOL, SPILL};
use super::light::{self, smooth};
use super::model::{self, light, Look, Model, Stand};
use crate::{add, cross, dot, mul, sub, unit, V3};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::OnceLock;

/// All a row of tiles is drawn from.
pub(super) struct Scene<'a> {
    pub model: &'a Model,
    pub view: &'a View,
    pub aim: &'a Aim,
    pub studio: &'static light::Studio,
    pub turned: (f32, f32),
    pub key: V3,
    pub wide: usize,
    pub high: usize,
    /// Tiles in a row.
    pub across: usize,
    pub stand: &'a Stand,
    pub corners: &'a [Corner],
    pub bins: &'a [Bins],
    pub lamp: &'a Shade,
    /// Empty when what is open to the sky is taken from `open`.
    pub sky: &'a [Shade],
    pub open: &'a [f32],
    pub ground: &'a [f32],
    /// How wide a place of the lamps' squares is.
    pub step: f32,
    pub sky_step: f32,
    pub floor: bool,
    pub floor_at: f32,
    pub middle: [f32; 2],
    pub reach: f32,
    pub lines: f32,
    pub edge: V3,
    pub centre: V3,
    pub lit: V3,
    /// Whether this is the first to be summed.
    pub first: bool,
    pub turn: usize,
    pub pins: &'a [Option<V3>],
    pub seen: &'a [AtomicBool],
}

/// What a thread works on.
pub(super) struct Bench {
    tile: Box<Tile>,
    faces: Box<[(u32, Face); 64]>,
    /// The triangles of a tile that are seen through, the furthest first.
    clear: Vec<(f32, Flat)>,
    found: Vec<(usize, usize, [bool; 4], [f32; 4])>,
    /// The tile's colours, and how much of each pixel is of the picked part.
    out: Box<[[f32; 4]; WIDE * HIGH]>,
}

impl Bench {
    pub fn new() -> Bench {
        Bench { tile: Tile::new(), faces: Box::new([(NONE, Face::default()); 64]), clear: Vec::new(), found: Vec::new(), out: Box::new([[0.; 4]; WIDE * HIGH]) }
    }
}

/// A triangle ready to be looked at anywhere on it.
#[derive(Clone, Copy, Default)]
struct Face {
    at: [V3; 3],
    /// Which way it faces, and how much of its second and third corner a step along it is.
    flat: V3,
    second: V3,
    third: V3,
    facing: [V3; 3],
    along: [V3; 3],
    lean: f32,
    uv: [[f32; 2]; 3],
    shade: [V3; 3],
    open: [f32; 3],
    spread: f32,
    look: u16,
    part: u16,
}

/// A place of a surface in the light.
struct Sent {
    color: V3,
    /// How much of what is behind it is hidden.
    hides: f32,
    glow: V3,
}

/// Draws one row of tiles with the widest numbers the processor has.
pub(super) fn strip(scene: &Scene, bench: &mut Bench, row: usize, sum: &mut [[f32; 4]], spill: &mut [V3]) {
    #[cfg(target_arch = "x86_64")]
    {
        #[target_feature(enable = "avx2,fma,bmi1,bmi2")]
        fn wide(scene: &Scene, bench: &mut Bench, row: usize, sum: &mut [[f32; 4]], spill: &mut [V3]) {
            strip_of(scene, bench, row, sum, spill);
        }
        static HAS: OnceLock<bool> = OnceLock::new();
        if *HAS.get_or_init(|| is_x86_feature_detected!("avx2") && is_x86_feature_detected!("fma") && is_x86_feature_detected!("bmi1") && is_x86_feature_detected!("bmi2")) {
            // Safe: the processor has what `wide` is built for.
            return unsafe { wide(scene, bench, row, sum, spill) };
        }
    }
    strip_of(scene, bench, row, sum, spill);
}

#[inline(always)]
fn strip_of(scene: &Scene, bench: &mut Bench, row: usize, sum: &mut [[f32; 4]], spill: &mut [V3]) {
    let (model, top, spill_wide) = (scene.model, row * HIGH, scene.wide.div_ceil(SPILL));
    let high = HIGH.min(scene.high - top);
    if scene.first {
        spill.fill([0.; 3]);
    }
    for column in 0..scene.across {
        let left = column * WIDE;
        let wide = WIDE.min(scene.wide - left);
        let part = [left as f32 / scene.wide as f32, (left + wide) as f32 / scene.wide as f32];
        if part[1] <= scene.view.across[0] || part[0] >= scene.view.across[1] {
            if scene.first {
                (0..high).for_each(|y| sum[y * scene.wide + left..][..wide].fill([0.; 4]));
            }
            continue;
        }
        let index = row * scene.across + column;
        let mut any = false;
        bench.clear.clear();
        for bins in scene.bins {
            for id in &bins.tiles[index] {
                if !any {
                    bench.tile.clear();
                    any = true;
                }
                let flat = if id & CUT != 0 { bins.cut[(id & !CUT) as usize] } else {
                    let [a, b, c] = model.faces[*id as usize].map(|i| scene.corners[i as usize]);
                    Flat { at: [[a.x, a.y], [b.x, b.y], [c.x, c.y]], deep: [a.deep, b.deep, c.deep], face: *id }
                };
                let look = &model.looks[usize::from(model.look[flat.face as usize])];
                let as_made = matches!(scene.view.mode, Mode::Lit | Mode::Colour);
                if look.clear && as_made {
                    bench.clear.push((flat.deep[0] + flat.deep[1] + flat.deep[2], flat));
                } else if let Some(cut) = look.cut.filter(|_| look.color.is_some()) {
                    bench.found.clear();
                    cover(&bench.tile, &flat, left, top, |x, y, on, near| bench.found.push((x, y, on, near)));
                    let face = scene.face(&mut bench.faces, flat.face);
                    for (x, y, on, near) in &bench.found {
                        if scene.solid(face, look, (left + x) as f32 + 0.5, (top + y) as f32 + 0.5) >= cut {
                            for s in (0..4).filter(|s| on[*s]) {
                                (bench.tile.deep[s][y * WIDE + x], bench.tile.face[s][y * WIDE + x]) = (near[s], flat.face);
                            }
                        }
                    }
                } else {
                    fill(&mut bench.tile, &flat, left, top);
                }
            }
        }
        for (i, pin) in scene.pins.iter().enumerate() {
            let Some([x, y, deep]) = pin else { continue };
            let (px, py) = (x - left as f32, y - top as f32);
            if any && px >= 0. && py >= 0. && px < wide as f32 && py < high as f32 {
                let place = py as usize * WIDE + px as usize;
                let hid = (0..4).filter(|s| bench.tile.deep[*s][place] > deep + (deep.abs() * 0.012).max(1e-4)).count();
                scene.seen[i].fetch_and(hid < 3, Ordering::Relaxed);
            }
        }
        for y in 0..high {
            let mut behind = [[0f32; WIDE]; 3];
            let row = y * WIDE..(y + 1) * WIDE;
            let bare = !any || (0..4).all(|s| bench.tile.face[s][row.clone()].iter().fold(NONE, |all, face| all & face) == NONE);
            if bare || (0..4).any(|s| bench.tile.face[s][row.clone()].contains(&NONE)) {
                scene.behind(left, top + y, &mut behind);
            }
            if bare {
                for (x, out) in bench.out[row].iter_mut().enumerate() {
                    *out = [behind[0][x], behind[1][x], behind[2][x], 0.];
                }
                continue;
            }
            for x in 0..wide {
                let place = y * WIDE + x;
                let on: [u32; 4] = std::array::from_fn(|s| bench.tile.face[s][place]);
                let (px, py) = ((left + x) as f32, (top + y) as f32);
                let mut out = [0f32; 4];
                let mut empty = 0;
                let mut done = [false; 4];
                for i in 0..4 {
                    // Another of the four begins each round: where several stand for one another
                    // each has its turn.
                    let s = (i + scene.turn) & 3;
                    if done[s] {
                        continue;
                    }
                    if on[s] == NONE {
                        empty += 1;
                        continue;
                    }
                    // Lit once, in the middle of the samples that are on it. Those on a triangle
                    // that shares a corner with it are on the same smooth surface: small ones
                    // would each be lit for a part of a pixel.
                    let (mut many, mut mine, mut mid) = (0, 0, [0i32; 2]);
                    let corners = model.faces[on[s] as usize];
                    for k in 0..4 {
                        if on[k] == on[s] {
                            mid = [mid[0] + SAMPLES[k][0], mid[1] + SAMPLES[k][1]];
                            mine += 1;
                        } else if done[k] || on[k] == NONE || !model.faces[on[k] as usize].iter().any(|i| corners.contains(i)) || model.part[on[k] as usize] != model.part[on[s] as usize] {
                            continue;
                        }
                        done[k] = true;
                        many += 1;
                    }
                    let by = many as f32 * 0.25;
                    let over = 1. / (mine * PART) as f32;
                    let face = scene.face(&mut bench.faces, on[s]);
                    let sent = scene.sent(face, px + mid[0] as f32 * over, py + mid[1] as f32 * over);
                    for k in 0..3 {
                        out[k] += sent.color[k] * by;
                    }
                    if Some(face.part) == scene.view.picked {
                        out[3] += by;
                    }
                    if sent.glow != [0.; 3] && !spill.is_empty() {
                        let held = &mut spill[y / SPILL * spill_wide + (left + x) / SPILL];
                        *held = add(*held, mul(sent.glow, by / (SPILL * SPILL) as f32));
                    }
                }
                if empty > 0 {
                    for k in 0..3 {
                        out[k] += behind[k][x] * empty as f32 * 0.25;
                    }
                }
                bench.out[place] = out;
            }
        }
        if !bench.clear.is_empty() {
            bench.clear.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.face.cmp(&b.1.face)));
            for i in 0..bench.clear.len() {
                let flat = bench.clear[i].1;
                bench.found.clear();
                cover(&bench.tile, &flat, left, top, |x, y, on, near| if x < wide && y < high { bench.found.push((x, y, on, near)) });
                let face = *scene.face(&mut bench.faces, flat.face);
                for (x, y, on, _) in &bench.found {
                    let (mut many, mut mid) = (0, [0i32; 2]);
                    for s in (0..4).filter(|s| on[*s]) {
                        many += 1;
                        mid = [mid[0] + SAMPLES[s][0], mid[1] + SAMPLES[s][1]];
                    }
                    let over = 1. / (many * PART) as f32;
                    let sent = scene.sent(&face, (left + x) as f32 + mid[0] as f32 * over, (top + y) as f32 + mid[1] as f32 * over);
                    let by = many as f32 * 0.25;
                    let held = &mut bench.out[y * WIDE + x];
                    for k in 0..3 {
                        held[k] += (sent.color[k] - sent.hides * held[k]) * by;
                    }
                    if Some(face.part) == scene.view.picked {
                        held[3] = held[3].max(by);
                    }
                }
            }
        }
        for y in 0..high {
            let (to, from) = (&mut sum[y * scene.wide + left..][..wide], &bench.out[y * WIDE..][..wide]);
            if scene.first {
                to.copy_from_slice(from);
            } else {
                to.iter_mut().zip(from).for_each(|(to, from)| (0..4).for_each(|k| to[k] += from[k]));
            }
        }
    }
}

/// A place of a surface: where, which way its triangle faces and which way it is smoothed to,
/// and the way it is looked at.
#[derive(Clone, Copy)]
struct Place {
    p: V3,
    flat: V3,
    n: V3,
    way: V3,
}

/// What light does on a surface, whatever it is made of.
struct Made {
    base: V3,
    metal: f32,
    rough: f32,
    coat: f32,
    coat_rough: f32,
    soft: V3,
}

impl Scene<'_> {
    #[inline(always)]
    fn face<'b>(&self, held: &'b mut [(u32, Face); 64], id: u32) -> &'b Face {
        let slot = &mut held[(id & 63) as usize];
        if slot.0 != id {
            *slot = (id, self.ready(id as usize));
        }
        &slot.1
    }

    fn ready(&self, id: usize) -> Face {
        let (model, corners) = (self.model, self.model.faces[id]);
        let at = corners.map(|i| self.stand.at[i as usize]);
        let (ab, ac) = (sub(at[1], at[0]), sub(at[2], at[0]));
        let across = cross(ab, ac);
        let room = dot(across, across);
        let over = if room > 1e-30 { 1. / room } else { 0. };
        Face {
            at, flat: unit(across), second: mul(cross(ac, across), over), third: mul(cross(across, ab), over),
            facing: corners.map(|i| self.stand.facing[i as usize]),
            along: if self.stand.along.is_empty() { [[0.; 3]; 3] } else { corners.map(|i| self.stand.along[i as usize]) },
            lean: model.along.get(corners[0] as usize).map_or(1., |along| if along[3] < 0. { -1. } else { 1. }),
            uv: corners.map(|i| model.uv[i as usize]),
            shade: if model.shade.is_empty() { [[1.; 3]; 3] } else { corners.map(|i| { let [r, g, b, _] = model.shade[i as usize]; [r, g, b].map(|n| f32::from(n) / 255.) }) },
            open: if self.open.is_empty() { [1.; 3] } else { corners.map(|i| self.open[i as usize]) },
            spread: model.spread[id], look: model.look[id], part: model.part[id],
        }
    }

    /// How much of each corner a line of sight meets a triangle at, and how far off.
    #[inline(always)]
    fn meets(face: &Face, from: V3, way: V3) -> (V3, f32) {
        let down = dot(face.flat, way);
        let down = if down.abs() < 1e-6 { 1e-6f32.copysign(down) } else { down };
        let far = dot(face.flat, sub(face.at[0], from)) / down;
        let on = sub(add(from, mul(way, far)), face.at[0]);
        let second = dot(on, face.second).clamp(0., 1.);
        let third = dot(on, face.third).clamp(0., 1. - second);
        ([1. - second - third, second, third], far)
    }

    /// How opaque a surface with holes is at a place of the picture.
    #[inline(always)]
    fn solid(&self, face: &Face, look: &Look, x: f32, y: f32) -> f32 {
        let (from, way) = self.aim.ray(x, y);
        let (by, far) = Self::meets(face, from, way);
        let uv = std::array::from_fn(|k| face.uv[0][k] * by[0] + face.uv[1][k] * by[1] + face.uv[2][k] * by[2]);
        look.alpha * look.color.map_or(1., |of| self.model.pictures[usize::from(of)].at(uv, self.aim.apart(far.abs()) * face.spread)[3])
    }

    /// A triangle's surface at a place of the picture, as the view shows it.
    #[inline(always)]
    fn sent(&self, face: &Face, x: f32, y: f32) -> Sent {
        let (from, way) = self.aim.ray(x, y);
        let (by, _) = Self::meets(face, from, way);
        let p = blend(&face.at, by);
        let back = dot(face.flat, way) > 0.;
        let flat = if back { mul(face.flat, -1.) } else { face.flat };
        let mut n = unit(blend(&face.facing, by));
        if back {
            n = mul(n, -1.);
        }
        let far = dot(sub(p, from), way);
        let pixel = self.aim.apart(far.max(1e-6));
        let slant = (-dot(flat, way)).max(0.08);
        let look = &self.model.looks[usize::from(face.look)];
        let beside = face.part == model::NONE;
        let mode = if beside { Mode::Clay } else { self.view.mode };
        let uv: [f32; 2] = std::array::from_fn(|k| face.uv[0][k] * by[0] + face.uv[1][k] * by[1] + face.uv[2][k] * by[2]);
        let apart = pixel * face.spread / slant.sqrt();
        let open = face.open[0] * by[0] + face.open[1] * by[1] + face.open[2] * by[2];
        let mut made = Made { base: [0.60, 0.605, 0.615], metal: 0., rough: 0.55, coat: 0., coat_rough: 0., soft: [0.; 3] };
        let (mut hides, mut glow, mut shut) = (1., [0f32; 3], 1.);
        match mode {
            Mode::Lit | Mode::Colour | Mode::Rough | Mode::Metal | Mode::Normals => {
                let mut base = mul_each(look.base, blend(&face.shade, by));
                if let Some(of) = self.picture(look.color, uv, apart) {
                    base = mul_each(base, [light(of[0]), light(of[1]), light(of[2])]);
                    hides = of[3];
                }
                let (mut rough, mut metal) = (look.rough, look.metal);
                if let Some(of) = self.picture(look.worn, uv, apart) {
                    (rough, metal) = (rough * of[1], metal * of[2]);
                    if look.shut == look.worn {
                        shut = of[0];
                    }
                }
                if mode == Mode::Lit && look.shut.is_some() && look.shut != look.worn {
                    shut = self.picture(look.shut, uv, apart).map_or(1., |of| of[0]);
                }
                if let Some(of) = self.picture(look.bumps, uv, apart) {
                    let t = blend(&face.along, by);
                    let t = sub(t, mul(n, dot(n, t)));
                    if dot(t, t) > 1e-12 {
                        let t = unit(t);
                        let over = mul(cross(if back { mul(n, -1.) } else { n }, t), face.lean);
                        let (dx, dy) = ((of[0] * 2. - 1.) * look.steep, (of[1] * 2. - 1.) * look.steep);
                        n = unit(add(add(mul(t, dx), mul(over, dy)), mul(n, (of[2] * 2. - 1.).max(0.05))));
                    }
                }
                hides = if look.clear { hides * look.alpha } else { 1. };
                match mode {
                    Mode::Colour => return Sent { color: base, hides, glow }.dimmed(hides),
                    Mode::Rough => return Sent { color: [light(rough); 3], hides: 1., glow },
                    Mode::Metal => return Sent { color: [light(metal); 3], hides: 1., glow },
                    Mode::Normals => return Sent { color: n.map(|n| light(n * 0.5 + 0.5)), hides: 1., glow },
                    _ => {}
                }
                glow = look.glow;
                if let Some(of) = self.picture(look.glows.filter(|_| glow != [0.; 3]), uv, apart) {
                    glow = mul_each(glow, [light(of[0]), light(of[1]), light(of[2])]);
                }
                made = Made { base, metal, rough: rough.clamp(0.03, 1.), coat: look.coat, coat_rough: look.coat_rough.clamp(0.03, 1.), soft: look.soft };
            }
            Mode::Checker => {
                // Sixteen squares across the whole picture, every fourth line of them stronger.
                let on = |by: f32| ((crate::floor(uv[0] * by) + crate::floor(uv[1] * by)) & 1) as f32;
                let hue = tone_of((crate::floor(uv[0] * 2.) + crate::floor(uv[1] * 2.) * 2).rem_euclid(97) as usize);
                let edge = smooth(0.7 - apart * 16.);
                made.base = mul(hue, 0.55 + (0.45 * on(16.) - 0.225) * edge * 1.5);
            }
            Mode::Parts => made.base = tone_of(usize::from(face.part)),
            Mode::Clay | Mode::Wire | Mode::Bones => {
                if beside {
                    (made.base, made.rough) = (look.base, look.rough);
                }
                if mode == Mode::Bones {
                    made.base = [0.40, 0.405, 0.415];
                }
            }
        }
        let (mut under, mut over) = self.lit(&Place { p, flat, n, way }, open, shut, &made);
        if beside {
            (under, over) = (mul(under, 0.8), mul(over, 0.4));
        }
        if mode == Mode::Wire {
            // How far the nearest edge is, in pixels, and how thick with edges it is here.
            let first = mul(add(face.second, face.third), -1.);
            let far = [first, face.second, face.third].iter().zip(by).map(|(grows, by)| by / dot(*grows, *grows).sqrt().max(1e-9)).fold(f32::MAX, f32::min) / pixel * slant.max(0.3);
            let room = 1. / dot(face.second, face.second).max(dot(face.third, face.third)).sqrt().max(1e-9) / pixel;
            let line = (1.35 - far).clamp(0., 1.) * (room / 5.).clamp(0.12, 1.) * 0.85;
            under = std::array::from_fn(|k| under[k] + ([0.012, 0.016, 0.024][k] - under[k]) * line);
            over = mul(over, 1. - line);
        }
        // What is seen through still mirrors what it would.
        let mut color = toned(add(add(mul(under, hides), over), glow));
        if Some(face.part) == self.view.picked {
            let accent = self.view.accent.map(|n| light(f32::from(n) / 255.));
            color = std::array::from_fn(|k| color[k] + (accent[k] * hides - color[k]) * 0.07);
        }
        let mirrors = over[1].min(0.9);
        Sent { color, hides: hides + (1. - hides) * mirrors * 0.8, glow }
    }

    /// What a picture on a surface shows there.
    #[inline(always)]
    fn picture(&self, of: Option<u16>, uv: [f32; 2], apart: f32) -> Option<[f32; 4]> {
        let of = &self.model.pictures[usize::from(of?)];
        Some(of.at(uv, apart))
    }

    /// What a surface this rough mirrors, looking `to`, and the lamp in it.
    #[inline(always)]
    fn mirrored(&self, to: V3, flat: V3, rough: f32, open: f32, free: f32) -> V3 {
        let (room, key) = self.studio.mirrored(turn(to, (-self.turned.0, self.turned.1)), rough);
        // Into the surface itself nothing is mirrored; in a corner, little.
        let horizon = (1. + dot(to, flat) * 1.4).clamp(0., 1.);
        let seen = (open * (1. + (1. - open) * (1. - rough) * 0.9)).min(1.) * horizon * horizon;
        add(mul(room, seen), mul(key, seen * (0.12 + 0.88 * free)))
    }

    /// The light a surface sends back: what is thrown every way, and what is mirrored.
    #[inline(always)]
    fn lit(&self, place: &Place, open: f32, shut: f32, made: &Made) -> (V3, V3) {
        let Place { p, flat, n, way } = *place;
        let to_eye = mul(way, -1.);
        let faces = dot(n, to_eye);
        // Bumps and smoothed corners can face away from an eye that sees them: bent back a little.
        let n = if faces < 0.02 { unit(add(n, mul(to_eye, 0.02 - faces))) } else { n };
        let faces = faces.clamp(0.02, 1.);
        let raised = |step: f32| add(p, mul(flat, step * 1.7));
        let toward = dot(n, self.key);
        // What is turned from the lamp is dark, and no lamp needs to be asked.
        let falls = toward.max(0.) * smooth(dot(flat, self.key) * 4. + 0.6);
        let free = if dot(flat, self.key) < -0.2 { 0. } else if self.sky.is_empty() { self.lamp.softly(raised(self.step), self.step * 2.) } else { self.lamp.lit(raised(self.step), self.step * 1.2) };
        let mut open = open;
        if !self.sky.is_empty() {
            let (mut got, mut all, raised) = (0., 1e-3, raised(self.sky_step));
            for sky in self.sky {
                let faces = dot(n, sky.ways[2]);
                if faces > 0. {
                    got += faces * sky.lit(raised, self.sky_step * 1.2);
                    all += faces;
                }
            }
            open = got / all;
        }
        let open = (open * shut).clamp(0.05, 1.);
        let mut sky = self.studio.thrown(turn(n, (-self.turned.0, self.turned.1)));
        // Light goes from surface to surface: a white crease is never as dark as a black one.
        for k in 0..3 {
            let base = made.base[k];
            sky[k] *= open.max(((open * (2.0404 * base - 0.3324) - 4.7951 * base + 0.6417) * open + 2.7552 * base + 0.6903) * open);
        }
        let lamp = mul(self.studio.key_light, falls * free);
        let thrown = add(sky, lamp);
        let under = mul(mul_each(made.base, thrown), 1. - made.metal);

        let to = sub(mul(n, 2. * dot(n, to_eye)), to_eye);
        let shine: V3 = std::array::from_fn(|k| 0.04 + (made.base[k] - 0.04) * made.metal);
        let (scale, more) = sent_back(made.rough, faces);
        let seen = self.mirrored(to, flat, made.rough, open, free);
        // What a rough metal loses at its first bounce comes back at the next.
        let lost = 1. / (scale + more).max(0.05) - 1.;
        let mut over: V3 = std::array::from_fn(|k| seen[k] * (shine[k] * scale + more) * (1. + shine[k] * lost));
        let mut under = under;
        let grazing = 1. - faces;
        if made.soft != [0.; 3] {
            let edge = grazing * grazing * grazing;
            under = add(under, mul(mul_each(made.soft, thrown), edge * 0.7));
        }
        if made.coat > 0. {
            let grazing = grazing * grazing;
            let film = (0.04 + 0.96 * grazing * grazing * (1. - faces)) * made.coat;
            let seen = self.mirrored(to, flat, made.coat_rough, open, free);
            under = mul(under, 1. - film);
            over = add(mul(over, 1. - film), mul(seen, film));
        }
        (under, over)
    }

    /// What is behind the model along a row of a tile: the room's dark, and the floor in the
    /// light. The eye is never rolled, so a row of the picture is all as far down as its first
    /// place, and what it meets of a level floor is a straight line.
    #[inline(always)]
    fn behind(&self, left: usize, y: usize, out: &mut [[f32; WIDE]; 3]) {
        let (over_wide, dy) = (1. / self.wide as f32, (y as f32 + 0.5) / self.high as f32 - 0.45);
        let mut by = [0f32; WIDE];
        for (x, by) in by.iter_mut().enumerate() {
            let dx = (left as f32 + x as f32 + 0.5) * over_wide - 0.5;
            *by = smooth(1. - (dx * dx + dy * dy).sqrt() * 1.5);
        }
        for (k, out) in out.iter_mut().enumerate() {
            let (edge, more) = (self.edge[k], self.centre[k] - self.edge[k]);
            out.iter_mut().zip(&by).for_each(|(out, by)| *out = edge + more * by);
        }
        let aim = self.aim;
        if !self.floor {
            return;
        }
        let (first, down) = ((left as f32 + 0.5 - aim.middle[0]) / aim.focal, (aim.middle[1] - y as f32 - 0.5) / aim.focal);
        let (from, way) = if aim.flat {
            (add(aim.eye, add(mul(aim.across, first), mul(aim.over, down))), mul(aim.toward, -1.))
        } else {
            (aim.eye, sub(add(mul(aim.across, first), mul(aim.over, down)), aim.toward))
        };
        if way[1] > -1e-3 {
            return;
        }
        let far = (self.floor_at - from[1]) / way[1];
        let grows = if aim.flat { 1. / aim.focal } else { far / aim.focal };
        let (x0, z0) = (from[0] + way[0] * far - self.middle[0], from[2] + way[2] * far - self.middle[1]);
        let (dx, dz) = (aim.across[0] * grows, aim.across[2] * grows);
        let (mut on_x, mut on_z, mut off, mut level) = ([0f32; WIDE], [0f32; WIDE], [0f32; WIDE], [0f32; WIDE]);
        let over_reach = 1. / self.reach;
        for x in 0..WIDE {
            let n = x as f32;
            (on_x[x], on_z[x]) = (x0 + dx * n, z0 + dz * n);
            off[x] = (on_x[x] * on_x[x] + on_z[x] * on_z[x]).sqrt() * over_reach;
            let across = if aim.flat { 0. } else { first + n / aim.focal };
            // How far down it is looked at: seen along itself a floor is a line, and goes before.
            level[x] = -way[1] / (1. + across * across + down * down).sqrt();
        }
        if self.view.floor {
            for x in 0..WIDE {
                by[x] = smooth(1. - off[x] * (1. / POOL)) * smooth(level[x] * 7.);
            }
            let mut light = [0f32; WIDE];
            for x in 0..WIDE {
                if by[x] <= 0. {
                    continue;
                }
                light[x] = if self.sky.is_empty() { grid_at(self.ground, LIT, self.reach, on_x[x], on_z[x]) } else {
                    let raised = |step: f32| [on_x[x] + self.middle[0], self.floor_at + step * 1.2, on_z[x] + self.middle[1]];
                    let (mut got, mut all, raised_sky) = (0., 1e-3, raised(self.sky_step));
                    for sky in self.sky.iter().filter(|sky| sky.ways[2][1] > 0.) {
                        got += sky.ways[2][1] * sky.lit(raised_sky, self.sky_step * 0.8);
                        all += sky.ways[2][1];
                    }
                    floor_light(self.lamp.lit(raised(self.step), self.step), got / all)
                };
            }
            for (out, lit) in out.iter_mut().zip(self.lit) {
                for x in 0..WIDE {
                    out[x] += (lit * light[x] - out[x]) * by[x];
                }
            }
        }
        if self.view.grid {
            let wide = |to: f32| grows * (1. + (to / way[1]).powi(2)).sqrt();
            let (wx, wz) = (wide(way[0]), wide(way[2]));
            let to = if self.edge[0] > 0.3 { 0.12 } else { 0.30 };
            for x in 0..WIDE {
                let fade = smooth(1.15 - off[x] / (POOL * 1.5)) * smooth(level[x] * 5.);
                if fade <= 0. {
                    continue;
                }
                let (px, pz) = (on_x[x] + self.middle[0], on_z[x] + self.middle[1]);
                let line = |step: f32| {
                    let near = |n: f32, wide: f32| { let on = n / step; let off = (on - crate::floor(on + 0.5) as f32).abs() * step / wide; (1.1 - off).clamp(0., 1.) * (step / wide / 5.).clamp(0., 1.) };
                    near(px, wx).max(near(pz, wz))
                };
                let middle = (1.4 - (px.abs() / wx).min(pz.abs() / wz)).clamp(0., 1.);
                let ink = (line(self.lines) * 0.28).max(line(self.lines * 10.) * 0.7).max(middle * 0.8) * fade;
                for out in out.iter_mut() {
                    out[x] += (to - out[x]) * ink * 0.55;
                }
            }
        }
    }
}

impl Sent {
    #[inline(always)]
    fn dimmed(self, by: f32) -> Sent {
        Sent { color: mul(self.color, by), ..self }
    }
}

#[inline(always)]
fn blend(of: &[V3; 3], by: V3) -> V3 {
    std::array::from_fn(|k| of[0][k] * by[0] + of[1][k] * by[1] + of[2][k] * by[2])
}

#[inline(always)]
fn mul_each(a: V3, b: V3) -> V3 {
    [a[0] * b[0], a[1] * b[1], a[2] * b[2]]
}

/// How much of what it mirrors a surface sends to an eye it faces this much: a part to be
/// multiplied by its own colour, and a part to be added.
#[inline(always)]
fn sent_back(rough: f32, faces: f32) -> (f32, f32) {
    let r = [1. - rough, 0.0425 - 0.0275 * rough, 1.04 - 0.572 * rough, 0.022 * rough - 0.04];
    let fall = (r[0] * r[0]).min(half(9.28 * faces)) * r[0] + r[1];
    (r[2] - 1.04 * fall, r[3] + 1.04 * fall)
}

/// One halved `n` times, to a hundredth.
#[inline(always)]
fn half(n: f32) -> f32 {
    let n = -n.min(40.);
    let whole = crate::floor(n);
    let part = n - whole as f32;
    f32::from_bits(((whole + 127) << 23) as u32) * (1. + part * (0.6565 + 0.3435 * part))
}

/// Light as a screen shows it: as it is up to near white, and past that ever closer to it, its
/// hue kept (Khronos' neutral tone, made for showing a product in its own colours).
#[inline(always)]
fn toned(color: V3) -> V3 {
    const START: f32 = 0.76;
    let least = color[0].min(color[1]).min(color[2]).max(0.);
    let off = if least < 0.08 { least - 6.25 * least * least } else { 0.04 };
    let color = color.map(|n| n - off);
    let most = color[0].max(color[1]).max(color[2]);
    if most < START || most.is_nan() {
        return color.map(|n| n.max(0.));
    }
    const LEFT: f32 = 1. - START;
    let to = 1. - LEFT * LEFT / (most + LEFT - START);
    let white = 1. - 1. / (0.15 * (most - to) + 1.);
    color.map(|n| { let n = n * to / most; n + (to - n) * white })
}

/// A colour for the part of this number, unlike those next to it.
fn tone_of(part: usize) -> V3 {
    let hue = (part as f32 * 0.618_034 + 0.08) % 1. * 6.;
    let (deep, bright) = ([0.62, 0.46, 0.74][part % 3], [0.86, 0.94, 0.72][part / 3 % 3]);
    let near = hue % 2.;
    let mid = 1. - (near - 1.).abs();
    let rgb = match hue as usize { 0 => [1., mid, 0.], 1 => [mid, 1., 0.], 2 => [0., 1., mid], 3 => [0., mid, 1.], 4 => [mid, 0., 1.], _ => [1., 0., mid] };
    rgb.map(|n| light(bright * (1. - deep + deep * n)))
}
