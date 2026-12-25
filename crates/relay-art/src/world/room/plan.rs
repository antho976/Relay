//! Whole rooms: a tavern, a bedroom, a dungeon cell, a laboratory and an office, laid out on a grid of 2 m from the
//! pieces of this folder, with lights and cameras to look at them from.

use super::shell::{self, THICK};
use super::shop::{Only, Shop};
use super::{paint::Looks, Piece};
use crate::star_room::{looks, plain};
use crate::tex::Rgb;
use relay_mesh::math::D3;
use serde_json::{json, Value};

pub const WHOLE: [&str; 5] = ["tavern", "bedroom", "cell", "laboratory", "office"];

/// One piece and all the places it stands at: x, y, z and its yaw.
pub struct Item { pub name: String, pub piece: Piece, pub looks: Looks, pub at: Vec<[f64; 4]>, pub size: u32 }

pub struct Whole { pub items: Vec<Item>, pub renders: Vec<(String, Value)> }

/// The sides of a room, each run along from its left as one looks at it from inside.
#[derive(Clone, Copy, PartialEq)]
enum Side { N, E, S, W }

struct Plan { w: f64, d: f64, h: f64, seed: u64, style: &'static str, items: Vec<Item>, lights: Vec<Value> }

pub fn usual(kind: &str) -> [f64; 2] { match kind { "tavern" => [8., 6.], "bedroom" => [6., 4.], "cell" => [4., 4.], "laboratory" => [8., 6.], _ => [6., 4.] } }

impl Plan {
    fn new(style: &'static str, size: [f64; 2], seed: u64) -> Plan { Plan { w: size[0], d: size[1], h: 3., seed, style, items: Vec::new(), lights: Vec::new() } }

    /// A place `u` along a side and `out` metres into the room, and the yaw of what stands with its back to it.
    fn by(&self, s: Side, u: f64, out: f64) -> [f64; 4] {
        match s { Side::N => [u, self.d - out, 0., 0.], Side::E => [self.w - out, self.d - u, 0., -90.], Side::S => [self.w - u, out, 0., 180.], Side::W => [out, u, 0., 90.] }
    }

    fn long(&self, s: Side) -> f64 { if matches!(s, Side::N | Side::S) { self.w } else { self.d } }

    fn piece(&self, what: &str, kind: &str) -> Piece { Piece { seed: self.seed + self.items.len() as u64, ..plain(what, kind, self.style) } }

    /// Puts a piece in; what gives light in it lights the room.
    fn put(&mut self, name: &str, p: Piece, at: &[[f64; 4]], size: u32) -> &mut Item {
        self.items.push(Item { name: name.into(), looks: looks(&p), piece: p, at: at.to_vec(), size });
        let i = self.items.len() - 1;
        &mut self.items[i]
    }

    /// A piece with its back on a wall.
    fn stand(&mut self, name: &str, p: Piece, s: Side, u: f64, gap: f64, size: u32) -> &mut Item {
        let deep = p.size[1] / 2.;
        let at = self.by(s, u, deep + gap);
        self.put(name, p, &[at], size)
    }

    /// Something on a wall, `z` up.
    fn hang(&mut self, name: &str, p: Piece, on: &[(Side, f64)], z: f64, size: u32) -> &mut Item {
        let at: Vec<[f64; 4]> = on.iter().map(|(s, u)| { let mut a = self.by(*s, *u, 0.); a[2] = z; a }).collect();
        self.put(name, p, &at, size)
    }

    /// A passage outside the east wall, behind its hole `k`, with a light in it: what is seen through bars.
    fn passage(&mut self, k: usize) {
        let (w, d, h) = (self.w + THICK, self.d, self.h);
        for (i, j) in [k.wrapping_sub(1), k, k + 1].into_iter().filter(|j| *j < 9).enumerate() {
            let y = d - 2. * (j + 1) as f64;
            for (name, at) in [(format!("Wall{}", i % 3 + 1), [w + 2., y + 2., 0., -90.]), (format!("Floor{}", i % 3 + 1), [w, y, 0., 0.]), (format!("Ceiling{}", i % 2 + 1), [w, y, h, 0.])] {
                if let Some(it) = self.items.iter_mut().find(|i| i.name == name) { it.at.push(at) }
            }
        }
        let lamp = self.piece("lamp", "wall");
        self.put("Sconce", lamp, &[[w + 2., d - 2. * k as f64 - 0.35, 1.62, -90.]], 1024);
    }

    /// Walls round it, a floor and a ceiling. `holes`: the side, which 2 m of it, and the door or window there.
    fn shell(&mut self, made: [&str; 3], holes: &[(Side, usize, &str)], tint: Option<Rgb>) {
        let mut solid: Vec<[f64; 4]> = Vec::new();
        for s in [Side::N, Side::E, Side::S, Side::W] {
            for k in 0..(self.long(s) / 2.).round() as usize { if !holes.iter().any(|h| h.0 == s && h.1 == k) { solid.push(self.by(s, 2. * k as f64, 0.)) } }
        }
        let wall = |p: &Plan, kind: &str, hole: &str, seed: u64| Piece { with: vec![made[0].into(), hole.into()], size: [2., THICK, p.h], seed, ..plain("wall", kind, p.style) };
        // Three of them, so that no two alike stand side by side.
        for v in 0..3 {
            let at: Vec<[f64; 4]> = solid.iter().enumerate().filter(|(i, _)| i % 3 == v).map(|(_, a)| *a).collect();
            if at.is_empty() { continue }
            let p = wall(self, "solid", "", self.seed * 7 + v as u64 + 1);
            self.put(&format!("Wall{}", v + 1), p, &at, 2048).looks.color = tint;
        }
        let mut kinds: Vec<&str> = holes.iter().map(|h| h.2).collect();
        kinds.sort_unstable();
        kinds.dedup();
        for of in kinds {
            let door = shell::DOORS.contains(&of);
            let what = if door { "door" } else { "window" };
            let at: Vec<[f64; 4]> = holes.iter().filter(|h| h.2 == of).map(|h| self.by(h.0, 2. * h.1 as f64, 0.)).collect();
            let cap = if door { "Door" } else { "Window" };
            let p = wall(self, what, of, self.seed * 7 + 11);
            self.put(&format!("Wall{cap}"), p, &at, 2048).looks.color = tint;
            let p = Piece { with: vec![of.into()], ..plain(what, of, self.style) };
            self.put(cap, p, &at, 2048);
        }
        let tiles: Vec<[f64; 2]> = (0..(self.w / 2.) as usize).flat_map(|i| (0..(self.d / 2.) as usize).map(move |j| [2. * i as f64, 2. * j as f64])).collect();
        for (what, of, z, cap) in [("floor", made[1], 0., "Floor"), ("ceiling", made[2], self.h, "Ceiling")] {
            let n = if what == "floor" { 3 } else { 2 };
            for v in 0..n {
                let at: Vec<[f64; 4]> = tiles.iter().filter(|t| ((t[0] + t[1] * 2.) / 2.) as usize % n == v).map(|t| [t[0], t[1], z, 0.]).collect();
                if at.is_empty() { continue }
                let p = Piece { with: vec![of.into()], size: [2., 2., 0.12], seed: self.seed * 5 + v as u64, ..plain(what, what, self.style) };
                let it = self.put(&format!("{cap}{}", v + 1), p, &at, 2048);
                if what == "ceiling" { it.looks.color = tint }
            }
        }
        let p = Piece { with: vec![made[0].into()], size: [THICK, THICK, self.h], ..plain("corner", "corner", self.style) };
        let (w, d) = (self.w, self.d);
        self.put("Corner", p, &[[w, d, 0., 0.], [w, 0., 0., -90.], [0., 0., 0., 180.], [0., d, 0., 90.]], 1024).looks.color = tint;
    }

    /// Lights where the lamps and candles of it shine, the strongest first; `flame` and `lamp` times as strong as they are.
    fn lit(&mut self, flame: f64, lamp: f64, most: usize) {
        let mut all: Vec<(f64, Value)> = Vec::new();
        for i in &self.items {
            let mut s = Shop::new(i.piece.seed, 0, Only::All, i.piece.open, 0.);
            s.lit = Some(Vec::new());
            super::fill(&mut s, &i.piece);
            for a in &i.at {
                let x = relay_mesh::math::Xf::at_rot([a[0], a[1], a[2]], [0., 0., a[3]]);
                for (p, watts, fire) in s.lit.iter().flatten() {
                    let q: D3 = super::shop::go(&x, *p).map(|v| (v * 1e3).round() / 1e3);
                    let w = watts * if *fire { flame } else if i.piece.kind == "tank" { 2.2 } else { lamp };
                    let c = if *fire { [1., 0.56, 0.24] } else if i.piece.kind == "tank" { [0.24, 1., 0.62] } else if self.style == "scifi" { [0.86, 0.95, 1.] } else { [1., 0.78, 0.54] };
                    all.push((w, json!({"ball": q, "r": if *fire { if *watts > 20. { 0.10 } else { 0.014 } } else { 0.03 }, "power": (w * 100.).round() / 100., "color": c})));
                }
            }
        }
        all.sort_by(|a, b| b.0.total_cmp(&a.0));
        self.lights.extend(all.into_iter().take(most).map(|l| l.1));
    }

    /// What is seen out of the window `k` along a side.
    fn outside(&mut self, s: Side, k: usize) {
        let v = self.piece("things", "view");
        let a = self.by(s, 2. * k as f64 + 1., -5.5);
        match self.items.iter_mut().find(|i| i.name == "View") { Some(i) => i.at.push(a), None => { self.put("View", v, &[a], 2048); } }
    }

    /// The sun, or the moon: the way to it from a window along a side, `aside` to its right and `high` of 1 out; W/m2.
    fn sun(&mut self, s: Side, aside: f64, high: f64, power: f64, color: Rgb) {
        let (a, b) = (self.by(s, 0., 0.), self.by(s, aside, -1.));
        self.lights.push(json!({"sun": [b[0] - a[0], b[1] - a[1], high], "angle": 0.9, "power": power, "color": color}));
    }

    /// Daylight or moonlight from the open sky, that comes in at a window `k` along a side.
    fn sky(&mut self, s: Side, k: usize, of: &str, power: f64, color: Rgb) {
        let [w, z0, z1] = shell::hole(of);
        // It looks straight into the room: were it tipped, its own plane would draw an edge across wall and ceiling.
        let a = self.by(s, 2. * k as f64 + 1., 0.05);
        let b = self.by(s, 2. * k as f64 + 1., 1.05);
        let z = (z0 + z1) / 2.;
        self.lights.push(json!({"area": [a[0], a[1], z], "to": [b[0], b[1], z], "size": [w, z1 - z0], "power": power, "color": color, "seen": false}));
    }

    fn done(self, renders: Vec<(&str, Value)>, all: Value) -> Whole {
        let lights = self.lights;
        let renders = renders.into_iter().map(|(n, own)| {
            let mut m = all.as_object().cloned().unwrap_or_default();
            m.insert("lights".into(), json!(lights));
            for (k, v) in own.as_object().into_iter().flatten() { m.insert(k.clone(), v.clone()); }
            (n.to_string(), Value::Object(m))
        }).collect();
        Whole { items: self.items, renders }
    }
}

fn cam(from: D3, to: D3, lens: f64) -> Value { json!({"camera": {"from": from, "to": to, "lens": lens}}) }

pub fn whole(kind: &str, size: [f64; 2], seed: u64) -> Whole {
    let [w, d] = size;
    let night = json!({"top": "#0b1424", "horizon": "#1f3350", "ground": "#0a0c10", "power": 0.6});
    // The ground gives hardly any of it back, or it would light the ceilings from below.
    let day = json!({"top": "#7fa6d8", "horizon": "#dfe9f2", "ground": "#2c2c26", "power": 2.2});
    match kind {
        "tavern" => {
            let mut p = Plan::new("medieval", size, seed);
            p.shell(["timber", "flagstone", "beams"], &[(Side::W, 1, "leaded"), (Side::S, 0, "plank"), (Side::E, 0, "leaded")], None);
            let hearth = Piece { with: vec!["stove".into(), "stove".into()], size: super::cook::size(&["stove".into(), "stove".into()], "medieval"), fill: 0.6, ..plain("kitchen", "run", "medieval") };
            p.stand("Hearth", hearth, Side::N, 2.6, 0., 2048);
            let table = p.piece("table", "dining");
            let bench = p.piece("seat", "bench");
            let bl = 0.86 / 2. + bench.size[1] / 2. + 0.02;
            let (tx, ty) = (w - 2.5, d - 2.95);
            p.put("Table", table.clone(), &[[tx, ty, 0., 0.], [2.4, 1.75, 0., 4.]], 2048);
            p.put("Bench", bench, &[[tx, ty - bl, 0., 0.], [tx + 0.05, ty + bl, 0., 180.], [2.4, 1.75 - bl, 0., 6.], [2.35, 1.75 + bl, 0., 183.]], 2048);
            let th = table.size[2];
            let supper = Piece { n: 4, size: [1.75, 0.56, 0.30], ..p.piece("things", "supper") };
            p.put("Supper", supper, &[[tx, ty, th, 0.], [2.4, 1.75, th, 184.]], 2048);
            let round = p.piece("table", "round");
            let rh = round.size[2];
            p.put("RoundTable", round, &[[w - 1.5, 1.15, 0., 20.]], 2048);
            let stool = p.piece("seat", "stool");
            p.put("Stool", stool, &[[w - 2.32, 1.05, 0., 80.], [w - 1.25, 0.38, 0., 200.], [w - 0.62, 1.35, 0., -60.]], 1024);
            let two = Piece { n: 2, size: [0.62, 0.50, 0.30], ..p.piece("things", "supper") };
            p.put("Supper2", two, &[[w - 1.5, 1.15, rh, 30.]], 1024);
            // The bar: a cask on it, more of them behind, and what there is written up.
            let bar = p.piece("table", "counter");
            let (bx, by, bz) = (w - 2.05, d - 1.42, bar.size[2]);
            p.put("Bar", bar, &[[bx, by, 0., 0.]], 2048);
            let cask = Piece { n: 1, size: [0.42, 0.50, 0.46], ..p.piece("things", "casks") };
            p.put("Cask", cask, &[[bx + 0.72, by + 0.02, bz, 0.]], 1024);
            let heap = p.piece("things", "casks");
            let hd = heap.size[1];
            p.put("Casks", heap, &[[w - 0.75, d - hd / 2. - 0.06, 0., 0.]], 2048);
            let full = Piece { n: 5, size: [0.62, 0.20, 0.30], ..p.piece("things", "bottles") };
            p.put("Flasks", full, &[[bx - 0.72, by + 0.10, bz, 0.]], 1024);
            let menu = p.piece("things", "menu");
            // It hangs before the timbers, which stand out from the plaster.
            for x in &mut p.hang("Menu", menu, &[(Side::E, 3.0)], 1.28, 1024).at { x[0] -= 0.036 }
            let shelf = p.piece("shelf", "wall");
            let sh = shelf.size;
            let top = 1.72 + sh[2] * 0.45 + 0.036;
            p.hang("Shelf", Piece { fill: 0., ..shelf }, &[(Side::N, 4.75), (Side::N, 6.05)], 1.72, 1024);
            let bottles = Piece { size: [sh[0] * 0.86, 0.18, 0.30], ..p.piece("things", "bottles") };
            let on = [4.75, 6.05].map(|u| { let a = p.by(Side::N, u, sh[1] * 0.55); [a[0], a[1], top, 0.] });
            p.put("Bottles", bottles, &on, 1024);
            let barrel = p.piece("things", "barrel");
            p.put("Barrel", barrel, &[[0.45, d - 0.48, 0., 140.]], 1024);
            let chest = p.piece("cupboard", "chest");
            p.stand("Chest", chest, Side::W, 3.9 + 0.75, 0.03, 1024);
            let rug = p.piece("rug", "hide");
            p.put("Hide", rug, &[[2.6, d - 1.75, 0.004, 12.]], 2048);
            let chair = p.piece("seat", "armchair");
            p.put("Armchair", chair, &[[1.35, d - 1.75, 0., 118.]], 2048);
            let lamp = p.piece("lamp", "ceiling");
            let lh = lamp.size[2];
            p.put("Chandelier", lamp, &[[tx - 0.15, ty - 0.05, p.h - 0.30 - lh, 20.], [2.45, 1.75, p.h - 0.30 - lh, 50.]], 1024);
            let wall = p.piece("lamp", "wall");
            p.hang("Sconce", wall, &[(Side::S, w - 4.4), (Side::N, 3.95), (Side::E, 3.75)], 1.62, 1024);
            let banner = p.piece("things", "banner");
            p.hang("Banner", banner, &[(Side::E, 4.0 + 0.55)], 0.98, 1024);
            let straw = p.piece("things", "straw");
            p.put("Straw", straw, &[[1.2, d - 0.9, 0., 0.]], 512);
            p.lit(1.5, 1., 14);
            for (s, k) in [(Side::W, 1), (Side::E, 0)] { p.outside(s, k) }
            p.sky(Side::W, 1, "leaded", 40., [0.42, 0.60, 1.]);
            p.sky(Side::E, 0, "leaded", 30., [0.42, 0.60, 1.]);
            let all = json!({"background": "env", "env": night, "tone": "agx", "exposure": 0.5, "bloom": 0.35, "size": [1600, 1000]});
            p.done(vec![
                ("Tavern", cam([0.55, 0.45, 1.62], [w * 0.60, d * 0.72, 1.02], 19.)),
                ("Tavern_Other", cam([w - 0.40, d - 1.95, 1.60], [w * 0.30, d * 0.18, 1.00], 19.)),
                ("Tavern_Hearth", { let mut m = cam([4.5, d - 3.3, 1.45], [2.2, d - 0.3, 0.95], 27.); m["exposure"] = json!(-0.45); m }),
                ("Tavern_Table", cam([tx - 1.5, ty - 1.35, 1.35], [tx + 0.1, ty, 0.80], 32.)),
            ], all)
        }
        "bedroom" => {
            let mut p = Plan::new("modern", size, seed);
            p.shell(["panelled", "planks", "plaster"], &[(Side::E, 0, "casement"), (Side::S, 0, "flush")], Some([0.36, 0.40, 0.37]));
            let bed = p.piece("bed", "double");
            let bw = bed.size[0];
            // The middle of a field between the mouldings of the wall.
            let c = (w / 2. - 0.4).floor() + 0.5;
            p.stand("Bed", bed, Side::N, c, 0.03, 2048);
            let side = p.piece("table", "side");
            let (sd, sh) = (side.size[1], side.size[2]);
            let near = [c - bw / 2. - 0.36, c + bw / 2. + 0.36];
            p.put("Nightstand", side, &near.map(|x| [x, d - sd / 2. - 0.03, 0., 0.]), 1024);
            let lamp = p.piece("lamp", "table");
            p.put("Lamp", lamp, &near.map(|x| [x, d - sd / 2. - 0.02, sh, 0.]), 1024);
            let rug = Piece { size: [2.9, 2.0, 0.014], ..p.piece("rug", "woven") };
            p.put("Rug", rug, &[[c, d - 1.95, 0., 0.]], 2048);
            let robe = p.piece("cupboard", "wardrobe");
            p.stand("Wardrobe", robe, Side::W, d - 1.15, 0.02, 2048);
            let chair = p.piece("seat", "armchair");
            p.put("Armchair", chair, &[[w - 0.85, 1.05, 0., -40. - 90.]], 2048);
            let stand = p.piece("lamp", "floor");
            p.put("FloorLamp", stand, &[[w - 0.38, 0.38, 0., 30.]], 1024);
            let chest = p.piece("cupboard", "drawers");
            let ch = chest.size;
            p.stand("Drawers", chest, Side::W, 0.95, 0.02, 2048);
            let plant = p.piece("things", "plant");
            p.put("Plant", plant, &[[w - 0.45, d - 0.42, 0., 0.]], 1024);
            let pic = Piece { size: [0.60, 0.04, 0.50], seed: 1, ..p.piece("things", "picture") };
            p.hang("Picture", pic, &[(Side::N, c)], 1.66, 1024);
            // The long wall over against it: a bench, a picture and a shelf, each in a field of its own.
            let seat = Piece { size: [1.30, 0.40, 0.46], ..p.piece("seat", "bench") };
            p.stand("Bench", seat, Side::S, w - 2.0, 0.04, 1024);
            let two = Piece { size: [0.50, 0.04, 0.62], seed: 7, ..p.piece("things", "picture") };
            p.hang("Print", two, &[(Side::S, w - 2.5)], 1.36, 1024);
            let books = Piece { size: [0.54, 0.17, 0.36], fill: 0.62, seed: 3, ..p.piece("shelf", "wall") };
            p.hang("Shelf", books, &[(Side::S, w - 1.5)], 1.42, 1024);
            let by = p.piece("things", "bedside");
            p.put("Bedside", by, &[[near[1] + 0.02, d - sd / 2. - 0.16, sh, -14.]], 1024);
            let pair = p.piece("things", "slippers");
            p.put("Slippers", pair, &[[near[0] - 0.10, d - 1.15, 0., 208.]], 1024);
            let drape = p.piece("things", "curtain");
            p.hang("Curtain", drape, &[(Side::E, 1.0)], 0., 2048);
            let book = Piece { n: 2, size: [0.42, 0.34, 0.12], ..p.piece("things", "papers") };
            let a = p.by(Side::W, 0.95, ch[1] / 2. + 0.02);
            p.put("Papers", book, &[[a[0], a[1], ch[2], 78.]], 1024);
            p.lit(1., 0.55, 6);
            p.outside(Side::E, 0);
            p.sun(Side::E, -0.30, 0.78, 26., [1., 0.88, 0.70]);
            p.sky(Side::E, 0, "casement", 110., [0.86, 0.93, 1.]);
            let all = json!({"background": "env", "env": day, "tone": "agx", "exposure": 0.45, "bloom": 0.22, "size": [1600, 1000]});
            p.done(vec![
                ("Bedroom", cam([0.75, 0.35, 1.50], [w * 0.56, d * 0.80, 0.86], 20.)),
                ("Bedroom_Other", cam([w - 0.5, d - 0.5, 1.55], [w * 0.26, d * 0.16, 0.95], 19.)),
                ("Bedroom_Bed", cam([c - 1.9, d - 2.7, 1.35], [c + 0.1, d - 0.7, 0.68], 32.)),
                ("Bedroom_Window", cam([c - 0.6, 0.6, 1.40], [w - 0.4, d * 0.52, 0.95], 26.)),
            ], all)
        }
        "cell" => {
            let mut p = Plan::new("medieval", size, seed);
            p.shell(["stone", "flagstone", "stone"], &[(Side::N, 0, "barred"), (Side::E, 1, "bars")], None);
            p.passage(1);
            let bed = Piece { fill: 1., age: 0.95, ..p.piece("bed", "pallet") };
            let bd = bed.size[0] / 2.;
            p.put("Pallet", bed, &[[bd + 0.06, d - 1.15, 0., 0.]], 2048);
            let bucket = p.piece("things", "bucket");
            p.put("Bucket", bucket, &[[1.45, d - 0.36, 0., 40.]], 1024);
            let chains = p.piece("things", "chains");
            p.hang("Chains", chains, &[(Side::N, w - 1.15), (Side::W, 1.0)], 0.98, 1024);
            let stool = p.piece("seat", "stool");
            p.put("Stool", stool, &[[w - 1.35, d - 1.35, 0., 20.]], 1024);
            let straw = Piece { size: [2.2, 2.0, 0.05], ..p.piece("things", "straw") };
            p.put("Straw", straw, &[[1.35, d - 1.5, 0., 0.]], 512);
            // More of it has drifted into the corners.
            let drift = Piece { size: [1.0, 0.8, 0.11], ..p.piece("things", "straw") };
            p.put("Drift", drift, &[[0.55, 0.45, 0., 0.], [w - 0.6, d - 0.45, 0., 70.]], 512);
            let lantern = p.piece("lamp", "lantern");
            p.put("Lantern", lantern, &[[w - 1.35, d - 1.35, 0.46, 70.]], 1024);
            p.lit(6., 1., 6);
            p.outside(Side::N, 0);
            p.sun(Side::N, 0.55, 0.62, 5., [0.62, 0.76, 1.]);
            p.sky(Side::N, 0, "barred", 22., [0.60, 0.74, 1.]);
            let all = json!({"background": "env", "env": night, "tone": "agx", "exposure": 0.8, "bloom": 0.35, "size": [1600, 1000]});
            p.done(vec![
                ("Cell", cam([w - 0.35, 0.40, 1.55], [w * 0.36, d * 0.78, 0.92], 19.)),
                ("Cell_Bed", cam([2.3, d - 2.6, 1.15], [0.55, d - 0.9, 0.42], 28.)),
                ("Cell_Door", cam([0.8, d - 0.9, 1.45], [w - 0.1, 1.0, 1.00], 24.)),
            ], all)
        }
        "laboratory" => {
            let mut p = Plan::new("scifi", size, seed);
            p.shell(["panel", "deck", "deck"], &[(Side::W, 1, "slide"), (Side::E, 1, "slit")], None);
            let desk = p.piece("desk", "work");
            let (dw, dd) = (desk.size[0], desk.size[1]);
            let us = [1.4, 1.4 + dw + 0.25];
            p.put("Desk", desk, &us.map(|u| p_by(d, u, dd)), 2048);
            let chair = p.piece("seat", "office");
            p.put("Chair", chair, &[[us[0] - 0.1, d - 1.30, 0., 165.], [us[1] + 0.1, d - 1.40, 0., 205.]], 2048);
            let tank = p.piece("things", "tank");
            p.put("Tank", tank, &[[w - 1.15, d - 1.15, 0., -45.]], 2048);
            let bench = Piece { size: [2.4, 0.86, 0.92], ..p.piece("table", "counter") };
            let bh = bench.size[2];
            p.put("Bench", bench, &[[w / 2. + 0.3, d / 2. - 0.35, 0., 0.]], 2048);
            let glass = p.piece("things", "glassware");
            p.put("Glassware", glass, &[[w / 2. - 0.25, d / 2. - 0.38, bh, 0.]], 1024);
            let locker = p.piece("cupboard", "locker");
            let ld = locker.size;
            let at: Vec<[f64; 4]> = (0..2).map(|k| p.by(Side::S, 2.35 + (ld[0] + 0.02) * k as f64, ld[1] / 2. + 0.06)).collect();
            p.put("Locker", locker, &at, 2048);
            let rack = p.piece("shelf", "rack");
            p.stand("Rack", rack, Side::E, d - 1.1, 0.06, 2048);
            let stool = p.piece("seat", "stool");
            p.put("Stool", stool, &[[w / 2. - 0.2, d / 2. - 1.15, 0., 10.], [w / 2. + 1.05, d / 2. + 0.42, 0., 190.]], 1024);
            p.outside(Side::E, 1);
            let boxes = p.piece("cupboard", "chest");
            p.stand("Case", boxes, Side::W, 5.15, 0.10, 2048);
            let read = p.piece("things", "monitor");
            p.put("Readout", read, &[[w / 2. + 0.86, d / 2. - 0.30, bh, -12.]], 1024);
            p.lit(1., 0.26, 14);
            let all = json!({"background": "env", "env": night, "tone": "agx", "exposure": 0.45, "bloom": 0.50, "size": [1600, 1000]});
            p.done(vec![
                ("Laboratory", cam([0.50, 0.45, 1.62], [w * 0.66, d * 0.76, 1.05], 19.)),
                ("Laboratory_Other", cam([w - 2.8, d - 0.55, 1.62], [w * 0.275, 0.8, 1.00], 19.)),
                ("Laboratory_Bench", cam([w / 2. - 1.3, d / 2. - 1.6, 1.50], [w / 2. + 0.35, d / 2. - 0.3, 0.98], 30.)),
                ("Laboratory_Tank", cam([w - 3.4, d - 2.9, 1.45], [w - 1.0, d - 0.9, 1.05], 27.)),
            ], all)
        }
        _ => {
            let mut p = Plan::new("worn", size, seed);
            p.shell(["brick", "planks", "plaster"], &[(Side::N, 1, "sash"), (Side::E, 1, "glazed"), (Side::N, 0, "sash")], None);
            let desk = p.piece("desk", "work");
            let dh = desk.size[2];
            let (x, y) = (w / 2. - 0.1, d - 1.95);
            p.put("Desk", desk, &[[x, y, 0., 180.]], 2048);
            let chair = p.piece("seat", "office");
            p.put("Chair", chair, &[[x + 0.05, y + 0.72, 0., 12.]], 2048);
            let visit = p.piece("seat", "chair");
            p.put("Visitor", visit, &[[x - 0.5, y - 0.95, 0., 200.], [w - 1.9, 0.45, 0., 170.]], 1024);
            let papers = Piece { size: [0.80, 0.50, 0.12], ..p.piece("things", "papers") };
            p.put("Papers", papers, &[[x + 0.27, y + 0.04, dh, 176.]], 1024);
            let lamp = p.piece("lamp", "table");
            p.put("DeskLamp", lamp, &[[x + 0.60, y - 0.20, dh, 200.]], 1024);
            let screen = p.piece("things", "monitor");
            p.put("Computer", screen, &[[x - 0.31, y + 0.02, dh, 191.]], 1024);
            let case = p.piece("shelf", "bookcase");
            p.stand("Bookcase", case, Side::W, d - 0.75, 0.03, 2048);
            let files = p.piece("cupboard", "drawers");
            p.stand("Drawers", files, Side::N, w - 0.75, 0.04, 1024);
            let sofa = Piece { n: 2, size: [1.55, 0.88, 0.82], ..p.piece("seat", "sofa") };
            p.stand("Sofa", sofa, Side::W, 1.15, 0.06, 2048);
            let rug = p.piece("rug", "woven");
            p.put("Rug", rug, &[[x - 0.2, y - 0.7, 0., 3.]], 2048);
            let drape = Piece { size: [1.75, 0.15, 2.50], ..p.piece("things", "curtain") };
            p.hang("Curtain", drape, &[(Side::N, 1.0), (Side::N, 3.0)], 0., 2048);
            let hang = p.piece("lamp", "ceiling");
            p.put("CeilingLamp", hang, &[[x, y - 0.6, p.h, 0.]], 1024);
            let pic = Piece { size: [0.80, 0.04, 0.60], seed: 1, ..p.piece("things", "picture") };
            p.hang("Picture", pic, &[(Side::W, 1.15)], 1.42, 1024);
            p.lit(1., 0.7, 8);
            for k in 0..2 { p.outside(Side::N, k); p.sky(Side::N, k, "sash", 60., [0.90, 0.90, 1.]) }
            p.sun(Side::N, -0.40, 0.62, 20., [1., 0.72, 0.42]);
            let all = json!({"background": "env", "env": {"top": "#8f9bb0", "horizon": "#ffd9a8", "ground": "#2a241c", "power": 1.1}, "tone": "agx", "exposure": 0.5, "bloom": 0.30, "size": [1600, 1000]});
            p.done(vec![
                ("Office", cam([w - 0.40, 0.35, 1.60], [w * 0.36, d * 0.78, 0.94], 20.)),
                ("Office_Other", cam([0.75, d - 0.45, 1.55], [w * 0.78, d * 0.16, 1.00], 20.)),
                ("Office_Desk", { let mut m = cam([x + 0.95, y + 1.35, 1.55], [x - 0.02, y - 0.05, 0.86], 27.); m["exposure"] = json!(-0.75); m }),
                ("Office_Sofa", cam([3.1, 0.55, 1.35], [0.4, 1.55, 0.66], 26.)),
            ], all)
        }
    }
}

/// Along the north wall, as [`Plan::by`] has it, before the plan is lent out.
fn p_by(d: f64, u: f64, deep: f64) -> [f64; 4] { [u, d - deep / 2. - 0.05, 0., 0.] }
