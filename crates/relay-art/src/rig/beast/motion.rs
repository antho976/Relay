//! What a beast does by itself in every clip: its shoulder blades ride with its forelegs,
//! its neck, tail and ears follow its stride, its wings lie folded along it; and its flight.

use crate::rig::act::{bend, give, turned_to};
use crate::rig::math::{axis, between, inv, norm, qmul, slerp, Trs, Q, STILL};
use crate::rig::moved::plain;
use crate::rig::roam::{Borne, Roam, Roamed};
use crate::rig::{globals, Clip, Figure};
use relay_mesh::math::{add, len, sub, unit, V3};
use std::f32::consts::TAU;

/// The bones it is about, found once a clip.
pub struct Gear {
    rest: Vec<Trs>,
    /// Shoulder blades, left and right, each with how long the leg under it is.
    blades: [Option<(usize, f32)>; 2],
    spine: Vec<usize>,
    neck: Vec<usize>,
    head: Option<usize>,
    ears: Vec<(usize, f32)>,
    tail: Vec<usize>,
    wings: Vec<Wing>,
    /// The arms of one that goes on two legs.
    arms: Vec<usize>,
    /// A bird's wings, which shut as a fan does.
    bird: Option<crate::life::flight::Wings>,
    /// A back that hardly bends: a hoofed animal's.
    pub stiff: bool,
}

/// A bone of a wing: which, its side, whether it is the arm's, and its turn on its parent when folded.
struct Wing {
    j: usize,
    side: f32,
    part: Part,
    folded: Q,
}

#[derive(Clone, Copy, PartialEq)]
enum Part { Upper, Fore, Finger(usize), Tip }

fn deg(a: f32, v: V3) -> Q { axis(v, a.to_radians()) }

const X: V3 = [1., 0., 0.];
const Y: V3 = [0., 1., 0.];
const Z: V3 = [0., 0., 1.];

