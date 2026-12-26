//! Paint that knows a beast: a coat that lies the way its hair grows (`rig/beast/coat.rs`), by
//! locks and by strands, with a kind's own pattern on it; scales that follow the body and grow
//! small round the joints; nose, lips, pads, lids and eyes where the body has them.

use super::field::{Batch, Field, Kind, Pattern, Scene};
use super::mats::hex;
use super::{noise, Layer, Mat, Paint, Rgb};
use crate::rig::beast::build::BeastRecipe;
use crate::rig::beast::coat::Hide;
use crate::rig::beast::kinds::Foot;
use crate::rig::beast::nap::Nap;
use crate::rig::beast::strewn::{self, Strewn};
use relay_mesh::math::{dot, V3};
use serde::Serialize;
use std::sync::Arc;

/// A beast to be painted: told by its recipe, with what was measured off it.
#[derive(Clone, Serialize)]
pub struct Beast {
    of: Arc<BeastRecipe>,
    #[serde(skip)]
    hide: Arc<Hide>,
}

impl PartialEq for Beast {
    fn eq(&self, o: &Beast) -> bool {
        self.of == o.of
    }
}

impl std::fmt::Debug for Beast {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Beast({})", self.of.kind)
    }
}

/// The row of the hair that is baked into the skin.
pub const NAP: u8 = 7;

/// How long a lock is in its own widths.
const LONG: f32 = 3.2;

impl Beast {
    pub fn new(r: &BeastRecipe) -> Result<Beast, String> {
        Ok(Beast { hide: Arc::new(Hide::new(r)?), of: Arc::new(BeastRecipe { shapes: Vec::new(), strands: false, ..r.clone() }) })
    }

    /// The locks (row 2) or the scales (row 3) on these triangles of its finished mesh.
    pub fn strew(&self, row: u8, at: &[V3], tris: &[[u32; 3]]) -> Strewn {
        let h = &*self.hide;
        let lie = |p: V3, n: V3| h.lie(p.map(|x| x / h.size), n).0;
        if row == 3 { return Strewn::over(at, tris, &|_| true, &|p, n| (h.scale(p), lie(p, n)), 1.6, self.of.seed) }
        Strewn::over(at, tris, &|_| true, &|p, n| { let x = h.hair(p, n); ((x.long * 0.30).clamp(0.0085 * h.size, 0.034 * h.size), x.way) }, LONG, self.of.seed).as_locks(LONG)
    }
}

impl Beast {
    /// The hair of its coat on these triangles, for a picture whose pixels are so many metres wide on each.
    pub fn nap(&self, at: &[V3], tris: &[[u32; 3]], px: &[f32]) -> Nap {
        let h = &*self.hide;
        // A larger beast's hair is no thicker, but is seen from further off.
        Nap::over(at, tris, &|p, n| { let x = h.hair(p, n); (x.way, x.long) }, px, 0.00055 * h.size.clamp(0.25, 2.5).sqrt(), self.of.seed)
    }
}

/// What of a beast, as a number at each place.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum HideIs {
    /// -1 under it to 1 on top; a leg's inner side to its outer.
    Over,
    /// 0 at the elbow or stifle, 1 at the wrist or hock, 2 at the knuckle, 3 at the toes; -1 on the body.
    Down,
    /// 0 to 1 along the tail; -1 on the body.
    Tail,
    /// Heights at the withers from the nose on, over the back, down the legs and the tail.
    Along,
    /// 1 on the head, 0 from the neck's middle on.
    Head,
    /// How thick the coat stands, in heights at the withers.
    Thick,
    /// 1 in the furrow between two toes.
    Toes,
    /// Along the head: 0 the back of the skull, 1 the nose; -9 off it. Over its line, and out from its middle.
    Ahead,
    High,
    Out,
    /// 0 a lock's root, 1 its tip, where it lies on top; strands in it; its own number.
    Lock,
    Strand,
    Own,
    /// The baked hair on top: how high it lies, how far along it that is, its own number.
    Nap,
    Grown,
    Hair,
    /// A scale: 0 between two, 1 at its top; its own number.
    Scale,
    Each,
    /// 1 on the bare skin of the nose, the lips' edge, in an ear, on the pads under a foot.
    Nose,
    Lips,
    Ear,
    Pad,
    /// Metres from the edge of the lids.
    Lid,
    /// How far round the eyeball from its front, in radians, and metres outside the pupil in the same.
    Iris,
    Pupil,
}

fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

impl HideIs {
    /// Which row of numbers it is in, and where in that.
    fn row(self) -> (u8, usize) {
        match self {
            HideIs::Over => (0, 0), HideIs::Down => (0, 1), HideIs::Tail => (0, 2), HideIs::Along => (0, 3),
            HideIs::Head => (1, 0), HideIs::Ahead => (1, 1), HideIs::High => (1, 2), HideIs::Out => (1, 3),
            HideIs::Lock => (2, 0), HideIs::Strand => (2, 1), HideIs::Own => (2, 3),
            HideIs::Scale => (3, 0), HideIs::Each => (3, 1),
            HideIs::Nose => (4, 0), HideIs::Lips => (4, 1), HideIs::Ear => (4, 2), HideIs::Pad => (4, 3),
            HideIs::Lid => (5, 0), HideIs::Iris => (5, 1), HideIs::Pupil => (5, 2),
            HideIs::Thick => (6, 0), HideIs::Toes => (6, 1),
            HideIs::Nap => (NAP, 0), HideIs::Grown => (NAP, 1), HideIs::Hair => (NAP, 2),
        }
    }

    /// Which strewn set it needs laid on the model before it can be painted.
    pub fn strewn(self) -> Option<u8> {
        Some(self.row().0).filter(|r| matches!(*r, 2 | 3 | NAP))
    }

    pub fn run(self, of: &Beast, b: &Batch, s: &Scene, out: &mut [f32]) {
        let (row, k) = self.row();
        let mut had = b.hides.borrow_mut();
        if !had.iter().any(|h| h.0 == row) {
            let made = rows(of, row, b, s);
            had.extend(made);
        }
        if let Some((_, v)) = had.iter().find(|h| h.0 == row) { out.iter_mut().zip(v).for_each(|(o, v)| *o = v[k]) }
    }
}

/// The black of the lids runs on past their two corners: far down toward the nose from the inner one, a little up and back from
/// the outer. How far a place seen from the eye is from that.
fn corners(head: &crate::rig::beast::head::Head, e: V3) -> f32 {
    let (r, k) = (head.ball(), &head.of);
    if k.fang < 0.05 || k.ear_size[0] <= 0. || k.ball < 0.045 { return f32::MAX }
    let w = k.lids[0] * r;
    [([-0.92 * w, -0.02 * r], [-1.55 * w, -0.34 * r]), ([0.92 * w, 0.02 * r], [1.40 * w, 0.14 * r])].iter().map(|(a, b)| {
        let (d, o) = ([b[0] - a[0], b[1] - a[1]], [e[0] - a[0], e[1] - a[1]]);
        let t = ((o[0] * d[0] + o[1] * d[1]) / (d[0] * d[0] + d[1] * d[1])).clamp(0., 1.);
        (o[0] - d[0] * t).hypot(o[1] - d[1] * t) + 0.24 * r * t
    }).fold(f32::MAX, f32::min)
}

