//! Acts written as poses at times (`scores.txt`), and what plays them.

use super::blows::lay;
use super::doll::{Lag, Set, SIGN, TOGETHER, WHIP};
use super::Show;
use crate::recipe::Ease;
use relay_mesh::math::V3;
use std::collections::BTreeMap;
use std::sync::OnceLock;

const QUIET: Lag = Lag { hips: -0.05, pelvis: -0.04, chest: -0.01, head: 0., shoulder: 0., arm: [0.03, 0.02], wrist: [0.08, 0.06] };

/// One pose of an act and what is with it.
#[derive(Clone, Debug, Default)]
struct Line { at: f64, guard: bool, says: Vec<(String, Vec<f32>)>, reach: [Option<V3>; 2], swing: [Option<f32>; 2], fingers: Vec<(usize, String, f32)>, events: Vec<(String, Option<f64>)>, steps: Vec<(usize, Option<[f32; 3]>, f64, f32)>, heels: Vec<(usize, f32)>, air: Vec<(usize, [f32; 6])>, low: Option<f32>, lie: Option<f32>, lag: Option<Lag>, hold: bool }

#[derive(Clone, Debug, Default)]
pub struct Score { pub long: f64, lag: Option<Lag>, lines: Vec<Line> }

/// As a body that lets go of itself comes down: the arms and the head after all the rest.
const LATE: Lag = Lag { hips: 0., pelvis: 0., chest: 0.02, head: 0.05, shoulder: 0.03, arm: [0.05, 0.07], wrist: [0.12, 0.14] };

fn lagged(v: &str) -> Result<Lag, String> { match v { "together" => Ok(TOGETHER), "whip" => Ok(WHIP), "late" => Ok(LATE), _ => Err(format!("lag={v}?")) } }

fn read(text: &str) -> Result<BTreeMap<String, Score>, String> {
    let mut out: BTreeMap<String, Score> = BTreeMap::new();
    let mut now = String::new();
    let num = |s: &str| s.parse::<f32>().map_err(|_| format!("{s} is no number"));
    let nums = |s: &str| s.split(',').map(num).collect::<Result<Vec<f32>, _>>();
    let three = |s: &str| nums(s).and_then(|v| <[f32; 3]>::try_from(v).map_err(|_| format!("{s} is not three numbers")));
    for l in text.lines().filter(|l| !l.starts_with('#') && !l.trim().is_empty()) {
        let mut w = l.split_whitespace();
        let first = w.next().unwrap_or("");
        let Some(at) = first.strip_prefix('@') else {
            now = first.into();
            out.insert(now.clone(), Score { long: num(w.next().unwrap_or(""))? as f64, lag: w.next().map(lagged).transpose()?, lines: Vec::new() });
            continue;
        };
        let mut line = Line { at: num(at)? as f64, ..Line::default() };
        for x in w {
            if x == "hold" { line.hold = true; continue }
            let (k, v) = x.split_once('=').ok_or_else(|| format!("{x}?"))?;
            let side = usize::from(k.contains('1'));
            let mut parts = v.split(':');
            let head = parts.next().unwrap_or("");
            match k {
                "from" => line.guard = v == "guard",
                "lag" => line.lag = Some(lagged(v)?),
                "low" => line.low = Some(num(v)?),
                "lie" => line.lie = Some(num(v)?),
                "air0" | "air1" => line.air.push((side, nums(v)?.try_into().map_err(|_| format!("{x} is not six numbers"))?)),
                "heel0" | "heel1" => line.heels.push((side, num(v)?)),
                "reach0" | "reach1" => line.reach[side] = Some(three(v)?),
                "arm0e" | "arm1e" => line.swing[side] = Some(num(v)?),
                "fingers0" | "fingers1" => line.fingers.push((side, head.into(), parts.next().map_or(Ok(1.), num)?)),
                "event" => line.events.push((head.into(), parts.next().map(num).transpose()?.map(|x| x as f64))),
                "step0" | "step1" => line.steps.push((side, if head == "home" { None } else { Some(three(head)?) }, parts.next().map_or(Ok(0.28), num)? as f64, parts.next().map_or(Ok(0.07), num)?)),
                _ => line.says.push((k.into(), nums(v)?)),
            }
        }
        out.get_mut(&now).ok_or("a pose before any act")?.lines.push(line);
    }
    Ok(out)
}

fn all() -> &'static BTreeMap<String, Score> {
    static ALL: OnceLock<BTreeMap<String, Score>> = OnceLock::new();
    ALL.get_or_init(|| read(include_str!("scores.txt")).unwrap_or_default())
}

/// An act written here, by its name.
pub fn of(kind: &str) -> Option<&'static Score> { all().get(kind) }

