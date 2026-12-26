//! One limit for all that is kept between calls. Each store ([`crate::cache::Lru`]) has a cap of its own, but there are a
//! dozen of them, and figures, their bakes and their noise went by how many they were, not by how large: 22 models left
//! gigabytes with a cap of one. So every store is known here, every use of anything in one is counted by one count, and
//! after a call whatever was used longest ago, in whichever store, is let go of until the program holds no more than its
//! limit ([`within`]): all that one call was the last to use at a time, for a model is of little use by halves. How much that is is asked of the C library and not added up, so nothing is left out of the sum.
//!
//! What an edit starts from is never let go of for the limit's sake, however large it is: all that the recipe worked on
//! now used in its last few edits ([`Calls`]), and the one before it too where work goes from one to the other and back,
//! as two agents' does. Going through twenty models one after the other holds on to one.

use std::sync::atomic::{AtomicU64, Ordering::Relaxed};
use std::sync::{Arc, Mutex, Weak};

/// A store as it is seen from here.
pub trait Store: Send + Sync {
    /// When what was used longest ago in it was used.
    fn oldest(&self) -> Option<u64>;
    /// Lets go of all that was last used before use `at`, and answers how many that were.
    fn drop_before(&self, at: u64) -> usize;
    /// How many things are in it.
    fn many(&self) -> usize;
}

static STORES: Mutex<Vec<Weak<dyn Store>>> = Mutex::new(Vec::new());
/// Uses of anything kept so far.
static USES: AtomicU64 = AtomicU64::new(0);
/// Things put into a store so far.
static MADE: AtomicU64 = AtomicU64::new(0);

/// The number of a use, larger than all before it.
pub fn used() -> u64 { USES.fetch_add(1, Relaxed) + 1 }

pub fn made() { MADE.fetch_add(1, Relaxed); }

pub fn know(s: Weak<dyn Store>) {
    let mut all = STORES.lock().unwrap_or_else(|e| e.into_inner());
    all.retain(|s| s.strong_count() > 0);
    all.push(s);
}

/// Bytes this program has taken from the C library and not given back; `None` where it does not say.
pub fn live() -> Option<usize> {
    #[cfg(all(target_os = "linux", target_env = "gnu"))]
    {
        #[repr(C)]
        struct Info { arena: usize, ordblks: usize, smblks: usize, hblks: usize, hblkhd: usize, usmblks: usize, fsmblks: usize, uordblks: usize, fordblks: usize, keepcost: usize }
        extern "C" { fn mallinfo2() -> Info; }
        // SAFETY: takes nothing, answers a plain struct, and may be called at any time from any thread.
        let i = unsafe { mallinfo2() };
        Some(i.hblkhd + i.uordblks)
    }
    #[cfg(not(all(target_os = "linux", target_env = "gnu")))]
    None
}

/// So many of the last calls that made something have all they used kept.
const CALLS: usize = 3;
/// So many calls back what each was the last to use is told apart.
const BEGAN: usize = 256;
/// So many recipes back one is known to have been worked on before.
const RECIPES: usize = 4;

/// What is in hand: the recipes worked on last and the calls that made something last, each with the use it began at.
#[derive(Default)]
pub struct Calls {
    /// The one worked on now last; and whether that was come back to.
    on: Vec<(String, u64)>,
    back: bool,
    from: Vec<u64>,
    made: u64,
    /// Where calls began, in order.
    began: Vec<u64>,
}

impl Calls {
    /// After a call about `on` that began at use `from`: from which use on things are in hand.
    pub fn after(&mut self, on: &str, from: u64) -> u64 {
        if !on.is_empty() && self.on.last().is_none_or(|x| x.0 != on) {
            let had = self.on.iter().position(|x| x.0 == on).map(|i| self.on.remove(i));
            self.back = had.is_some();
            self.on.push(had.unwrap_or_else(|| (on.to_string(), from)));
            if self.on.len() > RECIPES { self.on.remove(0); }
        }
        let i = self.began.partition_point(|x| *x < from);
        self.began.insert(i, from);
        if self.began.len() > BEGAN { self.began.remove(0); }
        let made = MADE.load(Relaxed);
        if made != self.made {
            self.made = made;
            self.from.push(from);
            if self.from.len() > CALLS { self.from.remove(0); }
        }
        let recipes = self.on.iter().rev().take(if self.back { 2 } else { 1 }).map(|x| x.1).min().unwrap_or(0);
        recipes.max(self.from.iter().copied().min().unwrap_or(0))
    }

    /// Where the calls before what is in hand began, in order, and where that does.
    pub fn steps(&self, hand: u64) -> Vec<u64> {
        self.began.iter().copied().filter(|x| *x < hand).chain([hand]).collect()
    }
}

