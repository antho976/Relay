//! Smoke, fire and blasts for a game (docs/ART.md, "Effects"): a real simulation drawn as a sheet of
//! frames, lit by itself or by the game, with how it moves between frames and what an engine needs to
//! know of it beside it.

pub(crate) mod sheet;

use crate::fluid::plume::{Plume, KINDS};
use crate::render::ask::Opts;
use crate::service::{fail, inside, write_atomic, Service};
use relay_mesh::math::V3;
use serde_json::{json, Value};
use std::path::Path;

/// What a sheet is asked for with.
#[derive(Debug, Clone, PartialEq)]
pub struct Ask {
    pub kind: String,
    /// The whole sheet's longer side in pixels.
    pub size: u32,
    pub frames: u32,
    pub cols: Option<u32>,
    pub fps: f32,
    pub looped: bool,
    pub color: V3,
    /// What burns: its middle, and its cooler edge.
    pub fire: [V3; 2],
    pub glow: f32,
    pub thick: f32,
    pub wind: f32,
    pub seed: u32,
    /// How many steps of the air a frame is.
    pub pace: f32,
    pub sixway: bool,
    pub vectors: bool,
    pub normal: bool,
    /// Also as a film to look at, over a dark ground.
    pub video: bool,
    pub out: String,
}

const TOP: &[&str] = &["kind", "size", "frames", "cols", "fps", "loop", "color", "fire", "glow", "thick", "wind", "seed", "speed", "sixway", "vectors", "normal", "out", "video"];

/// What a kind is when nothing more is said: its colour, and how fast it goes by.
pub(crate) struct Usual {
    pub color: V3,
    pub fire: [V3; 2],
    pub pace: f32,
    pub looped: bool,
    pub thick: f32,
    pub glow: f32,
    /// What of its box it is ever seen in: how far to a side, up and down from its source.
    pub fills: [f32; 3],
}

pub(crate) fn usual(kind: &str) -> Usual {
    let flame = [[1., 0.62, 0.16], [1., 0.13, 0.012]];
    let u = |color: V3, pace: f32, looped: bool, thick: f32, glow: f32| Usual { color, fire: flame, pace, looped, thick, glow, fills: [0.28, 1.01, 0.05] };
    match kind {
        "incense" => u([0.86, 0.87, 0.9], 2., true, 1., 0.),
        "steam" => u([0.95; 3], 1.5, true, 0.8, 0.),
        "chimney" => u([0.34, 0.33, 0.33], 2., true, 1.5, 0.),
        "dust" => Usual { fills: [0.54, 0.46, 0.1], ..u([0.62, 0.52, 0.4], 1.2, false, 0.8, 0.) },
        "fire" => Usual { fills: [0.22, 1.0, 0.09], ..u([0.09, 0.08, 0.08], 1.6, true, 0.7, 7.) },
        "torch" => Usual { fills: [0.16, 0.92, 0.04], ..u([0.09, 0.08, 0.08], 1.6, true, 0.6, 6.) },
        "explosion" | "blast" => Usual { fills: if kind == "blast" { [0.48, 1.0, 0.068] } else { [0.69, 1.0, 0.54] }, fire: [[1., 0.55, 0.2], [0.95, 0.2, 0.025]], ..u([0.17, 0.15, 0.14], 1.5, false, 1.6, 2.) },
        "magic" => Usual { fire: [[0.35, 0.75, 1.], [0.12, 0.1, 1.]], ..u([0.1, 0.1, 0.16], 2., true, 0.4, 4.) },
        _ => u([0.62, 0.62, 0.64], 2., true, 1.2, 0.),
    }
}

