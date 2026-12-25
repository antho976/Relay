//! What an answer needs of a figure. A picture of one that stands needs none of its clips, nor what cloth and hair do in
//! them, which take longer to make than all the rest of it; a look at one clip needs no other. What was left out is said
//! ([`crate::engine::Made::unmade`]), and a build, a check and a file always make all of it.

use crate::engine::Made;
use crate::recipe::{Act, ClipRecipe};
use serde_json::{json, Value};
use std::cell::RefCell;

#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub enum Want {
    #[default]
    All,
    /// As it stands, in no clip.
    Still,
    /// In these clips.
    In(Vec<String>),
}

impl Want {
    /// In one clip, or in none.
    pub fn of(clip: Option<&str>) -> Want {
        clip.map_or(Want::Still, |c| Want::In(vec![c.into()]))
    }

    /// What two answers from one figure need of it.
    pub fn and(self, o: Want) -> Want {
        match (self, o) {
            (Want::All, _) | (_, Want::All) => Want::All,
            (Want::Still, o) | (o, Want::Still) => o,
            (Want::In(mut a), Want::In(b)) => {
                b.into_iter().for_each(|n| if !a.contains(&n) { a.push(n) });
                a.sort_unstable();
                Want::In(a)
            }
        }
    }

    /// Which of a recipe's clips that is, each with those it starts from. One the recipe has not is looked for among all.
    pub fn clips(&self, all: &[ClipRecipe]) -> Vec<bool> {
        let place = |n: &str, before: usize| all[..before].iter().position(|c| c.name == n);
        let mut on = vec![*self == Want::All; all.len()];
        let Want::In(names) = self else { return on };
        let Some(mut todo) = names.iter().map(|n| place(n, all.len())).collect::<Option<Vec<usize>>>() else { return vec![true; all.len()] };
        while let Some(i) = todo.pop() {
            if std::mem::replace(&mut on[i], true) { continue }
            todo.extend(all[i].acts.iter().flat_map(|(a, _)| needs(a)).filter_map(|n| place(n, i)));
        }
        on
    }
}

/// What was left out of the figures of an answer.
#[derive(Default)]
pub(crate) struct Left {
    clips: Vec<String>,
    /// Clothes are given shapes for deep poses, chosen among all the clips: those of the clip it is in may lack some.
    folds: bool,
}

impl Left {
    pub fn add(&mut self, m: &Made) {
        m.unmade.iter().for_each(|n| if !self.clips.contains(n) { self.clips.push(n.clone()) });
        self.folds |= !m.unmade.is_empty() && !m.figure.clips.is_empty() && m.figure.mesh.u32s("worn").is_some_and(|w| w.iter().any(|w| *w > 0));
    }

    pub fn say(&self, v: &mut Value) {
        if self.clips.is_empty() { return }
        let folds = if self.folds { ", and may put right what comes through cloth here" } else { "" };
        v["not_looked_at"] = json!(format!("clips {}: not made for this, so not judged; build makes them all{folds}", self.clips.join(", ")));
    }
}

/// An answer from as much of a figure as it needs, which says what was left out: `make` puts that in what it is given.
/// What is wrong is said by all of it, for some of what it has not may only not have been made.
pub(crate) fn enough(want: Want, make: impl Fn(&Want, &RefCell<Left>) -> Result<Value, Value>) -> Result<Value, Value> {
    let left = RefCell::default();
    let mut v = match make(&want, &left) {
        Err(_) if !left.borrow().clips.is_empty() => return make(&Want::All, &RefCell::default()),
        v => v?,
    };
    left.borrow().say(&mut v);
    Ok(v)
}

/// The clips of the same figure that an act takes from.
pub(crate) fn needs(a: &Act) -> Vec<&str> {
    match a {
        Act::Use { path: None, clip, .. } => clip.iter().map(String::as_str).collect(),
        Act::Layer { clip, .. } => vec![clip],
        Act::Walk(w) => w.start.iter().chain(&w.stop).map(String::as_str).filter(|n| !n.is_empty()).collect(),
        Act::Turn { stand, .. } if !stand.is_empty() => vec![stand],
        Act::Go(g) if !g.start.is_empty() => vec![&g.start],
        Act::Play(p) if !p.start.is_empty() => vec![&p.start],
        Act::Polish(p) => p.needs(),
        Act::Roam(r) => [&r.start, &r.stop].into_iter().map(String::as_str).filter(|n| !n.is_empty()).collect(),
        _ => Vec::new(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::engine::Engine;

    const TEXT: &str = "f = Figure('A')\nf.human(tris=8000)\nf.wear('Suit', ['spine'], out=.004)\nf.done()\nf.clip('Ease', loop=True).idle(.5)\nf.clip('Go').use(clip='Ease')\nf.clip('Kneel').go('kneel', knees=1)\n";

    fn made(e: &Engine, text: &str, want: &Want) -> Made {
        let r = e.recipe("t.star", text).unwrap();
        e.figures_for(None, &r, &[], want).unwrap_or_else(|e| panic!("{e}")).remove(0)
    }

    #[test]
    fn only_what_is_asked_for_is_made() {
        let e = Engine::default();
        let names = |m: &Made| m.figure.clips.iter().map(|c| c.name.clone()).collect::<Vec<_>>();
        let still = made(&e, TEXT, &Want::Still);
        assert_eq!((names(&still), still.unmade.join(" ")), (vec![], "Ease Go Kneel".into()));
        // With the one it starts from.
        let go = made(&e, TEXT, &Want::of(Some("Go")));
        assert_eq!((names(&go).join(" "), go.unmade.join(" ")), ("Ease Go".into(), "Kneel".into()));
        // One that is not there is looked for in all of them.
        assert!(made(&e, TEXT, &Want::of(Some("Run"))).unmade.is_empty());
        let all = e.figures(None, &e.recipe("t.star", TEXT).unwrap(), &[]).unwrap().remove(0);
        assert_eq!((names(&all).len(), all.unmade.len()), (3, 0));
        assert!(all.key != still.key && all.key != go.key && go.key != still.key);
        // The same after a build as before one, and a build the same as if nobody had looked before.
        assert!(made(&e, TEXT, &Want::Still).figure.clips.is_empty());
        let new = made(&Engine::default(), TEXT, &Want::All);
        assert_eq!(crate::rig::glb::write(&all.figure), crate::rig::glb::write(&new.figure));
        // What is wrong with a clip is not in the way of a look at it as it stands, and is said by a build.
        let bad = format!("{TEXT}f.clip('Wag').key(.2, 'tail', (20, 0, 0))\n");
        assert_eq!(made(&e, &bad, &Want::Still).unmade.len(), 4);
        assert!(e.figures(None, &e.recipe("t.star", &bad).unwrap(), &[]).is_err());
    }

    #[test]
    fn one_whose_cloth_swings_is_made_with_all() {
        let text = "f = Figure('A')\nf.human(tris=8000)\nf.add(cloth.cape(.9, on=f, fabric='silk'), 'Veil', bone='spine_05', swing=True)\nf.done()\nf.clip('A', loop=True).idle(.3)\nf.clip('B', loop=True).idle(.3)\n";
        let e = Engine::default();
        assert_eq!(made(&e, text, &Want::Still).unmade.len(), 2);
        assert_eq!(made(&e, text, &Want::of(Some("A"))).figure.clips.len(), 2);
    }
}
