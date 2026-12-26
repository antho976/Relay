//! `tex.cover()` and `tex.over()`: materials laid on by how a surface faces (`crate::tex::cover`).

use crate::star_tex::{color, layers};
use crate::starlib::*;
use crate::tex::cover::{self, coat, Coat, Cover, Stuffed};
use crate::tex::{mats, Rgb};
use allocative::Allocative;
use starlark::any::ProvidesStaticType;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct OverValue(#[allocative(skip)] Stuffed);
starlark_simple_value!(OverValue);

impl std::fmt::Display for OverValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "tex.over({:?})", self.0.word)
    }
}

#[starlark_value(type = "tex_over")]
impl<'v> StarlarkValue<'v> for OverValue {}

fn share(b: &Bound, name: &str, usual: f64) -> anyhow::Result<f64> {
    b.f64(name, usual).and_then(|v| if (0. ..=1.).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(name)) })
}

fn above(b: &Bound, name: &str, usual: f64) -> anyhow::Result<f64> {
    b.f64(name, usual).and_then(|v| if v > 0.01 && v < 1e4 { Ok(v) } else { anyhow::bail!("{} is in metres, over 0, not {v}", b.what(name)) })
}

/// A painted stuff by its name or its layers, and what to call it.
fn stuff<'v>(v: Value<'v>, own: Option<Rgb>, seed: u32, heap: Heap<'v>, what: &str) -> anyhow::Result<(Vec<crate::tex::Layer>, String)> {
    match v.unpack_str() {
        Some(n) => match mats::made(n, &mats::Look { color: own, seed, ..Default::default() }) {
            Some(m) if cover::known(n) => Ok((m.layers, n.into())),
            _ => Err(match nearest(n, &mats::NAMES) {
                Some(near) => anyhow::anyhow!("{what}: no ready stuff {n:?}; did you mean {near:?}?"),
                None => anyhow::anyhow!("{what}: no ready stuff {n:?}; out of doors there are {}, and all that tex.like() has", crate::tex::nature::NAMES.join(", ")),
            }),
        },
        None => {
            if own.is_some() { anyhow::bail!("{what}: color= colours a ready one; this one has colours of its own") }
            Ok((layers(v, heap, what)?, "stuff".into()))
        }
    }
}

/// Snow of a ready cover lies where the land it is on is high: [`snow`] says from where, once that land is known.
fn snowline(of: &str, like: &str) -> Option<[f64; 2]> {
    (of == "snowfield").then_some(if like == "alpine" { [1., 1.] } else { [0., 0.] })
}

/// From what height snow lies on the land that has it, when nobody said: thin a sixth of the way up, whole over the half. On what is no
/// mountain it lies all over. Mountains in summer have it over the trees and the grass only, and lower land none.
pub fn snow(r: &mut crate::recipe::Recipe) {
    use crate::place::{High, Item};
    let line = |mat: &str| {
        let a = r.assets.iter().find_map(|a| a.parts.iter().filter(|p| p.mat == mat).find_map(|p| match &crate::world::grown(&p.shape)?.what { crate::world::Kind::Land(l) if l.high > 150. => Some((&a.name, l.high)), _ => None }))?;
        let at = r.place.iter().flat_map(|p| &p.items).filter_map(|i| match i { Item::Put(p) if p.mesh == *a.0 => Some(match p.high { High::At(z) => z, _ => 0. }), _ => None }).reduce(f64::min).unwrap_or(0.);
        Some((at, a.1))
    };
    let lines: Vec<_> = r.covers.iter().map(|c| line(&c.name)).collect();
    for (c, line) in r.covers.iter_mut().zip(lines) {
        c.coats.retain(|k| k.height != Some([1., 1.]) || line.is_some());
        for (k, (at, high)) in c.coats.iter_mut().filter_map(|k| Some((k, line?))) {
            let [a, b] = if k.height == Some([1., 1.]) { [0.34, 0.62] } else if k.height == Some([0., 0.]) { [0.14, 0.50] } else { continue };
            k.height = Some([at + high * a, at + high * b]);
        }
        c.coats.iter_mut().filter(|k| k.height == Some([0., 0.])).for_each(|k| k.height = None);
    }
}

