//! What grows and lies on the ground before an eye by itself. A cover is a picture: seen from a man's height its turf
//! is a sheet, whatever is painted on it. So where a place's land bears turf, short grass, leaves and stones are strewn
//! close by, thick in some places and thin in others, fewer the farther off; `world.place(.., wild=0)` has none.

use super::{Item, Row, Strew};
use crate::recipe::Recipe;
use crate::world::{self, Kind};

/// The same words a recipe would say, so that it is cached, drawn, exported and checked as those are.
const WORDS: &str = r##"
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
def one(name, what, mat=None):
    a = Asset(name)
    if mat: a.add(what, mat)
    else: a.add(what)
    a.done(collide="none", lods="auto")
    return a
sward = [one("SM_NearSward%d" % k, world.plant("meadow", height=h, width=w, n=n, seed=70 + k)) for k, h, w, n in [(1, .21, .95, 460), (2, .14, .80, 420), (3, .33, .90, 380)]]
stones = [one("SM_NearStone%d" % k, world.rock(s, "pebble", seed=80 + k), "NearStone") for k, s in [(1, (.17, .12, .09)), (2, (.30, .24, .15))]]
fallen = one("SM_NearFallen", world.plant("litter", seed=91))
p = world.place(g, eye=(0, 0), look=(0, 1))
p.strew({sward[0]: 4, sward[1]: 3, sward[2]: 2}, per_m2=15, slope=(0, 34), far=(0, 60), thin=11, clump=.34, patch=2.4, scale=(.6, 1.4), tint=.30, tilt=.8, seed=71)
p.strew({stones[0]: 5, stones[1]: 1}, per_m2=3, slope=(0, 40), far=(0, 40), thin=8, clump=.8, patch=2.8, scale=(.25, 1.1), sink=.03, tint=.3, tilt=1, seed=72)
p.strew(fallen, per_m2=1.1, slope=(0, 34), far=(0, 40), thin=10, clump=.5, patch=3, scale=(.6, 1.1), tint=.2, tilt=1, seed=73)
"##;

/// What lies at the foot of a ruin: blocks of its own stone, crumbs of it, and moss over the line where it meets the ground.
const FOOT: &str = r##"
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
def one(name, what, mat=None):
    a = Asset(name)
    if mat: a.add(what, mat)
    else: a.add(what)
    a.done(collide="none", lods="auto")
    return a
blocks = [one("SM_NearBlock%d_NAME" % k, solid.box(s, bev=.035, seg=2).dense(.09).rough(.035, .22, seed=k), "STONE") for k, s in [(1, (.72, .44, .36)), (2, (.46, .40, .30))]]
crumbs = [one("SM_NearCrumb%d_NAME" % k, world.rock(s, "slab" if k == 1 else "pebble", seed=60 + k), "STONE") for k, s in [(1, (.24, .19, .08)), (2, (.16, .13, .10))]]
moss = one("SM_NearMoss", world.plant("moss", seed=61))
p = world.place(g, eye=(0, 0), look=(0, 1))
p.strew({blocks[0]: 1, blocks[1]: 1.4}, per_m2=.32, slope=(0, 40), clump=.7, patch=3.5, keep=.5, scale=(.6, 1.5), tumble=True, sink=.02, tint=.12, seed=62)
p.strew({crumbs[0]: 1, crumbs[1]: 2}, per_m2=6, slope=(0, 45), clump=.65, patch=1.8, scale=(.25, 1.2), sink=.02, tilt=1, tint=.2, seed=63)
p.strew(moss, per_m2=1.6, slope=(0, 45), clump=.6, patch=1.5, scale=(.5, 1.2), tint=.15, tilt=1, seed=64)
"##;

/// A street between two rows of houses: a pavement of slabs behind a kerb, a gutter of long stones with a drain now
/// and then, ropes from house to house, and something left standing by a wall.
const STREET: &str = r##"
g = Asset("SM_NearGround")
g.add(solid.box((1, 1, 1)), "G")
luck = [.13, .71, .42, .93, .27, .58, .06, .84, .36, .65, .19, .77, .49, .02, .88, .31]
def l(i, a, b): return a + (b - a) * luck[i % 16]
def strip(k):
    a = Asset("SM_NearKerb%d_NAME" % k)
    cut = l(k, -.12, .12)
    for i, (x, w) in enumerate([((cut - .5) / 2, .5 + cut), ((cut + .5) / 2, .5 - cut)]):
        a.add(solid.box((w - .012, .165, .26), at=(x, .085 + l(k * 3 + i, -.006, .006), -.13 + l(k + i * 5, .083, .1)), bev=.022, seg=3), "NearKerb")
    y = .18
    for i in range(3):
        d = [.36, .30, .34][i] * WALK
        s = l(k * 5 + i, -.2, .2)
        for j, (x, w) in enumerate([((s - .5) / 2, .5 + s), ((s + .5) / 2, .5 - s)]):
            a.add(solid.box((w - .010, d - .010, .2), at=(x, y + d / 2, -.1 + l(k * 7 + i * 3 + j, .066, .078)), bev=.009, seg=2), "NearKerb")
        y += d
    for i in range(2):
        s = l(k * 11 + i, -.15, .15)
        for j, (x, w) in enumerate([((s - .5) / 2, .5 + s), ((s + .5) / 2, .5 - s)]):
            a.add(solid.box((w - .014, .148, .2), at=(x, -.085 - i * .16, -.1 + l(k * 2 + i + j * 3, .012, .022) + i * .012), bev=.012, seg=2), "NearKerb")
    if k == 1:
        for i in range(6): a.add(solid.box((.026, .27, .03), at=(-.17 + i * .068, -.165, .028), bev=.004), "NearIron")
        for y in (-.31, -.02): a.add(solid.box((.42, .03, .034), at=(0, y, .028), bev=.004), "NearIron")
    a.done(collide="none")
    return a