fn rows(of: &Beast, row: u8, b: &Batch, scene: &Scene) -> Vec<(u8, Vec<[f32; 4]>)> {
    let h = &*of.hide;
    let head = &h.head;
    let s = 1. / h.size;
    let each = |f: &dyn Fn(usize) -> [f32; 4]| -> Vec<[f32; 4]> { (0..b.p.len()).map(f).collect() };
    let q = |i: usize| b.p[i].map(|x| x * s);
    let laid = |row: u8| scene.strewn.iter().find(|x| x.1 == row && x.0 == *of).map(|x| &x.2);
    let on_head = |q: V3| { let t = head.of_place(q); if t[1] > -0.25 && t[0].abs() < 0.8 && t[2].abs() < 1. { t } else { [0., -9., 0.] } };
    match row {
        0 | 1 => {
            let all: Vec<_> = (0..b.p.len()).map(|i| h.lie(q(i), b.n[i]).1).collect();
            vec![(0, all.iter().map(|w| [w.over, w.down, w.tail, w.along]).collect()), (1, all.iter().enumerate().map(|(i, w)| { let t = on_head(q(i)); [w.head, t[1], t[2], t[0].abs()] }).collect())]
        }
        2 => {
            let Some(on) = laid(2) else { return vec![(2, each(&|_| [1., 0.5, 0., 0.5]))] };
            vec![(2, each(&|i| {
                let [high, x, a, own, size] = strewn::lock(on, b.p[i], b.n[i], LONG);
                // Strands run together to the lock's point, as many as the picture can show of them.
                let most = size * 1.5 / b.px.max(1e-9);
                let n = |many: f32, long: f32, seed: u32| { let many = many.min(most / 2.2); noise::smooth([x * many * 0.5, a * long, own * 97.], seed, [0; 3]) * ease(many - 0.6) };
                [high, (0.46 + 0.50 * n(7., 1.4, 11) + 0.45 * n(19., 2.2, 12)).clamp(0., 1.), a, own]
            }))]
        }
        3 => vec![(3, laid(3).map_or_else(|| each(&|_| [1., 0.5, 0., 0.]), |on| each(&|i| strewn::scale(on, b.p[i], b.n[i]))))],
        // Where none is laid it is asked what colour a strand has: one that is neither dark nor pale.
        NAP => vec![(NAP, scene.naps.iter().find(|x| x.0 == *of).map_or_else(|| each(&|_| [1., 0.7, 0.5, 0.]), |x| each(&|i| x.1.on(b.p[i], b.n[i]))))],
        4 => vec![(4, each(&|i| {
            let p = q(i);
            let t = on_head(p);
            let [nose, lips] = h.leather(p);
            let low = if let Some([_, toe, _]) = h.plan.foot.toes() { ease((-b.n[i][2] - 0.62) / 0.25) * ease((toe * 1.3 - p[2]) / (toe * 0.4)) } else { 0. };
            [nose, lips, if t[1] > -8. { (0.3 + 0.7 * head.ear_deep(p)) * head.in_ear(p) * ease((dot(b.n[i], [b.p[i][0].signum() * head.ear_axes()[2][0], head.ear_axes()[2][1], head.ear_axes()[2][2]]) + 0.1) / 0.5) } else { 0. }, low]
        }))],
        5 => {
            let pupil = Eye::of(&of.of.kind).pupil;
            vec![(5, each(&|i| {
                let p = q(i);
                let e = head.at_eye(p);
                let r = head.ball();
                let lid = if e[2] < 0. || dot(e, e).sqrt() > 3. * r { 1. } else { ((-head.in_eye(p)).max(0.)).min(corners(head, e) + 0.20 * r) * h.size };
                let (x, y) = (e[0].atan2(e[2]), e[1].atan2(e[2]));
                let far = x.hypot(y);
                let out = match pupil {
                    Pupil::Round(r) => far - r,
                    Pupil::Bar(w, h) => ((x / w).powi(4) + (y / h).powi(2)).powf(0.4) * h - h,
                    Pupil::Slit(w, h) => { let k = (1. - (y / h).powi(2)).max(0.); x.abs() - w * k + if y.abs() > h { y.abs() - h } else { 0. } }
                };
                [lid, if e[2] < 0. { 3. } else { far }, out, 0.]
            }))]
        }
        _ => vec![(6, each(&|i| { let p = q(i); [h.plan.coat_at(p, head.of_place(p)), h.between(p), 0., 0.] }))],
    }
}

/// How wide a pupil is, in radians from the middle: round, a bar lying down, a slit standing.
#[derive(Debug, Clone, Copy)]
enum Pupil {
    Round(f32),
    Bar(f32, f32),
    Slit(f32, f32),
}

struct Eye {
    pupil: Pupil,
    /// How far the coloured ring goes.
    ring: f64,
    color: &'static str,
}

impl Eye {
    fn of(kind: &str) -> Eye {
        match kind {
            "horse" | "deer" => Eye { pupil: Pupil::Bar(0.42, 0.20), ring: 1.15, color: "#3a1d0c" },
            "bear" | "boar" | "rat" => Eye { pupil: Pupil::Round(0.36), ring: 1.30, color: "#2c170b" },
            "dragon" | "raptor" | "wyvern" => Eye { pupil: Pupil::Slit(0.13, 0.80), ring: 1.05, color: "#e0a018" },
            // A great cat's stay round.
            "cat" | "lion" => Eye { pupil: Pupil::Round(0.20), ring: 0.92, color: "#b98a2c" },
            "dog" => Eye { pupil: Pupil::Round(0.27), ring: 0.88, color: "#6a3d18" },
            "wolf" => Eye { pupil: Pupil::Round(0.19), ring: 0.92, color: "#7d6640" },
            _ => Eye { pupil: Pupil::Round(0.25), ring: 0.82, color: "#6b3f1a" },
        }
    }
}

// ------------------------------------------------------------------ the coats

/// What a recipe says of a beast's looks: `tex.body(...)`.
#[derive(Debug, Clone, Default)]
pub struct Looks {
    /// A word its kind knows, or a colour that the rest is made from.
    pub coat: Option<Result<String, Rgb>>,
    pub pattern: Option<String>,
    pub eyes: Option<Rgb>,
    pub nose: Option<Rgb>,
    pub mane: Option<Rgb>,
    pub horn: Option<Rgb>,
    pub marks: Vec<String>,
    pub rough: Option<f64>,
    pub seed: u32,
}

pub const PATTERNS: [&str; 7] = ["plain", "stripes", "spots", "rosettes", "dapples", "patches", "brindle"];
pub const MARKS: [&str; 5] = ["star", "blaze", "socks", "mask", "ridge"];

/// Its colours: over the back, on the sides, under it, the legs, the feet, the face, its cheeks and
/// chin, its brow and bridge, the tail's end, the mane; and the pattern it has by itself.
#[derive(Debug, Clone, Copy)]
struct Coat {
    back: Rgb,
    side: Rgb,
    belly: Rgb,
    leg: Rgb,
    foot: Rgb,
    face: Rgb,
    cheek: Rgb,
    bridge: Rgb,
    tip: Rgb,
    mane: Rgb,
    ink: Rgb,
    /// How far up the leg the foot's colour comes, by how far down the leg it starts.
    sock: f64,
    /// Dark ends of the long hair over the back.
    saddle: f64,
    pattern: &'static str,
}

/// The coats a kind may be asked for by name, its usual one first.
pub fn coats(kind: &str) -> &'static [&'static str] {
    match kind {
        "wolf" => &["grey", "black", "white", "tan"],
        "horse" => &["bay", "chestnut", "black", "grey", "palomino", "dun", "white"],
        "dog" => &["fawn", "black", "brindle", "brown", "white"],
        "cat" => &["tawny", "tiger", "leopard", "panther", "snow"],
        "lion" => &["tawny", "white"],
        "boar" => &["brown", "black", "red"],
        "deer" => &["red", "grey", "spotted", "white"],
        "bear" => &["brown", "black", "grizzled", "white"],
        "rat" => &["brown", "black", "grey", "white"],
        "raptor" => &["green", "sand", "grey", "red"],
        "dragon" | "wyvern" => &["red", "green", "black", "blue", "gold", "white"],
        _ => &["brown"],
    }
}

fn to(c: Rgb, d: Rgb, t: f64) -> Rgb {
    std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t)
}

fn h(c: &str) -> Rgb {
    hex(c).unwrap_or([0.5; 3])
}

fn dark(c: Rgb, k: f64) -> Rgb {
    c.map(|x| x * k)
}

/// The two dyes in hair are a black and a red one: a grey made of them leans to brown, never to blue or mauve. A grey asked for
/// is that grey, as light as it was; a colour that was meant as one stays.
fn hairy(c: Rgb) -> Rgb {
    let (hi, lo) = (c[0].max(c[1]).max(c[2]), c[0].min(c[1]).min(c[2]));
    let l = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    if l <= 0. || c[2] < 0.82 * c[1] { return c }
    let grey = 1. - (((hi - lo) / hi - 0.22) / 0.18).clamp(0., 1.);
    // White hair has none of either.
    let k = grey * (1. - 0.75 * l);
    to(c, [1.14 * l, 0.985 * l, 0.78 * l], k)
}