/// A ready cover for a part nobody said anything of, as `tex.cover(name, like)` would make it.
pub fn plain(r: &mut crate::recipe::Recipe, name: &str, like: &str, span: crate::recipe::Span) {
    let Some(ready) = cover::ready(like) else { return };
    let hex = |c: &str| mats::hex(c).expect("a ready colour");
    starlark::environment::Module::with_temp_heap(|m| {
        let heap = m.heap();
        let made = |of: &str, color: Option<&str>, seed: u32| stuff(heap.alloc(of), color.map(hex), seed, heap, "a ready cover").map(|s| s.0);
        let Ok(base) = made(ready.base.0, ready.base.1, 1) else { return };
        let mut stuffs = vec![Stuffed { layers: base, word: ready.base.0.into(), coat: Coat { dry: cover::dries(ready.base.0), ..coat(ready.base.2, [0., 1.]) } }];
        for o in ready.over {
            let Ok(layers) = made(o.of, o.color, 2) else { return };
            stuffs.push(Stuffed { layers, word: o.of.into(), coat: Coat { share: o.share, patch: o.patch, low: o.low, bed: o.bed, path: o.path, dry: cover::dries(o.of), height: snowline(o.of, like), ..coat(o.metres, o.up) } });
        }
        let [bands, band, streaks, uneven, wear, dirt] = ready.by;
        cover::settle(r, Cover { name: name.into(), coats: Vec::new(), along: cover::along(like), bands, band, streaks, stain: hex(ready.stain), uneven, wear, dirt, wet: None, rain: None, seed: 1, blocks: cover::laid(ready.base.0).map(|w| (w, ready.base.1.map(hex))), span }, stuffs, 1024);
    })
}

/// What is built block by block wears stone without joints drawn on it ([`cover::unlaid`]).
pub fn unlaid(r: &mut crate::recipe::Recipe) {
    cover::unlaid(r, |word, color, seed| mats::made(word, &mats::Look { color: Some(color), seed, ..Default::default() }).map(|m| m.layers));
}

