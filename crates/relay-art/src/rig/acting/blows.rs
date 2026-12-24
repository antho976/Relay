//! The poses of every blow and when they are, from `blows.txt`: the arc a hand is led on from the hips, and never one pose and a gap.

use super::doll::Set;
use std::collections::BTreeMap;
use std::sync::OnceLock;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum At { Up(f64), Wind, Top, Mid(f64), Hit, Past, Over, Back(f64) }

/// One pose as it is written: what it says of a body that is otherwise as it was.
#[derive(Clone, Debug)]
struct Line { at: At, guard: bool, says: Vec<(String, Vec<f32>)> }

#[derive(Clone, Debug)]
struct Told { long: [f64; 5], lunge: f32, drive: bool, lines: Vec<Line> }

/// A blow of this body.
#[derive(Clone)]
pub struct Blow {
    /// On its way to being wound up, how far along in time.
    pub ups: Vec<(Set, f64)>,
    pub wind: Set,
    /// How it hangs at the top of it, the hips on their way already.
    pub top: Set,
    /// On the way, how far along in time.
    pub mids: Vec<(Set, f64)>,
    pub hit: Set,
    pub past: Set,
    /// What it still creeps to while it is held.
    pub over: Set,
    /// On its way back to its guard.
    pub backs: Vec<(Set, f64)>,
    /// Seconds to wind up, to strike, to go past, to hold it, to come back.
    pub long: [f64; 5],
    /// How far the front foot goes ahead, in legs.
    pub lunge: f32,
    /// The back heel comes up and turns.
    pub drive: bool,
}

impl Blow {
    /// Every pose of it.
    pub fn all(&mut self) -> impl Iterator<Item = &mut Set> {
        [&mut self.wind, &mut self.top, &mut self.hit, &mut self.past, &mut self.over].into_iter().chain(self.ups.iter_mut().chain(&mut self.mids).chain(&mut self.backs).map(|m| &mut m.0))
    }
}

fn read(text: &str) -> Result<BTreeMap<String, Told>, String> {
    let mut out: BTreeMap<String, Told> = BTreeMap::new();
    let mut now: Option<String> = None;
    let num = |s: &str| s.parse::<f32>().map_err(|_| format!("{s} is no number"));
    for l in text.lines().filter(|l| !l.starts_with('#') && !l.trim().is_empty()) {
        let mut w = l.split_whitespace();
        let first = w.next().unwrap_or("");
        let (word, by) = first.split_once('=').unwrap_or((first, ""));
        let at = match word { "up" => At::Up(num(by)? as f64), "wind" => At::Wind, "top" => At::Top, "mid" => At::Mid(num(by)? as f64), "hit" => At::Hit, "past" => At::Past, "over" => At::Over, "back" => At::Back(num(by)? as f64), _ => {
            let mut t = Told { long: [0.; 5], lunge: 0., drive: false, lines: Vec::new() };
            for (i, x) in w.enumerate() {
                if i < 5 { t.long[i] = num(x)? as f64 } else if let Some(x) = x.strip_prefix("lunge=") { t.lunge = num(x)? } else if x == "drive" { t.drive = true } else { return Err(format!("{word}: {x}?")) }
            }
            now = Some(word.into());
            out.insert(word.into(), t);
            continue;
        } };
        let t = now.as_ref().and_then(|n| out.get_mut(n)).ok_or("a pose before any blow")?;
        let mut line = Line { at, guard: at == At::Wind || matches!(at, At::Up(_)), says: Vec::new() };
        for x in w {
            let (k, v) = x.split_once('=').ok_or_else(|| format!("{x}?"))?;
            if k == "from" { line.guard = v == "guard"; continue }
            line.says.push((k.into(), v.split(',').map(num).collect::<Result<_, _>>()?));
        }
        t.lines.push(line);
    }
    Ok(out)
}

fn all() -> &'static BTreeMap<String, Told> {
    static ALL: OnceLock<BTreeMap<String, Told>> = OnceLock::new();
    ALL.get_or_init(|| read(include_str!("blows.txt")).unwrap_or_default())
}

