//! What is asked of the scene besides the picture itself: what of the motes in its air is seen, and its relief.

use super::pipes::Pipe;
use super::shoot::{Job, Run};
use crate::render::mood::{Hangs, Mote};
use crate::render::relief::Relief;
use crate::render::shoot::Print;
use relay_mesh::math::{sub, unit, V3};

/// Pixels of a relief that are asked for at once.
const ONCE: u32 = 1 << 20;

/// Whether each mote is seen, and in what light it hangs.
pub(super) fn motes(run: &mut Run, job: &Job) -> Result<Vec<Option<Mote>>, String> {
    if job.motes.is_empty() {
        return Ok(Vec::new());
    }
    let n = job.motes.len();
    let with = |v: [f32; 3], w: f32| [v[0], v[1], v[2], w];
    let mut words: Vec<[f32; 4]> = job.motes.iter().flat_map(|m: &Hangs| [with(m.at, m.far), with(m.from, f32::from_bits(m.which)), with(m.way, f32::from_bits(m.seed)), with(m.to, m.lit as u32 as f32)]).collect();
    words.resize(n * 5, [0.; 4]);
    let rooms = run.card.filled("asks", bytemuck::cast_slice(&words));
    run.asks(&rooms, |run| run.follow(Pipe::Motes, n as u32, 7, [0, 0, n as u32], None))?;
    let got = run.card.read("read", &[(&rooms, n as u64 * 64, n as u64 * 16)])?;
    Ok(bytemuck::cast_slice::<u8, [f32; 4]>(&got).iter().map(|m| (m[3] >= 0.).then_some(Mote { lets: m[3], light: [m[0], m[1], m[2]] })).collect())
}

/// The light that gets to each place and goes on to the eye, as [`crate::render::scene::Scene::floating`] has it.
pub(super) fn flecks(run: &mut Run, job: &Job, of: &[(usize, V3)]) -> Result<Vec<(usize, V3)>, String> {
    let n = of.len();
    let mut words: Vec<[f32; 4]> = of.iter().flat_map(|(_, p)| { let to = unit(sub(job.eye.at, *p)); [[p[0], p[1], p[2], 0.], [0.; 4], [0., 0., 0., f32::from_bits(job.shot.seed)], [to[0], to[1], to[2], 2.]] }).collect();
    words.resize(n * 5, [0.; 4]);
    let rooms = run.card.filled("asks", bytemuck::cast_slice(&words));
    run.asks(&rooms, |run| run.follow(Pipe::Motes, n as u32, 24, [0, 0, n as u32], None))?;
    let got = run.card.read("read", &[(&rooms, n as u64 * 64, n as u64 * 16)])?;
    Ok(of.iter().zip(bytemuck::cast_slice::<u8, [f32; 4]>(&got)).map(|((i, _), l)| (*i, [l[0], l[1], l[2]])).collect())
}

/// The way each pixel's surface faces, and how near it is ([`Relief::of`]).
pub(super) fn relief(run: &mut Run, of: [u32; 2], span: [f32; 2]) -> Result<Relief, String> {
    let size = of.map(|x| x as usize);
    let all = of[0] * of[1];
    let mut r = Relief { normal: Print { size, px: Vec::with_capacity(all as usize) }, depth: Print { size, px: Vec::with_capacity(all as usize) } };
    let rooms = run.card.room("asks", all.min(ONCE) as u64 * 32);
    for from in (0..all).step_by(ONCE as usize) {
        let some = ONCE.min(all - from);
        run.asks(&rooms, |run| run.follow(Pipe::Relief, some, 16, [from, span[1].to_bits(), span[0].to_bits()], None))?;
        let got = run.card.read("read", &[(&rooms, 0, some as u64 * 32)])?;
        for p in bytemuck::cast_slice::<u8, [[f32; 4]; 2]>(&got) {
            r.normal.px.push(p[0]);
            r.depth.px.push(p[1]);
        }
    }
    Ok(r)
}