impl Gear {
    pub fn new(f: &Figure) -> Gear {
        let rest = globals(&f.joints, &f.rest());
        let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == plain(n));
        let all = |n: &str| (1..=30).filter_map(|i| find(&format!("{n}_{i:02}"))).collect::<Vec<_>>();
        let blades = ["l", "r"].map(|s| {
            let (b, up, mid, end) = (find(&format!("scapula_{s}"))?, find(&format!("foreleg_upper_{s}"))?, find(&format!("foreleg_lower_{s}"))?, find(&format!("forefoot_{s}"))?);
            (f.joints[up].parent == Some(b)).then(|| (b, len(sub(rest[up].t, rest[mid].t)) + len(sub(rest[mid].t, rest[end].t))))
        });
        let head = find("head");
        let ears = head.map_or(Vec::new(), |h| f.joints.iter().enumerate().filter(|(_, j)| plain(&j.name).starts_with("ear")).map(|(k, _)| (k, (rest[k].t[0] - rest[h].t[0]).signum())).collect());
        let stiff = f.mats.iter().chain(&f.named).any(|m| m == "Hoof");
        let mut g = Gear { blades, spine: all("spine"), neck: all("neck"), head, ears, tail: all("tail"), wings: Vec::new(), arms: ["upperarm_l", "upperarm_r"].iter().filter_map(|n| find(n)).collect(), stiff, bird: crate::life::flight::Wings::of(f).filter(|w| w.feathered()), rest };
        g.wings = g.folded(f);
        g
    }

    pub fn winged(&self) -> bool { !self.wings.is_empty() }

    /// Each bone of a wing with the way it points when the wing is shut: the arm back and up, the
    /// forearm ahead again to over the shoulder, the fingers back from there along the flank.
    fn folded(&self, f: &Figure) -> Vec<Wing> {
        let mut out: Vec<Wing> = Vec::new();
        let mut lie: Vec<Option<Q>> = vec![None; f.joints.len()];
        for (j, b) in f.joints.iter().enumerate() {
            let n = b.name.to_lowercase();
            let Some(k) = n.strip_prefix("wing_") else { continue };
            let side = if n.ends_with("_r") { -1. } else { 1. };
            let k = k.trim_end_matches("_l").trim_end_matches("_r");
            let part = match k {
                "01" => Part::Upper,
                "02" => Part::Fore,
                k => { let i = k.bytes().next().map_or(0, |c| c.saturating_sub(b'a') as usize).min(3); if k.ends_with('2') { Part::Tip } else { Part::Finger(i) } }
            };
            // The way it points: to the bone after it, or on as the one before it does.
            let next = f.joints.iter().enumerate().filter(|(_, c)| c.parent == Some(j)).map(|(c, _)| c).max_by(|a, b| len(sub(self.rest[*a].t, self.rest[j].t)).total_cmp(&len(sub(self.rest[*b].t, self.rest[j].t))));
            let way = match (next, b.parent) { (Some(c), _) if part != Part::Fore => sub(self.rest[c].t, self.rest[j].t), (Some(c), _) => sub(self.rest[c].t, self.rest[j].t), (None, Some(p)) => sub(self.rest[j].t, self.rest[p].t), _ => Y };
            let to = match part {
                Part::Upper => [0.24, 0.80, 0.50],
                Part::Fore => [0.02, -0.95, 0.20],
                Part::Finger(i) => [[0.15, 0.95, -0.36], [0.12, 0.96, -0.22], [0.09, 0.97, -0.08], [0.05, 0.97, 0.05]][i],
                Part::Tip => { let i = k.bytes().next().map_or(0, |c| c.saturating_sub(b'a') as usize).min(3); [[0.02, 0.93, -0.46], [0.02, 0.95, -0.34], [0.02, 0.97, -0.20], [0.02, 0.99, -0.08]][i] }
            };
            let to = [to[0] * side, to[1], to[2]];
            let q = norm(qmul(between(way, to), self.rest[j].r));
            let above = b.parent.map_or(STILL, |p| lie[p].unwrap_or(self.rest[p].r));
            lie[j] = Some(q);
            out.push(Wing { j, side, part, folded: norm(qmul(inv(above), q)) });
        }
        out
    }

    /// The wings shut, `open` of the way to how they were made: 0 along its flanks, 1 spread.
    pub fn fold(&self, f: &Figure, p: &mut [Trs], open: f32) {
        if let Some(b) = &self.bird { return b.stand(f, p, open) }
        for w in &self.wings { p[w.j].r = slerp(w.folded, f.joints[w.j].rest.r, open) }
    }

    /// The blades turned toward where the forefeet go, before the legs are bent to them. `to`: how
    /// far behind its place under the body each forefoot is, and how high over the floor, in metres.
    pub fn ride(&self, f: &Figure, p: &mut [Trs], to: [[f32; 2]; 2]) {
        for (b, [back, up]) in self.blades.iter().zip(to) {
            let Some((j, long)) = b else { continue };
            let a = (24. * back / long).clamp(-17., 17.);
            p[*j].r = norm(qmul(f.joints[*j].rest.r, qmul(inv(self.rest[*j].r), qmul(deg(a, X), self.rest[*j].r))));
            // The body hangs between them: the one that bears it stands up over the back.
            let on = 1. - (up / (0.12 * long)).clamp(0., 1.);
            let above = f.joints[*j].parent.map_or(STILL, |k| self.rest[k].r);
            p[*j].t = add(f.joints[*j].rest.t, crate::rig::math::turn(inv(above), [0., 0., (0.045 * on - 0.018) * long]));
        }
    }

    /// Neck, tail, ears and wings in a stride, at `beat` of the cycle (0 to TAU), over what the stride gave them.
    /// `dives`: how far its chest is pitched down, in degrees; its neck makes up for most of it, so that it sees where it goes.
    pub fn follow(&self, f: &Figure, p: &mut [Trs], beat: f32, run: bool, gallop: bool, dives: f32) {
        if let Some(b) = &self.bird { return crate::life::flight::strides(f, b, p, beat, run) }
        let on = |p: &mut [Trs], j: usize, q: Q| give(&self.rest, p, j, q);
        let n = self.neck.len().max(1) as f32;
        let nod = if gallop { (if self.stiff { 9. } else { 13. }) + 7. * (beat - 2.2).sin() - 0.75 * dives } else if run { 5. + 1.5 * (2. * beat).cos() } else { 3. + 3.2 * (2. * beat + 0.6).cos() };
        for (k, j) in self.neck.iter().enumerate() { on(p, *j, deg(nod / n * if k == 0 { 1.4 } else { 0.8 }, X)) }
        if let Some(h) = self.head { on(p, h, deg(-(nod + 0.75 * dives) * 0.7 - 0.25 * dives, X)) }
        let n = self.tail.len().max(1) as f32;
        // It streams behind one that runs, and swings against the hips of one that walks.
        let (lift, wag, wave) = if gallop { (34., 5., 10.) } else if run { (16., 7., 4.) } else { (3., 11., 1.5) };
        for (k, j) in self.tail.iter().enumerate() {
            let late = beat - 0.75 * k as f32 * (4. / n).min(1.);
            let share = if k == 0 { 1.7 } else { (n - 1.7).max(0.3) / (n - 1.).max(1.) } / n;
            let long = (n / 4.).max(1.);
            on(p, *j, qmul(deg(wag * long * late.sin() * 1.6 / n, Z), deg((if n > 6. { 0.25 } else { 1. }) * lift * share + wave * (if gallop { late } else { 2. * late }).cos() * 2. / n, X)));
        }
        // Arms are drawn up as it runs, and bob a little late.
        for j in &self.arms { on(p, *j, deg(if run { -14. } else { 0. } + 4. * (2. * beat - 0.9).cos(), X)) }
        let back = if gallop { 30. } else if run { 10. } else { 2. + 3. * (2. * beat).sin() };
        for (j, side) in &self.ears { on(p, *j, qmul(deg(-back, X), deg(back * 0.3 * side, Z))) }
        if self.winged() { self.fold(f, p, if gallop { 0.05 + 0.03 * (beat - 1.).sin() } else { 0.012 * (2. * beat).sin().max(0.) }) }
    }
}