/// The number the next use will have.
pub fn next() -> u64 { USES.load(Relaxed) + 1 }

/// How many things are kept, in all stores together.
pub fn many() -> usize { stores().iter().map(|s| s.many()).sum() }

fn stores() -> Vec<Arc<dyn Store>> { STORES.lock().unwrap_or_else(|e| e.into_inner()).iter().filter_map(Weak::upgrade).collect() }

/// Lets go of what was used longest ago until no more than `most` bytes are taken: all that was last used before the first
/// of `steps` ([`Calls::steps`]), then before the next. Answers how many things went.
pub fn within(most: usize, steps: &[u64]) -> usize {
    down(&stores(), &live, most, steps)
}

/// Where the calls before what is in hand began, and where that does, as of the last call ([`Calls::steps`]). Nobody said: nothing is known to be done with.
static STEPS: Mutex<Vec<u64>> = Mutex::new(Vec::new());

pub fn steps_are(steps: &[u64]) { *STEPS.lock().unwrap_or_else(|e| e.into_inner()) = steps.to_vec() }

/// Lets go of about `short` bytes of what earlier calls left, longest ago first, and never of what is in hand: a call that
/// has to wait has time, and what the next edit starts from would only be made once more. Answers how many things went.
pub fn spare(short: usize) -> usize {
    let steps = STEPS.lock().unwrap_or_else(|e| e.into_inner()).clone();
    spare_in(&stores(), &live, short, &steps)
}

fn spare_in(stores: &[Arc<dyn Store>], live: &dyn Fn() -> Option<usize>, short: usize, steps: &[u64]) -> usize {
    live().map_or(0, |n| down(stores, live, n.saturating_sub(short), steps))
}

/// The same thing by thing, whatever is in hand: for a call that would not have room beside it.
pub fn down_to(most: usize) -> usize { one_by_one(&stores(), &live, most) }

fn one_by_one(stores: &[Arc<dyn Store>], live: &dyn Fn() -> Option<usize>, most: usize) -> usize {
    let mut gone = 0;
    while live().is_some_and(|n| n > most) {
        let Some(at) = stores.iter().filter_map(|s| s.oldest()).min() else { break };
        gone += stores.iter().map(|s| s.drop_before(at + 1)).sum::<usize>();
    }
    gone
}

