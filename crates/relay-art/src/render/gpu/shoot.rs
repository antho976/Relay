//! A picture run through the card's kernels: light for the pool, samples where they are still wanted, the cleaning,
//! and back. All work is sent in pieces that take a few milliseconds each, so that whoever else uses the card, above all
//! the desktop, has its turn between them. No thread pool is used here: one of its workers that waits for its own part
//! could be handed another picture, which waits for the card this one holds.

use super::asks;
use super::card::Card;
use super::goes::BOX;
use super::load::{load, on, Setup};
use super::pipes::{Pipe, With};
pub(super) use super::{Done, Job};
use crate::render::sample::MOST;
use crate::render::shoot::Film;
use relay_mesh::math::V3;
use std::collections::VecDeque;
use std::time::Instant;

/// How long one piece of work is to take, in milliseconds.
const PIECE: f64 = 5.;
/// Steps of its paths a pixel may take in one piece: as few as it takes for many to be at work at once, for the card does
/// thousands as fast as it does one. Hair takes long a step: with 16 at the least 4000 were at work, a tenth of what fills a large card.
const STEPS: [u32; 2] = [8, 256];
const WIDE: f64 = 65_536.;
/// The least that is asked for at once, in groups: below it a piece takes as long as its longest path, however few they are.
const GROUPS: u32 = 64;
/// The same of paths. Where others use the card too a piece waits for its turn far longer than it takes, which looks as if the card were
/// slow: pieces that then get smaller wait all the more often. This many take a large card 2 ms.
const MANY: u32 = 256;
/// How fast the card was with the last picture says little of this one: it begins with so small a part of that.
const BEGIN: f64 = 1. / 8.;
/// Pieces on their way at once: one worked at, one waiting.
const FLYING: usize = 3;
/// How much more than the last piece the next may be.
const RISE: f64 = 1.25;
/// Samples of a pixel that are taken one after another (paths.wgsl).
const RUN: u32 = 16;
/// Bytes a pixel of a band takes: its samples, what it wants, where it is listed, and all the cleaning works in; and a
/// spare place for more runs of one.
pub(super) const SUM: u64 = 128;
const PIXEL: u64 = SUM + 4 + 12 + 16 * 8;
const SPARE: u64 = SUM + 4 + 24;

/// How many spare places there are, as paths.wgsl has it too.
fn spares(px: u64) -> u64 {
    px.clamp(1 << 14, 1 << 17)
}

const TILE: u32 = 16;
/// Rows round a band the cleaning looks at too, in whole tiles ([`crate::render::shoot`]).
const MARGIN: u32 = 96;
/// Places for patches the pool begins with, and the most it may come to have.
const PATCHES: u32 = 1 << 18;
const MOST_PATCHES: u32 = 1 << 24;

pub(super) struct Run<'a> {
    pub card: &'a mut Card,
    pub scene: wgpu::BindGroup,
    film: wgpu::BindGroup,
    /// What the film's group is made of, but the last.
    films: [wgpu::Buffer; 7],
    cleans: [wgpu::BindGroup; 3],
    counts: wgpu::Buffer,
    /// What the picture has, by which its shaders are chosen.
    pub with: With,
    flying: VecDeque<(wgpu::SubmissionIndex, Pipe, f64, Instant)>,
    /// When the last piece was done.
    last: Instant,
    clock: Option<super::clock::Clock>,
}