impl Coat {
    /// Of one colour: darker over the back, paler under the belly, as nearly every animal is.
    fn from(c: Rgb) -> Coat {
        let pale = to(c, [0.80, 0.74, 0.64], 0.45);
        Coat { back: dark(c, 0.62), side: c, belly: pale, leg: dark(c, 0.85), foot: dark(c, 0.55), face: dark(c, 0.9), cheek: pale, bridge: dark(c, 0.55), tip: dark(c, 0.35), mane: dark(c, 0.4), ink: dark(c, 0.16), sock: 1.6, saddle: 0.35, pattern: "plain" }
    }

    /// A grey as hair has it. What colours hair is brown, so none is grey with less green in it than red and blue: a picker's
    /// grey that is a little so (#81777a) is a lilac beast, more so where light goes from hair to hair. A colour that is
    /// meant, a lilac or a pink one, stays as it is.
    fn as_hair(c: Rgb) -> Rgb {
        let (most, least) = (c.iter().copied().fold(1e-4, f64::max), c.iter().copied().fold(1., f64::min));
        if c[2] <= c[1] || c[0] < c[1] { return c }
        let gray = ((least / most - 0.72) / 0.14).clamp(0., 1.);
        [c[0], c[1] + (((c[0] + c[2]) / 2. - c[1]).max(0.)) * gray, c[2] - (c[2] - c[1]).clamp(0., 0.06) * gray]
    }

    /// A kind's own markings, as pale and as dark as they lie beside its sides, in another colour.
    fn dyed(kind: &str, c: Rgb) -> Coat {
        // Those whose markings are what they are known by; any other is darker above and paler below, as most are.
        if !matches!(kind, "wolf" | "bear" | "lion" | "deer" | "boar") { return Coat::from(c) }
        let k = Coat::of(kind, coats(kind)[0]);
        let light = |c: Rgb| 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
        let of = |x: Rgb| -> Rgb {
            let r = light(x) / light(k.side).max(1e-4);
            // Paler goes toward white and never past it, and is less coloured.
            if r <= 1. { return std::array::from_fn(|i| c[i] * (r * 0.75 + 0.25 * x[i] / k.side[i].max(1e-4))) }
            let up = ((light(x) - light(k.side)) / (0.92 - light(k.side)).max(0.05)).clamp(0., 1.);
            to(c, [0.80, 0.76, 0.69], 0.92 * up.powf(0.75))
        };
        // A wolf's legs and the back of its nose are tan, whatever grey it is.
        let warm = |x: Rgb, t: f64| -> Rgb { if kind == "wolf" { let l = light(x); to(x, [1.26 * l, 0.955 * l, 0.62 * l], t) } else { x } };
        Coat { back: of(k.back), side: c, belly: of(k.belly), leg: warm(of(k.leg), 0.70), foot: warm(of(k.foot), 0.40), face: of(k.face), cheek: of(k.cheek), bridge: warm(of(k.bridge), 0.55), tip: of(k.tip), mane: of(k.mane), ink: of(k.ink), ..k }
    }