kerbs = [strip(k) for k in range(1, 6)]
def rope(k, high, sag):
    a = Asset("SM_NearRope%d_NAME" % k)
    a.add(solid.box((.16, .11, .1), at=(0, 0, -.035), bev=.012, seg=2), "NearKerb")
    at = lambda t, s=1: (.25 * t * (k - 1.5), t * (WIDE / 2 + .15), high - sag * s * (1 - t * t))
    a.add(solid.tube([at(i / 12. - 1) for i in range(25)], .011, seg=6), "NearRope")
    if k == 1: a.add(solid.tube([at(i / 12. - 1, 1.7) for i in range(25)], .007, seg=6), "NearRope")
    a.done(collide="none")
    return a
ropes = [rope(1, 5.4, .42), rope(2, 6.3, .30)]
left = [Asset("SM_NearGoods%d_NAME" % k) for k in (1, 2)]
for k in (0, 1):
    left[k].add(world.goods([1.3, 1.9][k], seed=31 + k))
    left[k].done(collide="none")
p = world.place(g, eye=(0, 0), look=(0, 1))
line = [(0, 0), (0, 10)]
p.row(kerbs, line, every=1, wide=INNER, seed=5)
p.row(ropes, line, every=11, wide=0, seed=6)
p.row(left, line, every=13, wide=GOODS, seed=7)
"##;

/// What its assets' names begin with.
pub const NAME: &str = "SM_Near";

/// Trees that throw broad leaves.
const BROAD: [&str; 5] = ["oak", "birch", "poplar", "willow", "giant"];

/// The streets of a place are streets: whatever row of houses faces another over a width.
fn street(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let house = |n: &String| r.assets.iter().any(|a| a.name == *n && a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::House(_), .. }))));
    let rows: Vec<Row> = p.items.iter().filter_map(|i| match i { Item::Row(w) if w.wide >= 4. && w.things.iter().any(house) => Some(w.clone()), _ => None }).take(4).collect();
    let eye = p.eye.as_ref().map_or([0.; 2], |e| e.at);
    let puts: Vec<[f64; 2]> = p.items.iter().filter_map(|i| match i { Item::Put(q) => Some(q.at), _ => None }).collect();
    let (mut made, mut items) = (Vec::new(), Vec::new());
    for (k, row) in rows.iter().enumerate() {
        let walk = (row.wide * 0.12).clamp(0.45, 1.6);
        let num = |x: f64| format!("{x:.3}");
        let text = STREET.replace("NAME", &format!("{}", k + 1)).replace("WALK", &num(walk)).replace("WIDE", &num(row.wide)).replace("INNER", &num(row.wide - 2. * (walk + 0.18 + 0.33))).replace("GOODS", &num(row.wide - 1.9));
        let mut own = crate::eval("near", &text).expect("these words are a recipe");
        let lines = own.place.take().map(|p| p.items).unwrap_or_default();
        for (i, l) in lines.into_iter().enumerate() {
            let Item::Row(mut l) = l else { continue };
            l.line = row.line.clone();
            l.span = row.span.clone();
            // Ropes hang between two walls, and what stands by one is on the side that has it.
            if i == 1 && !(row.sides[0] && row.sides[1]) { continue }
            if i != 1 { l.sides = row.sides }
            if i == 2 && !puts.is_empty() { continue }
            items.push(Item::Row(l));
        }
        made.extend(own.assets);
        // It ends at houses that stand across it, and not at the bare horizon, unless something was put there.
        let n = row.line.len();
        let far = |q: [f64; 2]| (q[0] - eye[0]).hypot(q[1] - eye[1]);
        let (end, before) = if far(row.line[n - 1]) >= far(row.line[0]) { (row.line[n - 1], row.line[n - 2]) } else { (row.line[0], row.line[1]) };
        let l = (end[0] - before[0]).hypot(end[1] - before[1]).max(1e-9);
        let way = [(end[0] - before[0]) / l, (end[1] - before[1]) / l];
        let (on, side) = (row.wide * 0.9, row.wide / 2. + 9.);
        let mid = [end[0] + way[0] * on, end[1] + way[1] * on];
        if puts.iter().any(|q| (q[0] - mid[0]).hypot(q[1] - mid[1]) < 22.) { continue }
        let line = vec![[mid[0] - way[1] * side, mid[1] + way[0] * side], [mid[0] + way[1] * side, mid[1] - way[0] * side]];
        items.push(Item::Row(Row { line, every: None, gap: 0., wide: 0.1, sides: [true, false], seed: row.seed + 17, ..row.clone() }));
    }
    for mut a in made {
        if a.name == "SM_NearGround" || r.assets.iter().any(|b| b.name == a.name) { continue }
        if !items.iter().any(|i| matches!(i, Item::Row(w) if w.things.contains(&a.name))) { continue }
        a.parts.iter_mut().for_each(|p| p.span = a.span.clone());
        r.assets.push(a);
    }
    if items.is_empty() { return }
    if !r.covers.iter().any(|c| c.name == "NearKerb") { crate::star_cover::plain(r, "NearKerb", "paving stone", rows[0].span.clone()) }
    if let Some(p) = &mut r.place { p.items.extend(items) }
}