/// What a line says put on a pose. `two`: both hands are on what it holds, which is nearer the body then, or the second does not reach.
pub fn lay(s: &mut Set, says: &[(String, Vec<f32>)], two: bool) -> Result<(), String> {
    let put = |to: &mut [f32], v: &[f32], k: &str| if to.len() == v.len() { to.copy_from_slice(v); Ok(()) } else { Err(format!("{k} is {} numbers", to.len())) };
    for (k, v) in says {
        match k.as_str() {
            "hips" => put(&mut s.hips, v, k)?, "pelvis" => put(&mut s.pelvis, v, k)?, "chest" => put(&mut s.chest, v, k)?, "head" => put(&mut s.head, v, k)?,
            "sh0" => put(&mut s.shoulder[0], v, k)?, "sh1" => put(&mut s.shoulder[1], v, k)?,
            "arm0" => put(&mut s.arm[0], v, k)?,
            "arm1" => { put(&mut s.arm[1], v, k)?; if two { let a = &mut s.arm[1]; a[0] = a[0] * if a[0] > 0. { 0.55 } else { 0.8 } - 6.; a[2] *= 0.82 } }
            "wrist0" => put(&mut s.wrist[0], v, k)?, "wrist1" => put(&mut s.wrist[1], v, k)?,
            "aim0" if v.len() == 6 => s.aim(0, [v[0], v[1], v[2]], [v[3], v[4], v[5]]),
            "aim1" if v.len() == 6 => s.aim(1, [v[0], v[1], v[2]], [v[3], v[4], v[5]]),
            _ => return Err(format!("{k}?")),
        }
    }
    Ok(())
}

/// A blow by its name, from a guard; none of that name is the slash.
pub fn of(kind: &str, guard: &Set, two: bool) -> Blow {
    let same = Blow { ups: Vec::new(), wind: *guard, top: *guard, mids: Vec::new(), hit: *guard, past: *guard, over: *guard, backs: Vec::new(), long: [0.3, 0.13, 0.13, 0.05, 0.5], lunge: 0., drive: false };
    let Some(t) = all().get(kind).or_else(|| all().get("slash")) else { return same };
    let mut b = Blow { long: t.long, lunge: t.lunge, drive: t.drive, ..same };
    let mut now = *guard;
    let (mut top, mut over) = (None, None);
    for l in &t.lines {
        if l.guard { now = *guard }
        if lay(&mut now, &l.says, two).is_err() { continue }
        match l.at { At::Up(x) => b.ups.push((now, x)), At::Wind => b.wind = now, At::Top => top = Some(now), At::Mid(x) => b.mids.push((now, x)), At::Hit => b.hit = now, At::Past => b.past = now, At::Over => over = Some(now), At::Back(x) => b.backs.push((now, x)) }
    }
    b.top = top.unwrap_or_else(|| {
        // The hips go first: the chest and the hand are still on their way back.
        let next = b.mids.first().map_or(b.hit, |m| m.0);
        let mut s = guard.mix(&b.wind, 1.05);
        let on = b.wind.mix(&next, 0.22);
        (s.hips, s.pelvis, s.aim, s.wrist) = (on.hips, on.pelvis, b.wind.aim, b.wind.wrist);
        // The arm that does not strike pulls the shoulders round with them.
        let free = usize::from(["jab", "hook", "bash"].contains(&kind));
        s.arm[free] = on.arm[free];
        s
    });
    b.over = over.unwrap_or_else(|| { let mut s = b.hit.mix(&b.past, 1.10); s.aim = b.past.aim; s });
    b
}

#[cfg(test)]
mod tests {
    use super::*;
    use super::super::doll::EASY;

    #[test]
    fn every_blow_is_written_down_and_whole() {
        let all = read(include_str!("blows.txt")).unwrap();
        for k in super::super::STRIKES {
            let t = all.get(k).unwrap_or_else(|| panic!("no {k}"));
            assert!(t.long.iter().all(|x| *x > 0.), "{k}: {:?}", t.long);
            for l in &t.lines { lay(&mut EASY.clone(), &l.says, false).unwrap_or_else(|e| panic!("{k} {:?}: {e}", l.at)) }
            for at in [At::Wind, At::Hit, At::Past] { assert!(t.lines.iter().any(|l| l.at == at), "{k} has no {at:?}") }
        }
        assert_eq!(all.len(), super::super::STRIKES.len());
    }
}