impl Run<'_> {
    fn send(&mut self, pipe: Pipe, second: Option<usize>, say: [u32; 4], groups: [u32; 3]) -> Result<wgpu::SubmissionIndex, String> {
        let made = self.card.pipes.get(pipe, self.with);
        let mut enc = self.card.device.create_command_encoder(&Default::default());
        {
            let work = groups.iter().map(|g| *g as f64).product::<f64>() * pipe.starts().0 as f64 * if pipe == Pipe::Paths { say[3] as f64 } else { 1. };
            let timestamp_writes = self.clock.as_mut().and_then(|c| c.piece(pipe, work));
            let mut pass = enc.begin_compute_pass(&wgpu::ComputePassDescriptor { label: None, timestamp_writes });
            pass.set_pipeline(&made);
            pass.set_bind_group(0, &self.scene, &[]);
            pass.set_bind_group(1, second.map_or(&self.film, |i| &self.cleans[i]), &[]);
            pass.set_immediates(0, bytemuck::cast_slice(&say));
            pass.dispatch_workgroups(groups[0], groups[1], groups[2]);
        }
        self.card.sent(enc)
    }

    /// Waits for the piece sent first, and learns from how long it took.
    fn land(&mut self) -> Result<(), String> {
        let Some((sent, pipe, work, at)) = self.flying.pop_front() else { return Ok(()) };
        self.card.wait(sent)?;
        self.learn(pipe, work, at, 1)
    }

    /// What was sent at `at` is done now, in so many pieces: so much work, or below nought so many steps where the card was
    /// not kept busy.
    fn learn(&mut self, pipe: Pipe, work: f64, at: Instant, pieces: usize) -> Result<(), String> {
        let now = Instant::now();
        let ms = (now - at.max(self.last)).as_secs_f64() * 1e3;
        self.last = now;
        self.card.held.took(ms / pieces.max(1) as f64)?;
        if work > 0. {
            // Down at once and up by little: a piece of sky is done sooner than one of hair, and says nothing of it.
            let pace = &mut self.card.pace[pipe as usize];
            *pace = (work / ms.max(0.05)).clamp(*pace * 0.2, *pace * RISE).max(0.5);
        } else if work < 0. {
            let step = &mut self.card.step;
            *step = (ms / -work).clamp(*step * 0.5, *step * 2.).clamp(1e-3, 0.3);
        }
        Ok(())
    }

    /// Does something with another list in the place of what the light in the air lies in.
    pub fn asks(&mut self, rooms: &wgpu::Buffer, what: impl FnOnce(&mut Run) -> Result<bool, String>) -> Result<(), String> {
        let was = std::mem::replace(&mut self.film, lists(self.card, &self.films, rooms));
        let done = what(self).and_then(|_| self.landed());
        self.film = was;
        done
    }

    pub fn landed(&mut self) -> Result<(), String> {
        while !self.flying.is_empty() {
            self.land()?;
        }
        Ok(())
    }

    /// Works through `many` items, about `each` samples of each, a piece at a time. False when the time ran out.
    pub fn follow(&mut self, pipe: Pipe, many: u32, each: u32, say: [u32; 3], until: Option<Instant>) -> Result<bool, String> {
        let mut at = 0;
        while at < many {
            if until.is_some_and(|u| Instant::now() >= u) {
                self.landed()?;
                return Ok(false);
            }
            while self.flying.len() >= FLYING {
                self.land()?;
            }
            let wide = pipe.starts().0;
            let groups = ((self.card.pace[pipe as usize] * PIECE / each as f64) as u32).div_ceil(wide).clamp(self.least(GROUPS), 65_535).min((many - at).div_ceil(wide));
            let now = Instant::now();
            let sent = self.send(pipe, None, [at, say[0], say[1], say[2]], [groups, 1, 1])?;
            self.flying.push_back((sent, pipe, (groups * wide).min(many - at) as f64 * each as f64, now));
            at += groups * wide;
        }
        Ok(true)
    }

    /// The least of something in one piece, as the card has shown itself here.
    fn least(&self, of: u32) -> u32 {
        ((of as f64 * self.card.held.least) as u32).max(1)
    }

    /// One pass over the `many` places of a list, as many steps each as leave the card busy all through a piece. False when
    /// the time ran out.
    fn pass(&mut self, many: u32, list: u32, until: Option<Instant>) -> Result<bool, String> {
        if let Some(c) = &mut self.clock { c.turns += 1 }
        let mut at = 0;
        while at < many {
            if until.is_some_and(|u| Instant::now() >= u) {
                self.landed()?;
                return Ok(false);
            }
            while self.flying.len() >= FLYING {
                self.land()?;
            }
            let work = self.card.pace[Pipe::Paths as usize] * PIECE;
            let steps = ((work / WIDE.min(many as f64)).min(PIECE / self.card.step) as u32).clamp(self.least(STEPS[0]), STEPS[1]);
            let groups = ((work / steps as f64) as u32).div_ceil(64).clamp(self.least(MANY), 65_535).min((many - at).div_ceil(64));
            let now = Instant::now();
            let sent = self.send(Pipe::Paths, None, [at, list, many, steps], [groups, 1, 1])?;
            // How fast it is shows where the card has all it can do at once, and where it was given all that its pace was good for:
            // a card that was slow once would else be given little for good. Elsewhere, how long a step is (below nought).
            let some = (groups * 64).min(many - at) as f64;
            let full = (some >= WIDE / 4. || groups * 64 < many - at) && some * steps as f64 >= work * 0.5;
            self.flying.push_back((sent, Pipe::Paths, if full { some * steps as f64 } else { -(steps as f64) }, now));
            at += groups * 64;
        }
        Ok(true)
    }

    fn counted(&mut self) -> Result<[u32; 8], String> {
        if crate::jobs::left() { return Err("nobody waits for it any more".into()) }
        let c = self.counts.clone();
        if let Some(c) = &mut self.clock { c.asked += 1 }
        let got = self.card.read("read counts", &[(&c, 0, 32)])?;
        // What was sent before is done with it, all of it together.
        if let Some((_, pipe, first, at)) = self.flying.front() {
            let (pipe, at) = (*pipe, *at);
            let alike = self.flying.iter().all(|f| f.1 == pipe && f.2 * first > 0.);
            self.learn(pipe, if alike { self.flying.iter().map(|f| f.2).sum() } else { 0. }, at, self.flying.len())?;
            self.flying.clear();
        }
        self.last = Instant::now();
        let c: [u32; 8] = bytemuck::pod_read_unaligned(&got);
        if c[6] > 0 {
            return Err("its light goes more ways through glass and cloth than the shader keeps".into());
        }
        Ok(c)
    }

    fn uncount(&self) {
        self.card.queue.write_buffer(&self.counts, 0, &[0; 32]);
    }

    /// A kernel over all rows of the band, some at a time.
    fn rows(&mut self, pipe: Pipe, second: Option<usize>, mode: u32, size: [u32; 2], side: u32) -> Result<(), String> {
        let step = (600_000 / size[0].max(1)).next_multiple_of(side).max(side);
        for y in (0..size[1]).step_by(step as usize) {
            while self.flying.len() >= FLYING {
                self.land()?;
            }
            let sent = self.send(pipe, second, [y, mode, 0, 0], [size[0].div_ceil(side), step.min(size[1] - y).div_ceil(side), 1])?;
            self.flying.push_back((sent, pipe, 0., Instant::now()));
        }
        Ok(())
    }

    /// Short pieces one after another, each with what is said to it and its number of groups.
    pub fn steps(&mut self, all: &[(Pipe, [u32; 4], u32)]) -> Result<(), String> {
        let mut at = 0;
        while at < all.len() {
            while self.flying.len() >= FLYING {
                self.land()?;
            }
            let mut enc = self.card.device.create_command_encoder(&Default::default());
            let mut pass = enc.begin_compute_pass(&Default::default());
            pass.set_bind_group(0, &self.scene, &[]);
            pass.set_bind_group(1, &self.film, &[]);
            let mut much = 0;
            while at < all.len() && (much == 0 || much + all[at].2 < 16_384) {
                let (pipe, say, groups) = all[at];
                pass.set_pipeline(&self.card.pipes.get(pipe, self.with));
                pass.set_immediates(0, bytemuck::cast_slice(&say));
                pass.dispatch_workgroups(groups, 1, 1);
                (at, much) = (at + 1, much + groups);
            }
            drop(pass);
            let sent = self.card.sent(enc)?;
            self.flying.push_back((sent, Pipe::MistEven, 0., Instant::now()));
        }
        Ok(())
    }
}

