//! Manners: a word for how a body carries itself, as numbers for its steps and for how it holds itself.
//! A walk, a run and a stand all read the same word here, so one who is old is old whatever it does.

/// The words, the first for none.
pub const STYLES: [&str; 19] = ["", "sneak", "limp", "tired", "heavy", "proud", "scared", "drunk", "old", "elegant", "wounded", "cocky", "wary", "angry", "happy", "sad", "pushing", "wading", "balancing"];

/// What a manner makes of steps, times what they are without it, and of a body's bearing, in degrees on top.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Manner {
    /// How long its steps are, how long a walking foot stands (none: as others do), how high it is lifted.
    pub long: f64,
    pub stand: Option<f64>,
    pub lift: f64,
    pub bob: f64,
    pub sway: f64,
    /// Hips turned with the step, dropped on the free side; the chest turned against them, and tipped.
    pub twist: f64,
    pub list: f64,
    pub turn: f64,
    pub roll: f64,
    pub swing: f64,
    /// How far apart its feet go, 1 under its hips; how much lower its hips are, in legs.
    pub narrow: Option<f64>,
    pub crouch: f64,
    /// How hard it lands on its heels and leaves its toes; a landing so steep, whatever the speed.
    pub strike: f64,
    pub push: f64,
    pub lands: Option<f64>,
    /// Feet turned out.
    pub toes: f64,
    /// Leant from the ankles, bent in the back, tipped to its left; its head down.
    pub lean: f64,
    pub hunch: f64,
    pub tilt: f64,
    pub nod: f64,
    /// Shoulders up and forward.
    pub up: f64,
    pub fore: f64,
    /// Arms off the body, elbows folded more, wrists bent to the palm.
    pub out: f64,
    pub fold: f64,
    pub wrist: f64,
    /// Not sure of its way: how much it wanders over it, and how much it looks about.
    pub wander: f64,
    pub look: f64,
    /// Hands shut: 0 loose, 1 fists, below 0 open.
    pub fist: f64,
    /// How much further behind its hips its feet are put down, as a share of a step.
    pub behind: f64,
    /// Arms that do not swing: each hand's way out from ahead and up, how far, its elbow out; the palms ahead, at what is before it.
    pub arms: Option<[[f32; 4]; 2]>,
    pub palms: bool,
    /// How much of what it can carry it does, from 0 to 1 and a half, and whether that is before it.
    pub load: f64,
    pub before: bool,
}

pub const NONE: Manner = Manner {
    long: 1., stand: None, lift: 1., bob: 1., sway: 1., twist: 1., list: 1., turn: 1., roll: 1., swing: 1., narrow: None, crouch: 0., strike: 1., push: 1., lands: None, toes: 0.,
    lean: 0., hunch: 0., tilt: 0., nod: 0., up: 0., fore: 0., out: 0., fold: 0., wrist: 0., wander: 0., look: 0., fist: 0., behind: 0., arms: None, palms: false, load: 0., before: false,
};

