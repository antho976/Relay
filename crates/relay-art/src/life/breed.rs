//! What makes one bird not another: how long its legs are, how round it is, what its beak, eye,
//! wings, tail and feet are like. The sliders of `f.beast("robin")` are shares of these.

pub struct Breed {
    pub name: &'static str,
    /// How much shorter its bare legs are than a crow's, in heights of a crow.
    pub low: f32,
    /// How deep its breast is, how thick its neck, and how long that is, of a crow's.
    pub chest: f32,
    pub throat: f32,
    pub neck: f32,
    pub head: f32,
    /// Its beak: how long, how high and how wide.
    pub beak: [f32; 3],
    pub eye: f32,
    /// How far a brow stands out over that, 0 to 1.
    pub brow: f32,
    /// How thick its thighs are in their feathers, its bare legs, how long its toes and claws are.
    pub thigh: f32,
    pub leg: f32,
    pub toe: f32,
    pub claw: f32,
    /// Two toes ahead and two behind, or webs between those ahead.
    pub yoke: bool,
    pub web: bool,
    /// Its wings: how long, how broad, and how long the hand's feathers are against the rest.
    pub wings: f32,
    pub broad: f32,
    pub hand: f32,
    /// Its tail: how long, how wide its feathers are, and how much shorter the outer ones are.
    pub tail: f32,
    pub vane: f32,
    pub steps: f32,
    /// How many feathers lie side by side from its back to its belly.
    pub many: f32,
}

const CROW: Breed = Breed { name: "bird", low: 0.045, chest: 1.0, throat: 1.10, neck: 0.90, head: 1.0, beak: [1.0, 1.0, 1.0], eye: 1.0, brow: 0.15, thigh: 1.0, leg: 1.0, toe: 0.95, claw: 0.9, yoke: false, web: false, wings: 1.0, broad: 1.0, hand: 1.0, tail: 0.95, vane: 1.0, steps: 0.10, many: 21. };

pub const BREEDS: [Breed; 5] = [
    CROW,
    Breed { name: "eagle", low: 0.095, chest: 1.10, throat: 1.18, neck: 0.80, head: 0.92, beak: [0.86, 1.04, 1.06], eye: 1.0, brow: 1.0, thigh: 1.30, leg: 1.55, toe: 1.05, claw: 1.65, wings: 1.12, broad: 1.18, hand: 1.02, tail: 0.88, vane: 1.35, steps: 0.08, many: 26., ..CROW },
    Breed { name: "gull", low: 0.080, chest: 1.04, throat: 1.12, neck: 0.80, head: 0.98, beak: [0.95, 0.80, 0.78], eye: 0.92, brow: 0.35, thigh: 0.88, leg: 0.88, toe: 0.95, claw: 0.55, web: true, wings: 1.10, broad: 0.88, hand: 1.14, tail: 0.74, vane: 1.10, steps: 0.0, many: 26., ..CROW },
    Breed { name: "robin", low: 0.125, chest: 1.24, throat: 1.34, neck: 0.72, head: 1.20, beak: [0.52, 0.50, 0.55], eye: 1.18, brow: 0., thigh: 0.92, leg: 0.58, toe: 0.86, claw: 0.55, wings: 0.88, broad: 1.0, hand: 0.90, tail: 0.86, vane: 1.0, steps: 0.02, many: 17., ..CROW },
    Breed { name: "parrot", low: 0.135, chest: 1.02, throat: 1.30, neck: 0.82, head: 1.26, beak: [0.80, 1.12, 1.25], eye: 0.82, brow: 0., thigh: 1.0, leg: 1.30, toe: 0.95, claw: 0.95, yoke: true, wings: 1.0, broad: 1.0, hand: 1.02, tail: 1.65, vane: 0.92, steps: 0.62, many: 19., ..CROW },
];

pub fn of(kind: &str) -> &'static Breed { BREEDS.iter().find(|b| b.name == kind).unwrap_or(&BREEDS[0]) }

pub fn is(kind: &str) -> bool { BREEDS.iter().any(|b| b.name == kind) }
