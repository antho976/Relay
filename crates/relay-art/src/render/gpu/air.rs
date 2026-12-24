//! What hangs in a picture's air, put on the card, and the light in it found there before the picture is drawn
//! ([`crate::render::volume`], `wgsl/air.wgsl` and `wgsl/mist.wgsl`).

use super::card::Card;
use super::load::{on, Setup, NONE};
use super::pipes::Pipe;
use super::shoot::{Job, Run};
use crate::render::volume::Places;
use bytemuck::{Pod, Zeroable};
use relay_mesh::math::{dot, sub, V3};
use std::any::Any;
use std::sync::{Arc, Weak};

/// Clouds and layers of haze there is room for in the shader.
const MOST: usize = 8;

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Room {
    lo: V3,
    at: u32,
    per: V3,
    pad0: u32,
    n: [u32; 3],
    pad1: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Layer {
    color: V3,
    thick: f32,
    far: V3,
    turns: u32,
    low: [f32; 2],
    lies_low: u32,
    uneven: f32,
    billows: f32,
    seed: f32,
    pad: [u32; 2],
}

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Hung {
    lo: V3,
    step: f32,
    hi: V3,
    much: f32,
    color: V3,
    ahead: f32,
    hot: V3,
    glow: f32,
    warm: V3,
    light: u32,
    n: [u32; 3],
    thick: u32,
    soft_n: [u32; 3],
    soft: u32,
    wide: [u32; 3],
    blocks: u32,
    heat: u32,
    flame: u32,
    pad: [u32; 2],
    eye: Room,
    lamps: Room,
    rest: Room,
}

#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Works {
    many: u32,
    new: u32,
    other: u32,
    rays: u32,
}

/// `Air` of `wgsl/air.wgsl`.
#[repr(C)]
#[derive(Clone, Copy, Default, Pod, Zeroable)]
struct Bare {
    mid: V3,
    reach: f32,
    from: V3,
    long: f32,
    way: V3,
    ahead: f32,
    layers: u32,
    hung: u32,
    stir: u32,
    some: u32,
    net_n: [u32; 3],
    net: u32,
    net_near: f32,
    net_far: f32,
    rays: u32,
    lights: u32,
    new: u32,
    other: u32,
    pad: [u32; 2],
    lamps: Room,
    rest: Room,
    works: [Works; MOST + 1],
    layer: [Layer; MOST],
    cloud: [Hung; MOST],
}

/// The air of one picture on the card: all about it, and how much room its light takes, in places.
pub(super) struct Hanging {
    air: Bare,
    pub about: wgpu::Buffer,
    pub places: u64,
    rounds: usize,
    /// Where the rests of the last two rounds are kept, for each of the coarse rooms.
    was: [[u32; 2]; MOST + 1],
    /// How many columns the net of a wide view's air has.
    columns: u32,
    /// Where that net begins and how many places it has, when it is to be evened out.
    net: Option<(u32, u32)>,
}

