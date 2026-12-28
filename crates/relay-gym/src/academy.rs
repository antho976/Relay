//! The Academy (RS_SPEC section 5): the lessons as data, the course and the tracks, each lesson's
//! state folded from the `lesson_event` ledger, and which lessons the coach's changes point to.
//! Pure: no store, no clock.
//!
//! The 18 lessons are the Kotlin app's (`content.rs`), ported word for word and corrected where Avex
//! RS works otherwise. The three lessons for the owner's gear (`gear.rs`) are new: wherever they
//! state a rule, the number is a token (`{outgrown}`) resolved from [`GearThresholds`] and
//! [`AdaptThresholds`] when the lesson is drawn ([`Rules::text`]), so a threshold that changes
//! cannot leave a lesson saying the old number.

mod content;
mod gear;
#[cfg(test)]
mod tests;

use crate::coach::GearThresholds;
use crate::progression::AdaptThresholds;

/// The Academy's four tracks, in the order the page shows them.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Track {
    Training,
    Coach,
    Cardio,
    /// The three lessons for the owner's gear (new in Avex RS).
    Gear,
}

impl Track {
    pub const ALL: [Track; 4] = [Track::Training, Track::Coach, Track::Cardio, Track::Gear];
    /// The tracks the app lists: cardio left it on 2026-12-28 (its lessons stay readable by id, so
    /// what an old store or backup says was read still counts).
    pub const SHOWN: [Track; 3] = [Track::Training, Track::Coach, Track::Gear];
    pub fn name(self) -> &'static str {
        match self {
            Track::Training => "Training",
            Track::Coach => "Your coach",
            Track::Cardio => "Cardio",
            Track::Gear => "Your gear",
        }
    }
}

