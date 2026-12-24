//! What a picture's time went on, for its answer: a slow one says of itself what to change.

use std::collections::BTreeMap;
use std::sync::Mutex;
use std::time::Instant;

/// A picture that is there sooner than this says nothing of its time.
const SLOW: f64 = 5.;

/// Seconds by what was done, over all pictures of one answer; and of the drawing by what the eye met there.
#[derive(Debug, Default)]
pub struct Took {
    laps: Mutex<BTreeMap<Lap, f64>>,
    by: Mutex<BTreeMap<String, f64>>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum Lap { SetUp, Light, Meter, Rays, Card, Clean, Finish }

impl Lap {
    fn words(self) -> &'static str {
        match self {
            Lap::SetUp => "setting up",
            Lap::Light => "light and air",
            Lap::Meter => "metering",
            Lap::Rays => "drawing",
            Lap::Card => "on the card",
            Lap::Clean => "cleaning",
            Lap::Finish => "finishing",
        }
    }
}

/// So many seconds, short.
fn s(x: f64) -> String {
    if x >= 9.95 { format!("{x:.0}") } else { format!("{x:.1}") }
}

/// The three most of many, with how each is said, and none that is nothing much.
fn most(all: impl IntoIterator<Item = (String, f64)>, least: f64, say: impl Fn(f64) -> String) -> String {
    let mut all: Vec<(String, f64)> = all.into_iter().filter(|x| x.1 >= least).collect();
    all.sort_by(|a, b| b.1.total_cmp(&a.1).then_with(|| a.0.cmp(&b.0)));
    all.iter().take(3).map(|(n, x)| format!("{n} {}", say(*x))).collect::<Vec<_>>().join(", ")
}

impl Took {
    /// Counts the time since `from`; and from now on again.
    pub fn lap(&self, lap: Lap, from: &mut Instant) {
        let now = Instant::now();
        self.add(lap, (now - *from).as_secs_f64());
        *from = now;
    }

    pub fn add(&self, lap: Lap, seconds: f64) {
        *self.laps.lock().unwrap_or_else(|e| e.into_inner()).entry(lap).or_default() += seconds;
    }

    /// What of the drawing went on what the eye met: of each material's place in the scene (nothing first) the seconds.
    pub fn met(&self, spent: &[f64], name: impl Fn(usize) -> String) {
        let mut by = self.by.lock().unwrap_or_else(|e| e.into_inner());
        for (i, s) in spent.iter().enumerate().filter(|x| *x.1 > 0.) {
            *by.entry(if i == 0 { "what is behind it all".into() } else { name(i - 1) }).or_default() += s;
        }
    }

    /// In one line, when it was long. `all`: seconds since it was asked for; `made`: those before there was anything to draw,
    /// and what was made then, each with its own seconds; `draft`: it was a quick look already.
    pub fn said(&self, all: f64, made: f64, things: Vec<(String, f64)>, draft: bool) -> Option<String> {
        if all < SLOW { return None }
        let mut out = Vec::new();
        if made > all * 0.02 {
            let who = most(things, made * 0.05, s);
            out.push(format!("{} making things{}", s(made), if who.is_empty() { String::new() } else { format!(" ({who}: kept, not made again until changed)") }));
        }
        let by = self.by.lock().unwrap_or_else(|e| e.into_inner());
        let whole: f64 = by.values().sum::<f64>().max(1e-9);
        for (lap, x) in self.laps.lock().unwrap_or_else(|e| e.into_inner()).iter().filter(|l| *l.1 > all * 0.02) {
            let who = if *lap == Lap::Rays { most(by.iter().map(|(n, x)| (n.clone(), *x / whole)), 0.05, |x| format!("{:.0}%", x * 100.)) } else { String::new() };
            out.push(format!("{} {}{}", s(*x), lap.words(), if who.is_empty() { String::new() } else { format!(" ({who})") }));
        }
        let quick = if draft { "" } else { ". draft=True is a quick look" };
        Some(format!("{} s: {}{quick}", s(all), out.join(", ")))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_slow_picture_says_what_it_was_slow_with_and_a_quick_one_nothing() {
        let t = Took::default();
        t.add(Lap::Rays, 40.);
        t.add(Lap::Clean, 2.);
        t.add(Lap::Meter, 0.1);
        t.met(&[1., 3., 0., 6.], |i| ["SM_Land", "SM_Tree", "SM_Grass"][i].to_string());
        assert_eq!(t.said(60., 18., vec![("SM_Rock".into(), 15.2), ("SM_Pot".into(), 0.1)], false).unwrap(),
            "60 s: 18 making things (SM_Rock 15: kept, not made again until changed), 40 drawing (SM_Grass 60%, SM_Land 30%, what is behind it all 10%), 2.0 cleaning. draft=True is a quick look");
        assert!(t.said(4.9, 0., Vec::new(), false).is_none());
    }
}