impl Ask {
    pub fn read(v: &Value) -> Result<Ask, String> {
        let o = Opts::of(v, "effect", TOP)?;
        let kind = o.text("kind")?.unwrap_or("smoke").to_string();
        if Plume::named(&kind).is_none() {
            return Err(match crate::starlib::nearest(&kind, KINDS) {
                Some(n) => format!("no effect named {kind:?}; did you mean {n:?}?"),
                None => format!("no effect named {kind:?}; there are {}", KINDS.join(", ")),
            });
        }
        let u = usual(&kind);
        let two = |k: &str, or: u32, lo: u32, hi: u32| -> Result<u32, String> {
            let n = o.part(k, or as f32, lo as f32, hi as f32)? as u32;
            if n.is_power_of_two() { Ok(n) } else { Err(format!("effect `{k}` is a power of two from {lo} to {hi}, as a graphics card wants it; {} is the nearest to {n}", n.next_power_of_two().min(hi))) }
        };
        let frames = o.part("frames", 64., 1., 256.)? as u32;
        let cols = o.get("cols").map(|_| o.part("cols", 8., 1., 256.)).transpose()?.map(|c| c as u32);
        if cols.is_some_and(|c| !c.is_power_of_two()) {
            return Err("effect `cols` is a power of two (4, 8, 16), so that a frame is a whole number of pixels".into());
        }
        let fire = match o.get("fire") {
            None => u.fire,
            Some(Value::Array(a)) if a.len() == 2 && !a[0].is_number() => [crate::render::ask::color(&a[0], "effect `fire`")?, crate::render::ask::color(&a[1], "effect `fire`")?],
            // One colour: its edge is darker and further from white.
            Some(c) => { let c = crate::render::ask::color(c, "effect `fire` (one colour, or [hot, cool])")?; [c, c.map(|x| x * x * 0.6)] }
        };
        let out = match o.text("out")? {
            None => format!(".relay-art/effects/T_{}.png", kind[..1].to_uppercase() + &kind[1..]),
            Some(p) if p.ends_with(".png") => p.to_string(),
            Some(p) => return Err(format!("effect `out` is a .png inside the worktree, not {p:?}: the other pictures and the .json go beside it")),
        };
        Ok(Ask {
            size: two("size", 2048, 128, 8192)?, frames, cols, fps: o.part("fps", 30., 1., 120.)?, looped: o.flag("loop", u.looped)?,
            color: o.color("color")?.unwrap_or(u.color), fire, glow: o.part("glow", u.glow, 0., 100.)?, thick: o.part("thick", 1., 0.05, 10.)? * u.thick, wind: o.part("wind", 0., -1., 1.)?, seed: o.part("seed", 1., 0., 1e6)? as u32,
            pace: o.part("speed", 1., 0.1, 4.)? * u.pace, sixway: o.flag("sixway", true)?, vectors: o.flag("vectors", true)?, normal: o.flag("normal", false)?, video: o.flag("video", false)?, kind, out,
        })
    }

    /// What makes it, for frames so many pixels high.
    pub fn plume(&self, high: usize) -> Plume {
        let p = Plume::named(&self.kind).expect("looked up when it was read");
        // Places no finer than its pixels show, and points for those; a frame looks through all of it,
        // so it takes fewer than smoke that is walked round.
        let fine = high.div_ceil(p.n[2]).clamp(1, p.fine);
        let points = p.points * (fine * fine) / (p.fine * p.fine) / 2;
        Plume { wind: [self.wind * 0.35, 0., 0.], seed: self.seed, fine, points, ..p }
    }
}

impl Service {
    /// `effect`: a sheet of frames and what goes with it.
    pub(crate) fn op_effect(&self, root: &Path, req: &Value) -> Result<Value, Value> {
        let mut own = req.as_object().cloned().unwrap_or_default();
        for k in ["op", "root", "id", "write_roots", "fresh"] {
            own.remove(k);
        }
        let start = std::time::Instant::now();
        let ask = Ask::read(&Value::Object(own)).map_err(fail)?;
        inside(root, &ask.out)?;
        let made = sheet::draw(&ask).map_err(fail)?;
        let stem = ask.out.trim_end_matches(".png").to_string();
        let name = Path::new(&stem).file_name().and_then(|n| n.to_str()).unwrap_or("effect").to_string();
        let mut files: Vec<(String, Vec<u8>)> = made.pictures.iter().map(|(end, b)| (format!("{stem}{end}.png"), b.clone())).collect();
        let mut j = made.told.clone();
        j["images"] = made.pictures.iter().map(|(end, _)| (match *end { "" => "color", "_6P" => "light_positive", "_6N" => "light_negative", "_MV" => "motion", _ => "normal" }.to_string(), json!(format!("{name}{end}.png")))).collect::<serde_json::Map<_, _>>().into();
        files.push((format!("{stem}.json"), serde_json::to_string_pretty(&j).unwrap_or_default().into_bytes()));
        let mut film = Value::Null;
        if let Some((frames, size)) = &made.film {
            let room = inside(root, &stem)?.parent().map(Path::to_path_buf).unwrap_or_else(|| root.to_path_buf());
            std::fs::create_dir_all(&room).map_err(|e| fail(format!("{}: {e}", room.display())))?;
            let e = crate::video::encode(&crate::video::Film { frames, size: *size, fps: ask.fps }, false, &room);
            let to = if e.end == ".png" { format!("{stem}.film.png") } else { format!("{stem}{}", e.end) };
            film = json!({"path": to, "note": e.note});
            files.push((to, e.bytes));
        }
        let see = format!(".relay-art/views/{name}.effect.png");
        files.push((see.clone(), made.preview));
        for (p, b) in &files {
            write_atomic(&inside(root, p)?, b).map_err(|e| fail(format!("{p}: {e}")))?;
        }
        let mut v = json!({"ok": true, "kind": ask.kind, "path": ask.out, "files": files[1..files.len() - 1].iter().map(|f| f.0.clone()).collect::<Vec<_>>(), "preview": see, "ms": (start.elapsed().as_secs_f32() * 1e3).round()});
        for (k, x) in made.told.as_object().into_iter().flatten().filter(|(k, _)| !matches!(k.as_str(), "unreal" | "godot")) {
            v[k] = x.clone();
        }
        if !film.is_null() {
            v["video"] = film["path"].clone();
            if let Some(n) = film["note"].as_str() {
                v["note"] = json!(n);
            }
        }
        Ok(v)
    }
}
