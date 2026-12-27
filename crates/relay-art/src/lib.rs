//! The agent-first 3D art tool (docs/ART.md). A recipe is a Starlark file in the shape of
//! game-test's `Art/Home/kit.py`; [`eval`] runs it into a [`recipe::Recipe`] (parts, not yet
//! geometry), and [`build`] makes each asset's mesh natively on `relay-mesh`.

pub mod accept;
mod asked;
pub mod build;
pub mod burst;
pub mod spill;
pub mod cache;
pub mod check;
pub mod cloth;
pub mod daemon;
pub mod effect;
pub mod engine;
pub mod finish;
pub mod forge;
pub mod fluid;
pub mod fx;
pub mod gltf;
pub mod godot;
pub mod groom;
pub mod hollows;
pub mod hull;
pub mod jobs;
pub mod keep;
pub mod mcp;
pub mod mech;
pub mod mem;
pub mod now;
pub mod ornament;
pub mod model;
pub mod physics;
pub mod place;
pub mod query;
pub mod recipe;
pub mod render;
pub mod review;
pub mod rig;
mod round;
pub mod sculpt;
pub mod service;
pub mod shelf;
pub mod shapes;
pub mod show;
pub mod solid;
pub mod spec;
pub mod tex;
mod star_cloth;
mod star_sew;
mod star_model;
mod star_solid;
mod star_act;
mod star_arms;
mod star_roam;
mod star_figure;
mod star_panel;
mod star_plate;
mod star_fitted;
pub mod hide;
mod star_flesh;
mod star_forge;
mod star_hat;
mod star_horned;
mod star_suit;
mod star_gun;
mod star_room;
mod star_beast;
mod star_groom;
mod star_human;
mod star_lines;
mod star_mech;
mod star_physics;
mod star_place;
mod star_cover;
mod star_tex;
mod star_vehicle;
mod star_world;
mod start;
#[doc(hidden)]
pub mod starlib;
pub mod threads;
pub mod vehicle;
pub mod video;
pub mod view;
mod unread;
pub mod want;
mod words;
pub mod world;

pub use recipe::{Recipe, RecipeError, Span};
pub use starlib::{bend_path, nearest, rr_points, seed_of};

use starlark::environment::{GlobalsBuilder, LibraryExtension, Module};
use starlark::eval::Evaluator;
use starlark::syntax::{AstModule, Dialect};

/// Builds and finishes one asset of a recipe: parts, join, `done()`. An asset with no `done()`
/// is finished with kit.py's defaults.
pub fn build_asset(asset: &recipe::AssetRecipe) -> finish::Finished {
    let done = asset.done.clone().unwrap_or(recipe::Done { collide: recipe::Collide::Hull, ao: 0.10, sharp: 50., lods: Vec::new(), shatter: None, tris: None, full: false });
    finish::finish(&asset.name, build::assemble(asset).expect("a recipe that builds"), &done, &asset.hulls)
}

/// The recipe dialect: Python syntax with `def`, lambdas, comprehensions and top-level loops;
/// no `load` of files, no clock, no network.
#[doc(hidden)]
pub fn dialect() -> Dialect {
    Dialect { enable_top_level_stmt: true, enable_def: true, enable_lambda: true, enable_keyword_only_arguments: true, ..Dialect::Extended }
}

#[doc(hidden)]
pub fn globals() -> starlark::environment::Globals {
    GlobalsBuilder::extended_by(&[LibraryExtension::StructType, LibraryExtension::Json, LibraryExtension::Map, LibraryExtension::Filter, LibraryExtension::Partial])
        .with(starlib::globals)
        .with(star_figure::figures)
        .with_namespace("math", starlib::math)
        .with_namespace("vec", starlib::vec)
        .with_namespace("solid", |b| { star_solid::solid(b); star_model::solids(b) })
        .with_namespace("path", star_model::paths)
        .with_namespace("world", |b| { star_world::worlds(b); star_place::places(b) })
        .with_namespace("tex", |b| { star_tex::tex(b); star_cover::covers(b); star_suit::suits(b) })
        .with_namespace("cloth", |b: &mut GlobalsBuilder| { star_cloth::cloth_calls(b); star_sew::sew_calls(b) })
        .with_namespace("physics", star_physics::physics)
        .with_namespace("forge", |b| { star_forge::forges(b); star_horned::horned(b); star_gun::guns(b); star_arms::arms(b); star_mech::robot_kits(b); star_vehicle::parked(b) })
        .with_namespace("room", star_room::rooms)
        .build()
}