/// Puts it there. What the shader does not know how to draw is an error in words.
pub(super) fn hang(card: &mut Card, job: &Job, s: &mut Setup) -> Result<Hanging, String> {
    let (device, queue) = (card.device.clone(), card.queue.clone());
    let store = &mut card.store;
    let mut o = Bare::default();
    let mut was = [[0; 2]; MOST + 1];
    // The first place is nobody's: a room that is not there reads it.
    let mut places = 8u64;
    let mut take = |n: usize| -> Result<u32, String> {
        let at = places;
        places += n as u64;
        u32::try_from(places).map(|_| at as u32).map_err(|_| "its air has more places than can be counted".into())
    };
    let room = |p: Places, at: u32| Room { lo: p.1, per: p.2, n: p.0.map(|n| n as u32), at, ..Default::default() };
    let (stir, fine) = job.air.stir();
    let rays = ((48. * fine) as usize).max(16);
    let works = |take: &mut dyn FnMut(usize) -> Result<u32, String>, p: Places| -> Result<([Room; 2], Works, [u32; 2]), String> {
        let n = p.0[0] * p.0[1] * p.0[2];
        Ok(([room(p, take(n)?), room(p, take(n)?)], Works { many: n as u32, new: take(n)?, other: take(n)?, rays: take(n * rays)? }, [take(n)?, take(n)?]))
    };
    let mut largest = 0;
    if let Some((h, p)) = job.air.haze() {
        if h.layers.len() > MOST {
            return Err(format!("its haze has more than {MOST} layers"));
        }
        ([o.lamps, o.rest], o.works[0], was[0]) = works(&mut take, p)?;
        (o.mid, o.reach, o.ahead, o.from, o.way, o.long, o.layers) = (h.mid, h.reach, h.ahead, h.turns.0, h.turns.1, h.turns.2, h.layers.len() as u32);
        for (o, l) in o.layer.iter_mut().zip(&h.layers) {
            *o = Layer { color: l.color, thick: l.thick, far: l.far.unwrap_or_default(), turns: l.far.is_some() as u32, low: l.low.unwrap_or_default(), lies_low: l.low.is_some() as u32, uneven: l.uneven, billows: l.billows, seed: l.seed as f32, pad: [0; 2] };
        }
        o.stir = store.list(&device, &queue, bytemuck::cast_slice(stir))?.0;
        // The eye's net goes as deep as the ball of haze is.
        let (eye, size) = (job.eye, job.shot.size);
        let mid = -dot(sub(h.mid, eye.at), eye.back);
        let (near, far) = ((mid - h.reach).max(h.reach * 1e-3), mid + h.reach);
        if far > near {
            let long = size[0].max(size[1]) as f32;
            let across = (150. * fine).max(24.);
            let n = [(size[0] as f32 / long * across).ceil() as usize, (size[1] as f32 / long * across).ceil() as usize, (64. * fine).max(16.) as usize].map(|n| n.max(4));
            (o.net_n, o.net_near, o.net_far) = (n.map(|n| n as u32), near, far);
            o.net = take(n[0] * n[1] * (n[2] + 1))?;
            largest = n[0] * n[1] * n[2];
        }
    }
    let clouds = job.air.clouds();
    if clouds.len() > MOST {
        return Err(format!("it has more than {MOST} clouds"));
    }
    o.hung = clouds.len() as u32;
    for (i, h) in clouds.enumerate() {
        let c = &h.puff.cloud;
        let mut list = |v: &[f32]| {
            let owner: Weak<dyn Any + Send + Sync> = Arc::<crate::fluid::Cloud>::downgrade(c);
            store.known(&device, &queue, owner, bytemuck::cast_slice(v)).map(|x| x.0)
        };
        let (thick, blocks) = (list(&c.thick)?, list(&c.blocks)?);
        let heat = if c.heat.is_empty() { NONE } else { list(&c.heat)? };
        let ([lamps, rest], w, before) = works(&mut take, h.coarse)?;
        (o.works[i + 1], was[i + 1]) = (w, before);
        let n = h.eye.0[0] * h.eye.0[1] * h.eye.0[2];
        largest = largest.max(n);
        o.cloud[i] = Hung {
            lo: h.ends[0], hi: h.ends[1], step: h.step, much: h.puff.thick, color: h.puff.color, ahead: h.puff.ahead, hot: h.puff.fire[0], warm: h.puff.fire[1], glow: h.puff.glow,
            n: c.n.map(|n| n as u32), wide: c.wide.map(|n| n as u32), thick, blocks, heat, soft: store.list(&device, &queue, bytemuck::cast_slice(h.soft.0))?.0, soft_n: h.soft.1.map(|n| n as u32),
            light: h.fire.map_or(0, |f| f.0 as u32 + 1), flame: match h.fire { Some((_, f)) => store.own(&device, &queue, &f.words())?, None => NONE },
            eye: room(h.eye, take(n)?), lamps, rest, pad: [0; 2],
        };
    }
    let (mut columns, mut net) = (0, None);
    s.far = NONE;
    if let Some((plate, far)) = job.sky {
        let (n, px) = plate.parts();
        let mut words: Vec<u32> = n.iter().map(|n| *n as u32).collect();
        words.extend_from_slice(bytemuck::cast_slice(px));
        s.plate = store.own(&device, &queue, &words)?;
        if let Some(far) = far {
            let (n, mut words, stir, spray, skies) = far.parts();
            columns = (n[0] * n[1]) as u32;
            let many = n[0] * n[1] * (n[2] + 1);
            words[3] = take(many * 2)?;
            if far.shafts() {
                largest = largest.max(many);
                net = Some((words[3], many as u32));
            }
            words[15] = store.list(&device, &queue, bytemuck::cast_slice(stir))?.0;
            words[23] = if spray.is_empty() { NONE } else { store.own(&device, &queue, bytemuck::cast_slice(&spray))? };
            words[27] = store.own(&device, &queue, bytemuck::cast_slice(skies))?;
            s.far = store.own(&device, &queue, &words)?;
        }
    }
    // A kernel evens out all of a room at once.
    if largest > 65_535 * 64 {
        return Err("its air is worked out more finely than the shader does".into());
    }
    (o.new, o.other) = (take(largest)?, take(largest)?);
    (o.rays, o.lights, o.some) = (rays as u32, ((40. * fine) as u32).max(12), ((10. * fine) as u32).max(4));
    if !job.air.is_empty() {
        s.flags |= on::HAZE;
    }
    let about = card.filled("air", bytemuck::bytes_of(&o));
    Ok(Hanging { air: o, about, places, rounds: if job.air.is_empty() { 0 } else { job.air.rounds() }, was, columns, net })
}