/// One block of a lesson's body (Kotlin `LessonBlock`).
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Block {
    H(&'static str),
    P(&'static str),
    Bullets(&'static [&'static str]),
    /// The one thing to take away; one per lesson at most.
    Callout(&'static str),
    /// A figure drawn from its key, and its caption.
    Figure(&'static str, &'static str),
    /// A slot for the reader's own number, with what it says without one.
    Example { key: &'static str, label: &'static str, fallback: &'static str },
}

/// What opened a lesson in Kotlin (kept as data; every lesson is open from the start).
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Unlock {
    pub label: &'static str,
    pub detail: &'static str,
    pub by_you: bool,
}

/// One reference behind a lesson. Printed as plain text.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Source {
    pub authors: &'static str,
    pub title: &'static str,
    pub journal: Option<&'static str>,
    pub year: i32,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Lesson {
    pub id: &'static str,
    pub track: Track,
    pub title: &'static str,
    pub summary: &'static str,
    pub unlock: Unlock,
    pub blocks: &'static [Block],
    pub sources: &'static [Source],
}

impl Lesson {
    /// Reading time, Kotlin's `readMinutes`: 200 words a minute, a figure counted as 40 words
    /// plus its caption, rounded, at least one.
    pub fn minutes(&self) -> u32 {
        let words = |s: &str| s.split([' ', '\n']).filter(|w| !w.is_empty()).count();
        let n: usize = self
            .blocks
            .iter()
            .map(|b| match b {
                Block::H(t) | Block::P(t) | Block::Callout(t) => words(t),
                Block::Bullets(items) => items.iter().map(|i| words(i)).sum(),
                Block::Example { .. } => 0,
                Block::Figure(_, caption) => 40 + words(caption),
            })
            .sum();
        ((n + 100) / 200).max(1) as u32
    }
    /// The figure keys this lesson draws, in order.
    pub fn figures(&self) -> impl Iterator<Item = &'static str> + '_ {
        self.blocks.iter().filter_map(|b| match b {
            Block::Figure(k, _) => Some(*k),
            _ => None,
        })
    }
}

/// The ids of the three new lessons.
pub const GEAR_LIGHT: &str = "gear.light_dumbbells";
pub const GEAR_FIXED: &str = "gear.fixed_weight";
pub const GEAR_BUY: &str = "gear.buy_heavier";

/// Every lesson, in page order: Training (the course of seven, then the five that stand alone),
/// Your coach, Cardio, Your gear.
pub static LESSONS: [Lesson; 21] = [
    content::TRAINING_GETTING_STRONGER,
    content::TRAINING_EFFORT,
    content::TRAINING_VOLUME,
    content::TRAINING_FORM,
    content::TRAINING_RECOVERY,
    content::TRAINING_SORENESS,
    content::TRAINING_PROTEIN,
    content::TRAINING_SWAPS,
    content::TRAINING_PLATEAUS,
    content::TRAINING_COMING_BACK,
    content::TRAINING_LOSING_WEIGHT,
    content::TRAINING_BODY_PARTS,
    content::COACH_HOW_IT_DECIDES,
    content::COACH_READINESS,
    content::COACH_BLOCKS,
    content::CARDIO_ZONE2,
    content::CARDIO_INTERVALS,
    content::CARDIO_YOUR_WEEK,
    gear::LIGHT,
    gear::FIXED,
    gear::BUY,
];

/// The course: the first seven Training lessons, read in order (Kotlin `coldStartTrack`).
pub const COURSE_LEN: usize = 7;

pub fn course() -> &'static [Lesson] {
    &LESSONS[..COURSE_LEN]
}

/// Retired Kotlin ids and the lesson that absorbed each (Kotlin `AcademyRegistry.aliases`): the
/// imported ledger, the imported coach rows and the coach's own reasons still carry them.
pub const ALIASES: [(&str, &str); 35] = [
    ("fundamentals.what_a_program_is", "training.getting_stronger"),
    ("fundamentals.progressive_overload", "training.getting_stronger"),
    ("fundamentals.sets_reps_rpe", "training.effort"),
    ("programming.sweet_spot_reps", "training.effort"),
    ("library.proximity_to_failure", "training.effort"),
    ("programming.your_volume_landmarks", "training.volume"),
    ("programming.imbalances", "training.volume"),
    ("library.how_much_volume", "training.volume"),
    ("fundamentals.form_vs_load", "training.form"),
    ("fundamentals.warmups", "training.form"),
    ("fundamentals.rest_and_recovery", "training.recovery"),
    ("programming.your_recovery_curve", "training.recovery"),
    ("library.sleep_and_training", "training.recovery"),
    ("fundamentals.soreness_vs_injury", "training.soreness"),
    ("coach.strength_on_a_cut", "training.protein"),
    ("library.protein_intake", "training.protein"),
    ("fundamentals.how_the_coach_works", "coach.how_it_decides"),
    ("fundamentals.log_honestly", "coach.how_it_decides"),
    ("coach.trust_tiers", "coach.how_it_decides"),
    ("coach.taking_decisions_back", "coach.how_it_decides"),
    ("fundamentals.what_readiness_means", "coach.readiness"),
    ("coach.readiness_built_from", "coach.readiness"),
    ("signals.stress_hrv", "coach.readiness"),
    ("programming.what_a_block_is", "coach.blocks"),
    ("programming.four_phases", "coach.blocks"),
    ("programming.deloads_are_earned", "coach.blocks"),
    ("programming.reading_your_block_card", "coach.blocks"),
    ("coach.why_goals_fight", "coach.blocks"),
    ("coach.what_a_project_is", "coach.blocks"),
    ("engine.why_aerobic_base", "cardio.zone2"),
    ("engine.what_zone2_is", "cardio.zone2"),
    ("engine.reading_hr", "cardio.zone2"),
    ("engine.base_without_a_lab", "cardio.zone2"),
    ("engine.intervals", "cardio.intervals"),
    ("engine.interference", "cardio.intervals"),
];

/// The id a lesson ships under, for a current or a retired id.
pub fn canonical(id: &str) -> &str {
    ALIASES.iter().find(|(old, _)| *old == id).map_or(id, |(_, new)| new)
}

/// A lesson by its id, current or retired.
pub fn lesson(id: &str) -> Option<&'static Lesson> {
    let c = canonical(id);
    LESSONS.iter().find(|l| l.id == c)
}

pub fn by_track(t: Track) -> impl Iterator<Item = &'static Lesson> {
    LESSONS.iter().filter(move |l| l.track == t)
}