impl Manner {
    /// Of a walk: by its word and under what it carries. `long`: its legs, in metres.
    pub fn by(w: &crate::recipe::Walk, long: f64) -> Manner {
        let mut m = Manner::of(w.style.as_deref());
        let before = w.stance.as_deref() == Some("carry");
        // Thirty-five kilograms before it are much for a grown body, seventy over its shoulder; for a small one less.
        let most = if before { 35. } else { 70. } * (long / 0.9).powi(3);
        let q = match (w.load, w.stance.as_deref()) { (Some(kg), _) => (kg / most).min(1.5), (None, Some("carry")) => 0.35, (None, Some("shoulder")) => 0.8, _ => return m };
        m.load = q;
        m.before = before;
        // Shorter steps, longer on both feet, softer knees; over each foot in turn, and hardly up between them.
        m.long *= 1. - 0.13 * q;
        m.stand = Some(m.stand.unwrap_or(0.62) + 0.035 * q);
        m.lift *= 1. - 0.25 * q;
        m.bob *= 1. - 0.25 * q;
        m.sway *= 1. + 0.55 * q;
        m.turn *= 1. - 0.4 * q;
        m.swing *= 1. - 0.3 * q;
        m.crouch += 0.022 * q;
        m.strike *= 1. - 0.35 * q;
        m.push *= 1. - 0.12 * q;
        m.narrow = Some(m.narrow.unwrap_or(0.68) * (1. + 0.35 * q));
        if before {
            // Leant back until it is over its feet with what it holds, that drawing its shoulders down.
            m.lean -= 8. * q; m.hunch -= 3.5 * q; m.nod += 7.5 * q; m.up -= 5. * q; m.fore += 6. * q;
        } else {
            // A pack is behind it all, and it goes under that; what lies on a shoulder is all but over its feet already.
            let under = if w.stance.as_deref() == Some("shoulder") { 4. } else { 20. };
            m.lean += under * q; m.hunch += 5. * q; m.nod -= (1. + under * 0.9) * q; m.up += 2. * q;
        }
        m
    }
    pub fn of(word: Option<&str>) -> Manner {
        match word.unwrap_or("") {
            "sneak" => Manner { long: 0.9, stand: Some(0.66), lift: 2.1, bob: 0.4, sway: 0.8, twist: 0.8, list: 0.6, turn: 0.6, swing: 0.35, narrow: Some(0.85), crouch: 0.13, push: 0.6, lands: Some(5.), lean: 11., hunch: 14., nod: 2., up: 3., fore: 6., out: 5., fold: 48., look: 0.4, ..NONE },
            "limp" => Manner { long: 0.8, stand: Some(0.66), lift: 0.7, bob: 0.6, sway: 1.2, twist: 0.7, list: 0.5, turn: 0.7, swing: 0.6, narrow: Some(0.95), crouch: 0.01, strike: 0.7, push: 0.7, hunch: 6., nod: 4., out: 3., fold: 12., ..NONE },
            "tired" => Manner { long: 0.9, stand: Some(0.68), lift: 0.6, bob: 1.15, sway: 1.7, twist: 0.8, list: 1.5, turn: 0.8, roll: 1.4, swing: 0.6, narrow: Some(1.), crouch: 0.02, strike: 0.5, push: 0.7, lean: 2., hunch: 17., nod: 28., up: -5., fore: 9., fold: -5., wrist: 6., ..NONE },
            "heavy" => Manner { long: 1.02, stand: Some(0.67), lift: 1.2, bob: 1.8, sway: 2.6, twist: 1.5, list: 1.2, turn: 1.3, roll: 1.6, swing: 0.8, narrow: Some(1.35), crouch: 0.03, strike: 0.6, push: 0.8, toes: 7., lean: -1., hunch: -1., up: 1., fore: 5., out: 17., fold: 12., ..NONE },
            "proud" => Manner { stand: Some(0.6), lift: 1.1, bob: 1.1, sway: 1.1, twist: 1.4, turn: 1.6, swing: 1.25, narrow: Some(0.6), lean: -1.5, hunch: -8., nod: -3., up: -1., fore: -8., out: 4., ..NONE },
            "scared" => Manner { long: 0.8, stand: Some(0.64), bob: 0.6, sway: 0.6, twist: 0.4, list: 0.5, turn: 0.4, swing: 0.2, narrow: Some(0.65), crouch: 0.05, strike: 0.5, push: 0.7, lean: 3., hunch: 12., nod: 2., up: 9., fore: 9., look: 1., ..NONE },
            "drunk" => Manner { long: 0.82, stand: Some(0.66), lift: 1.1, sway: 2.2, twist: 1.3, list: 1.5, turn: 1.3, roll: 1.8, swing: 0.8, narrow: Some(1.3), crouch: 0.02, strike: 0.5, push: 0.75, toes: 6., lean: 1., hunch: 6., nod: 17., up: -4., fore: 3., out: 13., fold: 14., wrist: 10., wander: 1.3, ..NONE },
            "old" => Manner { long: 0.68, stand: Some(0.70), lift: 0.4, bob: 0.6, sway: 1.3, twist: 0.5, list: 0.8, turn: 0.5, swing: 0.45, narrow: Some(1.15), crouch: 0.05, strike: 0.4, push: 0.5, toes: 5., lean: 4., hunch: 24., nod: 9., up: 2., fore: 10., out: 3., fold: 24., wrist: 6., ..NONE },
            "elegant" => Manner { stand: Some(0.61), bob: 0.9, sway: 1.2, twist: 1.7, list: 1.6, turn: 1.1, swing: 0.9, narrow: Some(0.3), push: 1.05, lean: -0.5, hunch: -6., nod: -3., up: -3., fore: -4., out: 3., wrist: -12., ..NONE },
            "wounded" => Manner { long: 0.74, stand: Some(0.68), lift: 0.55, bob: 0.9, sway: 1.5, twist: 0.6, list: 0.9, turn: 0.6, swing: 0.5, narrow: Some(1.05), crouch: 0.04, strike: 0.4, push: 0.6, lean: 5., hunch: 19., tilt: 7., nod: 17., up: 3., fore: 7., fold: 10., wander: 0.25, ..NONE },
            "cocky" => Manner { stand: Some(0.63), bob: 1.3, sway: 2.0, twist: 1.2, list: 1.2, turn: 2.1, roll: 3.3, swing: 1.15, narrow: Some(1.1), toes: 6., lean: -3., hunch: -5., nod: -5., up: 1., fore: -3., out: 12., fold: 6., ..NONE },
            "wary" => Manner { long: 0.92, stand: Some(0.64), bob: 0.6, sway: 0.8, twist: 0.7, list: 0.7, turn: 0.6, swing: 0.5, narrow: Some(0.9), crouch: 0.045, strike: 0.6, push: 0.8, lean: 4., hunch: 7., nod: -1., up: 3., fore: 5., out: 6., fold: 34., look: 1., fist: 0.3, ..NONE },
            "angry" => Manner { long: 1.05, bob: 1.35, sway: 1.1, twist: 1.2, turn: 1.3, roll: 1.4, swing: 1.05, narrow: Some(0.95), strike: 1.1, lean: 5., hunch: 7., nod: 7., up: 7., fore: 5., out: 9., fold: 18., fist: 1., ..NONE },
            "happy" => Manner { bob: 1.6, lift: 1.2, list: 1.3, turn: 1.3, roll: 1.6, swing: 1.3, narrow: Some(0.75), push: 1.1, lean: -1., hunch: -5., nod: -4., up: 1., fore: -3., out: 5., fold: 8., ..NONE },
            "sad" => Manner { long: 0.84, stand: Some(0.66), lift: 0.5, bob: 0.7, sway: 1.1, twist: 0.7, turn: 0.6, swing: 0.45, narrow: Some(0.7), crouch: 0.01, strike: 0.5, push: 0.7, lean: 1., hunch: 13., nod: 35., up: -2., fore: 11., wrist: 6., ..NONE },
            // Against something heavy at its chest, a cart or a block: long and low, its feet far behind it.
            "pushing" => Manner { long: 0.88, stand: Some(0.70), lift: 0.6, bob: 0.4, sway: 1.3, twist: 0.8, list: 0.8, turn: 0.35, swing: 0., narrow: Some(1.05), crouch: 0.10, strike: 0.3, push: 1.1, lands: Some(4.), lean: 27., hunch: -2., nod: -14., up: 2., fore: 13., fist: -1., behind: 0.42, arms: Some([[-2., -11., 0.78, 30.], [-2., -11., 0.76, 30.]]), palms: true, ..NONE },
            // Through water or snow to its thighs: its arms over it, its legs lifted out and each step pushed through.
            "wading" => Manner { long: 0.86, stand: Some(0.66), lift: 4.2, bob: 0.8, sway: 2.2, twist: 1.9, list: 0.9, turn: 1.9, roll: 1.5, swing: 0., narrow: Some(1.25), crouch: 0.02, strike: 0.3, push: 0.8, lands: Some(2.), lean: 7., hunch: 5., nod: 5., up: 5., arms: Some([[64., -34., 0.74, 34.], [68., -30., 0.72, 34.]]), ..NONE },
            // Along a beam or a wall's top: one foot before the other, the arms out, its eyes on it.
            "balancing" => Manner { long: 0.52, stand: Some(0.70), lift: 1.1, bob: 0.5, sway: 0.35, twist: 0.5, list: 0.5, turn: 0.4, swing: 0., narrow: Some(0.), crouch: 0.03, strike: 0.2, push: 0.6, lands: Some(3.), lean: 1., hunch: 3., nod: 34., up: 2., wander: 0.12, fist: -0.4, arms: Some([[82., 2., 0.92, 12.], [80., -2., 0.92, 12.]]), ..NONE },
            _ => NONE,
        }
    }
}
