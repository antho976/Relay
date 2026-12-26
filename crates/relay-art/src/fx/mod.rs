//! Effects with a shape (docs/ART.md, "Effects"): an orb, a beam between two places, lightning, a stream along a
//! path, a ring or a glyph, a trail behind what moves, an aura, a shield, a flame; and what is no light but is lit:
//! leaves, snow and rain in the wind ([`flying`]), a splash and a ribbon of water ([`water`]). [`ask`] is what one is asked for with;
//! [`glow`] what each is made of (lines, balls and mist of light) and how a ray sees it; the rest are the kinds.
//! All go by one clock: the same second is the same picture, and after `loop` seconds it is as it was.

pub mod ask;
mod aura;
mod beam;
mod bed;
mod curve;
pub mod flame;
pub mod flying;
pub mod glow;
pub mod look;
pub mod maps;
pub mod noise;
mod orb;
mod ring;
pub mod water;
pub mod blast;
pub mod seats;
pub mod char;

pub use ask::{Facing, FxAsk, Kind, Said};
pub use glow::{Glow, Glows, Line};

use crate::render::eye::Eye;
use relay_mesh::math::{dot, sub, V3};

/// `art_spec("effects")`.
pub const SPEC: &str = r##"Effects with a shape: one line each, in every picture, sheet and film. They move by themselves, are as they were after
`loop` seconds, light what is near, are seen in mirrors, and blur with shutter and lens.
effect("Orb", "orb")                                  then render(..., effects="Orb") or a list; alone: render(..., of="Orb")
render(..., effects=[{"kind": "orb", "at": "hand_r"}])     or said on the spot, no line in the recipe
Quick looks, a second or two: art_view(asset="Orb"): four moments of its loop; art_film(figure="Orb"): eight, video=true: all of it.
orb        a burning ball: white hot in its middle, threads wound round its skin, tongues that leave it, sparks, wisps.
           at= (else over the higher hand)  wisps= (0: no tongues either)  rings=3 (hoops off its rim)
           draws=[x, y, z]: draws a thread and drops of blood up from there
beam       from at= to to=: hot core, threads wound round it, veils, sparks  twist= many= bend= (hangs) strike= source=
lightning  from at= to to=: forks, flickers; rate=2 strikes a second, no two alike  many= (arms) bend= strike= source=
stream     along path=[p, q, ..] or at= to=: threads, drops and motes that flow; falls onto something: rings  twist= many= strike= source=
ring       a glyph that turns: hoops, signs, a star. at= (else round the feet)  facing="up" "front" "side" "eye" [x,y,z]  rings=3 runes= points=6
trail      behind what moves in a clip: on="Steel" (what the blade is made of; its ends are found) or at="hand_r", to="middle_03_r"  seconds=.25 many=
aura       flame that lies on a body and licks upward. on= (else the first thing)  rise= wisps=; size: how thick, m
shield     a ball of cells round a place, clear in the middle: its pattern is seen at the rim and where it is struck; lights the floor
           rings=3: how much strikes it  cells= (0: smooth)
flame      like="candle" "lantern" "torch" "campfire" "brazier": see-through, blue at the wick, flickers, lights what is near, trails when carried.
           at="Wick": stands on top of what is made of that (untold: on a wick, else on top; a campfire: down among its logs)  size: how high  wide= wind=[x,y,z] m/s  smoke=0 (1: much)
           campfire, brazier: a bed of coals comes with it, wood in it is charred and glows, stones beside it are sooty, all by
           itself; torch: what it burns on is charred  coals=0: none of that
In the air, lit by the picture's light: they fill it, near ones soft, and fall and turn as what they are. wind=[x,y,z] m/s  many=
           at= wide=2.5: only so far round a place   color= autumn green blossom rose white crow grey or "#rrggbb"   loop=8
leaves petals feathers ash snow rain dust
splash     a crown of water that rises, falls, a jet, drops, rings: at= (else at the feet)  size=.5: the crown's width  rings=3 (0: none)
explosion  several bursts that turn to smoke, which rises, leans and falls apart, a flash, sparks, pieces that trail smoke, a
           ring of dust along the ground: at= (else on the ground)  size=3: how wide it gets  many= (pieces) sparks=
           dust= (0: in the air) smoke= wind=[x,y,z]  a still shows its best moment
           bursts="SM_Drum": what goes off, round `at`; its torn shell, lid and scraps come as assets
water      a ribbon of water along path=[p, q, ..] or at= to=: (else winds round what is there)  size=.07: how thick  twist= sparks= (drops)
All: size= metres (orb, ring, shield: across; beam, stream: how wide; lightning: .04)   at=, to=: [x, y, z], a bone, "hand_r+0,0,.2", a
  material, a thing; off=[x, y, z] from there   mood= calm alive wild   speed= sparks= many= ..: times the usual   seed=
  color= fire blood holy frost water storm arcane poison nature spirit void moon or "#rrggbb"; core= edge= of their own
  glow= how bright to look at (1 suits any light)   light= how much it lights (0: nothing)   loop=4 s   time= s into it
In a clip it follows the bones it is on. A film of an effect alone is one loop long.
Smoke, fire, haze, embers, halos: art_spec("atmosphere"). A flipbook for a game: art_effect, there too.