pub fn grow(r: &mut Recipe) {
    let Some(p) = &r.place else { return };
    let (much, span) = (p.wild, p.span.clone());
    if much <= 0. || p.eye.is_none() { return }
    street(r);
    let Some(p) = &r.place else { return };
    let Some(land) = r.assets.iter().find(|a| a.name == p.land) else { return };
    let Some(marks) = land.parts.iter().find_map(|p| match world::grown(&p.shape)?.what { Kind::Land(ref l) => Some(l.marks.clone()), _ => None }) else { return };
    let Some(cover) = r.covers.iter().find(|c| land.parts.iter().any(|p| p.mat == c.name)) else { return };
    // Turf, not moss on a rock, and not paving.
    if !cover.coats.iter().any(|c| c.dry >= 0.5) || cover.coats[0].dry <= 0. { return }
    let trees: Vec<(String, f64)> = r.assets.iter().filter_map(|a| a.parts.iter().find_map(|p| match &world::grown(&p.shape)?.what { Kind::Tree(t) if BROAD.contains(&t.kind.as_str()) => Some((a.name.clone(), (t.high * 0.35).min(9.))), _ => None }))
        .filter(|(n, _)| super::asks(p).any(|a| a == n)).collect();
    // What is built of stone and broken, or carved, and stands on this land; its stone is its first part's.
    let ruins: Vec<(String, String)> = r.assets.iter().filter(|a| p.items.iter().any(|i| matches!(i, Item::Put(q) if q.mesh == a.name)))
        .filter_map(|a| a.parts.iter().find(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: Kind::Ruin(_), .. }))).map(|p| (a.name.clone(), p.mat.clone()))).take(4).collect();
    let words = |text: &str| -> (Vec<crate::recipe::AssetRecipe>, Vec<Strew>) {
        let mut own = crate::eval("near", text).expect("these words are a recipe");
        let items = own.place.take().map(|p| p.items).unwrap_or_default();
        (own.assets, items.into_iter().filter_map(|i| match i { Item::Strew(s) => Some(s), _ => None }).collect())
    };
    let (mut made, mut said) = words(WORDS);
    // Leaves under what throws some.
    if trees.is_empty() { said.truncate(2) } else { said[2].near = trees }
    for (name, stone) in &ruins {
        let (a, mut s) = words(&FOOT.replace("NAME", name.trim_start_matches("SM_")).replace("STONE", stone));
        // The crumbs reach farther than the blocks, and the moss lies in the corner itself.
        for (s, reach) in s.iter_mut().zip([2.6, 3.4, 0.7]) { s.near = vec![(name.clone(), reach)] }
        made.extend(a);
        said.extend(s);
    }
    for s in &mut said {
        s.per *= much;
        s.span = span.clone();
        if !marks.paths.is_empty() { s.off.push(("path".into(), 0.2)) }
        if marks.wet() { s.off.push(("water".into(), 0.1)) }
    }
    let used: Vec<&String> = said.iter().flat_map(|s| s.things.iter().map(|t| &t.0)).collect();
    for mut a in made {
        if !used.contains(&&a.name) || r.assets.iter().any(|b| b.name == a.name) { continue }
        a.span = span.clone();
        a.parts.iter_mut().for_each(|p| p.span = span.clone());
        r.assets.push(a);
    }
    if !r.covers.iter().any(|c| c.name == "NearStone") { crate::star_cover::plain(r, "NearStone", "river rock", span) }
    if let Some(p) = &mut r.place { p.items.extend(said.into_iter().map(Item::Strew)) }
}