/// How it is at one moment in the air: how high, how pitched and banked, where in its wings' beat,
/// how far they beat, how far shut they are, and how far its legs are drawn up.
#[derive(Clone, Copy)]
struct Air { up: f32, pitch: f32, bank: f32, beat: f32, wide: f32, shut: f32, tuck: f32, crouch: f32 }

impl Gear {
    fn air(&self, f: &Figure, legs: &[([usize; 3], bool)], size: f32, a: &Air) -> Vec<Trs> {
        let mut p = f.rest();
        let on = |p: &mut [Trs], j: usize, q: Q| give(&self.rest, p, j, q);
        let Some(pelvis) = f.joints.iter().position(|j| plain(&j.name) == "pelvis") else { return p };
        let above = f.joints[pelvis].parent.map_or(STILL, |k| self.rest[k].r);
        // It rises as the wings come down, a little after them.
        let heave = -0.055 * size * (a.beat - 0.5).cos() * a.wide;
        p[pelvis].t = add(f.joints[pelvis].rest.t, crate::rig::math::turn(inv(above), [0., 0., a.up + heave - a.crouch * 0.16 * size]));
        on(&mut p, pelvis, qmul(deg(a.bank, Y), deg(-a.pitch + 2.5 * (a.beat - 0.9).cos() * a.wide, X)));
        let n = self.spine.len().max(1) as f32;
        for j in &self.spine { on(&mut p, *j, deg(-3.5 * (a.beat - 0.7).cos() * a.wide / n, X)) }
        let n = self.neck.len().max(1) as f32;
        for (k, j) in self.neck.iter().enumerate() { on(&mut p, *j, qmul(deg(-a.bank * 0.25 / n, Z), deg((14. * a.tuck + a.pitch * 0.5 + 5. * (a.beat - 1.1 - 0.25 * k as f32).cos() * a.wide) / n, X))) }
        if let Some(h) = self.head { on(&mut p, h, deg(-8. * a.tuck + a.pitch * 0.4 - 3. * (a.beat - 1.6).cos() * a.wide, X)) }
        let n = self.tail.len().max(1) as f32;
        for (k, j) in self.tail.iter().enumerate() { let late = a.beat - 0.8 - 0.55 * k as f32; on(&mut p, *j, qmul(deg(-a.bank * 0.35 / n, Z), deg((-6. * a.tuck - a.pitch * 0.4 + 20. * late.cos() * a.wide) / n, X))) }
        // Down in a strong slow sweep; up drawn in and quick.
        let down = a.beat.sin();
        for w in &self.wings {
            let shut = (a.shut + (1. - a.shut) * a.wide * 0.30 * (-down).max(0.)).clamp(0., 1.);
            p[w.j].r = slerp(f.joints[w.j].rest.r, w.folded, shut);
            // -1 at the top of the beat, 1 at its foot.
            let at = |late: f32| -(a.beat - late).cos();
            let open = 1. - a.shut;
            let q = match w.part {
                Part::Upper => qmul(deg(w.side * open * (24. + 44. * a.wide * at(0.)), Y), deg(-7. * down * a.wide * open, X)),
                Part::Fore => deg(w.side * open * a.wide * 15. * at(0.55), Y),
                Part::Finger(_) => deg(w.side * open * a.wide * 9. * at(0.95), Y),
                Part::Tip => deg(w.side * open * a.wide * 10. * at(1.35), Y),
            };
            give(&self.rest, &mut p, w.j, q);
        }
        // Forefeet folded under the chest, hind feet trailing.
        let g = globals(&f.joints, &p);
        let floor: Vec<V3> = legs.iter().map(|(l, _)| self.rest[l[2]].t).collect();
        for ((l, fore), stood) in legs.iter().zip(floor) {
            let hip = g[l[0]].t;
            let long = len(sub(self.rest[l[0]].t, self.rest[l[1]].t)) + len(sub(self.rest[l[1]].t, self.rest[l[2]].t));
            let side = self.rest[l[2]].t[0] - self.rest[l[0]].t[0];
            let sway = 0.03 * (a.beat - if *fore { 1.2 } else { 1.8 }).cos() * a.wide;
            let way = unit(if *fore { [0.10 * side.signum(), 0.10 + sway, -1.] } else { [0.12 * side.signum(), 0.85 + sway, -0.62] });
            let far = long * if *fore { 0.62 } else { 0.86 };
            let to: V3 = std::array::from_fn(|k| hip[k] + way[k] * far);
            let to: V3 = std::array::from_fn(|k| stood[k] + (to[k] - stood[k]) * a.tuck);
            bend(f, &mut p, *l, to, None, 1., 0.);
            turned_to(f, &mut p, l[2], norm(qmul(deg(a.tuck * if *fore { 62. } else { 74. }, X), self.rest[l[2]].r)), 1.);
        }
        p
    }
}