/// The lesson after this one in its track, and the one before.
pub fn next_in_track(id: &str) -> Option<&'static Lesson> {
    let l = lesson(id)?;
    let all: Vec<&Lesson> = by_track(l.track).collect();
    let i = all.iter().position(|x| x.id == l.id)?;
    all.get(i + 1).copied()
}
pub fn previous_in_track(id: &str) -> Option<&'static Lesson> {
    let l = lesson(id)?;
    let all: Vec<&Lesson> = by_track(l.track).collect();
    let i = all.iter().position(|x| x.id == l.id)?;
    i.checked_sub(1).map(|j| all[j])
}

/// Where a lesson sits in its track: (1-based place, the track's count).
pub fn place(id: &str) -> Option<(usize, usize)> {
    let l = lesson(id)?;
    let all: Vec<&Lesson> = by_track(l.track).collect();
    Some((all.iter().position(|x| x.id == l.id)? + 1, all.len()))
}

/// What a `lesson_event` row records (Kotlin `LessonEventKind`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum EventKind {
    Unlocked,
    Opened,
    Completed,
}

impl EventKind {
    pub fn code(self) -> &'static str {
        match self {
            EventKind::Unlocked => "unlocked",
            EventKind::Opened => "opened",
            EventKind::Completed => "completed",
        }
    }
    pub fn from_code(c: &str) -> Option<EventKind> {
        [EventKind::Unlocked, EventKind::Opened, EventKind::Completed].into_iter().find(|k| k.code() == c)
    }
}

/// One row of the ledger, as read.
#[derive(Debug, Clone, PartialEq)]
pub struct Event {
    pub lesson_id: String,
    pub kind: String,
    pub at_ms: i64,
}

/// One lesson's state for the reader, folded from the ledger.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct State {
    pub opened: bool,
    pub finished: bool,
}

/// The lessons the app lists ([`Track::SHOWN`]), in page order.
pub fn shown() -> impl Iterator<Item = &'static Lesson> {
    LESSONS.iter().filter(|l| Track::SHOWN.contains(&l.track))
}

/// Every lesson's state, in [`LESSONS`] order. Unknown ids are ignored; retired ones count toward
/// the lesson that absorbed them.
pub fn states(events: &[Event]) -> Vec<State> {
    LESSONS
        .iter()
        .map(|l| {
            let own = events.iter().filter(|e| canonical(&e.lesson_id) == l.id);
            let mut s = State::default();
            for e in own {
                match EventKind::from_code(&e.kind) {
                    Some(EventKind::Opened) => s.opened = true,
                    Some(EventKind::Completed) => {
                        s.finished = true;
                        s.opened = true;
                    }
                    _ => {}
                }
            }
            s
        })
        .collect()
}

pub fn state_of(id: &str, events: &[Event]) -> State {
    let c = canonical(id);
    LESSONS.iter().position(|l| l.id == c).map(|i| states(events)[i]).unwrap_or_default()
}

/// The course's next lesson: the first not finished. `None` once all seven are.
pub fn next_course(events: &[Event]) -> Option<(usize, &'static Lesson)> {
    let s = states(events);
    course().iter().enumerate().find(|(i, _)| !s[*i].finished)
}

/// (finished, count) for a track.
pub fn track_progress(t: Track, events: &[Event]) -> (usize, usize) {
    let s = states(events);
    let mut done = 0;
    let mut all = 0;
    for (i, l) in LESSONS.iter().enumerate() {
        if l.track == t {
            all += 1;
            if s[i].finished {
                done += 1;
            }
        }
    }
    (done, all)
}

/// The lesson a coach change's kind explains (new: Kotlin's reasons carried an id, Avex RS's pass
/// writes this one into `coach_change.lesson_id`).
pub fn lesson_for_change(kind: &str) -> Option<&'static str> {
    Some(match kind {
        "swap" => "training.swaps",
        "rep_shift" => "training.plateaus",
        "volume_up" | "volume_down" => "training.volume",
        "band_up" | "harder_variant" | "tempo" => GEAR_FIXED,
        "deload" => "coach.blocks",
        "revert" => "coach.how_it_decides",
        "gear_advice" => GEAR_BUY,
        _ => return None,
    })
}