#[starlark_module]
pub fn covers(builder: &mut GlobalsBuilder) {
    /// What lies on a cover's rock by a rule: how it faces, how high it is, in what share of places.
    fn over<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<OverValue> {
        let b = bind("tex.over", &["like", "up", "height", "share", "patch", "ragged", "low", "metres", "color", "seed", "bed", "path", "dry"], 1, &args.items, &kwargs)?;
        let own = b.get("color").map(|v| color(v, heap, "tex.over() `color`")).transpose()?;
        let (l, word) = stuff(b.get("like").expect("required"), own, b.uint("seed", 1, 0)?, heap, "tex.over()")?;
        let dry = share(&b, "dry", cover::dries(&word))?;
        let two = |n: &str| b.get(n).map(|v| vecn::<2>(v, heap, &b.what(n))).transpose();
        let up = two("up")?.unwrap_or([0.55, 0.8]);
        if up.iter().any(|x| !(-1.2..=1.2).contains(x)) || up[0] == up[1] {
            anyhow::bail!("tex.over() `up` is (none, all) by how a surface faces: 1 straight up, 0 a wall, -1 a ceiling; (.5, .8) lies on what faces up, (.8, .6) on what is steep; not ({}, {})", up[0], up[1]);
        }
        let height = two("height")?;
        if height.is_some_and(|h| h[0] == h[1]) { anyhow::bail!("tex.over() `height` is (none, all) in metres: (40, 60) lies high up, (3, 1) low down") }
        Ok(OverValue(Stuffed { layers: l, word, coat: Coat { height, share: share(&b, "share", 1.)?, patch: above(&b, "patch", 7.)?, ragged: share(&b, "ragged", 0.5)?, low: share(&b, "low", 0.)?, bed: share(&b, "bed", 0.)?, path: share(&b, "path", 0.)?, dry, ..coat(above(&b, "metres", 2.2)?, up) } }))
    }

    /// How water looks: a stream, a sea, a fall. What the materials of world.water(), world.falls() and world.terraces() are.
    fn water<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        use crate::tex::water;
        let b = bind("tex.water", &["name", "like", "color", "clear", "murk", "ripple", "foam", "speed"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let name = b.string("name", "")?;
        if name.is_empty() { anyhow::bail!("tex.water() needs the name a part's `mat` has: \"Water\", or \"Falls\"") }
        let like = b.string("like", if name.contains("Fall") { "falls" } else { "stream" })?;
        let Some((c, clear, murk, ripple, foam)) = water::ready(&like) else {
            match nearest(&like, &water::KINDS) {
                Some(near) => anyhow::bail!("tex.water() `like`: no water is like {like:?}; did you mean {near:?}?"),
                None => anyhow::bail!("tex.water() `like`: no water is like {like:?}; there are {}", water::KINDS.join(", ")),
            }
        };
        let times = |n: &str, usual: f64| b.f64(n, 1.).and_then(|v| if (0. ..=10.).contains(&v) { Ok(v * usual) } else { anyhow::bail!("{} is times its own, 0 to 10, not {v}", b.what(n)) });
        let falls = like == "falls";
        let s = store(eval)?;
        let w = water::Water {
            color: b.get("color").map(|v| color(v, heap, "tex.water() `color`")).transpose()?.unwrap_or(c).map(|x| x.clamp(0.01, 0.99)), clear: above(&b, "clear", clear)?, murk: share(&b, "murk", murk)?,
            ripple: times("ripple", ripple)?, foam: times("foam", foam)?, speed: b.f64("speed", if falls { 6. } else { 1.6 })?.clamp(0., 60.), ..water::plain(&name, falls, here(eval, &s.file))
        };
        let mut r = s.recipe.borrow_mut();
        if let Some(had) = r.waters.iter().find(|c| c.name == name) { anyhow::bail!("tex.water({name:?}) was said already at {}", had.span) }
        r.waters.push(w);
        Ok(NoneType)
    }

    /// A material laid on by how a surface faces, in the world's metres: for cliffs, land and ruins.
    fn cover<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let b = bind("tex.cover", &["name", "like", "over", "color", "metres", "bands", "band", "streaks", "stain", "uneven", "wear", "dirt", "wet", "rain", "green", "dry", "along", "seed", "size"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let name = b.string("name", "")?;
        if name.is_empty() { anyhow::bail!("tex.cover() needs the name a part's `mat` has") }
        let own = b.get("color").map(|v| color(v, heap, "tex.cover() `color`")).transpose()?;
        let seed = b.uint("seed", 1, 0)?;
        let like = b.get("like").expect("required");
        let ready = like.unpack_str().and_then(cover::ready);
        let what = "tex.cover() `like`";
        // Said, it is as much for all that grows on it.
        let dry = b.get("dry").map(|_| share(&b, "dry", 0.)).transpose()?;
        let dry = |word: &str| { let own = cover::dries(word); dry.map_or(own, |d| if own > 0. { d } else { 0. }) };
        if let Some(n) = like.unpack_str().filter(|n| ready.is_none() && !cover::known(n)) {
            let all: Vec<&str> = cover::KINDS.iter().chain(&crate::tex::nature::NAMES).copied().collect();
            match nearest(n, &all) {
                Some(near) => anyhow::bail!("{what}: no cover is like {n:?}; did you mean {near:?}?"),
                None => anyhow::bail!("{what}: no cover is like {n:?}; there are {}, and any stuff of tex.like()", cover::KINDS.join(", ")),
            }
        }
        let hex = |c: &str| mats::hex(c).expect("a ready colour");
        let green = b.get("green").map(|_| share(&b, "green", 0.)).transpose()?;
        let [bands, band, streaks, uneven, wear, dirt] = ready.as_ref().map_or([0., 6., 0.3, 0.5, 0.4, 0.6], |r| r.by);
        let blocks = cover::laid(&match &ready { Some(r) => r.base.0.to_string(), None => like.unpack_str().unwrap_or("").to_string() }).map(|w| (w, own.or(ready.as_ref().and_then(|r| r.base.1).map(hex))));
        let mut stuffs = vec![match &ready {
            Some(r) => Stuffed { layers: stuff(heap.alloc(r.base.0), own.or(r.base.1.map(hex)), seed, heap, what)?.0, word: r.base.0.into(), coat: Coat { dry: dry(r.base.0), ..coat(above(&b, "metres", r.base.2)?, [0., 1.]) } },
            None => { let (l, word) = stuff(like, own, seed, heap, what)?; Stuffed { layers: l, coat: Coat { dry: dry(&word), ..coat(above(&b, "metres", 3.)?, [0., 1.]) }, word } }
        }];
        match (b.get("over"), &ready) {
            (Some(v), _) => {
                if green.is_some() { anyhow::bail!("tex.cover() green= is how much of the ready one's moss and turf there is; over= has taken their place: give those share=") }
                for o in list(v, heap, "tex.cover() `over`, a list of tex.over(..),")? {
                    stuffs.push(match o.downcast_ref::<OverValue>() {
                        Some(o) => o.0.clone(),
                        None => anyhow::bail!("tex.cover() `over` is a list of tex.over(\"turf\", up=(.5, .8)), not of {} `{o}`", o.get_type()),
                    });
                }
            }
            (None, Some(r)) => for o in r.over {
                let grows = matches!(o.of, "turf" | "moss");
                let k = if grows { green.map_or(1., |g| g * 2.) } else { 1. };
                if k <= 0. { continue }
                stuffs.push(Stuffed { layers: stuff(heap.alloc(o.of), o.color.map(hex), seed + 1, heap, what)?.0, word: o.of.into(), coat: Coat { share: (o.share * k).min(1.), patch: o.patch, low: (o.low * k).min(1.), bed: o.bed, path: o.path, dry: dry(o.of), height: snowline(o.of, like.unpack_str().unwrap_or("")), ..coat(o.metres, o.up) } });
            },
            _ => {}
        }
        if stuffs.len() > cover::MOST {
            anyhow::bail!("tex.cover() lays {} stuffs over its rock; {} are the most: a game's material reads sixteen pictures, three to a stuff", stuffs.len() - 1, cover::MOST - 1);
        }
        // What one walks on is seen from a metre and a half, and so is a trunk: twice as fine as a wall or a cliff.
        let ground = like.unpack_str().is_some_and(|n| ["cobbles", "forest", "valley", "alpine", "bark", "pine bark", "mossy bark", "dark bark"].contains(&n));
        let size = b.uint("size", if ground { 2048 } else { 1024 }, 256)?;
        if ![256, 512, 1024, 2048, 4096].contains(&size) { anyhow::bail!("tex.cover() `size` is 256, 512, 1024, 2048 or 4096, not {size}") }
        let s = store(eval)?;
        let c = Cover {
            name: name.clone(), coats: Vec::new(), along: b.bool("along", like.unpack_str().is_some_and(cover::along))?, bands: share(&b, "bands", bands)?, band: above(&b, "band", band)?, streaks: share(&b, "streaks", streaks)?,
            stain: b.get("stain").map(|v| color(v, heap, "tex.cover() `stain`")).transpose()?.unwrap_or_else(|| hex(ready.as_ref().map_or("#4a453d", |r| r.stain))),
            uneven: share(&b, "uneven", uneven)?, wear: share(&b, "wear", wear)?, dirt: share(&b, "dirt", dirt)?,
            wet: b.get("wet").map(|v| num(v, "tex.cover() `wet`, the height it is wet under,")).transpose()?, rain: b.get("rain").map(|_| share(&b, "rain", 0.)).transpose()?, seed, blocks, span: here(eval, &s.file),
        };
        let mut r = s.recipe.borrow_mut();
        if let Some(had) = r.covers.iter().find(|c| c.name == name) {
            anyhow::bail!("tex.cover({name:?}) was said already at {}", had.span);
        }
        cover::settle(&mut r, c, stuffs, size);
        Ok(NoneType)
    }
}