impl Hanging {
    /// Which of the coarse rooms there are.
    fn coarse(&self) -> impl Iterator<Item = u32> + '_ {
        (0..=MOST as u32).filter(|w| self.air.works[*w as usize].many > 0)
    }

    /// Of each cloud that burns: which of the picture's lights that is, and where its flame lies.
    pub fn fires(&self) -> impl Iterator<Item = (usize, u32)> + '_ {
        self.air.cloud.iter().filter(|h| h.light > 0).map(|h| (h.light as usize - 1, h.flame))
    }

    fn rest(&self, w: u32) -> Room {
        if w == 0 { self.air.rest } else { self.air.cloud[w as usize - 1].rest }
    }

    fn lamps(&self, w: u32) -> Room {
        if w == 0 { self.air.lamps } else { self.air.cloud[w as usize - 1].lamps }
    }

    /// Goes down all columns of the net of a wide view's air.
    pub fn far(&self, run: &mut Run) -> Result<(), String> {
        run.follow(Pipe::FarDown, self.columns, 1, [0; 3], None)?;
        let Some((first, many)) = self.net else { return Ok(()) };
        // What luck there was in one column's looks goes: twice with those beside it both ways, all the air's and then the mist's.
        let even = |from: u32, op: u32, to: u32| (Pipe::MistEven, [from, op | 255 << 4, to, many], many.div_ceil(64));
        let all: Vec<_> = [first, first + many].into_iter().flat_map(|at| [even(at, 1, self.air.new), even(self.air.new, 2, at), even(at, 1, self.air.new), even(self.air.new, 2, at)]).collect();
        run.steps(&all)
    }

    /// Finds the light in it ([`crate::render::scene::Scene::light_air`]), and what is to be said to the shader so that paths meet it from here on.
    pub fn light(&self, run: &mut Run, rooms: &wgpu::Buffer) -> Result<u32, String> {
        if self.rounds == 0 {
            return Ok(0);
        }
        let mut enc = run.card.device.create_command_encoder(&Default::default());
        enc.clear_buffer(rooms, 0, None);
        run.card.queue.submit([enc.finish()]);
        // A room of `many` places evened out on its way from `new` to `to`.
        let even = |whose: u32, many: u32, new: u32, other: u32, to: u32| -> [(Pipe, [u32; 4], u32); 5] {
            [(new, other, 0), (other, new, 0), (new, other, 1), (other, new, 2), (new, to, 3)].map(|(a, b, op)| (Pipe::MistEven, [a, op | whose << 4, b, many], many.div_ceil(64)))
        };
        let copy = |from: u32, to: u32, many: u32| (Pipe::MistEven, [from, 4, to, many], many.div_ceil(64));
        let work = |w: u32| self.air.works[w as usize];
        for w in self.coarse() {
            run.follow(Pipe::MistAround, work(w).many, 1, [w, 0, 0], None)?;
        }
        for w in self.coarse() {
            run.steps(&even(w, work(w).many, work(w).new, work(w).other, self.lamps(w).at))?;
        }
        // Round and round: each place gets what the others threw on in the round before.
        for round in 0..self.rounds {
            if round + 2 >= self.rounds {
                let k = round + 2 - self.rounds;
                run.steps(&self.coarse().map(|w| copy(self.rest(w).at, self.was[w as usize][k], work(w).many)).collect::<Vec<_>>())?;
            }
            for w in self.coarse() {
                run.follow(Pipe::MistOn, work(w).many, 1, [w, 0, 0], None)?;
            }
            run.steps(&self.coarse().flat_map(|w| even(w, work(w).many, work(w).new, work(w).other, self.rest(w).at)).collect::<Vec<_>>())?;
        }
        // Each round brings the same share of what the one before it did: so all that would still come is known.
        run.landed()?;
        for w in self.coarse() {
            let bytes = work(w).many as u64 * 16;
            let at = [self.was[w as usize][0], self.was[w as usize][1], self.rest(w).at].map(|a| (rooms, a as u64 * 16, bytes));
            let got = run.card.read("read rooms", &at)?;
            let all: &[[f32; 4]] = bytemuck::cast_slice(&got);
            let (a, more) = all.split_at(bytes as usize / 16);
            let (b, now) = more.split_at(bytes as usize / 16);
            let much = |a: &[[f32; 4]], b: &[[f32; 4]]| a.iter().zip(b).map(|(a, b)| ((a[0] - b[0]) + (a[1] - b[1]) + (a[2] - b[2])) as f64).sum::<f64>();
            let share = (much(now, b) / much(b, a).max(1e-9)).clamp(0., 0.9) as f32;
            let on = share / (1. - share);
            let new: Vec<[f32; 4]> = now.iter().zip(b).map(|(v, b)| std::array::from_fn(|c| if c < 3 { v[c] + (v[c] - b[c]).max(0.) * on } else { v[c] })).collect();
            run.card.queue.write_buffer(rooms, self.rest(w).at as u64 * 16, bytemuck::cast_slice(&new));
        }
        // What of the lamps goes on to the eye, finely.
        let count = |n: [u32; 3]| n[0] * n[1] * n[2];
        if self.air.net != 0 {
            let many = count(self.air.net_n);
            run.follow(Pipe::MistEye, many, 1, [0, 0, 0], None)?;
            run.steps(&even(9, many, self.air.new, self.air.other, self.air.other))?;
            run.steps(&[(Pipe::MistDown, [0; 4], (self.air.net_n[0] * self.air.net_n[1]).div_ceil(64))])?;
        }
        for (i, h) in self.air.cloud.iter().enumerate().take(self.air.hung as usize) {
            let many = count(h.eye.n);
            run.follow(Pipe::MistEye, many, 1, [i as u32 + 1, 0, 0], None)?;
            run.steps(&even(10 + i as u32, many, self.air.new, self.air.other, h.eye.at))?;
        }
        run.landed()?;
        Ok(on::AIR_READY | if self.air.net != 0 { on::NET } else { 0 })
    }
}