/// What the coach did, as "For you" says it ("The coach widened a range").
pub fn change_reason(kind: &str) -> &'static str {
    match kind {
        "swap" => "The coach swapped a lift",
        "rep_shift" => "The coach changed a range",
        "volume_up" => "The coach added a set",
        "volume_down" => "The coach took a set off",
        "band_up" => "The coach widened a range",
        "harder_variant" => "The coach picked a harder movement",
        "tempo" => "The coach slowed a lift down",
        "deload" => "The coach called a deload",
        "revert" => "The coach put a change back",
        "gear_advice" => "The coach named a size to buy",
        _ => "The coach made a change",
    }
}

/// A coach change as "For you" reads it.
#[derive(Debug, Clone, PartialEq)]
pub struct ChangeRef<'a> {
    pub kind: &'a str,
    /// `coach_change.lesson_id`, when the row carries one.
    pub lesson_id: Option<&'a str>,
    /// `applied`, `proposed` (gear advice), others.
    pub status: &'a str,
    pub at_ms: i64,
}

/// One "For you" lesson and why.
#[derive(Debug, Clone, PartialEq)]
pub struct ForYou {
    pub lesson: &'static Lesson,
    pub reason: &'static str,
}

/// How far back "For you" looks at the coach's changes.
pub const FOR_YOU_DAYS: i64 = 14;

/// The lessons the coach's recent changes point to, newest change first, each lesson once,
/// finished ones left out (RS_SPEC 5: "what the coach does marks one as for you").
pub fn for_you(changes: &[ChangeRef], events: &[Event], now: i64) -> Vec<ForYou> {
    let from = now - FOR_YOU_DAYS * 24 * 60 * 60 * 1000;
    let mut c: Vec<&ChangeRef> = changes
        .iter()
        .filter(|c| c.at_ms >= from && matches!(c.status, "applied" | "proposed"))
        .collect();
    c.sort_by_key(|c| std::cmp::Reverse(c.at_ms));
    let mut out: Vec<ForYou> = Vec::new();
    for ch in c {
        let Some(l) = ch.lesson_id.and_then(lesson).or_else(|| lesson_for_change(ch.kind).and_then(lesson)) else { continue };
        if out.iter().any(|f| f.lesson.id == l.id) || state_of(l.id, events).finished {
            continue;
        }
        out.push(ForYou { lesson: l, reason: change_reason(ch.kind) });
    }
    out
}

/// The rules a lesson's numbers come from, read when the lesson is drawn.
#[derive(Debug, Clone)]
pub struct Rules {
    pub gear: GearThresholds,
    pub adapt: AdaptThresholds,
    /// The heaviest dumbbell pair owned, pounds.
    pub heaviest_lb: f64,
    /// Days a change is watched (`week::watch::WINDOW_DAYS`).
    pub watch_days: i64,
}

impl Default for Rules {
    fn default() -> Self {
        Rules {
            gear: GearThresholds::default(),
            adapt: AdaptThresholds::default(),
            heaviest_lb: 20.0,
            watch_days: crate::week::watch::WINDOW_DAYS,
        }
    }
}