/// Runs a recipe's text. `file` is the name its errors and spans use.
pub fn eval(file: &str, source: &str) -> Result<Recipe, RecipeError> {
    let ast = AstModule::parse(file, source.to_owned(), &dialect()).map_err(|e| { let mut e = error(file, e); e.fix = words::python(source, &e.at).or(e.fix); e })?;
    let store = starlib::Store { file: file.to_string(), ..Default::default() };
    let globals = globals();
    unread::forget();
    let result = Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        // A runaway loop stops rather than holding the daemon.
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(Limit::new())));
        ev.extra = Some(&store);
        ev.eval_module(ast, &globals).map(|_| ())
    });
    // Stopped by an option with no say, or done with one in its last line.
    let stopped = result.as_ref().is_err_and(|e| e.without_diagnostic().to_string().starts_with(STOPPED));
    if result.is_ok() || stopped {
        if let Some(e) = unread::error(file, source, store.ran.borrow_mut().make_contiguous()) { return Err(e) }
    }
    result.map_err(|e| error(file, e))?;
    let mut recipe = store.recipe.into_inner();
    recipe.assets.iter_mut().for_each(world::asked);
    place::near::grow(&mut recipe);
    // A file that lays no cover has it as one plain colour.
    let mut stuffs = store.stuffs.into_inner();
    // What stands in a street by itself is of what it was made of there: a name alone is white to an engine.
    let near: Vec<tex::stuff::Stuff> = recipe.assets.iter().filter(|a| a.name.starts_with(place::near::NAME)).flat_map(|a| a.stuffs.iter().cloned()).collect();
    // But not what is made below where nothing is said of it: a plain stuff called Water would leave a brook of the recipe bare glass.
    let made = |name: &str| recipe.assets.iter().any(|a| a.parts.iter().any(|p| p.mat == name && (world::watery(&p.shape).is_some() || world::stony(&p.shape).is_some() || world::bare(&p.shape, &p.mat).is_some())));
    for s in near { if !made(&s.name) && !stuffs.iter().any(|h| h.name == s.name) && !recipe.covers.iter().any(|c| c.name == s.name) { stuffs.push(s) } }
    vehicle::coat::settle(&mut recipe, &mut stuffs);
    // The stones water brings with it are stones, whether or not a recipe says so.
    let bare: Vec<(String, &'static str, recipe::Span)> = recipe.assets.iter().flat_map(|a| a.parts.iter().filter_map(|p| world::stony(&p.shape).map(|l| (p.mat.clone(), l, p.span.clone())))).collect();
    // So has a place's tree its bark, and what was built there its stone: what a recipe paints is left as it is said.
    let mut own: Vec<String> = Vec::new();
    let place = recipe.place.is_some();
    let some: Vec<(String, &'static str, recipe::Span)> = recipe.assets.iter().filter(|a| place && a.texture.is_none()).flat_map(|a| a.parts.iter().filter_map(|p| world::bare(&p.shape, &p.mat).map(|l| (p.mat.clone(), l, p.span.clone())))).collect();
    for (name, like, span) in bare.into_iter().chain(some) {
        if recipe.covers.iter().any(|c| c.name == name) || stuffs.iter().any(|s| s.name == name) || recipe.tiles.iter().any(|t| t.name.ends_with(&name)) { continue }
        own.push(name.clone());
        star_cover::plain(&mut recipe, &name, like, span);
    }
    star_cover::unlaid(&mut recipe);
    star_cover::snow(&mut recipe);
    // Rain on a place is on all that is laid there.
    // And it comes out of cloud: a sky of layers is shut over it and shows no stars, unless a recipe says them.
    if let Some(p) = &mut recipe.place {
        let rain = p.rain.unwrap_or(0.);
        if let Some(sky) = p.sky.as_mut().and_then(|s| s.as_object_mut()).filter(|s| rain >= 0.4 && matches!(s.get("kind").and_then(|k| k.as_str()), Some("night" | "dusk" | "dawn" | "torn"))) {
            sky.entry("clouds").or_insert_with(|| serde_json::json!(0.5 + 0.5 * rain));
            sky.entry("stars").or_insert_with(|| serde_json::json!(0.));
            // No moon comes through that.
            if sky["kind"] == "night" { sky.entry("power").or_insert_with(|| serde_json::json!(0.45)); }
        }
    }
    if let Some(rain) = recipe.place.as_ref().and_then(|p| p.rain) { recipe.covers.iter_mut().for_each(|c| c.rain = c.rain.or(Some(rain))) }
    for c in &recipe.covers {
        if stuffs.iter().any(|s| s.name == c.name) { continue }
        let (color, rough) = c.plain();
        stuffs.push(tex::stuff::Stuff { name: c.name.clone(), color: Some(color), rough: Some(rough), metal: Some(0.), marks: true, span: c.span.clone(), ..Default::default() });
    }
    // Water nothing is said of is a stream's, and what falls is white.
    for w in std::mem::take(&mut recipe.waters) { tex::water::settle(&mut recipe, w, &mut stuffs) }
    let wet: Vec<(String, bool, recipe::Span)> = recipe.assets.iter().flat_map(|a| a.parts.iter().filter_map(|p| world::watery(&p.shape).map(|f| (p.mat.clone(), f, p.span.clone())))).collect();
    for (name, falls, span) in wet {
        if recipe.waters.iter().any(|w| w.name == name) || stuffs.iter().any(|s| s.name == name) { continue }
        tex::water::settle(&mut recipe, tex::water::plain(&name, falls, span), &mut stuffs);
    }
    // Leaves nothing is said of are leaves all the same.
    for a in &recipe.assets {
        for p in a.parts.iter().filter(|p| !a.texture.as_ref().is_some_and(|t| t.mats.iter().any(|m| m.0 == p.mat))) {
            let Some(like) = world::leafy(&p.shape).or_else(|| forge::like(&p.shape)) else { continue };
            if stuffs.iter().any(|s| s.name == p.mat) || recipe.tiles.iter().any(|t| t.name.ends_with(&p.mat)) { continue }
            stuffs.extend(tex::stuff::Stuff::like(like).map(|s| tex::stuff::Stuff { name: p.mat.clone(), span: p.span.clone(), ..s }));
        }
    }
    // Needles and sprigs are cut out of a picture, and are bare cards without it: those that share a material with anything else, or whose
    // material is another thing than leaves, get one of their own.
    let mut parted: Vec<(String, tex::leafage::Leafage, recipe::Span)> = Vec::new();
    for (a, i) in recipe.assets.iter().enumerate().flat_map(|(a, x)| (0..x.parts.len()).map(move |i| (a, i))).collect::<Vec<_>>() {
        let p = &recipe.assets[a].parts[i];
        let Some(one) = world::leafage(&p.shape).filter(|l| l.cut()) else { continue };
        let name = p.mat.clone();
        let painted = recipe.assets[a].texture.as_ref().is_some_and(|t| t.mats.iter().any(|m| m.0 == name));
        let plain = stuffs.iter().find(|s| s.name == name).is_some_and(|s| s.cut.is_none() && s.glass == 0. && s.sheer == 0.) && !painted
            && !recipe.covers.iter().any(|c| c.name == name) && !recipe.waters.iter().any(|w| w.name == name) && !recipe.tiles.iter().any(|t| t.name.ends_with(&name));
        let first = recipe.assets.iter().flat_map(|a| &a.parts).filter(|p| p.mat == name).map(|p| world::leafage(&p.shape));
        let alone = first.clone().all(|l| l.is_some_and(|l| l.cut()));
        if plain && alone && first.flatten().next() == Some(one) { continue }
        parted.push((name.clone(), one, p.span.clone()));
        recipe.assets[a].parts[i].mat = format!("{name}{}", one.word());
    }
    for (name, one, span) in parted {
        let new = format!("{name}{}", one.word());
        if stuffs.iter().any(|s| s.name == new) { continue }
        let leaf = tex::stuff::Stuff::like(if one == tex::leafage::Leafage::Broad { "foliage" } else { "needles" }).expect("a ready one");
        // Its colour is what was said for the other.
        let said = stuffs.iter().find(|s| s.name == name && s.glass == 0.).and_then(|s| Some((s.color?, s.other, s.through)));
        stuffs.push(match said { Some((c, other, through)) => tex::stuff::Stuff { color: Some(c), other: other.or_else(|| leaf.other.zip(leaf.color).map(|(o, l)| std::array::from_fn(|k| (c[k] * o[k] / l[k].max(1e-3)).min(1.)))), through: if through > 0. { through } else { leaf.through }, name: new, span, ..leaf }, None => tex::stuff::Stuff { name: new, span, ..leaf } });
    }
    // And have a picture of what they are, where all that wear a material are leaves of one kind.
    for s in stuffs.iter_mut().filter(|s| s.cut.is_none() && s.glass == 0. && s.sheer == 0.) {
        let mut all = recipe.assets.iter().flat_map(|a| &a.parts).filter(|p| p.mat == s.name).map(|p| world::leafage(&p.shape));
        let Some(Some(one)) = all.next() else { continue };
        if !all.all(|l| l == Some(one)) { continue }
        s.leaf = Some(one);
        if one.cut() { s.cut = Some(0.4) }
    }
    // The rooms behind a house's lit windows: a lamp as bright as one is, which lights the room, the
    // curtains light comes through and the street before it; where a dim one was asked for, the walls glow a little themselves.
    if let Some(at) = recipe.assets.iter().find(|a| a.parts.iter().any(|p| p.mat == "Room") && a.parts.iter().any(|p| p.mat == "Curtain")).map(|a| a.span.clone()) {
        let plain = |name: &str| tex::stuff::Stuff { name: name.into(), span: at.clone(), ..Default::default() };
        if !stuffs.iter().any(|s| s.name == "Glass") { stuffs.push(tex::stuff::Stuff { color: Some([0.90, 0.96, 0.93]), rough: Some(0.), glass: 1., ior: Some(1.5), depth: Some(0.), ..plain("Glass") }) }
        if !stuffs.iter().any(|s| s.name == "Lamp") { stuffs.push(tex::stuff::Stuff { glow: Some([1., 0.50, 0.17]), power: Some(260.), ..plain("Lamp") }) }
        let (glow, power) = stuffs.iter().find(|s| s.name == "Lamp").map(|s| (s.glow.or(s.color).unwrap_or([1.; 3]), s.power.unwrap_or(1.))).expect("said above");
        if !stuffs.iter().any(|s| s.name == "Room") { stuffs.push(tex::stuff::Stuff { color: Some([0.15, 0.10, 0.065]), rough: Some(0.9), metal: Some(0.), glow: Some([glow[0], glow[1] * 0.80, glow[2] * 0.62]), power: Some(if power < 30. { power * 0.10 } else { 0.06 }), ..plain("Room") }) }
        if !stuffs.iter().any(|s| s.name == "Curtain") { stuffs.push(tex::stuff::Stuff { color: Some([0.44, 0.27, 0.14]), rough: Some(0.9), metal: Some(0.), through: 0.55, ..plain("Curtain") }) }
    }
    // A street lamp is lit, and its panes let its light out: as thin glass does, not as a lens.
    if let Some(at) = recipe.assets.iter().find(|a| a.parts.iter().any(|p| matches!(world::grown(&p.shape), Some(world::Grown { what: world::Kind::Prop(p), .. }) if p.what == "lamp"))).map(|a| a.span.clone()) {
        let plain = |name: &str| tex::stuff::Stuff { name: name.into(), span: at.clone(), ..Default::default() };
        if !stuffs.iter().any(|s| s.name == "Glass") { stuffs.push(tex::stuff::Stuff { color: Some([0.90, 0.96, 0.93]), rough: Some(0.), glass: 1., ior: Some(1.5), depth: Some(0.), ..plain("Glass") }) }
        if !stuffs.iter().any(|s| s.name == "Lamp") { stuffs.push(tex::stuff::Stuff { glow: Some([1., 0.50, 0.17]), power: Some(260.), ..plain("Lamp") }) }
    }
    // The word of a sign is bent of glass tubes, each a quarter as wide as the stroke of a painted letter: what is said of its light
    // is said of the letters, so the tubes are brighter, and the sign lights its street as much. Bulbs of the same stuff stay as they are.
    let tubes = |p: &recipe::Part| matches!(world::grown(&p.shape), Some(world::Grown { what: world::Kind::Prop(s), part: world::sign::TUBES, .. }) if s.what == "sign");
    let lit: std::collections::BTreeMap<String, recipe::Span> = recipe.assets.iter().flat_map(|a| &a.parts).filter(|p| tubes(p)).map(|p| (p.mat.clone(), p.span.clone())).collect();
    for (name, span) in lit {
        if recipe.assets.iter().any(|a| a.texture.as_ref().is_some_and(|t| t.mats.iter().any(|m| m.0 == name))) { continue }
        let said = stuffs.iter().find(|s| s.name == name).cloned().unwrap_or_else(|| tex::stuff::Stuff { name: name.clone(), span, glow: Some([1., 0.023, 0.045]), power: Some(16.), ..Default::default() });
        if said.glow.is_none() { continue }
        let bright = tex::stuff::Stuff { power: Some(said.power.unwrap_or(1.) * world::sign::BRIGHT), ..said };
        if recipe.assets.iter().flat_map(|a| &a.parts).any(|p| p.mat == name && !tubes(p)) {
            let new = format!("{name}Tube");
            for p in recipe.assets.iter_mut().flat_map(|a| &mut a.parts).filter(|p| p.mat == name) { if tubes(p) { p.mat = new.clone() } }
            stuffs.push(tex::stuff::Stuff { name: new, ..bright });
        } else {
            stuffs.retain(|s| s.name != name);
            stuffs.push(bright);
        }
    }
    // Lit windows of a tower, a castle or a portal, seen from afar, glow themselves; so does the gold in a split trunk.
    for (name, glow, power) in [("Light", [1., 0.62, 0.30], 5.), ("Heart", [1., 0.50, 0.10], 9.)] {
        if stuffs.iter().any(|s| s.name == name) { continue }
        let Some(p) = recipe.assets.iter().flat_map(|a| &a.parts).find(|p| p.mat == name && world::shines(&p.shape)) else { continue };
        let gold = (name == "Heart").then_some(1.);
        stuffs.push(tex::stuff::Stuff { name: name.into(), span: p.span.clone(), glow: Some(glow), power: Some(power), color: gold.map(|_| [0.95, 0.62, 0.20]), metal: gold, rough: gold.map(|_| 0.32), ..Default::default() });
    }
    // So is what a scabbard or the straps of armour are of.
    for f in &recipe.figures {
        let told = |n: &str| f.texture.as_ref().is_some_and(|t| t.mats.iter().any(|m| m.0 == n));
        let own = f.parts.iter().filter_map(|p| Some((&p.part.mat, forge::like(&p.part.shape)?, &p.part.span))).chain(f.plates.iter().filter_map(|p| Some((&p.straps.as_ref()?.mat, "leather", &p.span))));
        for (mat, like, span) in own {
            if told(mat) || stuffs.iter().any(|s| s.name == *mat) || recipe.tiles.iter().any(|t| t.name.ends_with(mat.as_str())) { continue }
            stuffs.extend(tex::stuff::Stuff::like(like).map(|s| tex::stuff::Stuff { name: mat.clone(), span: span.clone(), ..s }));
        }
    }
    // Shoes and gloves bring thread, rubber and buckles that nobody named: painted with the rest, not left as draws of their own.
    for f in recipe.figures.iter_mut().filter(|f| !(f.shoes.is_empty() && f.gloves.is_empty())) {
        let Some(t) = &mut f.texture else { continue };
        for (name, mat) in tex::words::stock() {
            if !t.mats.iter().any(|m| m.0 == name) && !stuffs.iter().any(|s| s.name == name) { t.mats.push((name.into(), mat)) }
        }
    }
    // So does a garment with facings, lace or a sash: each painted by its own name.
    for f in &mut recipe.figures {
        let brought: std::collections::BTreeSet<String> = f.parts.iter().filter(|p| cloth::fall_of(&p.part.shape).is_some()).map(|p| p.part.mat.clone()).collect();
        let outfit = f.parts.iter().any(|p| cloth::outfit(&p.part.shape).iter().any(|o| o.1 == "Brass"));
        for name in brought {
            if stuffs.iter().any(|s| s.name == name) { continue }
            let told = f.texture.as_ref().map_or(&[][..], |t| &t.mats);
            if told.iter().any(|m| m.0 == name) { continue }
            let Some(mat) = tex::words::named(&name, told).or_else(|| (outfit && name == "Brass").then(|| tex::words::paint("brass", &Default::default())).flatten()) else { continue };
            match &mut f.texture {
                Some(t) => t.mats.push((name, mat)),
                None => stuffs.extend(tex::stuff::plainly(&name, &mat).map(|s| tex::stuff::Stuff { name, ..s })),
            }
        }
    }
    // A strap on a painted thing is woven, or a hide, and its thread and rivets are painted too: left bare it is a stiff ribbon of one colour.
    for a in recipe.assets.iter_mut() {
        let Some(t) = &mut a.texture else { continue };
        for p in a.parts.iter().filter(|p| forge::strapped(&p.shape)) {
            if t.mats.iter().any(|m| m.0 == p.mat) || stuffs.iter().any(|s| s.name == p.mat) { continue }
            let Some(m) = forge::like(&p.shape).and_then(|w| tex::words::paint(w, &tex::mats::Look { wear: 0.35, dirt: 0.35, ..Default::default() })) else { continue };
            t.mats.push((p.mat.clone(), m));
        }
    }
    // Glass is glass and velvet has its sheen by the one word that painted it.
    for t in recipe.assets.iter().filter_map(|a| a.texture.as_ref()).chain(recipe.figures.iter().filter_map(|f| f.texture.as_ref())) {
        for (name, m) in &t.mats {
            let Some(like) = m.layers.iter().find_map(|l| l.like.as_deref()) else { continue };
            if stuffs.iter().any(|s| s.name == *name) { continue }
            stuffs.extend(tex::stuff::Stuff::like(like).map(|s| tex::stuff::Stuff { name: name.clone(), span: t.span.clone(), color: None, rough: None, metal: None, ..s }));
        }
    }
    // Light goes under skin wherever it is painted: ears and noses glow against it, and no line of a recipe says so. Not as far
    // as like="skin" has it: the lines of a face are in its picture, and would be washed out.
    let skin = tex::grain::number("skin");
    for t in recipe.assets.iter().filter_map(|a| a.texture.as_ref()).chain(recipe.figures.iter().filter_map(|f| f.texture.as_ref())).filter(|t| t.grain > 0.) {
        for (name, m) in &t.mats {
            if stuffs.iter().any(|s| s.name == *name) || !m.layers.iter().any(|l| l.grain.is_some_and(|g| Some(g.0) == skin)) { continue }
            stuffs.push(tex::stuff::Stuff { name: name.clone(), span: t.span.clone(), color: m.tone(), soft: 0.0025, soft_on: skin, ..Default::default() });
        }
    }
    let covered: Vec<String> = recipe.covers.iter().map(|c| c.name.clone()).filter(|n| !own.contains(n)).collect();
    for a in &mut recipe.assets { a.scenic = a.parts.iter().any(|p| covered.contains(&p.mat) || world::large(&p.shape)) }
    for a in recipe.assets.iter_mut().filter(|a| !a.scenic) {
        for p in &mut a.parts { if let Some(s) = world::modest(&p.shape) { p.shape = s } }
    }
    tex::stuff::settle(&mut recipe, stuffs).map_err(|(at, message)| RecipeError { at, message, fix: None })?;
    for a in &recipe.assets {
        if a.done.is_none() {
            recipe.warnings.push(recipe::Warning { at: a.span.clone(), message: format!("{} was started but never done(), so it is not built", a.name), fix: "end it with .done()".to_string() });
        }
        if let Some(t) = &a.texture {
            let mut mats = build::slots(a);
            mats.extend(t.high.iter().map(|p| p.mat.clone()));
            recipe.warnings.extend(star_tex::unknown(t, &mats, &a.name));
        }
    }
    Ok(recipe)
}

/// What a recipe stopped by an option that has no say is stopped with.
const STOPPED: &str = "an option with no say";

/// The most statements a recipe runs, and the longest it may take, before it is stopped: a loop
/// that never ends would otherwise hold a daemon thread, and the agent's call, for good.
/// `RELAY_ART_EVAL_STEPS` and `RELAY_ART_EVAL_SECS` change them.
pub const EVAL_STEPS: u64 = 50_000_000;
pub const EVAL_SECS: u64 = 60;

/// Counts statements as a recipe runs and stops it past either limit.
struct Limit {
    steps: u64,
    most: u64,
    until: std::time::Instant,
    secs: u64,
}

impl Limit {
    fn new() -> Limit {
        let env = |k: &str, d: u64| std::env::var(k).ok().and_then(|v| v.trim().parse::<u64>().ok()).filter(|n| *n > 0).unwrap_or(d);
        let secs = env("RELAY_ART_EVAL_SECS", EVAL_SECS);
        Limit { steps: 0, most: env("RELAY_ART_EVAL_STEPS", EVAL_STEPS), until: std::time::Instant::now() + std::time::Duration::from_secs(secs), secs }
    }
}

impl<'e> starlark::eval::BeforeStmtFuncDyn<'e> for Limit {
    fn call<'v>(&mut self, span: starlark::codemap::FileSpanRef, _continued: bool, eval: &mut Evaluator<'v, '_, 'e>) -> starlark::Result<()> {
        if unread::any() {
            return Err(starlark::Error::new_other(anyhow::anyhow!("{STOPPED}")));
        }
        if let Ok(s) = starlib::store(eval) {
            let mut ran = s.ran.borrow_mut();
            if ran.len() == unread::BACK { ran.pop_front(); }
            ran.push_back((span.span.begin().get() as usize, span.span.end().get() as usize));
        }
        self.steps += 1;
        if self.steps > self.most {
            return Err(starlark::Error::new_other(anyhow::anyhow!("the recipe ran {} statements without finishing; a loop is too long or never ends (RELAY_ART_EVAL_STEPS raises the limit)", self.most)));
        }
        // The clock is read every 4,096 statements: a read costs more than a statement.
        if self.steps.is_multiple_of(4096) && std::time::Instant::now() > self.until {
            return Err(starlark::Error::new_other(anyhow::anyhow!("the recipe ran for over {} s without finishing; a loop is too long or never ends (RELAY_ART_EVAL_SECS raises the limit)", self.secs)));
        }
        Ok(())
    }
}

fn error(file: &str, e: starlark::Error) -> RecipeError {
    let at = e.span().map(|s| {
        let r = s.resolve_span();
        Span { file: s.filename().to_string(), line: r.begin.line as u32 + 1, col: r.begin.column as u32 + 1 }
    });
    let message = e.without_diagnostic().to_string();
    let message = message.lines().next().unwrap_or("").trim().to_string();
    // The language's own guess is of the nearest letters: `bolt` for `ball`.
    let (instead, there) = words::instead(&message);
    let message = if instead.is_some() || !there.is_empty() { format!("{}{there}", message.split(", did you mean ").next().unwrap_or("")) } else { message };
    let fix = instead.or_else(|| message.split("did you mean ").nth(1).map(|s| format!("use {}", s.trim_end_matches('?'))));
    // A number cannot be taught to give up a field; the other way round is the same.
    let fix = fix.or_else(|| (message.contains("`-`") && message.ends_with("and `field`")).then(|| "write -field + number (or field.invert() for 1 - field)".to_string()));
    RecipeError { at: at.unwrap_or(Span { file: file.to_string(), line: 0, col: 0 }), message, fix }
}