pub const FLIES: [&str; 5] = ["hover", "flap", "glide", "take_off", "land"];

/// Whether a clip in the air is one of a beast.
pub fn flies(f: &Figure) -> bool { crate::rig::acting::beast::is(f) }

/// The flight of a beast on its own wings.
pub fn fly(f: &Figure, c: &mut Clip, r: &Roam, fresh: bool) -> Result<(), String> {
    let g = Gear::new(f);
    let what = match r.part.as_str() { "forward" => "flap", w => w };
    if !FLIES.contains(&what) { return Err(format!("fly({what:?}) is for a person's body; a beast's has {}", FLIES.join(", "))) }
    if !g.winged() { return Err("fly() beats wings: this body has no bones named wing_01_l, wing_02_l and on; beast(\"dragon\") and beast(\"wyvern\") have them".into()) }
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n).ok_or_else(|| format!("fly() found no {n}"));
    let mut legs = Vec::new();
    for (n, fore) in [("forefoot_l", true), ("forefoot_r", true), ("foot_l", false), ("foot_r", false)] {
        // One whose arms are its wings has none before.
        let j = match find(n) { Err(_) if fore => continue, j => j? };
        let mid = f.joints[j].parent.ok_or("a foot needs a leg")?;
        legs.push(([f.joints[mid].parent.ok_or("a foot needs a leg")?, mid, j], fore));
    }
    let size = g.rest[find("pelvis")?].t[2] / 0.85;
    let slow = (size / 0.8).clamp(0.1, 6.).sqrt();
    let once = matches!(what, "take_off" | "land");
    if once == c.looped { return Err(if once { format!("fly({what:?}) is done once: clip(…) without loop=True") } else { format!("fly({what:?}) goes round and round: clip(…, loop=True); \"take_off\" and \"land\" are done once") }) }
    let beat = 0.62 * slow;
    let usual = match what { "hover" => 2. * beat * 1.05, "flap" => 2. * beat, "glide" => 3.6 * slow, _ => 1.5 * slow };
    let end = r.seconds.unwrap_or(f64::from(usual)) as f32;
    if !(0.3 * slow..=20.).contains(&end) { return Err(format!("fly({what:?}) takes {:.1} to 20 seconds of this body, not {end:.2}", 0.3 * slow)) }
    let speed = match what { "flap" => r.speed.unwrap_or(f64::from(9. * slow)), "glide" => r.speed.unwrap_or(f64::from(11. * slow)), _ => 0. } as f32;
    let bank = -(r.bank.unwrap_or(0.) as f32);
    let high = r.high.map_or(1.6 * size, |h| h as f32);
    if !(0.2 * size..=30. * size).contains(&high) { return Err(format!("fly({what:?}): `high` is {:.1} to {:.0} metres for this body, not {high}", 0.2 * size, 30. * size)) }
    let beats = (end / (if what == "hover" { 1.05 } else { 1. } * beat)).round().max(1.);
    let n = (end * c.fps).round() as usize + 1;
    let ease = super::head::ease;
    let root = if fresh { Trs::HERE } else { c.frames.last().map_or(Trs::HERE, |p| { let r = p[0].from(&f.joints[0].rest); Trs { t: r.t, r: r.r, s: [1.; 3] } }) };
    let mut frames: Vec<Vec<Trs>> = Vec::with_capacity(n);
    for i in 0..n {
        let u = i as f32 / (n - 1) as f32;
        let a = match what {
            "glide" => Air { up: 0.03 * size * (u * TAU).sin(), pitch: 1.5 * (u * TAU + 1.).sin(), bank: bank + 2.5 * (u * TAU + 0.4).sin(), beat: u * TAU, wide: 0.06, shut: 0.04, tuck: 1., crouch: 0. },
            "hover" => Air { up: 0., pitch: 26., bank, beat: u * beats * TAU, wide: 1., shut: 0., tuck: 0.8, crouch: 0. },
            "flap" => Air { up: 0., pitch: 3., bank, beat: u * beats * TAU, wide: 0.9, shut: 0., tuck: 1., crouch: 0. },
            _ => {
                // Down with the wings up, off with their first beat; landing is that turned round, with softer legs.
                let u = if what == "land" { 1. - u } else { u };
                let off = 0.40;
                let gone = ((u - off) / (1. - off)).max(0.);
                Air { up: high * ease(gone.powf(0.85)), pitch: 26. * ease((u - 0.25) / 0.35), bank: 0., beat: (u - off) / (1. - off) * TAU * if u > off { 2. } else { 0.001 }, wide: ease((u - 0.12) / 0.24), shut: 1. - ease((u - 0.02) / 0.32), tuck: 0.8 * ease((gone - 0.06) / 0.5), crouch: ease(u / 0.26) * (1. - ease((u - 0.30) / 0.10)) }
            }
        };
        let mut p = g.air(f, &legs, size, &a);
        let go = root.then(&Trs { t: if r.travel { [0., -speed * u * end, 0.] } else { [0.; 3] }, ..Trs::HERE });
        p[0] = go.then(&p[0]);
        frames.push(p);
    }
    if c.looped { let first = frames[0].clone(); let last = frames.len() - 1; if !r.travel { frames[last] = first } }
    let base = if fresh { 0 } else { c.frames.len() - 1 };
    let begin = base as f32 / c.fps;
    c.frames.truncate(base);
    c.frames.append(&mut frames);
    let free = match what { "take_off" => [0.40 * end, end], "land" => [0., 0.60 * end], _ => [0., end] };
    c.roam = Roamed { goes: if r.travel { [0.; 3] } else { [0., -speed * end, 0.] }, borne: c.roam.borne.iter().cloned().chain([(free.map(|t| t + begin), Borne::Air)]).collect(), ..std::mem::take(&mut c.roam) };
    let of = |t: f32| begin + t;
    let k = |name: &str, t: f32| crate::rig::acting::Event { name: name.into(), t: of(t), long: None, bone: None };
    if what == "take_off" { c.events.push(k("takeoff", 0.40 * end)) }
    if what == "land" { c.events.push(k("footstep", 0.60 * end)) }
    for i in 0..beats as usize { if !once && what != "glide" { c.events.push(k("flap", (i as f32 + 0.25) / beats * end)) } }
    if !c.morphs.is_empty() { let last = c.morphs.last().cloned().unwrap_or_default(); c.morphs.resize(base + n, last) }
    Ok(())
}