/// The three poses of a hit taken (struck, thrown, caught) as so much of each written one: the trunk's are laid on how it stands,
/// a free arm goes to its own. One from the side is told for a body thrown to its left; less than none is the other way.
pub fn blend(g: &Set, kind: &str, parts: &[(&str, f32)], free: [bool; 2]) -> [Set; 3] {
    let mut out = [*g; 3];
    for (i, out) in out.iter_mut().enumerate() {
        for (name, much) in parts.iter().filter(|p| p.1.abs() > 1e-4) {
            let Some(s) = of(&format!("{name}{kind}")).or_else(|| of(name)) else { continue };
            let mut to = Set { hips: [0.; 3], pelvis: [0.; 3], chest: [0.; 3], head: [0.; 3], shoulder: [[0.; 2]; 2], ..*g };
            for l in &s.lines[..=i.min(s.lines.len() - 1)] { let _ = lay(&mut to, &l.says, false); }
            let to = if *much < 0. { to.mirrored() } else { to };
            let w = much.abs();
            let on = |a: &mut [f32], b: &[f32]| a.iter_mut().zip(b).for_each(|(a, b)| *a += b * w);
            on(&mut out.hips, &to.hips); on(&mut out.pelvis, &to.pelvis); on(&mut out.chest, &to.chest); on(&mut out.head, &to.head);
            for k in 0..2 {
                on(&mut out.shoulder[k], &to.shoulder[k]);
                // One that holds what points gives way and keeps it.
                let w = w.min(1.) * if free[k] { 1. } else { 0.3 };
                for j in 0..4 { out.arm[k][j] += (to.arm[k][j] - g.arm[k][j]) * w }
                if free[k] { for j in 0..3 { out.wrist[k][j] += (to.wrist[k][j] - g.wrist[k][j]) * w } }
            }
        }
        for k in 0..2 { out.arm[k][2] = out.arm[k][2].clamp(0.3, 0.97) }
    }
    out
}

impl Show<'_> {
    /// Played from now on, `pace` times as slow, held for so long where it says so. Gives when it ends and the pose it ends in.
    pub(super) fn score(&mut self, s: &Score, pace: f64, hold: f64) -> (f64, Set) {
        let (t, g) = (self.now, self.stance.set);
        let (mut now, mut late) = (g, 0.);
        let home = [0, 1].map(|k| self.spot[self.side(k)]);
        for l in &s.lines {
            if l.guard { now = g }
            // Every word of it was read when the tests ran.
            let _ = lay(&mut now, &l.says, false);
            if let Some(x) = l.low { now.hips[2] = x - self.d.mid[2] / self.d.leg }
            for k in 0..2 { if let Some(e) = l.swing[k] { now.arm[k][3] = e } }
            for k in 0..2 {
                if let Some(p) = l.reach[k] { self.reach(&mut now, k, p); }
                self.d.ease(self.side(k), &mut now);
                if let Some(p) = l.reach[k] { self.reach(&mut now, k, p); }
            }
            let at = t + l.at * pace + late;
            for (k, v, long, high) in &l.steps { let kk = self.side(*k); let to = v.map_or(home[*k], |v| self.stood(kk, v)); self.step(kk, at - long * pace, at, to, *high) }
            for (k, tip) in &l.heels { let kk = self.side(*k); let yaw = self.spot[kk][2]; self.pivot(kk, at, yaw, *tip, Ease::Smooth) }
            for (k, [out, ahead, up, tip, yaw, hang]) in &l.air {
                let kk = self.side(*k);
                if self.s.foot[kk].last().is_none_or(|f| f.0 < t) { self.plant(kk, t) }
                let ankle = self.d.rest[self.d.legs[kk][2]].t[2];
                let p = self.base.point([out * self.d.half * SIGN[kk], -ahead * self.d.leg, ankle + up * self.d.leg]);
                let v = self.d.air(kk, p, *tip, self.base.yaw + yaw * SIGN[kk], *hang);
                self.s.step(kk, at, v, Ease::Smooth);
            }
            if let Some(x) = l.lie { self.lying.push((at, [x], Ease::Smooth)) }
            self.key(at, &now, l.lag.as_ref().or(s.lag.as_ref()).unwrap_or(&QUIET), Ease::Smooth);
            for (k, pose, much) in &l.fingers { self.fingers(*k, at, pose, *much) }
            for (name, long) in &l.events { let bone = self.d.arms[self.side(1)].map(|a| a[2]); self.event(name, at, long.map(|x| x * pace), bone) }
            if l.hold && hold > 0. {
                late += hold;
                self.key(at + hold, &now, &TOGETHER, Ease::Smooth);
            }
        }
        (s.lines.last().map_or(t, |l| t + l.at * pace + late), now)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_act_that_is_written_down_reads() {
        for (name, s) in read(include_str!("scores.txt")).unwrap() {
            assert!(s.lines.windows(2).all(|w| w[0].at < w[1].at) && s.lines.last().is_some_and(|l| l.at < s.long), "{name}: its poses are not one after the other");
            for l in &s.lines { lay(&mut super::super::doll::EASY.clone(), &l.says, false).unwrap_or_else(|e| panic!("{name} at {}: {e}", l.at)) }
        }
    }
}