/// The film's lists and one more, as the shader is given them.
fn lists(card: &Card, films: &[wgpu::Buffer; 7], last: &wgpu::Buffer) -> wgpu::BindGroup {
    let entries: Vec<_> = films.iter().chain([last]).enumerate().map(|(i, b)| wgpu::BindGroupEntry { binding: i as u32, resource: b.as_entire_binding() }).collect();
    card.device.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout: &card.pipes.film, entries: &entries })
}

pub(super) fn film(card: &mut Card, job: &Job) -> Result<Done, String> {
    let had = card.bytes();
    card.pace.iter_mut().zip(super::pipes::paces()).for_each(|(p, first)| *p = p.min(p.max(first) * BEGIN));
    card.held = super::card::Held::NEW;
    if job.pieces < 1. {
        card.held.least = job.pieces.max(super::card::Held::LEAST);
        card.pace.iter_mut().for_each(|p| *p *= job.pieces);
    }
    let done = match tried(card, job) {
        // What was kept from other pictures may be what there was no room beside.
        Err(_) if had > 0 && !card.held.is_too_long() && card.well().is_ok() && !crate::jobs::left() => {
            card.free();
            tried(card, job)
        }
        done => done,
    };
    // Of what it was in the middle of nothing is to be taken for whole.
    if done.is_err() && card.well().is_ok() {
        card.free();
    }
    // Why the card did not do it says more than what came of that.
    done.map_err(|e| card.well().err().unwrap_or(e))
}

