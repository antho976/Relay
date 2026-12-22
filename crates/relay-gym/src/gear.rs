//! The weights the owner has (RS_SPEC.md section 2). New in Avex RS: the Kotlin app knew only one
//! "heaviest dumbbell" number and a 2.5 lb step, so it asked for 12.5, 15 and 17.5 lb. Here every
//! load the coach names comes from this list.
//!
//! Dumbbells are the owned pair weights, the load a dumbbell set logs. The machine's stack moves one
//! plate at a time ([`crate::units::PLATE_LB`] by default), from one plate up to what it holds.
//! Bodyweight has no load, and the pool has no lift in [`ExerciseUnit::Weight`] (no barbell), so
//! neither has owned loads: every operation answers `None` / `false` for them.

use crate::units::{ExerciseUnit, PLATE_LB};
use serde::{Deserialize, Serialize};

/// Loads within this many pounds are the same load (a stored 19.99 is the 20s).
pub const LOAD_EPS_LB: f64 = 0.01;

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, schemars::JsonSchema)]
pub struct Gear {
    /// The weight of each owned dumbbell pair, in pounds.
    pub dumbbells_lb: Vec<f64>,
    /// Pounds per plate on the stack.
    pub plate_lb: f64,
    /// How many plates the stack holds; `None` until the owner says.
    pub stack_plates: Option<u32>,
}

impl Default for Gear {
    /// Two 10s and two 20s (settled 2026-12-01), 15 lb plates.
    fn default() -> Self { Gear { dumbbells_lb: vec![10.0, 20.0], plate_lb: PLATE_LB, stack_plates: None } }
}

impl Gear {
    /// The owned dumbbell weights, lightest first, without repeats or nonsense.
    pub fn dumbbells(&self) -> Vec<f64> {
        let mut v: Vec<f64> = self.dumbbells_lb.iter().copied().filter(|w| w.is_finite() && *w > 0.0).collect();
        v.sort_by(f64::total_cmp);
        v.dedup_by(|a, b| (*a - *b).abs() < LOAD_EPS_LB);
        v
    }

    /// The heaviest owned pair (the Kotlin coach's "heaviest dumbbell").
    pub fn heaviest_dumbbell(&self) -> Option<f64> { self.dumbbells().last().copied() }

    /// Adds a pair; one already owned changes nothing.
    pub fn add_dumbbells(&mut self, lb: f64) {
        if lb.is_finite() && lb > 0.0 && !self.dumbbells_lb.iter().any(|w| (w - lb).abs() < LOAD_EPS_LB) {
            self.dumbbells_lb.push(lb);
        }
    }

    fn plate_ok(&self) -> bool { self.plate_lb.is_finite() && self.plate_lb > 0.0 }

    /// The plate count of `lb` when it is a whole count on the stack.
    fn whole_plates(&self, lb: f64) -> Option<u32> {
        if !self.plate_ok() || !lb.is_finite() { return None; }
        let n = (lb / self.plate_lb).round();
        let fits = n >= 1.0 && self.stack_plates.is_none_or(|max| n <= max as f64);
        ((lb - n * self.plate_lb).abs() < LOAD_EPS_LB && fits).then_some(n as u32)
    }

    /// Every owned load for a unit, lightest first, when the list is finite. A stack of unknown
    /// height has no end, so it answers `None`; use the operations below.
    pub fn loads(&self, unit: ExerciseUnit) -> Option<Vec<f64>> {
        match unit {
            ExerciseUnit::Dumbbell => Some(self.dumbbells()),
            ExerciseUnit::Plates if self.plate_ok() =>
                self.stack_plates.map(|n| (1..=n).map(|i| i as f64 * self.plate_lb).collect()),
            _ => Some(Vec::new()),
        }
    }

    /// Whether the owner can load exactly `lb` on a lift of this unit.
    pub fn is_available(&self, unit: ExerciseUnit, lb: f64) -> bool {
        match unit {
            ExerciseUnit::Dumbbell => self.dumbbells().iter().any(|w| (w - lb).abs() < LOAD_EPS_LB),
            ExerciseUnit::Plates => self.whole_plates(lb).is_some(),
            _ => false,
        }
    }

    /// The owned load closest to `lb`; on a tie the lighter one.
    pub fn nearest(&self, unit: ExerciseUnit, lb: f64) -> Option<f64> {
        if !lb.is_finite() { return None; }
        match unit {
            ExerciseUnit::Dumbbell => self.dumbbells().into_iter()
                .min_by(|a, b| (a - lb).abs().total_cmp(&(b - lb).abs()).then(a.total_cmp(b))),
            ExerciseUnit::Plates if self.plate_ok() => {
                let max = self.stack_plates.map_or(f64::INFINITY, |n| n as f64);
                if max < 1.0 { return None; }
                let x = lb / self.plate_lb;
                // Round half down: the lighter of two equally close counts.
                let n = (x - 0.5).ceil().clamp(1.0, max);
                Some(n * self.plate_lb)
            }
            _ => None,
        }
    }

    /// The lightest owned load heavier than `lb`, or `None` at the top.
    pub fn next_up(&self, unit: ExerciseUnit, lb: f64) -> Option<f64> {
        if !lb.is_finite() { return None; }
        match unit {
            ExerciseUnit::Dumbbell => self.dumbbells().into_iter().find(|w| *w > lb + LOAD_EPS_LB),
            ExerciseUnit::Plates if self.plate_ok() => {
                let n = ((lb + LOAD_EPS_LB) / self.plate_lb).floor().max(0.0) + 1.0;
                self.stack_plates.is_none_or(|max| n <= max as f64).then_some(n * self.plate_lb)
            }
            _ => None,
        }
    }