    fn of(kind: &str, name: &str) -> Coat {
        let six = |c: [&str; 10], sock: f64, saddle: f64, pattern: &'static str| { let c = c.map(h); Coat { back: c[0], side: c[1], belly: c[2], leg: c[3], foot: c[4], face: c[5], cheek: c[6], bridge: c[7], tip: c[8], mane: c[9], ink: dark(c[0], 0.3), sock, saddle, pattern } };
        match (kind, name) {
            ("wolf", "grey") => six(["#544d45", "#8c8273", "#cfc7b8", "#ab997f", "#bbad94", "#7f7363", "#ebe6db", "#54483b", "#1b1816", "#453e37"], 1.0, 1.0, "plain"),
            ("wolf", "black") => six(["#17151a", "#221f1f", "#3a342f", "#1f1c1b", "#2a2624", "#1d1b1b", "#4a4440", "#161414", "#0d0c0c", "#141212"], 1.0, 0.4, "plain"),
            ("wolf", "white") => six(["#cfc6b4", "#e2dccd", "#f0ece2", "#e4dccb", "#ece6d9", "#e2dbcc", "#f3efe7", "#cabfa9", "#b7ab96", "#d6cdbb"], 1.0, 0.25, "plain"),
            ("wolf", "tan") => six(["#5d4430", "#a27850", "#dcc7a5", "#b07f4e", "#c69c6d", "#a47449", "#e4d5bb", "#6e4c30", "#1e1713", "#543c2a"], 1.0, 0.7, "plain"),
            ("horse", "bay") => six(["#4a2411", "#6d3416", "#6e3a1b", "#5a2b13", "#100c0a", "#5e2c13", "#4d2917", "#54270f", "#0d0a09", "#0e0b0a"], 0.55, 0., "plain"),
            ("horse", "chestnut") => six(["#5f2a10", "#853f18", "#985430", "#7a3a17", "#6d3216", "#7a3816", "#7a4427", "#6f3213", "#7a3c18", "#8a4a20"], 1.4, 0., "plain"),
            ("horse", "black") => six(["#0f0d0d", "#171413", "#1d1816", "#141111", "#100e0e", "#141111", "#231c19", "#110f0f", "#0b0a0a", "#0c0a0a"], 1.4, 0., "plain"),
            ("horse", "grey") => six(["#8d8b88", "#a9a7a3", "#c4c1bb", "#7c7a78", "#403e3e", "#b3b0aa", "#7e7a76", "#a5a29d", "#c9c5bd", "#6f6c6a"], 0.4, 0., "dapples"),
            ("horse", "palomino") => six(["#a9713a", "#c58c4b", "#d8ae78", "#bf8a4e", "#caa06a", "#c08847", "#b98a5a", "#b67d3f", "#e6d8bd", "#e9dcc2"], 1.6, 0., "plain"),
            ("horse", "dun") => six(["#8c6b43", "#ab8555", "#c2a277", "#7a5c3c", "#1d1713", "#94714a", "#6f5236", "#7d5d3b", "#17120f", "#1a1410"], 0.6, 0., "plain"),
            ("horse", "white") => six(["#d6d1c7", "#e2ded5", "#e9e5dd", "#ddd8ce", "#d3cdc2", "#dfdad0", "#b9aea4", "#dad5cb", "#ebe7df", "#eae6de"], 1.8, 0., "plain"),
            ("dog", "fawn") => six(["#7a5230", "#a67445", "#c9a578", "#a87a4c", "#b58a5c", "#8a5e38", "#2c211b", "#4a3424", "#3a281b", "#7a5230"], 1.2, 0.30, "plain"),
            ("dog", "black") => six(["#121011", "#181516", "#8a5228", "#5a3519", "#9a5e2e", "#171415", "#9a5e2e", "#131112", "#0f0d0e", "#121011"], 0.2, 0., "plain"),
            ("dog", "brindle") => six(["#5a3c22", "#7d5530", "#a98a62", "#76502e", "#8a643c", "#5e4026", "#2a1f19", "#3f2c1d", "#33241a", "#5a3c22"], 1.4, 0., "brindle"),
            ("dog", "brown") => six(["#3a1f12", "#4a2817", "#5a3521", "#472616", "#4e2c1a", "#44251a", "#5c3a26", "#3c2114", "#331b10", "#3a1f12"], 1.4, 0., "plain"),
            ("dog", "white") => six(["#d8cfbf", "#e4ddd0", "#eee9df", "#e6dfd2", "#e9e3d8", "#e3dccf", "#efeae1", "#d9d0c0", "#d8cfbf", "#d8cfbf"], 1.6, 0., "plain"),
            ("lion", "tawny") => six(["#8d6a43", "#ab8656", "#c6a97d", "#b08d5f", "#bf9f73", "#a88152", "#e6dac4", "#8a6440", "#2e1f16", "#54341d"], 1.6, 0., "plain"),
            ("cat", "tawny") => six(["#8d6a43", "#ab8656", "#d9c6a5", "#b39164", "#c4a57a", "#a88152", "#e6dac4", "#8a6440", "#2e1f16", "#54341d"], 1.6, 0., "plain"),
            ("lion", "white") => six(["#cbbb9c", "#ddd0b6", "#efe8d9", "#dfd3bb", "#e6dcc8", "#dccfb4", "#f1ebdf", "#c9b897", "#a08a68", "#c4ae88"], 1.6, 0., "plain"),
            ("cat", "tiger") => six(["#a3541c", "#c0691f", "#e6dcc8", "#c98a4c", "#dcbf95", "#c06c26", "#ece4d6", "#a8571d", "#1a1310", "#c0691f"], 1.6, 0., "stripes"),
            ("cat", "leopard") => six(["#a87a3c", "#c79a58", "#e6dac2", "#d0ab72", "#dabd8d", "#bf9150", "#eadfcb", "#a87a3c", "#2a1d14", "#c79a58"], 1.6, 0., "rosettes"),
            ("cat", "panther") => six(["#0e0c0d", "#141112", "#191516", "#131011", "#110f10", "#151213", "#1f1a1a", "#0f0d0e", "#0c0a0b", "#0e0c0d"], 1.6, 0., "plain"),
            ("cat", "snow") => six(["#8d887f", "#b3ada2", "#e6e2d9", "#bdb7ac", "#cbc5ba", "#aea89d", "#e8e4dc", "#8f8a81", "#2a2726", "#b3ada2"], 1.6, 0., "rosettes"),
            ("boar", "brown") => six(["#3a2f27", "#584b3e", "#4a3e34", "#30271f", "#1b1612", "#4d4137", "#877660", "#352b23", "#1d1815", "#2a221c"], 0.5, 0.5, "plain"),
            ("boar", "black") => six(["#141212", "#1f1c1b", "#1c1918", "#171514", "#0f0e0e", "#1d1a19", "#3a3431", "#151312", "#100f0e", "#141212"], 0.5, 0.2, "plain"),
            ("boar", "red") => six(["#4d2a17", "#733f22", "#5a3520", "#4a2817", "#23150e", "#663820", "#8a6040", "#4e2b18", "#2a1810", "#4d2a17"], 0.5, 0.4, "plain"),
            ("deer", "red") => six(["#553019", "#7d4a28", "#9a744e", "#744a2c", "#5c3a24", "#704527", "#a58a6a", "#4d2f1c", "#a8794c", "#5a3a24"], 1.4, 0., "plain"),
            ("deer", "grey") => six(["#473a2e", "#66574a", "#a39580", "#5f5043", "#473a30", "#5f5145", "#a89a86", "#3f342b", "#6e5f50", "#473a2e"], 1.4, 0., "plain"),
            ("deer", "spotted") => Coat { ink: h("#eadfca"), ..six(["#6a3d1e", "#96602f", "#e0d0b4", "#a87748", "#a07148", "#8a5a30", "#cbb594", "#6a4122", "#40261a", "#6a3d1e"], 1.6, 0., "spots") },
            ("deer", "white") => six(["#d3ccbd", "#ded8cb", "#e9e5da", "#ddd6c8", "#d0c8b8", "#dcd5c7", "#e6e1d6", "#d1c9b9", "#ddd6c8", "#d3ccbd"], 1.8, 0., "plain"),
            ("bear", "brown") => six(["#553721", "#513420", "#442b19", "#402818", "#26170d", "#4b311c", "#85705a", "#4c321e", "#3a2414", "#5e3d22"], 0.6, 0., "plain"),
            ("bear", "black") => six(["#131112", "#181516", "#161314", "#141112", "#0f0d0e", "#1a1616", "#7c5a3b", "#4a3526", "#100e0e", "#151213"], 0.6, 0., "plain"),
            ("bear", "grizzled") => six(["#7a624a", "#5a402b", "#35241a", "#33221a", "#20150f", "#6a4f37", "#8f7253", "#6d5239", "#35241a", "#7a624a"], 0.5, -0.8, "plain"),
            ("bear", "white") => six(["#dcd3ba", "#e4ddc9", "#d8cfb6", "#e0d8c2", "#dcd2b8", "#e5dfcd", "#e6e0d0", "#ded6c0", "#dcd3ba", "#e4ddc9"], 1.8, 0., "plain"),
            ("dragon" | "wyvern", "red") => six(["#220b09", "#5a1812", "#a47a54", "#461410", "#1c0a08", "#561a13", "#7e4430", "#2c0d0a", "#180806", "#8a3a22"], 1.5, 0., "plain"),
            ("dragon" | "wyvern", "green") => six(["#171f11", "#37462a", "#a39a70", "#2c3a22", "#141a0f", "#3a4a2c", "#777a50", "#1c2715", "#11170c", "#7d7044"], 1.5, 0., "plain"),
            ("dragon" | "wyvern", "black") => six(["#0e0e11", "#1f2025", "#4a474a", "#1a1b1f", "#0c0c0e", "#222329", "#3e3b3e", "#111114", "#0a0a0c", "#4a2a2c"], 1.5, 0., "plain"),
            ("dragon" | "wyvern", "blue") => six(["#10233a", "#285276", "#a9b3ac", "#214463", "#0f1d2d", "#2c5a80", "#7c97a0", "#142b45", "#0d1928", "#5d7f98"], 1.5, 0., "plain"),
            ("dragon" | "wyvern", "gold") => six(["#5c3a10", "#a8752a", "#dcc48a", "#94641f", "#46290c", "#b07d31", "#d0ae68", "#6b4513", "#3b240c", "#d0a050"], 1.5, 0., "plain"),
            ("dragon" | "wyvern", "white") => six(["#8f9aa0", "#c3c9ca", "#e6e3da", "#b2babd", "#76828a", "#c9cecd", "#dcdad2", "#9aa5ab", "#6d7a83", "#d9d3c8"], 1.5, 0., "plain"),
            ("rat", "brown") => six(["#3f342a", "#5a4a3a", "#8a7d6c", "#5f4f3f", "#a5877a", "#57483a", "#7d6f5f", "#463a2f", "#9c7d74", "#3f342a"], 2.3, 0.6, "plain"),
            ("rat", "black") => six(["#141213", "#1f1b1a", "#3a3532", "#1f1b1a", "#7a625b", "#1e1a19", "#36302d", "#161314", "#6e5751", "#141213"], 2.3, 0.2, "plain"),
            ("rat", "grey") => six(["#4d4b49", "#6b6865", "#97928c", "#6c6864", "#ab938b", "#67635f", "#8b867f", "#53504d", "#a08880", "#4d4b49"], 2.3, 0.5, "plain"),
            ("rat", "white") => six(["#d9d4cb", "#e4e0d8", "#ece8e0", "#e2ddd4", "#d6aba0", "#e1dcd3", "#ebe7df", "#dbd6cc", "#cfa298", "#d9d4cb"], 2.3, 0., "plain"),
            ("raptor", "green") => six(["#2b3320", "#55603c", "#b5a87c", "#4b5535", "#2a2c1f", "#58623e", "#a3976c", "#2f3823", "#232818", "#7a3f22"], 1.5, 0., "stripes"),
            ("raptor", "sand") => six(["#6b4c2c", "#a88358", "#d9c49a", "#96734a", "#58422b", "#a8835a", "#d0b88c", "#73522f", "#4c3823", "#8a4a26"], 1.5, 0., "stripes"),
            ("raptor", "grey") => six(["#30353a", "#5d656b", "#b0aca0", "#535a60", "#2a2d30", "#616a70", "#a39f94", "#363b41", "#272a2e", "#5a6a78"], 1.5, 0., "stripes"),
            ("raptor", "red") => six(["#3f1d14", "#84402a", "#cda67a", "#713623", "#331a13", "#8a452e", "#bb8a62", "#4a2217", "#2c1611", "#b0502a"], 1.5, 0., "stripes"),
            _ => Coat::from(h("#6d4a2e")),
        }
    }
}