/// 0 to 99 in words, as a sentence's first word ("Twenty").
pub fn words(n: i64) -> String {
    const ONES: [&str; 20] = [
        "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen",
        "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen",
    ];
    const TENS: [&str; 10] = ["", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"];
    match n {
        0..=19 => ONES[n as usize].to_string(),
        20..=99 if n % 10 == 0 => TENS[(n / 10) as usize].to_string(),
        20..=99 => format!("{}-{}", TENS[(n / 10) as usize], ONES[(n % 10) as usize]),
        _ => n.to_string(),
    }
}

fn cap(s: &str) -> String {
    let mut c = s.chars();
    c.next().map(|f| f.to_uppercase().collect::<String>() + c.as_str()).unwrap_or_default()
}

fn num(v: f64) -> String {
    if v.fract().abs() < 1e-9 { format!("{}", v as i64) } else { format!("{v:.1}") }
}

/// Reps a set at `at_lb` for `reps` predicts at `to_lb`, by the estimated max (Epley, the coach's).
pub fn predicted_reps(at_lb: f64, reps: i32, to_lb: f64) -> i32 {
    crate::coach::predicted_reps(crate::e1rm::epley(at_lb, reps), to_lb).max(0)
}

impl Rules {
    fn band(&self, i: usize) -> String {
        self.gear.bands.get(i).map_or_else(String::new, |b| format!("{} to {}", b.min, b.max))
    }

    /// The worked example in "When to buy heavier": a set of `outgrown` reps to failure at the
    /// heaviest pair, and the reps it predicts at the next two sizes sold.
    fn size_example(&self) -> String {
        let at = self.heaviest_lb;
        let r = self.gear.outgrown_reps;
        let up: Vec<f64> = self.gear.sizes_lb.iter().copied().filter(|s| *s > at).take(2).collect();
        let [a, b] = [up.first().copied().unwrap_or(at + 5.0), up.get(1).copied().unwrap_or(at + 10.0)];
        let (ra, rb) = (predicted_reps(at, r, a), predicted_reps(at, r, b));
        let u = self.gear.usable_reps;
        let pick = if rb >= u {
            format!("so it says {}s", num(b))
        } else if ra >= u {
            format!("so it says {}s, not {}s", num(a), num(b))
        } else {
            "so it names neither".to_string()
        };
        format!(
            "{} reps to failure at {} lb predicts about {rb} reps at {} lb and about {ra} at {} lb, {pick}.",
            cap(&words(r as i64)),
            num(at),
            num(b),
            num(a)
        )
    }

    fn token(&self, t: &str) -> Option<String> {
        let g = &self.gear;
        let last = g.bands.last();
        Some(match t {
            "outgrown" => g.outgrown_reps.to_string(),
            "Outgrown_words" => cap(&words(g.outgrown_reps as i64)),
            "outgrown_words" => words(g.outgrown_reps as i64),
            "workouts" => words(g.outgrown_workouts as i64),
            "usable" => g.usable_reps.to_string(),
            "between" => g.between_sizes_reps.to_string(),
            "lifts" => g.advice_min_lifts.to_string(),
            "lifts_words" => words(g.advice_min_lifts as i64),
            "band1" => self.band(0),
            "band2" => self.band(1),
            "band3" => self.band(2),
            "band_low" => g.bands.first().map_or(0, |b| b.min).to_string(),
            "band_top" => last.map_or(0, |b| b.max).to_string(),
            "jump" => g.min_jump_reps.to_string(),
            "try_at" => g.step_up_from_reps.to_string(),
            "hold" => words(g.too_heavy_reps as i64),
            "quiet" => g.advice_quiet_weeks.to_string(),
            "tempo" => g.tempo_cue.clone(),
            "ease_small" => words(g.small_ease_reps as i64),
            "ease_deep" => words(g.deep_ease_reps as i64),
            "rpe_easy" => num(self.adapt.rpe_easy_max),
            "rir_easy" => num(10.0 - self.adapt.rpe_easy_max),
            "Heaviest_words" => cap(&words(self.heaviest_lb.round() as i64)),
            "heaviest" => num(self.heaviest_lb),
            "watch_days" => self.watch_days.to_string(),
            "size_example" => self.size_example(),
            _ => return None,
        })
    }

    /// A line of a lesson with its rule tokens resolved. Text without tokens comes back as it is.
    pub fn text(&self, s: &str) -> String {
        if !s.contains('{') {
            return s.to_string();
        }
        let mut out = String::with_capacity(s.len() + 16);
        let mut rest = s;
        while let Some(i) = rest.find('{') {
            out.push_str(&rest[..i]);
            let after = &rest[i + 1..];
            match after.find('}').and_then(|j| self.token(&after[..j]).map(|v| (j, v))) {
                Some((j, v)) => {
                    out.push_str(&v);
                    rest = &after[j + 1..];
                }
                None => {
                    out.push('{');
                    rest = after;
                }
            }
        }
        out.push_str(rest);
        out
    }
}
