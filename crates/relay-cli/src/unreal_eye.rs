//! Eyes: a painted ball under a clear skin. What is seen through mirrors next to nothing in the engine, so there the
//! ball mirrors for it (`unreal_py/art_eye.py`), and has to know how the skin lies: a ball, and the bulge before the
//! iris as another. This measures it. By shape alone, whatever a maker calls them: a bottle, goggles, a watch glass and
//! a snow globe hold nothing that is a ball close under them.

use super::*;

type P = [f64; 3];
/// A ball: its middle and how wide it is from there.
type Ball = (P, f64);
/// A place and how much face there is about it.
type Spot = (P, f64);

fn sub(a: P, b: P) -> P { std::array::from_fn(|k| a[k] - b[k]) }
fn dot(a: P, b: P) -> f64 { (0..3).map(|k| a[k] * b[k]).sum() }
fn len(a: P) -> f64 { dot(a, a).sqrt() }
fn unit(a: P) -> P { let l = len(a).max(1e-12); a.map(|x| x / l) }
fn cross(a: P, b: P) -> P { std::array::from_fn(|k| a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3]) }

/// The ball that some places lie on, as near as one does; None where any would do.
fn ball<'a>(of: impl Iterator<Item = &'a Spot> + Clone) -> Option<Ball> {
    let all: f64 = of.clone().map(|s| s.1).sum();
    if all <= 0. { return None }
    let mid: P = std::array::from_fn(|k| of.clone().map(|s| s.0[k] * s.1).sum::<f64>() / all);
    let wide = (of.clone().map(|s| dot(sub(s.0, mid), sub(s.0, mid)) * s.1).sum::<f64>() / all).sqrt().max(1e-9);
    // |q|² = 2 c·q + k: straight in what is asked, which is found by taking each row off the others.
    let mut m = [[0.; 5]; 4];
    for (p, w) in of {
        let q = sub(*p, mid).map(|x| x / wide);
        let row = [q[0], q[1], q[2], 1., dot(q, q)];
        for i in 0..4 { for j in 0..5 { m[i][j] += w / all * row[i] * row[j] } }
    }
    for i in 0..4 {
        let top = (i..4).max_by(|a, b| m[*a][i].abs().total_cmp(&m[*b][i].abs()))?;
        m.swap(i, top);
        if m[i][i].abs() < 1e-9 { return None }
        let from = m[i];
        for (_, row) in m.iter_mut().enumerate().filter(|(j, _)| *j != i) { let by = row[i] / from[i]; for (x, y) in row.iter_mut().zip(from) { *x -= by * y } }
    }
    let c: P = std::array::from_fn(|k| m[k][4] / m[k][k] / 2.);
    let r = (m[3][4] / m[3][3] + dot(c, c)).max(0.).sqrt();
    Some((std::array::from_fn(|k| mid[k] + c[k] * wide), r * wide)).filter(|b| b.1.is_finite() && b.1 > 0.)
}

/// How far off a ball they lie, squared and by how much face each stands for.
fn off<'a>(b: Ball, of: impl Iterator<Item = &'a Spot>) -> f64 { of.map(|s| (len(sub(s.0, b.0)) - b.1).powi(2) * s.1).sum() }

/// The clear skin of one eye.
struct Skin { ball: Ball, dome: Ball, ahead: P, limb: f64, covers: f64, spots: Vec<Spot> }

/// The pieces that hang together, each as its places. Points in one place are one, whatever seams run there.
fn pieces(corners: &[P], faces: &[usize]) -> Vec<Vec<Spot>> {
    let mut one = std::collections::HashMap::new();
    let mut at: Vec<P> = Vec::new();
    let to: Vec<usize> = corners.iter().map(|p| *one.entry(p.map(|x| (x * 1e4).round() as i64)).or_insert_with(|| { at.push(*p); at.len() - 1 })).collect();
    let mut with: Vec<usize> = (0..at.len()).collect();
    fn root(with: &mut [usize], mut n: usize) -> usize { while with[n] != n { with[n] = with[with[n]]; n = with[n] } n }
    let threes: Vec<[usize; 3]> = faces.as_chunks::<3>().0.iter().filter(|t| t.iter().all(|n| *n < to.len())).map(|t| t.map(|n| to[n])).collect();
    for t in &threes { for k in 1..3 { let (a, b) = (root(&mut with, t[0]), root(&mut with, t[k])); with[a] = b } }
    let mut face = vec![0.; at.len()];
    // Which way each place looks: a skin with a thickness has an inside too, and that is not what mirrors.
    let mut way = vec![[0.; 3]; at.len()];
    for t in &threes {
        let over = cross(sub(at[t[1]], at[t[0]]), sub(at[t[2]], at[t[0]]));
        for n in t { face[*n] += len(over) / 6.; for k in 0..3 { way[*n][k] += over[k] } }
    }
    let mut out: BTreeMap<usize, Vec<usize>> = BTreeMap::new();
    for n in (0..at.len()).filter(|n| face[*n] > 0.) { out.entry(root(&mut with, n)).or_default().push(n) }
    out.into_values().map(|of| {
        let all: Vec<Spot> = of.iter().map(|n| (at[*n], face[*n])).collect();
        let Some((mid, _)) = ball(all.iter()) else { return all };
        // Told in the engine's axes, one of which is turned over: there what looks out goes round the other way.
        let outer: Vec<Spot> = of.iter().filter(|n| dot(way[**n], sub(at[**n], mid)) < 0.).map(|n| (at[*n], face[*n])).collect();
        let much = |of: &[Spot]| of.iter().map(|s| s.1).sum::<f64>() / all.iter().map(|s| s.1).sum::<f64>();
        if (0.3..0.98).contains(&much(&outer)) { outer } else { all }
    }).collect()
}