fn down(stores: &[Arc<dyn Store>], live: &dyn Fn() -> Option<usize>, most: usize, steps: &[u64]) -> usize {
    let mut gone = 0;
    for at in steps {
        // The C library goes through all it has free to answer: only asked where something would go.
        if !stores.iter().any(|s| s.oldest().is_some_and(|x| x < *at)) { continue }
        if live().is_none_or(|n| n <= most) { break }
        gone += stores.iter().map(|s| s.drop_before(*at)).sum::<usize>();
    }
    gone
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::AtomicUsize;

    /// A store of its own, that no other test's limit reaches: each thing in it takes ten bytes.
    struct Few(Mutex<Vec<(u64, u8)>>, Arc<AtomicUsize>);

    impl Few {
        fn of(live: &Arc<AtomicUsize>, all: &[(u64, u8)]) -> Arc<Few> {
            live.fetch_add(all.len() * 10, Relaxed);
            Arc::new(Few(Mutex::new(all.to_vec()), live.clone()))
        }
        fn has(&self) -> Vec<u8> { self.0.lock().unwrap().iter().map(|x| x.1).collect() }
    }

    impl Store for Few {
        fn oldest(&self) -> Option<u64> { self.0.lock().unwrap().iter().map(|x| x.0).min() }
        fn many(&self) -> usize { self.0.lock().unwrap().len() }
        fn drop_before(&self, at: u64) -> usize {
            let mut all = self.0.lock().unwrap();
            let was = all.len();
            all.retain(|x| x.0 >= at);
            self.1.fetch_sub((was - all.len()) * 10, Relaxed);
            was - all.len()
        }
    }

    #[test]
    fn what_was_used_longest_ago_goes_first_from_whichever_store() {
        let live = Arc::new(AtomicUsize::new(0));
        let (a, b) = (Few::of(&live, &[(1, 1), (4, 4), (6, 6)]), Few::of(&live, &[(2, 2), (3, 3), (5, 5)]));
        let stores: Vec<Arc<dyn Store>> = vec![a.clone(), b.clone()];
        let now = { let l = live.clone(); move || Some(l.load(Relaxed)) };
        // Calls began at 1, 3 and 6: what one of them was the last to use goes together.
        assert_eq!(down(&stores, &now, 60, &[1, 3, 6, 9]), 0, "it is no more than the limit");
        assert_eq!(down(&stores, &now, 55, &[1, 3, 6, 9]), 2);
        assert_eq!((a.has(), b.has()), (vec![4, 6], vec![3, 5]));
        // Nothing where the C library does not say how much there is.
        assert_eq!(down(&stores, &|| None, 5, &[1, 3, 6]), 0);
        // What is in hand, from the last step on, stays however little there may be.
        assert_eq!(down(&stores, &now, 5, &[1, 3, 6]), 3);
        assert_eq!((a.has(), b.has()), (vec![6], vec![]));
    }

    #[test]
    fn a_call_that_waits_for_room_takes_nothing_that_is_in_hand() {
        let live = Arc::new(AtomicUsize::new(0));
        let a = Few::of(&live, &[(1, 1), (4, 4), (6, 6)]);
        let stores: Vec<Arc<dyn Store>> = vec![a.clone()];
        let now = { let l = live.clone(); move || Some(l.load(Relaxed)) };
        // Nobody said what is done with, as where no daemon serves: all of it stays.
        assert_eq!(spare_in(&stores, &now, 1000, &[]), 0);
        // No more than is asked for, the oldest first; and what is in hand from 6 on not at all.
        assert_eq!(spare_in(&stores, &now, 10, &[2, 5, 6]), 1);
        assert_eq!(a.has(), vec![4, 6]);
        assert_eq!(spare_in(&stores, &now, 1000, &[2, 5, 6]), 1);
        assert_eq!(a.has(), vec![6]);
    }

    #[test]
    fn what_makes_room_for_a_call_is_the_oldest_and_no_more_of_it_than_that() {
        let live = Arc::new(AtomicUsize::new(0));
        let (a, b) = (Few::of(&live, &[(1, 1), (4, 4)]), Few::of(&live, &[(2, 2), (3, 3)]));
        let stores: Vec<Arc<dyn Store>> = vec![a.clone(), b.clone()];
        let now = live.load(Relaxed);
        let one = now / 4;
        one_by_one(&stores, &|| Some(live.load(Relaxed)), now - 2 * one);
        assert_eq!((a.has(), b.has()), (vec![4], vec![3]));
        one_by_one(&stores, &|| Some(live.load(Relaxed)), 0);
        assert_eq!((a.has(), b.has()), (vec![], vec![]));
    }

    #[test]
    fn looking_again_at_the_same_thing_keeps_what_its_next_edit_starts_from() {
        // By a program of its own: what the other tests make would count too.
        if std::env::var_os("RELAY_ART_ALONE").is_none() {
            let me = std::process::Command::new(std::env::current_exe().unwrap()).args(["--exact", "keep::tests::looking_again_at_the_same_thing_keeps_what_its_next_edit_starts_from"]).env("RELAY_ART_ALONE", "1").output().unwrap();
            let said = String::from_utf8_lossy(&me.stdout);
            assert!(me.status.success() && said.contains("1 passed"), "{said}");
            return;
        }
        let mut c = Calls::default();
        let mut call = |on: &str, from: u64, makes: bool| { if makes { made() } c.after(on, from) };
        assert_eq!(call("a", 10, true), 10);
        // Ten calls that made nothing: still the first is what an edit starts from.
        for i in 0..10 { assert_eq!(call("a", 20 + i, false), 10) }
        // The next recipe has the place to itself, until work goes back to the one before: then both stay.
        assert_eq!(call("b", 40, true), 40);
        assert_eq!(call("a", 50, false), 10);
        assert_eq!(call("b", 55, false), 10);
        assert_eq!(call("c", 60, true), 60);
        assert_eq!(call("d", 70, false), 70);
        // What earlier edits of the one recipe made goes, however long it is worked on.
        for (i, first) in [70, 70, 101, 102, 103, 104].into_iter().enumerate() { assert_eq!(call("d", 101 + i as u64, true), first) }
        assert_eq!(c.steps(100), [10, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 40, 50, 55, 60, 70, 100]);
        let mut call = |on: &str, from: u64, makes: bool| { if makes { made() } c.after(on, from) };
        // One that was left too long ago is a new one.
        for (i, on) in ["e", "f", "g", "h", "a"].into_iter().enumerate() { assert_eq!(call(on, 110 + i as u64, true), 110 + i as u64) }
        // And it counts what the C library has given out, large and small.
        let was = live().unwrap();
        let some: Vec<Vec<u8>> = (0..1000).map(|_| vec![1; 50_000]).chain([vec![1; 50 << 20]]).collect();
        let now = live().unwrap();
        assert!((90 << 20..130 << 20).contains(&(now - was)), "{} MB", (now - was) >> 20);
        drop(some);
        assert!(live().unwrap() < was + (5 << 20));
    }
}