    /// The heaviest owned load lighter than `lb`, or `None` at the bottom.
    pub fn next_down(&self, unit: ExerciseUnit, lb: f64) -> Option<f64> {
        if !lb.is_finite() { return None; }
        match unit {
            ExerciseUnit::Dumbbell => self.dumbbells().into_iter().rev().find(|w| *w < lb - LOAD_EPS_LB),
            ExerciseUnit::Plates if self.plate_ok() => {
                let n = ((lb - LOAD_EPS_LB) / self.plate_lb).ceil() - 1.0;
                let n = self.stack_plates.map_or(n, |max| n.min(max as f64));
                (n >= 1.0).then_some(n * self.plate_lb)
            }
            _ => None,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::ExerciseUnit::*;

    fn owned(g: &Gear, unit: ExerciseUnit, x: Option<f64>) {
        if let Some(x) = x { assert!(g.is_available(unit, x), "{unit:?} {x} is not owned"); }
    }

    #[test]
    fn default_is_two_pairs_and_fifteen_pound_plates() {
        let g = Gear::default();
        assert_eq!(g.dumbbells(), vec![10.0, 20.0]);
        assert_eq!(g.plate_lb, 15.0);
        assert_eq!(g.heaviest_dumbbell(), Some(20.0));
    }

    #[test]
    fn dumbbell_operations() {
        let g = Gear::default();
        assert!(g.is_available(Dumbbell, 10.0) && g.is_available(Dumbbell, 20.0));
        assert!(!g.is_available(Dumbbell, 15.0) && !g.is_available(Dumbbell, 12.5));
        assert_eq!(g.nearest(Dumbbell, 14.0), Some(10.0));
        assert_eq!(g.nearest(Dumbbell, 15.0), Some(10.0)); // a tie goes lighter
        assert_eq!(g.nearest(Dumbbell, 17.5), Some(20.0));
        assert_eq!(g.nearest(Dumbbell, 100.0), Some(20.0));
        assert_eq!(g.next_up(Dumbbell, 10.0), Some(20.0));
        assert_eq!(g.next_up(Dumbbell, 12.5), Some(20.0));
        assert_eq!(g.next_up(Dumbbell, 20.0), None);
        assert_eq!(g.next_down(Dumbbell, 20.0), Some(10.0));
        assert_eq!(g.next_down(Dumbbell, 10.0), None);
        assert_eq!(g.next_down(Dumbbell, 5.0), None);
    }

    #[test]
    fn plates_move_one_at_a_time() {
        let mut g = Gear::default();
        assert!(g.is_available(Plates, 75.0));
        assert!(!g.is_available(Plates, 80.0) && !g.is_available(Plates, 0.0));
        assert_eq!(g.next_up(Plates, 75.0), Some(90.0));
        assert_eq!(g.next_up(Plates, 80.0), Some(90.0));
        assert_eq!(g.next_down(Plates, 75.0), Some(60.0));
        assert_eq!(g.next_down(Plates, 15.0), None);
        assert_eq!(g.nearest(Plates, 82.0), Some(75.0));
        assert_eq!(g.nearest(Plates, 82.5), Some(75.0));
        assert_eq!(g.nearest(Plates, 3.0), Some(15.0));
        g.stack_plates = Some(10);
        assert_eq!(g.next_up(Plates, 150.0), None);
        assert_eq!(g.nearest(Plates, 400.0), Some(150.0));
        assert_eq!(g.next_down(Plates, 400.0), Some(150.0));
        assert!(!g.is_available(Plates, 165.0));
        assert_eq!(g.loads(Plates).unwrap().len(), 10);
    }

    #[test]
    fn bodyweight_and_weight_have_no_loads() {
        let g = Gear::default();
        for u in [Bodyweight, Weight] {
            assert!(!g.is_available(u, 20.0));
            assert_eq!(g.nearest(u, 20.0), None);
            assert_eq!(g.next_up(u, 20.0), None);
            assert_eq!(g.next_down(u, 20.0), None);
        }
    }

    #[test]
    fn adding_a_pair_widens_the_list() {
        let mut g = Gear::default();
        g.add_dumbbells(25.0);
        g.add_dumbbells(20.0);
        assert_eq!(g.dumbbells(), vec![10.0, 20.0, 25.0]);
        assert_eq!(g.next_up(Dumbbell, 20.0), Some(25.0));
    }

    /// Every load a naive rule might ask for: a 2.5 lb grid, 5 lb steps, and a 10% cut from 20,
    /// against two dumbbell lists and two stacks. Whatever comes back is owned.
    #[test]
    fn no_operation_ever_names_a_load_the_owner_does_not_have() {
        let mut asks: Vec<f64> = (0..=40).map(|i| i as f64 * 2.5).collect();
        asks.extend((0..=40).map(|i| i as f64 * 5.0));
        asks.extend([18.0, 20.0 * 0.9, 20.0 * 1.1, 22.0, 12.5, 17.5, 0.0, -5.0, 0.01, 1e9, f64::NAN]);
        let gears = [
            Gear::default(),
            Gear { dumbbells_lb: vec![20.0, 10.0, 10.0, 25.0], plate_lb: 15.0, stack_plates: Some(12) },
            Gear { dumbbells_lb: vec![], plate_lb: 10.0, stack_plates: Some(1) },
        ];
        for g in &gears {
            for &x in &asks {
                for u in [Dumbbell, Plates] {
                    owned(g, u, g.nearest(u, x));
                    owned(g, u, g.next_up(u, x));
                    owned(g, u, g.next_down(u, x));
                    if let Some(up) = g.next_up(u, x) { assert!(up > x); }
                    if let Some(down) = g.next_down(u, x) { assert!(down < x); }
                }
                if let Some(d) = g.nearest(Dumbbell, x) { assert!(g.dumbbells().contains(&d)); }
            }
        }
    }
}