impl Skin {
    fn of(spots: Vec<Spot>) -> Option<Skin> {
        if spots.len() < 24 { return None }
        let all: f64 = spots.iter().map(|s| s.1).sum();
        let whole = ball(spots.iter())?;
        let mid: P = std::array::from_fn(|k| spots.iter().map(|s| s.0[k] * s.1).sum::<f64>() / all);
        let far = |b: Ball| (off(b, spots.iter()) / all).sqrt() / b.1;
        let round = |s: Skin| { let covers = s.spots.iter().map(|p| dot(unit(sub(p.0, s.ball.0)), s.ahead)).fold(1., f64::min); Skin { covers, ..s } };
        if far(whole) < 0.004 {
            // One ball or a cap of one. Where it is whole, no side of it is ahead.
            let ahead = if len(sub(mid, whole.0)) > 0.02 * whole.1 { unit(sub(mid, whole.0)) } else { [0., 1., 0.] };
            return Some(round(Skin { ball: whole, dome: whole, ahead, limb: 0.99, covers: -1., spots }));
        }
        // It bulges to where its farthest places lie.
        let mut order: Vec<&Spot> = spots.iter().collect();
        order.sort_by(|a, b| len(sub(b.0, whole.0)).total_cmp(&len(sub(a.0, whole.0))));
        let top = &order[..(order.len() / 50).max(4)];
        let seen = unit(std::array::from_fn(|k| top.iter().map(|s| s.0[k] - whole.0[k]).sum()));
        let (mut from, mut ahead, mut best) = (whole.0, seen, None::<(f64, Ball, Ball)>);
        for _ in 0..3 {
            for deg in (10..76).step_by(2) {
                let limb = f64::from(deg).to_radians().cos();
                let front = |s: &&Spot| dot(unit(sub(s.0, from)), ahead) > limb;
                let (inner, outer) = (spots.iter().filter(front), spots.iter().filter(|s| !front(s)));
                if inner.clone().count() < 10 || outer.clone().count() < 10 { continue }
                let (Some(dome), Some(ball)) = (ball(inner.clone()), ball(outer.clone())) else { continue };
                let far = off(dome, inner) + off(ball, outer);
                if best.is_none_or(|b| far < b.0) { best = Some((far, dome, ball)) }
            }
            let (_, dome, ball) = best?;
            from = ball.0;
            ahead = unit(sub(dome.0, ball.0));
            if dot(ahead, seen) < 0. { ahead = ahead.map(|x| -x) }
        }
        let (_, dome, ball) = best?;
        // Where the one goes over into the other, seen from the middle of the ball.
        let (mut limb, mut least) = (0.9, f64::MAX);
        for n in 4..20 {
            let at = f64::from(n) * 0.05;
            let far: f64 = spots.iter().map(|s| { let b = if dot(unit(sub(s.0, ball.0)), ahead) > at { dome } else { ball }; (len(sub(s.0, b.0)) - b.1).powi(2) * s.1 }).sum();
            if far < least { (limb, least) = (at, far) }
        }
        // Neither may be the flat of a pane, and together they have to be the skin.
        let fits = (least / all).sqrt() < 0.025 * ball.1 && dome.1 < 3. * ball.1 && ball.1 < 3. * dome.1;
        fits.then(|| round(Skin { ball, dome, ahead, limb, covers: -1., spots }))
    }
    /// Whether what some places are of lies in it: within it where it goes all round, else close behind it.
    fn holds(&self, p: P) -> bool {
        // The sharp rim of a sunk iris may stand out of it a little, under the lid.
        if self.covers < 0.6 { len(sub(p, self.ball.0)) < 1.08 * self.ball.1 || len(sub(p, self.dome.0)) < 1.02 * self.dome.1 } else { len(sub(p, self.dome.0)) < 2.8 * self.dome.1 }
    }
}

