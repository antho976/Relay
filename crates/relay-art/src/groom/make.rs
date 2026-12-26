//! One groom made on a figure as it stands: roots spread, guides combed, strands told which they go by.

use super::coat::Coat;
use super::comb::{parted, round, Combing, Guide, ROW, WISP};
use super::head::{Head, Near, Seed, Skin};
use super::land::{is_hairy, Land};
use super::style::Comb;
use super::{chance, ease, luck, mix, Groom, GroomRecipe, Root, Stir, MOST};
use crate::rig::moved::plain;
use crate::rig::{globals, hang_on, Figure, Hang};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// `bare`: its skin whole, with what clothes hide.
pub fn grow(r: &GroomRecipe, f: &Figure, bare: &Figure, human: Option<&crate::rig::human::build::HumanRecipe>, beast: Option<&crate::rig::beast::build::BeastRecipe>) -> Result<Groom, String> {
    let coat = Coat::of(r, beast, f)?;
    let names = if f.named.is_empty() { &f.mats } else { &f.named };
    let slots = f.mesh.u32s("named").or_else(|| f.mesh.u32s("mat")).unwrap_or_default();
    let none = human.is_some_and(|h| !h.has("head"));
    if none && coat.is_none() && r.on.is_none() && r.lines.is_empty() { return Err(format!("{} grows on a head, and this body is made without one", r.kind)) }
    let head = match if none { Err(String::new()) } else { Head::of(f, bare, human) } {
        _ if coat.is_some() => Head::none([0.; 3], coat.as_ref().map_or(0.01, Coat::cm)),
        Ok(h) => h,
        Err(_) if r.on.is_some() || !r.lines.is_empty() => {
            let (lo, hi) = f.mesh.bounds().unwrap_or(([0.; 3], [1.; 3]));
            Head::none([(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., hi[2]], ((hi[2] - lo[2]) / 170.).clamp(1e-3, 0.05))
        }
        Err(e) => return Err(e),
    };
    let cm = head.size;
    let s = r.style(cm);
    let s = coat.as_ref().map_or(s, |c| c.style(s));
    let first: Vec<V3> = r.lines.iter().map(|l| l[0]).collect();
    // ---- where it grows
    // A brow is narrower than the faces under it are wide, and none of their corners may lie in it: they are taken from all
    // round it, and what grows is asked at each root.
    let brow = matches!(s.comb, Comb::Brow) && head.face().is_some() && r.on.is_none() && r.lines.is_empty() && coat.is_none();
    let skin = if let Some(c) = &coat {
        let mat = bare.mesh.u32s("mat").unwrap_or_default();
        let furry: Vec<bool> = bare.mats.iter().map(|m| matches!(m.as_str(), "Skin" | "Head")).collect();
        Skin::new(bare, |t| mat.get(t).is_some_and(|m| furry.get(*m as usize) == Some(&true)), |p| c.about(p))
    } else if let Some(on) = &r.on {
        let k = names.iter().position(|n| n == on).ok_or_else(|| format!("on={on:?}: it has no such material; it has {}", names.join(", ")))? as u32;
        Skin::new(f, |t| slots.get(t) == Some(&k), |_| 1.)
    } else {
        let hairy: Vec<bool> = bare.mats.iter().map(|m| is_hairy(m)).collect();
        let mat = bare.mesh.u32s("mat").unwrap_or_default();
        let may = |t: usize| mat.get(t).is_none_or(|m| !hairy.get(*m as usize).copied().unwrap_or(false));
        if !s.is_scalp() && !matches!(s.comb, Comb::Lash) && head.face().is_none() && r.lines.is_empty() {
            return Err(format!("{} grows on the face human() makes; elsewhere draw it: lines=[[..]]", r.kind));
        }
        Skin::new(bare, may, |p| {
            let mut much = if s.is_scalp() { if r.lines.is_empty() || head.face().is_some() { head.scalp(p) } else { 1. } } else if matches!(s.comb, Comb::Lash) { 0. } else if brow { f32::from(u8::from(head.by_brows(p))) } else { head.grows(&r.kind, p) };
            // Closer along a parting and behind the hairline, where one looks into it.
            if s.comb == Comb::Part && r.lines.is_empty() && much > 0. {
                let l = head.l(p);
                let open = ease((1.9 - (l[0] - parted(&s, l)).abs()) / 0.8) * ease((6. - l[1]) / 2.) * ease((l[2] - 5.) / 2.);
                much *= mix(0.7, 1., open.max(ease((2.6 - head.above(p)) / 1.) * ease((-2. - l[1]) / 2.)));
            }
            // A crest, no more than a hand wide.
            if s.comb == Comb::Up { much *= 1. - ease((head.l(p)[0].abs() - 1.7) / 0.7) }
            if s.comb == Comb::Rows { much *= 1. - ease((between_rows(head.l(p)) - 0.62) / 0.2) }
            if !r.places.is_empty() { much *= r.places.iter().map(|n| head.place(n, p)).fold(0., f32::max) }
            if !first.is_empty() {
                let d = first.iter().map(|q| len(sub(*q, p))).fold(f32::MAX, f32::min);
                much *= ease((r.reach as f32 - d) / (0.3 * r.reach as f32));
            }
            much
        })
    };
    let lash = matches!(s.comb, Comb::Lash);
    if skin.area() <= 0. && !lash { return Err(format!("no {} grows there: {}", r.kind, if r.places.is_empty() { "nothing of its skin is where it would" } else { "where= leaves none of the head" })) }
    let full = if s.is_scalp() { 0.062 * (cm as f64 / 0.01).powi(2) } else { skin.area() };
    // Lashes stand in four lines, not on a piece of skin: about so much is round them.
    let area = if lash { 1.5 * (cm as f64).powi(2) } else { skin.area() };
    let many = if s.strands > 0 { if lash { s.strands as f64 } else { s.strands as f64 * (area / full).min(1.3) * if matches!(s.comb, Comb::Brow) { (0.42 + 0.68 * head.brows as f64) * head.full as f64 } else { 1. } } } else { area * 1e4 * 95. / (s.wide as f64 / 40.) };
    if many > MOST as f64 {
        return Err(format!("{:.0} strands is more than a figure is given ({MOST}): thick={:.2}, or on= a smaller part of it", many, MOST as f64 / many * 0.95));
    }
    let many = many as usize;
    // ---- guides
    let mut seeds = if lash { lashes(&head, bare)? } else { skin.spread(s.apart * cm, r.seed.wrapping_add(1)) };
    let strewn = |many: usize, salt: u32| -> Vec<Seed> {
        if let Some(c) = &coat {
            let all = skin.scatter(many * 9 / 4, r.seed.wrapping_add(salt)).into_par_iter().enumerate().filter(|(i, x)| c.stands(x.at, luck(r.seed ^ salt, *i as u32, 91))).map(|x| x.1).collect::<Vec<_>>();
            let few = many.min(all.len());
            return (0..few).map(|i| all[i * all.len() / few]).collect()
        }
        if !brow { return skin.scatter(many, r.seed.wrapping_add(salt)) }
        let mut on: Vec<Seed> = skin.scatter(many * 24, r.seed.wrapping_add(salt)).into_par_iter().enumerate().filter(|(i, x)| luck(r.seed, *i as u32, 91) < head.grows(&r.kind, x.at)).map(|x| x.1).collect();
        // Evenly fewer: they come in the order of the faces they stand on.
        if on.len() > many { let all = on.len(); on = (0..many).map(|i| on[i * all / many]).collect() }
        on
    };
    if brow {
        let on: Vec<Seed> = seeds.iter().filter(|x| head.grows(&r.kind, x.at) > 0.).cloned().collect();
        if on.len() > 8 { seeds = on }
    }
    if !lash && seeds.len() > 60_000 { return Err(format!("{} guides: this is too large a skin for fur so short; on= a smaller part of it, or long= more", seeds.len())) }
    if s.is_scalp() && matches!(s.comb, Comb::Rows) { seeds.sort_by(|a, b| head.l(a.at)[1].total_cmp(&head.l(b.at)[1])) }
    let tried: Vec<(V3, V3)> = seeds.iter().step_by((seeds.len() / 300).max(1)).map(|s| (s.at, s.up)).collect();
    let land = Land::new(f, bare, if s.is_scalp() { &tried } else { &[] }, cm);
    let combing = Combing::new(r, s, &head, &land);
    let mut guides = coat.as_ref().map_or_else(|| combing.all(&seeds), |c| c.all(&combing, &seeds));
    if !r.lines.is_empty() { drawn(r, &seeds, &mut guides, &combing) }
    let n = s.points;
    // ---- strands, and the locks they are of
    let ropes = s.rope > 0. && !matches!(s.comb, Comb::Knot(_));
    let own = if lash { fan(&seeds, many, r.seed) } else { strewn(many, 2) };
    let at: Vec<V3> = seeds.iter().map(|s| s.at).collect();
    // Hair of the lower jaw goes by the lower jaw's, however close the lips lie.
    let jaw = f.joints.iter().position(|j| plain(&j.name) == "jaw").filter(|_| coat.is_some()).map(|j| j as u16);
    let below = |s: &Seed| -> Option<u32> { jaw.map(|j| skin.hang(s).iter().any(|x| x.0 == j && x.1 > 0.5) as u32) };
    let groups: Vec<u32> = guides.par_iter().zip(&seeds).map(|(g, s)| below(s).unwrap_or(g.group)).collect();
    let mut near = Near::new(s.apart * cm * 1.6);
    at.iter().enumerate().for_each(|(i, p)| near.put(*p, i as u32));
    if at.is_empty() { return Err(format!("no room for {} there", r.kind)) }
    let led = |p: V3, group: Option<u32>| -> Root {
        let own = |g: u32| group.is_none_or(|x| groups[g as usize] == x);
        let few = near.nearest::<4>(p, &at, own);
        let few = if few.is_empty() { near.nearest::<4>(p, &at, |_| true) } else { few };
        // By how near, down to nothing where another takes its place.
        let far = few.get(3).map_or(few.last().map_or(1., |x| x.0 * 1.3), |x| x.0).max(1e-6);
        let mut o = Root { at: p, long: 1., wide: 1., ..Default::default() };
        let w: Vec<f32> = few.iter().take(3).map(|x| (1. - x.0 / far).max(0.01).powi(2)).collect();
        let sum: f32 = w.iter().sum();
        for k in 0..3 { if let Some(x) = few.get(k) { o.by[k] = x.1 as u16; o.w[k] = w[k] / sum } else { o.by[k] = o.by[0] } }
        o
    };
    // A strand goes by the guides on its own side; which that is, the nearest one says where the place itself does not.
    let of = |p: V3| -> Option<u32> {
        // Of a lash the lid it stands on says it.
        if lash { return near.nearest::<1>(p, &at, |_| true).first().map(|x| groups[x.1 as usize]) }
        if s.is_scalp() || matches!(s.comb, Comb::Brow) { let g = combing.group(head.l(p)); let near = near.nearest::<1>(p, &at, |i| if matches!(s.comb, Comb::Rows) { groups[i as usize] == g } else { groups[i as usize] % 10 == g % 10 }); near.first().map(|x| groups[x.1 as usize]) } else { None }
    };
    let count = |per: f32| ((s.locks[0] as f32 * per) as f64 * if s.is_scalp() { (area / full).min(1.3) } else { 1. }) as usize;
    let large = if s.locks[0] == 0 { ((area / ((s.long * 0.45 * cm) as f64).powi(2)) as usize).clamp(4, 60_000) } else { count(1.).max(1) };
    let small = (large * s.locks[1].max(1) as usize).min(150_000);
    let centres = |many: usize, salt: u32| -> Vec<Root> {
        let seeds = if lash { fan(&seeds, many, salt) } else { strewn(many, salt) };
        seeds.par_iter().map(|x| led(x.at, below(x).or_else(|| of(x.at)))).collect()
    };
    let (mut big, mut little) = if ropes { (Vec::new(), Vec::new()) } else { (centres(large, 3), centres(small, 4)) };
    if !ropes && !lash && !matches!(s.comb, Comb::Rows) {
        for (p, g) in at.iter().zip(&groups).filter(|g| *g.1 >= WISP) {
            let own = led(*p, Some(*g));
            big.push(own);
            little.push(own);
        }
    }
    // Of what grows where one hangs in the face, less than half goes with it.
    let own_of = |i: usize, p: V3| of(p).map(|g| if g >= WISP && !matches!(s.comb, Comb::Rows) && luck(r.seed, i as u32, 66) > 0.45 { g % WISP } else { g });
    let nearest = |to: &[Root], from: &[(V3, Option<u32>)]| -> Vec<u32> {
        let pos: Vec<V3> = to.iter().map(|x| x.at).collect();
        let mut near = Near::new(((area / to.len().max(1) as f64).sqrt() as f32).max(1e-5) * 1.2);
        pos.iter().enumerate().for_each(|(i, p)| near.put(*p, i as u32));
        // Locks are not of straight-sided plots.
        let wobble = |p: V3| add(p, mul(super::drift(mul(p, 1. / (0.9 * cm)), r.seed + 31), 0.25 * near_cell(area, to.len())));
        let side: Vec<u32> = to.iter().map(|x| groups[x.by[0] as usize]).collect();
        // Nor of one size: a large one takes from those round it.
        let bulk = |i: u32| if s.is_scalp() || r.kind == "beard" { 0.62 + 1.05 * luck(r.seed, i, 92 + (to.len() % 7) as u32).powi(2) } else { 1. };
        from.par_iter().map(|(p, g)| {
            let q = wobble(*p);
            let a = near.nearest::<5>(q, &pos, |i| g.is_none_or(|g| side[i as usize] == g));
            a.iter().min_by(|a, b| (a.0 / bulk(a.1)).total_cmp(&(b.0 / bulk(b.1)))).or(near.nearest::<1>(q, &pos, |_| true).first()).map_or(0, |x| x.1)
        }).collect()
    };
    if !ropes {
        big.iter_mut().enumerate().for_each(|(i, x)| x.lock = [i as u32; 2]);
        let l = nearest(&big, &little.iter().map(|x| (x.at, Some(groups[x.by[0] as usize]))).collect::<Vec<_>>());
        little.iter_mut().zip(l).enumerate().for_each(|(i, (x, l))| x.lock = [l, i as u32]);
    }
    let sides: Vec<Option<u32>> = own.par_iter().enumerate().map(|(i, x)| below(x).or_else(|| own_of(i, x.at))).collect();
    let of_small = if ropes { Vec::new() } else { nearest(&little, &own.iter().zip(&sides).map(|(x, g)| (x.at, *g)).collect::<Vec<_>>()) };
    // Cut at one line; with layers asked for its ends are at many.
    let blunt = s.cut < 50. && s.layers < 0.2;
    let drawn = s.is_scalp() && (matches!(s.comb, Comb::Knot(_) | Comb::Back | Comb::Rows) || !blunt && s.long > 12. && !ropes);
    let furry = coat.as_ref().is_some_and(|c| !c.long);
    let lens: Vec<f32> = if !ropes { guides.iter().map(|g| g.at.windows(2).map(|w| len(sub(w[1], w[0]))).sum()).collect() } else { Vec::new() };
    let mut roots: Vec<Root> = own.par_iter().enumerate().map(|(i, x)| {
        let g = sides[i];
        let i = i as u32;
        let mut o = if ropes && s.plait == 0. {
            // All of a rope goes by one guide.
            let few = near.nearest::<1>(x.at, &at, |_| true);
            let g = few.first().map_or(0, |x| x.1);
            Root { at: x.at, by: [g as u16; 3], w: [1., 0., 0.], lock: [g, g], ..Default::default() }
        } else { led(x.at, g) };
        if !ropes { o.lock = [little[of_small[i as usize] as usize].lock[0], of_small[i as usize]] }
        // Beside the face few are, or they are a net over the cheek.
        let face = if s.is_scalp() && s.long > 12. { ease((head.l(x.at)[1] + 5.) / 5.) } else { 1. };
        o.loose = luck(r.seed, i, 60) < s.fly * mix(0.2, 1., face);
        // A lock is about as long as its hairs, and they thin out toward its point.
        let lock = if ropes { luck(r.seed, i, 61) } else { luck(r.seed, o.lock[1], 64) };
        // Long hair that is cut has its guides end at the cut: `trim` layers it from there, and shortened here too a cut at the neck is one at the chin.
        let hewn = s.cut < 50. && s.is_scalp() && s.long > 12. && !ropes;
        o.long = if hewn { 1. } else { 1. - s.layers * (0.55 * lock.powf(1.4) + 0.45 * luck(r.seed, i, 61).powf(1.6)) };
        if !blunt && !ropes && !hewn { o.long *= 1. - 0.42 * s.spike * luck(r.seed, i, 65).powf(1.3) }
        // Hairs of one long lock end one after another, or it is a brush that was chopped off.
        if !blunt && !ropes && !hewn && s.is_scalp() && s.long > 12. { o.long *= 1. - 0.46 * luck(r.seed, i, 72).powf(1.7) }
        if o.loose && !blunt { o.long *= 0.55 + 0.45 * luck(r.seed, i, 62) }
        // Where a coat is long it is two: dense wool, each hair for itself and half as high, and the long hairs in tufts over it.
        if furry && !lens.is_empty() && luck(r.seed, i, 70) < 0.55 * ease((lens[o.by[0] as usize] / cm - 2.4) / 2.6) {
            (o.long, o.loose) = (o.long * (0.48 + 0.24 * luck(r.seed, i, 71)), true);
        }
        // What is no longer than a lock is wide stands hair by hair: gathered, a cropped nape is spots of hair on bare skin.
        if coat.is_none() && !lens.is_empty() && !brow && !lash && luck(r.seed, i, 75) < ease((3.0 - lens[o.by[0] as usize] * o.long / cm) / 1.8) { o.loose = true }
        // Under a beard stands another, short and close, or skin shines between its locks.
        if r.kind == "beard" && luck(r.seed, i, 73) < 0.34 { (o.long, o.loose) = (o.long * (0.22 + 0.22 * luck(r.seed, i, 74)), true) }
        // One that hangs in the face by itself ends in a few hairs, not in a brush.
        if g.is_some_and(|g| g >= WISP) && !matches!(s.comb, Comb::Rows) {
            o.long *= 1. - 0.6 * luck(r.seed, i, 67);
            if luck(r.seed, i, 70) < 0.7 { (o.long, o.loose) = ((1. + 2. * luck(r.seed, i, 69)) / s.long.max(8.), true) }
        }
        // Thinner at the edge of where it grows, and of what is long some there is too short to go with the rest.
        let inner = if coat.as_ref().is_some_and(|c| !c.long) { 1. } else { ease(x.much * 1.45) };
        o.wide = (1. + 0.22 * chance(r.seed, i, 63)).max(0.4) * (0.55 + 0.45 * inner);
        // Where many stand close they are fine.
        if let Some(c) = &coat { o.wide /= c.close(x.at).sqrt() }
        if drawn && luck(r.seed, i, 68) < 0.6 * (1. - inner) {
            let most = if matches!(s.comb, Comb::Part) { 1.1 } else { 2.4 };
            (o.long, o.loose) = ((0.5 + most * luck(r.seed, i, 69)) / s.long.max(8.), true);
            o.wide *= 0.75;
        }
        // What grows before an ear, under its top, is too short to be drawn back over it: else it goes through its hollow.
        if let Some((lo, hi)) = head.ears.filter(|_| matches!(s.comb, Comb::Knot(_) | Comb::Back) && !r.float) {
            let l = head.l(x.at);
            if l[2] < hi[2] + 0.3 && l[0].abs() > lo[0] - 1.5 && (lo[1] - 2.2..mix(lo[1], hi[1], 0.85)).contains(&l[1]) {
                // And no longer than there is room before it: what grows at its very top is down.
                let room = (0.4 + 0.9 * luck(r.seed, i, 69)).min((lo[1] - l[1] + 0.5).max(0.2));
                let guide = guides[o.by[0] as usize].at.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() / cm;
                (o.long, o.loose) = (room / guide.max(8.), true);
            }
        }
        o
    }).collect();
    // ---- in the order of its locks, so that what is near is near in memory too
    let mut order: Vec<u32> = (0..roots.len() as u32).collect();
    order.sort_by_key(|i| (roots[*i as usize].lock[0], roots[*i as usize].lock[1], *i));
    roots = order.iter().map(|i| roots[*i as usize]).collect();
    // ---- what it hangs on
    let bones = bones(f, &head);
    let hang: Vec<Hang> = guides.par_iter().zip(&seeds).flat_map_iter(|(g, seed)| {
        let own = if lash { hang_on(bones.first().map(|b| vec![(b.0, 1.)]).unwrap_or_default(), 4) } else { skin.hang(seed) };
        let scalp = s.is_scalp();
        if let Some(c) = &coat { return g.at.iter().map(|p| c.hang(*p, seed.at, own)).collect::<Vec<_>>() }
        g.at.iter().map(|p| if scalp && !bones.is_empty() { hung(*p, &bones) } else { own }).collect::<Vec<_>>()
    }).collect();
    // ---- and the face shapes it goes along with
    let mut stir: Vec<(u32, Vec<Stir>)> = Vec::new();
    if coat.is_some() {
        stir = super::shifts(f, &at).into_iter().enumerate().filter(|(_, d)| d.iter().any(|d| *d != [0.; 3])).map(|(k, d)| (k as u32, d.into_iter().map(|go| Stir { go, turn: [0.; 3] }).collect())).collect();
    } else if !s.is_scalp() && r.on.is_none() && !f.morphs.is_empty() {
        let low = head.p([0., 0., -14.])[2];
        let near: Vec<(u32, V3)> = f.mesh.positions.iter().enumerate().filter(|(_, p)| p[2] > low).map(|(i, p)| (i as u32, *p)).collect();
        let on: Vec<u32> = at.par_iter().map(|p| near.iter().fold((f32::MAX, 0), |a, (i, q)| { let d = sub(*p, *q); let d = dot(d, d); if d < a.0 { (d, *i) } else { a } }).1).collect();
        at.iter().zip(&on).for_each(|(p, v)| {
            let d = len(sub(*p, f.mesh.positions[*v as usize]));
            [-d, d].into_iter().for_each(|d| land.room.add(add(*p, [d; 3])));
        });
        for (k, m) in f.morphs.iter().enumerate() {
            let to: std::collections::HashMap<u32, V3> = m.moves.iter().copied().collect();
            let own: Vec<V3> = on.iter().map(|v| to.get(v).copied().unwrap_or([0.; 3])).collect();
            if own.iter().any(|d| *d != [0.; 3]) { stir.push((k as u32, own.iter().enumerate().map(|(i, d)| Stir { go: *d, turn: if lash { rolled(&at, i, *d, cm) } else { [0.; 3] } }).collect())) }
        }
    }
    // ---- and from where on it hangs free of the head
    let swing = r.swing.filter(|_| s.is_scalp() && r.on.is_none() && !bones.is_empty() && s.lift < 0.9 && !matches!(s.comb, Comb::Up | Comb::Knot(super::style::Knot::Bun)));
    let free: Vec<f32> = guides.iter().map(|g| {
        if swing.is_none() { return 1. }
        let on = |p: V3| { let l = head.l(p); l[2] > -3.5 && (l[0] / 7.4).powi(2) + (l[1] / 9.7).powi(2) + (l[2] / 11.8).powi(2) < (1.16 + 0.07 * s.high).powi(2) };
        let k = g.at.iter().rposition(|p| on(*p)).unwrap_or(0);
        (k as f32 / (n - 1) as f32).max(if g.tie < 1. { g.tie } else { 0. }).min(1.)
    }).collect();
    let mut g = Groom {
        kind: r.kind.clone(), mat: r.mat.clone(), style: s, look: r.look.clone(), seed: r.seed, cm, n,
        tie: guides.iter().map(|g| [g.tie, g.row, g.at.windows(2).map(|w| len(sub(w[1], w[0]))).sum()]).collect(),
        guides: Vec::with_capacity(guides.len() * n), ground: Vec::with_capacity(guides.len() * n), roof: Vec::with_capacity(guides.len() * n), hang, roots, locks: [big, little],
        side: groups, cap: (s.is_scalp() && r.on.is_none()).then(|| std::sync::Arc::new(skin.cap(head.at))), tris: r.tris, stir, free, swing, wind: r.wind.map(|x| x as f32), float: r.float,
        varied: coat.is_some(), tones: Vec::new(), room: land.room.all((super::land::FAR + 0.5) * cm),
    };
    for x in guides { g.guides.extend(x.at); g.ground.extend(x.ground); g.roof.extend(x.roof) }
    if s.cut < 50. { g.trim(head.p([0., 0., s.cut])[2], 0.10 * cm, if blunt { 0. } else { 18. * s.layers * cm }) }
    if land.has_hat() { g.under_hat(&land) }
    Ok(g)
}

impl Groom {
    /// What would come out through a hat ends in it: it is pressed under there, and no one sees what becomes of it.
    fn under_hat(&mut self, land: &Land) {
        let points = self.points();
        // A shorter one waves otherwise and may come through elsewhere: it is looked at again.
        for _ in 0..5 {
            let s = self.strands(&self.posed(None, points), 1);
            let cut: Vec<Option<f32>> = s.at.par_chunks(s.n).map(|l| (1..s.n).find(|k| land.through(l[k - 1], l[*k])).map(|k| (k as f32 - 1.) / (s.n - 1) as f32)).collect();
            if cut.iter().all(Option::is_none) { break }
            for (i, c) in s.which.iter().zip(cut) { if let Some(c) = c { let r = &mut self.roots[*i as usize]; r.long = (r.long.min(1.) * c * 0.8).max(0.01) } }
        }
    }
}

fn near_cell(area: f64, many: usize) -> f32 { (area / many.max(1) as f64).sqrt() as f32 }

/// Strands made of lines the recipe drew: the seeds near one go as it does, those between two as both.
fn drawn(r: &GroomRecipe, seeds: &[Seed], guides: &mut Vec<Guide>, c: &Combing) {
    let lines: Vec<Vec<V3>> = r.lines.iter().map(|l| super::comb::even(l, c.s.points)).collect();
    let reach = r.reach as f32;
    let made: Vec<Guide> = seeds.par_iter().zip(&*guides).map(|(s, own)| {
        let w: Vec<f32> = lines.iter().map(|l| (1. - len(sub(l[0], s.at)) / (1.3 * reach)).max(0.).powi(2)).collect();
        let sum: f32 = w.iter().sum();
        if sum <= 0. { return own.clone() }
        let at: Vec<V3> = (0..c.s.points).map(|k| lines.iter().zip(&w).fold([0.; 3], |a, (l, w)| add(a, mul(add(s.at, sub(l[k], l[0])), w / sum)))).collect();
        let mut g = Guide { group: 0, ..Default::default() };
        c.stand(&mut g, at);
        g
    }).collect();
    *guides = made;
}

/// Where lashes grow: along the rims of both lids of both eyes. `much` under .75 is a lower lid's, `on` how far out it is.
fn lashes(head: &Head, bare: &Figure) -> Result<Vec<Seed>, String> {
    let (f, up) = head.face().ok_or("lashes grow on the lids human() makes; elsewhere draw them: lines=[[..]]")?;
    let near = relay_mesh::bvh::Bvh::of(&bare.mesh);
    let mut out = Vec::new();
    for side in [1f32, -1.] {
        for low in [false, true] {
            let n = 44;
            // By the lid itself, however the face was pulled about.
            let rim = head.rim(side, low);
            if rim.len() > 8 {
                let line = super::comb::even(&rim, n + 1);
                let own = super::comb::even(&line[2..n], n + 1);
                out.extend(own.iter().enumerate().map(|(i, p)| Seed { at: *p, up: [0., -1., 0.], much: if low { 0.5 } else { 1. }, tri: 0, on: [i as f32 / n as f32, 0., 0.] }));
                continue;
            }
            for i in 0..=n {
                let t = -0.80 + 1.76 * i as f32 / n as f32;
                let x = t * f.open[2] * 0.985;
                let e = f.rims(x)[low as usize];
                let q = f.off_eye([x, e, (1. - x * x - e * e).max(0.01).sqrt()]);
                let p = add([q[0] * side, q[1], q[2]], up);
                let p = near.nearest(p, 0.6 * f.cm).map_or(p, |h| h.1);
                out.push(Seed { at: p, up: [0., -1., 0.], much: if low { 0.5 } else { 1. }, tri: 0, on: [(t + 0.8) / 1.76, 0., 0.] });
            }
        }
    }
    Ok(out)
}

/// How a lash turns as its lid goes so far: a lid rolls over the eye, about a line through both its corners' depths.
fn rolled(at: &[V3], i: usize, go: V3, cm: f32) -> V3 {
    let row = at.len() / 4;
    let (a, b) = (at[i / row * row], at[i / row * row + row - 1]);
    let along = unit(sub(b, a));
    let out = sub(at[i], add(mul(add(a, b), 0.5), [0., 0.6 * cm, 0.]));
    let out = sub(out, mul(along, dot(out, along)));
    mul(along, (dot(cross(out, go), along) / dot(out, out).max(1e-9)).clamp(-1., 1.))
}

/// Places between those along a rim: most on the upper lid.
fn fan(seeds: &[Seed], many: usize, seed: u32) -> Vec<Seed> {
    let row = seeds.len() / 4;
    (0..many as u32).map(|i| {
        let low = luck(seed, i, 1) > 0.80;
        let r = 2 * (luck(seed, i, 2) < 0.5) as usize + low as usize;
        let x = luck(seed, i, 3) * (row - 1) as f32;
        let k = (x as usize).min(row - 2);
        let (a, b) = (&seeds[r * row + k], &seeds[r * row + k + 1]);
        let t = x - k as f32;
        let wide = 0.35e-3 * chance(seed, i, 4);
        Seed { at: add(relay_mesh::math::lerp(a.at, b.at, t), [0., wide * 0.3, wide * 0.5]), on: [a.on[0] + (b.on[0] - a.on[0]) * t, 0., 0.], much: 1., ..*a }
    }).collect()
}

/// The bones long hair goes by, from the head down, each with where it is.
fn bones(f: &Figure, head: &Head) -> Vec<(u16, V3)> {
    let g = globals(&f.joints, &f.rest());
    let Some(mut j) = f.joints.iter().position(|j| plain(&j.name) == "head") else { return Vec::new() };
    let mut out = vec![(j as u16, g[j].t)];
    while let Some(p) = f.joints[j].parent {
        if out.len() == 4 || g[p].t[2] < head.p([0., 0., -48.])[2] || ["pelvis", "root"].contains(&plain(&f.joints[p].name).as_str()) { break }
        out.push((p as u16, g[p].t));
        j = p;
    }
    out
}

/// What a place of long hair hangs on: the head, and further down more and more what is below it.
fn hung(p: V3, bones: &[(u16, V3)]) -> Hang {
    let at: [V3; 4] = std::array::from_fn(|k| bones[k.min(bones.len() - 1)].1);
    if bones.len() < 4 { return hang_on(vec![(bones[0].0, 1.)], 4) }
    let w = crate::rig::human::hair::hang(p, at);
    hang_on(bones.iter().zip(w).map(|(b, w)| (b.0, w)).collect(), 4)
}

impl Groom {
    /// Cut off at a height, each strand a little off it: how long each is says so from then on.
    /// `layered`: how far over it the highest of its locks end; most end by it.
    fn trim(&mut self, z: f32, rough: f32, layered: f32) {
        let all = self.strands(&self.posed(None, self.points()), 1);
        let n = all.n;
        let ends: Vec<f32> = all.at.par_chunks(n).enumerate().map(|(i, p)| {
            let z = z + rough * chance(self.seed, i as u32, 50) + layered * (0.6 * luck(self.seed, self.roots[i].lock[1], 51).powf(2.4) + 0.4 * luck(self.seed, i as u32, 52).powf(2.4));
            (3..n).find(|k| p[*k][2] < z && p[k - 1][2] >= z).map_or(1., |k| (k as f32 - ((z - p[k][2]) / (p[k - 1][2] - p[k][2]).max(1e-6)).clamp(0., 1.)) / (n - 1) as f32)
        }).collect();
        self.roots.iter_mut().zip(ends).for_each(|(r, e)| r.long *= e);
    }

    /// What it takes to keep, bytes.
    pub fn bytes(&self) -> usize {
        (self.roots.len() + self.locks[0].len() + self.locks[1].len()) * size_of::<Root>() + self.guides.len() * (12 + 16 + 4 + size_of::<Hang>())
    }

    /// The box of its strands, by its guides.
    pub fn bounds(&self) -> (V3, V3) {
        self.guides.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), p| (std::array::from_fn(|k| lo[k].min(p[k])), std::array::from_fn(|k| hi[k].max(p[k]))))
    }
}

/// How far off its row's middle a place is, 0 to 1 at the edge of the next: skin shows there.
pub fn between_rows(l: V3) -> f32 {
    let x = round(l) / ROW;
    (x - x.round()).abs() * 2.
}