fn tried(card: &mut Card, job: &Job) -> Result<Done, String> {
    let (shot, eye) = (job.shot, job.eye);
    let [w, h] = shot.size;
    if w == 0 || h == 0 {
        return Err("it is a picture of no size".into());
    }
    let most = shot.samples.clamp(1, MOST);
    let budget = card.budget().min(job.most.unwrap_or(u64::MAX));
    // What another program took meanwhile is not to be had by what is kept here.
    if card.bytes() > budget {
        card.free();
    }
    card.store.next(budget * 3 / 5);
    let mut on_card = load(card, job)?;
    let mut s = Setup {
        size: [w, h], seed: shot.seed, depth: shot.rules.depth, at: eye.at, flat: eye.flat as u32, right: eye.right, lens: eye.lens, up: eye.up, focus: eye.focus, back: eye.back, clamp: shot.rules.clamp,
        sees: eye.half, off: eye.off, behind: shot.rules.behind, exposure: shot.exposure, samples: most, noise: shot.noise, pixel: eye.pixels(w), ..on_card.setup
    };
    for (yes, bit) in [(shot.rules.caustics, on::CAUSTICS), (shot.rules.world, on::SEE_WORLD), (shot.clean, on::CLEANS)] {
        if yes {
            s.flags |= bit;
        }
    }
    if let Some(g) = &eye.goes {
        s.flags |= on::MOVES | on::EYE_GOES;
        (s.about, s.spin, s.shift, s.pan_x, s.pan_y) = (g.about, g.spin, g.shift, g.pan[0], g.pan[1]);
    }
    let mut patches = if job.pool.is_some() { PATCHES } else { 1 };
    loop {
        match drawn(card, job, &mut on_card, s, budget, patches)? {
            Some(d) => return Ok(Done { notes: on_card.notes, ..d }),
            // The pool's light did not find room: with more of it, and from the beginning, so that it is the same each time.
            None if patches < MOST_PATCHES => patches *= 8,
            None => return Err("its light is on more patches than there is room for".into()),
        }
    }
}