```
effect("Orb", "orb", size=.24, color="blood")
effect("Tie", "beam", at=[-.6, 0, 2.1], to=[.9, -.2, 0], color="arcane")
effect("Lit", "flame", like="torch")
effect("Blown", "leaves", wind=[2, 0, 0])
effect("Fall", "stream", path=[[0, 0, 2.2], [.1, 0, 1.4], [0, .1, 0]], color="frost")
render("Orb", of="Orb", size=[600, 600], light="none", background="#050304")
```
"##;

/// Raised when what an effect looks like changes, so that kept pictures of it are drawn anew.
pub const MADE_BY: &str = "fx 7";

/// Where an effect is at one moment of a picture.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Here {
    /// Its places: one, or two or more it goes by.
    pub at: Vec<V3>,
    /// The same some time before, evenly from now back, of what leaves a trail.
    pub past: Vec<Vec<V3>>,
    /// A flame with nothing it burns on: in a hand, in the air. Its foot is seen.
    pub bare: bool,
}

/// What a kind has to go by to be made for one picture.
pub struct Now<'a> {
    pub ask: &'a FxAsk,
    /// The second it is, of the picture's middle.
    pub time: f32,
    /// How long the lens is open, and how many moments of that are made: an odd number.
    pub open: f32,
    /// Where it is at each of them.
    pub here: Vec<Here>,
    /// Points all over what it is on, half way through: of an aura.
    pub body: Vec<V3>,
    pub eye: &'a Eye,
    pub across: u32,
    /// What light is made larger by before it is shown: a glow of 1 looks the same in any light.
    pub exposure: f32,
    /// Shown as film shows it, which makes bright colours pale: what is to be orange has to be redder.
    pub film: bool,
}

impl Now<'_> {
    /// How far through its loop it is, 0 to 1.
    fn phase(&self) -> f32 {
        // In steps far finer than a picture, so that a loop on it is the same number and not nearly so.
        (((self.time + self.ask.time) / self.ask.round * 65536.).round() / 65536.).rem_euclid(1.)
    }

    /// A whole number of times something that is to happen `rate` times a second does so in a loop.
    fn times(&self, rate: f32) -> f32 {
        (rate * self.ask.speed * self.ask.round).round().max(1.)
    }

    /// Seconds from the picture's middle to its `k`th moment.
    fn off(&self, k: usize) -> f32 {
        let n = self.here.len();
        if n < 2 { 0. } else { self.open * (k as f32 / (n - 1) as f32 - 0.5) }
    }

    /// How fast its `i`th place goes.
    fn speed(&self, i: usize) -> V3 {
        match (self.here.first(), self.here.last()) {
            (Some(a), Some(b)) if self.open > 0. && self.here.len() > 1 => sub(b.at[i], a.at[i]).map(|x| x / self.open),
            _ => [0.; 3],
        }
    }

    fn mid(&self) -> &Here {
        &self.here[self.here.len() / 2]
    }

    /// How wide a pixel is where something is.
    fn pixel(&self, p: V3) -> f32 {
        self.eye.pixel(p, self.across)
    }

    /// From a place to the eye.
    fn to_eye(&self, p: V3) -> V3 {
        if self.eye.flat { self.eye.back } else { let d = sub(self.eye.at, p); let l = dot(d, d).sqrt().max(1e-9); d.map(|x| x / l) }
    }

    /// What it is made of when that is not light: the same faces at each of these times from the picture's middle.
    pub fn solid(&self, offs: &[f32]) -> Option<flying::Solid> {
        if self.ask.kind.flies() { flying::solid(self, offs) } else { water::solid(self, offs) }
    }

    pub fn made(&self) -> Glow {
        if self.ask.kind == Kind::Splash {
            return Glow { lines: water::spray(self), open: self.open, ..Glow::default() };
        }
        if flying::small(self.ask.kind) {
            return Glow { lines: flying::flecks(self), open: self.open, ..Glow::default() };
        }
        let mut g = match self.ask.kind {
            Kind::Orb => orb::made(self),
            Kind::Beam => beam::beam(self),
            Kind::Lightning => beam::lightning(self),
            Kind::Stream => beam::stream(self),
            Kind::Ring => ring::ring(self),
            Kind::Trail => ring::trail(self),
            Kind::Shield => ring::shield(self),
            Kind::Aura => aura::aura(self),
            Kind::Flame => flame::flame(self),
            Kind::Explosion => blast::blast(self),
            // Of faces, or flecks.
            _ => Glow::default(),
        };
        let k = self.ask.glow / self.exposure;
        // What is lit is no brighter for how bright its lights are.
        g.lines.iter_mut().flatten().filter(|l| l.hides == 0.).for_each(|l| l.c = l.c.map(|c| c.map(|x| x * k)));
        g.balls.iter_mut().for_each(|b| {
            let paint = b.paint.clone();
            b.paint = std::sync::Arc::new(move |p| { let c = paint(p); [c[0] * k, c[1] * k, c[2] * k, c[3]] });
            if let Some(o) = &mut b.own { o.by *= k }
        });
        g.mists.iter_mut().for_each(|m| m.glow *= k);
        g.fires.iter_mut().for_each(|f| f.1 = f.1.map(|x| x * k));
        g.chars.iter_mut().for_each(|c| c.by *= k);
        // What is too bright to look at is shown no brighter than white; what it lights knows how bright it is.
        (g.cast, g.open) = (self.ask.light * match self.ask.kind { Kind::Orb => 10., Kind::Flame => self.ask.like.casts, Kind::Explosion => 18., Kind::Lightning => 17., Kind::Shield => 5., _ => 2. }, self.open);
        g
    }
}