/// Every material of a body that `beast()` made, painted.
pub fn body(r: &BeastRecipe, k: &Looks) -> Result<Vec<(String, Mat)>, String> {
    let of = Beast::new(r)?;
    let size = r.height;
    let kind = r.kind.as_str();
    let mut c = match &k.coat {
        None => Coat::of(kind, coats(kind)[0]),
        Some(Ok(name)) => Coat::of(kind, name),
        Some(Err(c)) => Coat::dyed(kind, if of.hide.plan.skull.ear_size[0] > 0. { hairy(Coat::as_hair(*c)) } else { *c }),
    };
    if let Some(m) = k.mane { c.mane = m; if kind == "horse" { c.tip = m } }
    let pattern = k.pattern.as_deref().unwrap_or(c.pattern);
    let is = |i: HideIs| Field::Pelt { of: of.clone(), is: i };
    let one = |c: Rgb| Some(Paint::One(c));
    let num = Field::Num;
    let n = |kind: Kind, size: f64, s: u32| Field::noise(kind, size, k.seed.wrapping_mul(97).wrapping_add(s));
    let plate = |color: Option<Paint>, mask: Field| Layer { color, mask: Some(mask), ..Default::default() };
    let shade = |color: Rgb, mask: Field| Layer { color: Some(Paint::One(color)), multiply: true, mask: Some(mask), ..Default::default() };
    let scaled = of.hide.plan.skull.ear_size[0] <= 0.;
    let old = of.hide.plan.old as f64;
    let pawed = matches!(of.hide.plan.foot, Foot::Paw { .. }) && !scaled;

    // ---- where which colour lies; its borders wander, as they do where hair of two colours mixes
    let wander = (n(Kind::Fbm, 0.09 * size, 1) - num(0.5)) * match kind { "horse" => 0.22, "wolf" => 0.26, _ => 0.45 };
    let over = is(HideIs::Over) + wander.clone();
    let down = is(HideIs::Down) + wander.clone() * 0.35;
    let far = is(HideIs::Ahead) + wander.clone() * 0.12;
    let face = is(HideIs::Head).step(0.45, 0.85);
    let high = is(HideIs::High) + wander.clone() * 0.10;
    let mut zones = vec![Layer { color: Some(Paint::Ramp(over.clone() * 0.5 + num(0.5), vec![c.belly, c.belly, to(c.belly, c.side, 0.55), c.side, c.side, to(c.side, c.back, 0.6), c.back])), rough: Some(num(k.rough.unwrap_or(if scaled { 0.46 } else if kind == "horse" { 0.52 } else { 0.78 }))), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() }];
    zones.push(plate(Some(Paint::Ramp(over.clone() * 0.5 + num(0.5), vec![to(c.belly, c.leg, 0.35), c.leg, c.leg])), down.clone().step(-0.95, 0.45)));
    zones.push(plate(one(c.foot), down.clone().step(c.sock - 0.45, c.sock + 0.30)));
    // The face: its sides, the pale of cheek, lip and chin, the dark over the brow and down the bridge.
    zones.push(plate(one(c.face), is(HideIs::Head).step(0.35, 0.95)));
    zones.push(plate(one(c.cheek), far.clone().step(0.06, 0.30) * (if kind == "wolf" { high.clone().step(0.075, -0.045) } else { high.clone().step(0.04, -0.09) }) * face.clone() * match kind { "bear" => 0.25, "lion" => 0.22, _ => 1. }));
    zones.push(plate(one(c.cheek), far.clone().step(if kind == "bear" { 0.52 } else { 0.74 }, 0.92) * high.clone().step(match kind { "bear" => 0.30, "lion" => 0.02, _ => 0.10 }, if kind == "lion" { -0.07 } else { 0.0 }) * face.clone() * 0.8));
    zones.push(plate(one(c.bridge), far.clone().step(0.12, 0.30) * high.clone().step(0.08, 0.17) * is(HideIs::Out).step(0.24, 0.10) * face.clone() * 0.8));
    if matches!(kind, "wolf" | "dog") && pattern == "plain" {
        // A wolf's mask: white up the sides of its muzzle, a pale spot over each eye, a dark line from its corner to the ear.
        let out = is(HideIs::Out);
        if kind == "wolf" { zones.push(plate(one(c.cheek), far.clone().step(0.47, 0.66) * high.clone().step(0.085, 0.005) * face.clone() * 0.85)) }
        zones.push(plate(one(to(c.cheek, c.face, if kind == "wolf" { 0.60 } else { 0.5 })), far.clone().step(0.385, 0.45) * far.clone().step(0.535, 0.47) * high.clone().step(0.165, 0.200) * out.clone().step(0.035, 0.065) * out.clone().step(0.165, 0.125) * 0.36));
        // Dark down the forehead between the pale of brow and cheek, and round the ears' roots.
        if kind == "wolf" { zones.push(plate(one(c.back), far.clone().step(0.02, 0.16) * far.clone().step(0.50, 0.40) * high.clone().step(0.10, 0.17) * (n(Kind::Fbm, 0.012 * size, 12).step(0.25, 0.70) * 0.6 + num(0.4)) * 0.80)) }
        // The ruff's hind edge is dark against the neck.
        if kind == "wolf" { zones.push(plate(one(c.bridge), far.clone().step(-0.20, -0.10) * far.clone().step(0.09, 0.0) * high.clone().step(-0.34, -0.22) * high.clone().step(0.16, 0.04) * out.clone().step(0.16, 0.26) * 0.75)) }
        zones.push(plate(one(c.bridge), far.clone().step(0.20, 0.30) * far.clone().step(0.47, 0.43) * high.clone().step(0.045, 0.085) * high.clone().step(0.165, 0.125) * out.step(0.14, 0.18) * 0.55));
    }
    if matches!(kind, "cat" | "lion") {
        // Pale under its eyes and over their inner ends.
        let out = is(HideIs::Out);
        zones.push(plate(one(to(c.cheek, c.face, 0.15)), far.clone().step(0.52, 0.60) * far.clone().step(0.76, 0.70) * high.clone().step(0.005, 0.060) * high.clone().step(0.135, 0.075) * out.clone().step(0.07, 0.15) * 0.34));
        zones.push(plate(one(to(c.cheek, c.face, 0.25)), far.clone().step(0.54, 0.60) * far.clone().step(0.72, 0.66) * high.clone().step(0.180, 0.225) * out.clone().step(0.05, 0.11) * out.step(0.23, 0.15) * 0.20));
    }
    if matches!(kind, "cat" | "lion") {
        // Each whisker stands in a dark spot of its own, in rows along the pad.
        let rows = |of: &Field, period: f64| Field::Wave { of: Box::new(of.clone()), period };
        let pad = far.clone().step(0.80, 0.85) * far.clone().step(0.965, 0.93) * high.clone().step(-0.150, -0.125) * high.clone().step(0.015, -0.010);
        zones.push(plate(one(dark(c.face, 0.22)), (rows(&far, 0.032) * rows(&high, 0.030)).step(0.62, 0.86) * pad * 0.62));
    }
    // Down the throat and the front of the chest it is pale as its cheeks are.
    if kind == "wolf" {
        let fore = is(HideIs::Along).step(0.95, 0.70) * is(HideIs::Head).step(0.95, 0.70);
        zones.push(plate(one(to(c.cheek, c.belly, 0.35)), over.clone().step(0.05, -0.45) * fore * down.clone().step(0.10, -0.20) * 0.80));
    }
    // A coat is of several hairs: pale wool under it, and longer ones over that whose bands are dark, or on a bear gold. Which one
    // a hair is, is its own; how many of each, goes by the place. A lock is a little darker or paler than the next.
    if let Some((wool, guard, shares)) = match kind {
        "wolf" => Some((to(c.side, c.cheek, 0.62), dark(c.ink, 1.1), [0.36, 0.30])),
        "bear" => Some((dark(c.side, 0.62), to(c.side, h("#a87b4c"), 0.50), [0.30, 0.20])),
        "boar" | "rat" | "deer" => Some((to(c.side, c.belly, 0.5), dark(c.back, 0.6), [0.24, 0.22])),
        _ => None,
    } {
        let deep = is(HideIs::Thick).step(0.006, 0.022);
        let hair = |share: f64, s: u32| n(Kind::Fbm, 0.0024 * size, s).step(0.58 - 0.30 * share, 0.74 - 0.30 * share);
        zones.push(plate(one(wool), hair(shares[0], 6) * (deep.clone() * 0.44 + num(0.14)) * n(Kind::Fbm, 0.05 * size, 8).step(0.25, 0.65)));
        zones.push(plate(one(guard), hair(shares[1], 7) * (deep.clone() * 0.44 + num(0.10)) * over.clone().step(-0.75, 0.35)));
        zones.push(shade([0.60, 0.56, 0.53], n(Kind::Fbm, 0.030 * size, 9).step(0.52, 0.72) * deep.clone() * 0.62));
        zones.push(Layer { color: one([1.34, 1.31, 1.25]), multiply: true, mask: Some(n(Kind::Fbm, 0.034 * size, 10).step(0.54, 0.74) * deep * 0.70), ..Default::default() });
    }
    zones.push(plate(one(c.tip), is(HideIs::Tail).step(0.70, 0.92)));
    if pawed { zones.push(shade([0.30, 0.26, 0.24], is(HideIs::Toes) * 0.72)) }
    if kind == "lion" {
        // The long hair of its mane is dark, the darker the longer and the lower; the tail's tuft with it.
        zones.push(plate(one(to(c.mane, c.side, 0.35)), is(HideIs::Thick).step(0.022, 0.050)));
        zones.push(plate(one(c.mane), is(HideIs::Thick).step(0.045, 0.085) * (over.clone().step(0.9, -0.3) * 0.7 + num(0.3))));
    }
    if kind == "horse" {
        // Bare and dark round the mouth and the nose.
        zones.push(plate(one(k.nose.unwrap_or(to(c.face, h("#1c1716"), 0.72))), far.clone().step(0.80, 0.97) * 0.9));
    }
    if c.saddle != 0. {
        let ink = if c.saddle > 0. { c.ink } else { h("#a8957a") };
        // Hair by hair: more of them are dark at their ends the nearer the back's middle, none half dark.
        // A wolf's cape lies on its back and shoulders alone and is even; it thins out down the ruff and the haunch.
        let cape = kind == "wolf";
        let [from, full, clouds] = if cape { [0.10, 1.05, 0.22] } else { [-0.05, 0.75, 0.45] };
        let much = over.clone().step(from, full) * if cape { is(HideIs::Head).step(0.62, 0.05) } else { is(HideIs::Head).step(0.95, 0.35) } * is(HideIs::Down).step(if cape { 0.05 } else { -0.35 }, if cape { -0.95 } else { -0.8 }) * (n(Kind::Fbm, 0.07 * size, 3).step(0.2, 0.7) * clouds + num(1. - clouds)) * c.saddle.abs();
        // So many of them are dark at a place, in a picture of any size; which ones is seen where a pixel is as fine as a hair,
        // and where it is not they are that share of dark: a threshold on hairs it cannot show would leave hard blotches.
        let share = ((n(Kind::Fbm, 0.030 * size, 5) - num(0.5)) * if cape { 0.16 } else { 0.35 } + much.clone() * 1.75 - num(0.80)).step(-0.55, 0.95);
        let which = (n(Kind::Fbm, 0.0016 * size, 4).step(0.36, 0.64) - num(0.5)) * 4.;
        zones.push(plate(one(ink), (share.clone() + which * share.clone() * share.turned()) * 0.72 + much * 0.24));
        zones.push(plate(one(ink), is(HideIs::Tail).step(0.0, 0.3) * over.clone().step(-0.2, 0.7) * (c.saddle.abs() * 0.6)));
    }
    // ---- the pattern
    let along = is(HideIs::Along) + (n(Kind::Fbm, 0.16 * size, 21) - num(0.5)) * 0.13;
    let bare = is(HideIs::Over).step(-0.85, -0.35);
    match pattern {
        "stripes" => zones.push(plate(one(c.ink), (Field::Wave { of: Box::new(along), period: 0.105 } + (n(Kind::Fbm, 0.05 * size, 22) - num(0.5)) * 0.9).step(0.60, 0.72) * bare * far.clone().step(0.85, 0.6))),
        "brindle" => zones.push(plate(one(c.ink), (Field::Wave { of: Box::new(along), period: 0.036 } * n(Kind::Fbm, 0.05 * size, 22).step(0.3, 0.6)).step(0.40, 0.75) * bare * 0.8)),
        "spots" => zones.push(plate(one(c.ink), Field::Noise(Pattern { share: 0.95, warp: 0.25, seed: k.seed + 23, ..Pattern::new(Kind::Spots, 0.048 * size) }).step(0.25, 0.45) * bare)),
        "rosettes" => {
            let cells = Field::Noise(Pattern { warp: 0.5, seed: k.seed + 24, ..Pattern::new(Kind::Cells, 0.085 * size) });
            zones.push(plate(one(to(c.side, c.ink, 0.25)), cells.clone().step(0.42, 0.34) * bare.clone()));
            zones.push(plate(one(c.ink), cells.clone().step(0.24, 0.31) * cells.step(0.50, 0.43) * n(Kind::Fbm, 0.035 * size, 25).step(0.32, 0.46) * bare));
        }
        "dapples" => {
            let cells = Field::Noise(Pattern { warp: 0.3, seed: k.seed + 26, ..Pattern::new(Kind::Cells, 0.055 * size) });
            let on = down.clone().step(0.2, -0.6) * is(HideIs::Head).step(0.7, 0.0);
            zones.push(plate(one(dark(c.side, 0.62)), cells.clone().step(0.32, 0.72) * on.clone() * 0.75));
            zones.push(plate(one(to(c.side, [0.9, 0.89, 0.86], 0.5)), cells.step(0.40, 0.10) * on * 0.6));
        }
        "patches" => zones.push(plate(one(h("#e6e0d4")), n(Kind::Fbm, 0.42 * size, 27).step(0.505, 0.525))),
        _ => {}
    }
    for m in &k.marks {
        let white = h("#e8e3d8");
        match m.as_str() {
            "socks" => zones.push(plate(one(white), down.clone().step(1.05, 1.20))),
            "star" => zones.push(plate(one(white), far.clone().step(0.20, 0.27) * far.clone().step(0.40, 0.33) * is(HideIs::Out).step(0.055, 0.035) * high.clone().step(0.05, 0.09))),
            "blaze" => zones.push(plate(one(white), far.clone().step(0.20, 0.27) * is(HideIs::Out).step(0.060, 0.042) * is(HideIs::High).step(0.02, 0.04))),
            "mask" => zones.push(plate(one(c.ink), far.clone().step(0.36, 0.5) * 0.9)),
            _ => zones.push(plate(one(c.ink), is(HideIs::Over).step(0.955, 0.985) * is(HideIs::Head).step(0.6, 0.1) * down.clone().step(-0.2, -0.8))),
        }
    }
    if old > 0. {
        // Grey about the muzzle and the eyes.
        zones.push(plate(one(h("#b9b3aa")), far.clone().step(0.45, 0.95) * n(Kind::Fbm, 0.008 * size, 28).step(0.35, 0.65) * (0.75 * old)));
    }

    // ---- hair or scales over it
    let thick = is(HideIs::Thick);
    let (lock, strand, own) = (is(HideIs::Lock), is(HideIs::Strand), is(HideIs::Own));
    // `drawn`: with strands drawn on each lock.
    let over_it = |soft: f64, drawn: bool| -> Vec<Layer> {
        let fine = if drawn { soft } else { 0. };
        let deep = thick.clone().step(0.002, 0.026);
        let on = is(HideIs::Nose).max(is(HideIs::Pad)).turned();
        let pale = c.side.map(|x| x * 1.7 + 0.03);
        vec![
            shade([0.34, 0.30, 0.28], lock.clone().step(0.62, 0.20) * (deep.clone() * 0.30 + num(0.09 * soft)) * on.clone()),
            shade([0.62, 0.58, 0.55], own.clone().step(0.4, 1.) * (deep.clone() * 0.22 + num(0.08 * soft))),
            shade([0.46, 0.42, 0.39], strand.clone().step(0.52, 0.16) * num(0.42 * fine) * on.clone()),
            plate(one(pale), strand.clone().step(0.56, 0.95) * lock.clone().step(0.30, 0.9) * num(0.18 * fine) * on.clone()),
            Layer { height: Some(lock.clone() * (deep * (0.0026 * size) + num(0.0006 * size.min(1.4) * soft)) + strand.clone() * (0.0006 * size.min(1.4) * fine)), mask: Some(on), ..Default::default() },
        ]
    };
    // What a game shows of the hair that is too short for strips: each hair of it dark at its root and between
    // the others, some darker and some paler, and as high as it lies. As light in all as the hair is.
    let (nap, grown, hair) = (is(HideIs::Nap), is(HideIs::Grown), is(HideIs::Hair));
    let short = |much: f64| -> Vec<Layer> {
        let on = is(HideIs::Nose).max(is(HideIs::Pad)).turned();
        let light = 1. + 0.12 * much;
        vec![
            // Baked, it lies under a game's layers of that coat and is all there is of it far away: as dark as hair is among hair.
            Layer { color: one([0.62 * light, 0.58 * light, 0.52 * light]), multiply: true, mask: Some(nap.clone().step(1.0, 0.985) * on.clone()), ..Default::default() },
            shade([0.46, 0.42, 0.39], nap.clone().step(0.46, 0.10) * num(0.62 * much) * on.clone()),
            shade([0.60, 0.56, 0.53], grown.clone().step(0.55, 0.05) * num(0.42 * much) * on.clone()),
            shade([0.62, 0.58, 0.55], hair.clone().step(0.60, 1.) * num(0.40 * much) * on.clone()),
            Layer { color: one([1.24, 1.22, 1.18]), multiply: true, mask: Some(hair.clone().step(0.42, 0.) * grown.clone().step(0.2, 0.8) * num(0.70 * much) * on.clone()), ..Default::default() },
            Layer { rough: Some(num(k.rough.unwrap_or(if kind == "horse" { 0.56 } else { 0.80 })) - nap.clone() * 0.08), height: Some(nap.clone() * (0.0011 * size.clamp(0.3, 1.4) * much)), mask: Some(on), ..Default::default() },
        ]
    };
    // Pale hair fills an ear from its edge in, and thins out over the skin at its bottom; round the edge itself it is dark.
    let ear = is(HideIs::Ear);
    let filled = ear.clone().step(0.03, 0.20) * 0.85;
    // A cat's is pale nearly to its bottom, under long thin hair.
    let catty = matches!(kind, "cat" | "lion");
    let mut ears = Vec::new();
    ears.push(plate(one(to(c.cheek, c.face, if kind == "bear" { 0.7 } else { 0.25 })), ear.clone().step(if catty { 0.30 } else if kind == "wolf" { 0.22 } else { 0.56 }, if catty { 0.62 } else if kind == "wolf" { 0.52 } else { 0.78 }) * if catty { 0.92 } else { 0.80 }));
    ears.push(plate(Some(Paint::Ramp(n(Kind::Fbm, 0.02 * size, 31), vec![to(c.cheek, h("#7c5146"), 0.55), to(c.cheek, h("#4a302a"), 0.6)])), ear.clone().step(if catty { 0.92 } else { 0.80 }, 1.0) * n(Kind::Fbm, 0.012 * size, 35).step(0.25, 0.65) * if kind == "bear" { 0.3 } else { 0.55 }));
    if pawed { ears.push(plate(one(dark(c.face, 0.36)), ear.clone().step(0.02, 0.14) * ear.step(0.80, 0.54) * if catty { 0.30 } else if kind == "wolf" { 0.20 } else { 0.72 })) }
    let mut skin = zones.clone();
    let mut head = [&zones[..], &ears[..]].concat();
    if scaled {
        let belly = is(HideIs::Over).step(-0.38, -0.66) * is(HideIs::Down).step(-0.35, -0.85) * is(HideIs::Head).step(1.0, 0.8);
        let on = belly.clone().turned();
        let (s, each) = (is(HideIs::Scale), is(HideIs::Each));
        // Clouds of darker and duller hide over many scales, then each a little its own.
        skin.push(plate(one(dark(c.back, 0.9)), n(Kind::Fbm, 0.22 * size, 41).step(0.48, 0.72) * on.clone() * 0.55));
        skin.push(plate(one(to(c.side, h("#4a4038"), 0.55)), n(Kind::Fbm, 0.09 * size, 42).step(0.52, 0.75) * on.clone() * 0.45));
        skin.push(shade([0.62, 0.60, 0.60], each.clone().step(0.45, 1.) * on.clone() * 0.50));
        skin.push(Layer { color: one([1.35, 1.32, 1.24]), multiply: true, mask: Some(each.step(0.26, 0.) * on.clone() * 0.8), ..Default::default() });
        skin.push(shade([0.34, 0.30, 0.29], s.clone().step(0.30, 0.02) * on.clone() * 0.80));
        // Worn pale at the free edge, and fine grains on all of it.
        skin.push(plate(one(to(c.side, [0.80, 0.70, 0.58], 0.40)), s.clone().step(0.74, 1.) * n(Kind::Fbm, 0.03 * size, 43).step(0.35, 0.7) * on.clone() * 0.30));
        skin.push(Layer { rough: Some(s.clone() * -0.16 + n(Kind::Fbm, 0.05 * size, 44) * 0.22 + num(0.48)), height: Some(s * (0.0030 * size) + n(Kind::Cells, 0.0022 * size, 45) * (0.0003 * size)), mask: Some(on), ..Default::default() });
        // Broad plates across the belly and the throat, each over the next.
        let plates = Field::Wave { of: Box::new(is(HideIs::Along)), period: 0.052 };
        skin.push(Layer { color: Some(Paint::Ramp(plates.clone(), vec![dark(c.belly, 0.42), c.belly, to(c.belly, [1., 0.96, 0.86], 0.18)])), rough: Some(num(0.42)), height: Some(plates.step(0., 0.55) * (0.0034 * size)), mask: Some(belly), ..Default::default() });
    } else {
        // The longer the coat, the more its locks part.
        let coat = if kind == "horse" { [0.30, 0.62] } else { [1., 1.] };
        for of in [&mut skin, &mut head] { of.extend(over_it(coat[0], false).into_iter().chain(short(coat[1]))) }
    }

    // ---- bare skin: in the ears, the nose's leather, the lips, the lids
    let leather = k.nose.unwrap_or(h(match kind { "cat" | "lion" => "#5e453d", "rat" => "#8c5a52", _ => "#1b1817" }));
    // The edges of lips and lids are black on most whose nose is not.
    let rim = if matches!(kind, "cat" | "lion") { h("#1d1716") } else { leather };
    if scaled { head = skin.clone() }
    head.push(Layer { color: one(leather), rough: Some(num(0.34)), height: Some(Field::noise(Kind::Cracks, 0.0026 * size.min(1.4), k.seed + 32).step(0., 0.4) * (0.00026 * size.min(1.4))), mask: Some(is(HideIs::Nose)), fill: 1., ..Default::default() });
    head.push(Layer { color: one(to(rim, c.face, if scaled { 0.4 } else { 0.05 })), rough: Some(num(0.33)), height: Some(n(Kind::Cells, 0.0045 * size, 37) * (0.0007 * size.min(1.4))), mask: Some((is(HideIs::Lips) + (n(Kind::Fbm, 0.005 * size, 36) - num(0.5)) * 0.8).step(0.40, 0.80) * 0.92), fill: 0.6, ..Default::default() });
    let ball = of.hide.head.ball() as f64 * size;
    // Round a bear's small eye the short hair is dark too, as far as no strand grows: a bare ring would be a pale one.
    if kind == "bear" { head.push(Layer { color: one(to(c.back, rim, 0.45)), mask: Some(is(HideIs::Lid).step(ball * 1.25, ball * 0.45) * 0.88), ..Default::default() }) }
    head.push(Layer { color: one(dark(rim, 0.8)), rough: Some(is(HideIs::Lid).step(ball * 0.03, ball * 0.12) * 0.36 + num(0.42)), mask: Some(is(HideIs::Lid).step(ball * match kind { "cat" | "lion" => 0.24, "bear" => 0.55, "wolf" | "dog" => 0.40, _ => 0.28 }, ball * 0.10)), ..Default::default() });
    skin.push(Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.006 * size, 33), vec![h("#1d1917"), h("#3a302b")])), rough: Some(num(0.7)), height: Some(Field::noise(Kind::Cells, 0.004 * size, k.seed + 34) * (0.0007 * size)), mask: Some(is(HideIs::Pad)), fill: 1., ..Default::default() });

    // ---- eyes
    let eye = Eye::of(kind);
    let e = k.eyes.unwrap_or_else(|| h(eye.color));
    let ring = is(HideIs::Iris) * (1. / eye.ring);
    let rays = Field::Noise(Pattern { octaves: 3, seed: k.seed + 51, ..Pattern::new(Kind::Fbm, ball * 0.13) });
    let eyes = vec![
        Layer { color: Some(Paint::Ramp(ring.clone().step(0.9, 1.6), vec![h("#1c120d"), h("#3b2a21"), h("#6d574a")])), rough: Some(num(0.08)), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() },
        Layer { color: Some(Paint::Ramp(ring.clone() * 0.9 + (rays - num(0.5)) * 0.35, vec![dark(e, 0.45), dark(e, 0.8), e.map(|x| (x * 1.35 + 0.02).min(1.)), e, dark(e, 0.7), dark(e, 0.10)])), rough: Some(num(0.05)), mask: Some(ring.step(1.06, 0.94)), ..Default::default() },
        Layer { color: one([0.004; 3]), mask: Some(is(HideIs::Pupil).step(0.05, -0.03)), ..Default::default() },
    ];
    // ---- what is hard, and the mouth
    let ivory = h("#ebe2cb");
    let teeth = vec![
        Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.012 * size, 61), vec![dark(ivory, 0.62), dark(ivory, 0.86), ivory])), rough: Some(num(0.26)), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() },
        Layer { color: one([0.62, 0.47, 0.32]), multiply: true, mask: Some(Field::Cavity(0.012 * size) * 0.75), ..Default::default() },
    ];
    let wet = if matches!(kind, "wolf" | "bear" | "dragon" | "wyvern" | "raptor" | "dog" | "cat" | "lion" | "boar") { [h("#74443f"), h("#b07c74"), h("#c99d93")] } else { [h("#7a3c3a"), h("#a86560"), h("#b87a72")] };
    let mouth = vec![Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.022 * size, 62), wet.to_vec())), rough: Some(num(0.26)), metal: Some(num(0.)), height: Some(n(Kind::Cells, 0.0035 * size, 63) * (3e-4 * size) + n(Kind::Fbm, 0.012 * size, 64) * (9e-4 * size)), ..Default::default() },
        // Black patches in the pink, as nearly every hunting beast has them.
        plate(one([0.022, 0.015, 0.016]), n(Kind::Fbm, 0.026 * size, 65).step(0.52, 0.60) * is(HideIs::Out).step(0.045, 0.075) * if matches!(kind, "wolf" | "bear" | "dog") { 0.80 } else { 0. }),
        // The lips' black turns in as far as the gum.
        plate(one(rim), if matches!(kind, "horse" | "deer" | "rat") || scaled { num(0.) } else { is(HideIs::Lips) * 0.94 }),
        // Dark toward the throat, and pale over the ridge of the tongue and the palate.
        plate(one(to(wet[2], [0.86, 0.55, 0.50], 0.30)), is(HideIs::Out).step(0.055, 0.02) * is(HideIs::Ahead).step(0.55, 0.75) * 0.45),
        shade([0.22, 0.14, 0.14], is(HideIs::Ahead).step(0.62, 0.34))];
    let horny = |base: Rgb, rough: f64, s: u32| {
        // Grown along its length: long fibres, and a few rings where it grew slowly.
        let long = Field::Noise(Pattern { stretch: [14., 1., 1.], octaves: 3, seed: k.seed + s, ..Pattern::new(Kind::Fibres, 0.010 * size) });
        let rings = Field::Noise(Pattern { stretch: [1., 22., 22.], octaves: 2, seed: k.seed + s + 1, ..Pattern::new(Kind::Fbm, 0.016 * size) });
        vec![
            Layer { color: Some(Paint::Ramp(long.clone() * 0.7 + rings.clone() * 0.3, vec![dark(base, 0.66), base, to(base, [0.9, 0.82, 0.68], 0.16)])), rough: Some(long.clone() * 0.2 + num(rough)), metal: Some(num(0.)), height: Some(long * (6e-4 * size) + rings * (8e-4 * size)), ..Default::default() },
            Layer { color: one([0.40, 0.34, 0.30]), multiply: true, mask: Some(Field::Cavity(0.02 * size) * 0.8), ..Default::default() },
        ]
    };
    let horn = k.horn.unwrap_or(if scaled { to(h("#4b4038"), c.back, 0.25) } else if kind == "boar" { h("#d2c3a0") } else { h("#5d4732") });
    // ---- hair with a shape of its own: its strands run along each lock
    let mut fur = zones;
    // What fills an ear is pale.
    if pawed { fur.push(plate(one(to(c.cheek, c.face, if kind == "bear" { 0.7 } else { 0.25 })), filled)) }
    fur.extend(over_it(1., true));
    fur.push(shade([0.45, 0.41, 0.38], Field::Cavity(0.02 * size) * 0.45));
    // Hair that hangs is drawn from top to bottom.
    let fall = |many: f64, s: u32| Field::Noise(Pattern { stretch: [1., 1., 26.], octaves: 2, seed: k.seed + s, ..Pattern::new(Kind::Fbm, many) });
    let fine = fall(0.0050 * size, 71) * 0.5 + fall(0.012 * size, 72) * 0.5;
    let g = c.mane;
    let hair = vec![
        Layer { color: Some(Paint::Ramp(fine.clone().step(0.2, 0.8), vec![dark(g, 0.45), g, to(g.map(|x| (x * 1.5).min(1.)), [0.8, 0.7, 0.55], 0.05)])), rough: Some(fine.clone() * -0.12 + num(0.58)), metal: Some(num(0.)), height: Some(fine * (4e-4 * size)), ..Default::default() },
        Layer { color: one([0.45, 0.42, 0.40]), multiply: true, mask: Some(Field::Cavity(0.03 * size) * 0.8), ..Default::default() },
    ];
    // ---- a wing's skin: thin, folded finely, with veins that branch
    let veins = Field::Noise(Pattern { warp: 0.12, octaves: 5, stretch: [1.7, 1., 1.], seed: k.seed + 81, ..Pattern::new(Kind::Ridge, 0.42 * size) });
    let folds = n(Kind::Ridge, 0.035 * size, 82);
    let web = c.mane;
    let sheet = vec![
        Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.35 * size, 83), vec![dark(web, 0.55), dark(web, 0.85), web])), rough: Some(num(0.55)), metal: Some(num(0.)), height: Some(folds.clone() * (0.0011 * size)), ..Default::default() },
        shade([0.62, 0.52, 0.50], folds.step(0.55, 0.9) * 0.4),
        Layer { color: one(to(web, dark(c.back, 0.8), 0.6)), height: Some(veins.clone().step(0.88, 0.99) * (0.0012 * size)), mask: Some(veins.step(0.84, 0.98) * 0.6), ..Default::default() },
        Layer { color: one([0.42, 0.36, 0.35]), multiply: true, mask: Some(Field::Cavity(0.05 * size) * 0.7), ..Default::default() },
    ];
    let mut all = vec![("Skin", skin), ("Head", head), ("Mouth", mouth), ("Eye", eyes), ("Teeth", teeth)];
    let p = &of.hide.plan;
    if p.skull.whisk > 0. { all.push(("Whisker", vec![Layer { color: one(h(match kind { "cat" | "lion" => "#e9e3d8", "rat" => "#6a5f54", _ => "#2b2521" })), rough: Some(num(0.35)), metal: Some(num(0.)), height: Some(num(0.)), ..Default::default() }])) }
    match p.foot { Foot::Hoof { .. } | Foot::Cloven { .. } => all.push(("Hoof", horny(h("#4a3f35"), 0.42, 41))), Foot::Paw { .. } | Foot::Talon { .. } => if p.claws > 0. { all.push(("Claw", horny(if scaled { dark(horn, 0.6) } else { h(match kind { "cat" | "lion" => "#8d7f69", "bear" => "#4f3f2c", _ => "#332b25" }) }, 0.38, 43))) } }
    if !p.kind.horns.is_empty() && p.horns > 0. { all.push(("Horn", horny(horn, 0.40, 45))) }
    if p.wing.is_some() { all.push(("Membrane", sheet)) }
    if r.fur > 0. && !scaled { all.push(("Fur", fur)); if p.mane > 0. || !p.brush.is_empty() { all.push(("Hair", hair)) } }
    Ok(all.into_iter().map(|(n, layers)| (n.to_string(), Mat { layers })).collect())
}

/// More pixels where one looks: for the materials [`body`] paints.
pub const DENSE: [(&str, f64); 10] = [("Whisker", 0.2), ("Head", 2.0), ("Eye", 5.), ("Teeth", 0.8), ("Mouth", 0.6), ("Fur", 0.75), ("Hair", 0.9), ("Membrane", 0.45), ("Horn", 1.2), ("Claw", 2.0)];

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_gray_coat_is_no_lilac_one_and_a_lilac_one_is() {
        let c = Coat::as_hair(h("#81777a"));
        assert!(c[1] >= c[2] && c[0] >= c[1] && c[0] - c[2] < 0.06, "{c:?}");
        for own in ["#c090e0", "#8c8273", "#221f1f", "#6d3416", "#808890"] { assert_eq!(Coat::as_hair(h(own)), h(own), "{own}") }
    }
}