fn drawn(card: &mut Card, job: &Job, on_card: &mut super::load::Loaded, mut s: Setup, budget: u64, patches: u32) -> Result<Option<Done>, String> {
    let shot = job.shot;
    let [w, h] = shot.size;
    let limits = card.device.limits();
    // As many rows at once as there is room for, and the rows round them that the cleaning needs.
    let extra = spares(w as u64 * h as u64);
    let left = budget.saturating_sub(card.store.bytes() + patches as u64 * 48 + on_card.air.places * 16 + on_card.going.bytes() + on_card.hair.as_ref().map_or(0, |h| h.boxes()) + extra * SPARE).min((limits.max_storage_buffer_binding_size / SUM).saturating_sub(extra) * PIXEL);
    let out = if job.glow { 48 } else { 32 };
    let room = left / ((PIXEL + 2 * out) * w as u64);
    let margin = if shot.clean { MARGIN } else { 0 };
    let rows = if room >= h as u64 { h } else {
        let some = (room as u32).saturating_sub(2 * margin) / TILE * TILE;
        if some < 4 * TILE {
            return Err(format!("the picture needs more than the {} MB that are to be had of the graphics card's memory", budget >> 20));
        }
        some
    };
    let high = if rows == h { h } else { (rows + 2 * margin).min(h) };
    let px = w as u64 * high as u64;
    let across = w.div_ceil(TILE);
    let (sums, wants, list) = (card.room("sums", (px + extra) * SUM), card.room("wants", (px + extra) * 4), card.room("list", px * 12 + extra * 24));
    let tiles = card.room("tiles", across as u64 * high.div_ceil(TILE) as u64 * 16);
    let (pool_sums, pool_table, counts) = (card.room("pool sums", patches as u64 * 32), card.room("pool", patches as u64 * 16), card.room("counts", 32));
    let rooms = card.room("rooms", on_card.air.places * 16);
    let many = on_card.going.boxes();
    if many * BOX > limits.max_storage_buffer_binding_size.min(u32::MAX as u64) {
        return Err(format!("{many} boxes of what goes about are more than a list holds"));
    }
    let boxes = card.room("boxes", many * BOX);
    let clean: Vec<wgpu::Buffer> = ["ways", "unsure", "tint", "tint2", "light", "light2", "dim", "dim2"].iter().map(|n| card.room(n, if shot.clean { px * 16 } else { 16 })).collect();
    let told = card.room("told", px * out);
    if let Some((mid, reach)) = job.pool {
        (s.pool_mid, s.pool_reach, s.pool_mask) = (mid, reach, patches - 1);
        s.flags |= on::POOL;
    }
    let strands = on_card.hair.as_ref().filter(|h| !h.grown).map(|h| card.room("hair boxes", h.boxes()));
    let setup = card.filled("setup", bytemuck::bytes_of(&s));
    card.well()?;

    let group = |layout: &wgpu::BindGroupLayout, all: &[&wgpu::Buffer], tlas: Option<&wgpu::Tlas>| {
        let mut entries: Vec<wgpu::BindGroupEntry> = Vec::new();
        for b in all {
            if entries.len() == 1 {
                if let Some(t) = tlas {
                    entries.push(wgpu::BindGroupEntry { binding: 1, resource: t.as_binding() });
                }
            }
            entries.push(wgpu::BindGroupEntry { binding: entries.len() as u32, resource: b.as_entire_binding() });
        }
        card.device.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout, entries: &entries })
    };
    let scene = group(&card.pipes.scene, &[&setup, &card.store.heap, &on_card.insts, &on_card.geos, &on_card.mats, &on_card.lamps, &on_card.air.about], Some(&on_card.tlas));
    let films = [sums.clone(), wants, list, tiles.clone(), pool_sums.clone(), pool_table.clone(), counts.clone()];
    let film = lists(card, &films, &rooms);
    let strands = strands.map(|b| { let g = lists(card, &films, &b); (b, g) });
    let boxes = (!on_card.going.all.is_empty()).then(|| { let g = lists(card, &films, &boxes); (boxes, g) });
    let [ways, unsure, tint, tint2, light, light2, dim, dim2] = &clean[..] else { return Err("eight are made above".into()) };
    let cleans = [
        group(&card.pipes.cleans, &[&sums, ways, unsure, tint, tint2, light, light2, dim, dim2, &told], None),
        group(&card.pipes.cleans, &[&sums, ways, unsure, tint2, tint, light, light2, dim, dim2, &told], None),
        group(&card.pipes.cleans, &[&sums, ways, unsure, tint, tint2, light2, light, dim2, dim, &told], None),
    ];
    let bytes = card.bytes() as usize;
    let with = With { air: !job.air.is_empty(), going: !on_card.going.all.is_empty(), hair: on_card.hair.is_some(), sky: job.sky.is_some(), glows: job.glows.is_some() };
    let flecks = job.glows.map_or_else(Vec::new, |g| g.unlit());
    let mut needs = vec![Pipe::Paths, Pipe::Parted, Pipe::Joined, Pipe::Wanting, Pipe::Telling, Pipe::Out];
    for (yes, some) in [
        (job.pool.is_some(), &[Pipe::Scouts, Pipe::Kept][..]), (shot.clean, &[Pipe::Resolve, Pipe::Settle, Pipe::Ready, Pipe::Over, Pipe::Spread, Pipe::Graven, Pipe::Apart, Pipe::Near, Pipe::Level]),
        (with.air, &[Pipe::MistAround, Pipe::MistOn, Pipe::MistEye, Pipe::MistDown, Pipe::MistEven]), (with.going, &[Pipe::GoesBoxes]), (strands.is_some(), &[Pipe::HairBoxes]), (job.sky.is_some_and(|s| s.1.is_some()), &[Pipe::FarDown]), (!job.motes.is_empty() || !flecks.is_empty(), &[Pipe::Motes]), (job.relief.is_some(), &[Pipe::Relief]),
    ] {
        needs.extend(some.iter().filter(|_| yes));
    }
    // Shaders are made once and kept: a picture that is given a second does not lose it to them.
    let made = card.pipes.ready(&needs, with);
    let end = shot.until.map(|u| u + made);
    let clock = super::clock::Clock::new(&card.device);
    let mut run = Run { clock, card, scene, film, films, cleans, counts, with, flying: VecDeque::new(), last: Instant::now() };

    if let Some(b) = &boxes {
        on_card.going.grow(&mut run, &mut on_card.tlas, on_card.still, &s, b)?;
    }
    if let (Some(h), Some(b)) = (&mut on_card.hair, &strands) {
        let last = on_card.still + on_card.going.all.len() * on_card.going.steps as usize;
        h.grow(&mut run, &mut on_card.tlas, last, b)?;
    }
    let mut dark = s;
    dark.flags &= !on::POOL;
    run.card.queue.write_buffer(&setup, 0, bytemuck::bytes_of(&dark));
    let lit = on_card.air.light(&mut run, &rooms)?;
    on_card.air.far(&mut run)?;
    s.flags |= lit;
    if let Some(g) = job.glows.filter(|_| !flecks.is_empty()) {
        // What flies is lit by all there is but the effects themselves.
        let mut dark = s;
        dark.flags &= !(on::POOL | on::GLOWS_GO);
        run.card.queue.write_buffer(&setup, 0, bytemuck::bytes_of(&dark));
        let lit = asks::flecks(&mut run, job, &flecks)?;
        let p = g.parts();
        run.card.queue.write_buffer(&run.card.store.heap, on_card.lines as u64 * 4, bytemuck::cast_slice(&super::glow::strokes(p.lines, p.many, &lit)));
    }
    run.card.queue.write_buffer(&setup, 0, bytemuck::bytes_of(&s));
    if job.pool.is_some() {
        let mut enc = run.card.device.create_command_encoder(&Default::default());
        enc.clear_buffer(&pool_sums, 0, None);
        enc.clear_buffer(&pool_table, 0, None);
        run.card.sent(enc)?;
        let blocks = w.div_ceil(4) * h.div_ceil(4);
        let mut done = 0;
        for round in [1, 1, 2, 4, 8] {
            run.uncount();
            // About five paths each: one that looks, and from each place it tells of another.
            run.follow(Pipe::Scouts, blocks * round, 5, [0, done, blocks * round], None)?;
            done += round;
            for first in (0..patches).step_by(1 << 21) {
                let sent = run.send(Pipe::Kept, None, [first, 0, 0, 0], [(patches - first).min(1 << 21).div_ceil(64), 1, 1])?;
                run.flying.push_back((sent, Pipe::Kept, 0., Instant::now()));
            }
            let c = run.counted()?;
            if c[4] > 0 || c[5] > patches / 2 {
                return Ok(None);
            }
            if end.is_some_and(|u| Instant::now() >= u) {
                break;
            }
        }
    }

    let n = (w * h) as usize;
    let mut made = (Vec::<V3>::with_capacity(n), Vec::<f32>::with_capacity(n), Vec::<[f32; 2]>::with_capacity(n), Vec::<f32>::with_capacity(n), Vec::<V3>::new());
    let (mut all, mut top, mut worst, mut late) = ([0f64; 2], 0u32, (0f32, [0u32; 2]), false);
    let mut from = 0;
    while from < h {
        let to = (from + rows).min(h);
        let (a, b) = (from.saturating_sub(margin), (to + margin).min(h));
        (s.band_top, s.band_rows) = (a, b - a);
        run.card.queue.write_buffer(&setup, 0, bytemuck::bytes_of(&s));
        let until = end.map(|u| {
            let now = Instant::now();
            now + u.saturating_duration_since(now).mul_f64((to - from) as f64 / (h - from) as f64)
        });
        let size = [w, b - a];
        run.uncount();
        run.rows(Pipe::Wanting, None, 0, size, TILE)?;
        let mut first = true;
        'more: loop {
            let c = run.counted()?;
            if c[0] == 0 {
                break;
            }
            // As many pixels at once as there are spare places for the runs of.
            let more = c[2].div_ceil(RUN).max(1) - 1;
            let some = (spares(size[0] as u64 * size[1] as u64) as u32).checked_div(more).unwrap_or(c[0]).max(1);
            for begin in (0..c[0]).step_by(some as usize) {
                let own = some.min(c[0] - begin);
                let (mut many, mut list) = (own, 2);
                if more > 0 {
                    run.uncount();
                    run.follow(Pipe::Parted, own, 1, [begin, own, 0], None)?;
                    (many, list) = (run.counted()?[3], 0);
                }
                let mut turns = 0;
                while many > 0 && !late {
                    // Each turn brings each of them a sample at least, and none wants more than a run of them.
                    turns += 1;
                    if turns > 2 * RUN {
                        return Err("its samples come to no end".into());
                    }
                    run.uncount();
                    late = !run.pass(many, list, until.filter(|_| !first))?;
                    (many, list) = (run.counted()?[3], (list == 0) as u32);
                }
                if more > 0 {
                    run.follow(Pipe::Joined, own, 1, [begin, own, 0], None)?;
                }
                if late {
                    break 'more;
                }
            }
            first = false;
            run.uncount();
            run.rows(Pipe::Wanting, None, 1, size, TILE)?;
        }
        if shot.clean {
            run.rows(Pipe::Resolve, Some(0), 0, size, 8)?;
            run.rows(Pipe::Settle, Some(0), 1, size, 8)?;
            run.rows(Pipe::Settle, Some(1), 2, size, 8)?;
            run.rows(Pipe::Ready, Some(0), 0, size, 8)?;
            run.rows(Pipe::Over, Some(0), 0, size, 8)?;
            run.rows(Pipe::Spread, Some(0), 0, size, 8)?;
            run.rows(Pipe::Graven, Some(2), 0, size, 8)?;
            run.rows(Pipe::Apart, Some(2), 0, size, 8)?;
            for level in 0..5 {
                let g = if level % 2 == 0 { 2 } else { 0 };
                run.rows(Pipe::Near, Some(g), 1 << level, size, 8)?;
                run.rows(Pipe::Level, Some(g), 1 << level, size, 8)?;
            }
            run.rows(Pipe::Apart, Some(0), 1, size, 8)?;
        }
        run.rows(Pipe::Out, Some(0), shot.clean as u32 | (job.glow as u32) << 1, size, 8)?;
        run.rows(Pipe::Telling, None, 0, size, TILE)?;
        run.landed()?;
        let (skip, keep) = ((from - a) as u64, (to - from) as u64);
        let t0 = skip / TILE as u64 * across as u64 * 16;
        let tn = keep.div_ceil(TILE as u64) * across as u64 * 16;
        let got = run.card.read("read", &[(&told, skip * w as u64 * out, keep * w as u64 * out), (&tiles, t0, tn)])?;
        let (pixels, tiles) = got.split_at((keep * w as u64 * out) as usize);
        let words: &[[f32; 4]] = bytemuck::cast_slice(pixels);
        let step = out as usize / 16;
        made.0.extend(words.chunks_exact(step).map(|p| [p[0][0], p[0][1], p[0][2]]));
        made.1.extend(words.chunks_exact(step).map(|p| p[0][3]));
        made.2.extend(words.chunks_exact(step).map(|p| [p[1][0], p[1][1]]));
        made.3.extend(words.chunks_exact(step).map(|p| p[1][2]));
        if job.glow {
            made.4.extend(words.chunks_exact(step).map(|p| [p[2][0], p[2][1], p[2][2]]));
        }
        for (i, t) in bytemuck::cast_slice::<u8, [u32; 4]>(tiles).iter().enumerate() {
            all = [all[0] + t[0] as f64, all[1] + f32::from_bits(t[1]) as f64];
            top = top.max(t[3]);
            if t[3] > s.samples {
                return Err("more samples came than were asked for".into());
            }
            let e = f32::from_bits(t[2]);
            if e > worst.0 {
                worst = (e, [i as u32 % across * TILE, from + i as u32 / across * TILE]);
            }
        }
        from = to;
    }
    if let Some(c) = run.clock.take() { c.told(&run.card.queue, [w, h]) }
    let motes = asks::motes(&mut run, job)?;
    let relief = job.relief.map(|span| asks::relief(&mut run, s.size, span)).transpose()?;
    run.card.well()?;
    let film = Film::made([w as usize, h as usize], made.0, made.1, made.2, made.3, made.4, all, top, worst, late, shot);
    Ok(Some(Done { film, notes: Vec::new(), moves: !on_card.going.all.is_empty() || job.glows.is_some_and(|g| g.moves()), bytes, motes, relief }))
}