/// What is an eye under a clear skin in a file is said to be, and that skin what it is there: `materials` as they lie in it.
pub(super) fn paired(glb: &Glb, stand: &[M4], materials: &mut [Value]) {
    // Clear, smooth, and of no colour of its own.
    let clear: Vec<usize> = (0..materials.len()).filter(|n| {
        let of = &materials[*n]["special"];
        of["kind"] == "Glass" && of["Transmission"].as_f64() >= Some(0.8) && materials[*n]["rough"].as_f64() < Some(0.35) && of["Tint"].as_array().into_iter().flatten().all(|c| c.as_f64() > Some(0.8))
    }).collect();
    let painted: Vec<usize> = (0..materials.len()).filter(|n| materials[*n]["alpha"] == "OPAQUE" && [&Value::Null, &json!("Coat"), &json!("Skin")].contains(&&materials[*n]["special"]["kind"])).collect();
    if clear.is_empty() || painted.is_empty() { return }
    let shape = |n: usize| glb.of(n, stand).map(|(corners, faces)| (corners.iter().map(|p| cm(*p)).collect::<Vec<P>>(), faces)).filter(|(corners, _)| !corners.is_empty());
    let painted: Vec<(usize, Vec<Spot>)> = painted.into_iter().filter_map(|n| shape(n).map(|(corners, faces)| (n, pieces(&corners, &faces).concat()))).collect();
    for n in clear {
        let Some((corners, faces)) = shape(n) else { continue };
        let mut of = pieces(&corners, &faces);
        let face = |one: &[Spot]| one.iter().map(|s| s.1).sum::<f64>();
        of.sort_by(|a, b| face(b).total_cmp(&face(a)));
        let most = of.first().map_or(0., |one| face(one));
        of.retain(|one| face(one) > 0.02 * most);
        if of.len() > 2 { continue }
        let many = of.len();
        let skins: Vec<Skin> = of.into_iter().filter_map(Skin::of).collect();
        if skins.is_empty() || skins.len() < many { continue }
        let under: Vec<&(usize, Vec<Spot>)> = painted.iter().filter(|(at, spots)| materials[*at]["special"]["kind"] != "Eye" && !spots.is_empty() && spots.iter().filter(|s| skins.iter().any(|skin| skin.holds(s.0))).map(|s| s.1).sum::<f64>() > 0.97 * face(spots)).collect();
        let mut backed: f64 = 0.;
        let all = skins.iter().all(|skin| {
            // What lies in it is a ball itself, about as wide and in the same place, but for the hollow of its iris.
            let mine: Vec<Spot> = under.iter().flat_map(|(_, spots)| spots.iter().filter(|s| skin.holds(s.0))).copied().collect();
            let Some((mid, wide)) = ball(mine.iter()) else { return false };
            let shell = skin.covers < 0.6;
            let like = if shell { (0.75..1.1).contains(&(wide / skin.ball.1)) && len(sub(mid, skin.ball.0)) < 0.3 * skin.ball.1 } else { (0.4..1.3).contains(&(skin.dome.1 / wide)) && len(sub(mid, skin.dome.0)) < 1.2 * wide };
            if !like || (off((mid, wide), mine.iter()) / face(&mine)).sqrt() > 0.15 * wide { return false }
            // How far behind the skin it lies at the most.
            let every = skin.spots.len().div_ceil(300);
            let deep = skin.spots.iter().step_by(every).map(|s| mine.iter().map(|m| len(sub(m.0, s.0))).fold(f64::MAX, f64::min)).fold(0., f64::max);
            backed = backed.max(deep);
            deep < 0.75 * wide
        });
        if !all { continue }
        let near = |x: f64| (x * 1e5).round() / 1e5;
        let ior = materials[n]["special"]["IOR"].as_f64().unwrap_or(1.5);
        let shine = near(((ior - 1.) / (ior + 1.)).powi(2) / 0.08);
        // A skin with no thickness lets light on as it comes.
        let bends = if materials[n]["special"]["Thick"].as_f64() > Some(0.) { ior } else { 1. };
        let mut eye = json!({"kind": "Eye", "IOR": bends, "Specular": shine, "Covers": near(skins.iter().map(|s| s.covers).fold(1., f64::min)), "Wet": materials[n]["rough"].as_f64().unwrap_or(0.).clamp(0.03, 0.35)});
        for (at, skin) in ["1", "2"].iter().zip(skins.iter().cycle()) {
            for (name, p, w) in [("Ball", skin.ball.0, skin.ball.1), ("Dome", skin.dome.0, skin.dome.1), ("Ahead", skin.ahead, skin.limb)] { eye[format!("{name}{at}")] = json!([near(p[0]), near(p[1]), near(p[2]), near(w)]) }
        }
        let under: Vec<usize> = under.iter().map(|(at, _)| *at).collect();
        for at in under { materials[at]["special"] = eye.clone() }
        materials[n]["special"] = json!({"kind": "Cornea", "Specular": shine, "Backed": near((2. * backed).max(0.02))});
    }
}
