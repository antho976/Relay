//! The coach's words (RS_SPEC 1.3, 1.4; docs/RS_HANDS_OFF.md): what a change is called, what it is
//! now and why, for the notifications, the finish page, the Academy and Profile. Everything here
//! words what the worker read from the store ([`CoachData`]); no rule is worked out here.

use relay_gym::avex::CoachChange;

use crate::today::CoachData;

/// The store refused an undo (`undo_coach_change` false), in its own words; `{}` is the change.
pub const REFUSED: &str =
    "{} was not undone: a newer change on it comes off first, or its slot has changed since.";
/// The store refused a put-back after an undo.
pub const NOT_REDONE: &str = "{} was not put back: its slot has changed since, or its week is over.";
/// The watch window, in days (the store's `watch::WINDOW_DAYS`).
pub const WATCH_DAYS: i64 = relay_gym::week::watch::WINDOW_DAYS;

// ── Words ────────────────────────────────────────────────────────────────

/// The lift's name as the library has it ("DB Lateral Raise").
fn lift(id: &str) -> String {
    relay_gym::library::by_id(id).map_or_else(|| id.to_string(), |d| d.name.to_string())
}

/// The slot as it was before the change (`undo_data`'s first slot).
fn before(c: &CoachChange) -> Option<serde_like::Slot> {
    serde_like::first_slot(c.undo_data.as_deref()?)
}

/// "12-15" as the drawing sets a range: "12–15".
fn range(s: &str) -> String {
    s.replace('-', "–")
}

/// The row's title on Train and the snackbar's subject: "Wide Lat Pulldown, one set added".
pub fn row_title(c: &CoachChange) -> String {
    let name = &c.target_name;
    match c.kind.as_str() {
        "volume_up" => format!("{name}, one set added"),
        "volume_down" => format!("{name}, one set fewer"),
        "band_up" => format!("{name}, range widened"),
        "rep_shift" => format!("{name}, new rep range"),
        "tempo" => format!("{name}, slower reps"),
        "swap" => format!("{name} swapped for {}", lift(c.payload.as_deref().unwrap_or_default())),
        "harder_variant" => format!("{name}, a harder version"),
        "deload" => "A lighter week".into(),
        "plan" => "A new plan".into(),
        "revert" => format!("{}, put back", c.target_name),
        _ => c.summary.clone(),
    }
}

/// The change as a figure: "3 → 4 sets", "12–15 → 15–20 reps", "3 second lowering".
pub fn figure(c: &CoachChange) -> String {
    let b = before(c);
    let payload = c.payload.clone().unwrap_or_default();
    match c.kind.as_str() {
        "volume_up" | "volume_down" => match b {
            Some(s) => {
                let n = if c.kind == "volume_up" { s.sets + 1 } else { (s.sets - 1).max(1) };
                format!("{} → {n} sets", s.sets)
            }
            None => c.summary.clone(),
        },
        "band_up" | "rep_shift" => match b {
            Some(s) => format!("{} → {} reps", range(&s.reps), range(&payload)),
            None => format!("{} reps", range(&payload)),
        },
        "tempo" => capital(&payload),
        "swap" | "harder_variant" => format!("{} → {}", c.target_name, lift(&payload)),
        "deload" => "Fewer sets this week".into(),
        "revert" => "As it was".into(),
        _ => c.summary.clone(),
    }
}

/// What it is now, for Train's line: "3 sets to 4.", "Now 15 to 20 reps."
fn detail(c: &CoachChange) -> String {
    let payload = c.payload.clone().unwrap_or_default();
    match c.kind.as_str() {
        "volume_up" | "volume_down" => match before(c) {
            Some(s) => {
                let n = if c.kind == "volume_up" { s.sets + 1 } else { (s.sets - 1).max(1) };
                format!("{} sets to {n}.", s.sets)
            }
            None => String::new(),
        },
        "band_up" | "rep_shift" => format!("Now {} reps.", payload.replace('-', " to ")),
        "tempo" => format!("Now with a {payload}."),
        "swap" | "harder_variant" => format!("Now {}.", lift(&payload)),
        "deload" => "Fewer sets, each a rep or two short.".into(),
        "revert" => "Back as it was.".into(),
        _ => String::new(),
    }
}

fn capital(s: &str) -> String {
    let mut c = s.chars();
    c.next().map(|f| f.to_uppercase().chain(c).collect()).unwrap_or_default()
}

/// The reading behind a change, as one sentence: the store's reason, capitalised, with its stop.
pub fn reading(c: &CoachChange) -> String {
    let r = c.reason.trim();
    let r = r.strip_prefix("Revert: ").unwrap_or(r);
    let mut s = capital(r);
    if !s.ends_with('.') && !s.is_empty() {
        s.push('.');
    }
    s
}

/// The line under a change: what it is now, then why, in plain words.
pub fn row_line(c: &CoachChange) -> String {
    let d = detail(c);
    let r = match c.kind.as_str() {
        "volume_up" => "It is gaining slowest, and you are recovering well.".to_string(),
        "volume_down" => "It was more than you recover from right now.".to_string(),
        "deload" => "The full plan comes back by itself after it.".to_string(),
        "revert" => "The change did not work out.".to_string(),
        "plan" => reading(c),
        _ => short_reading(c),
    };
    if d.is_empty() { r } else { format!("{d} {r}") }
}

/// The reading's first clause, for a row that has two lines: "DB Curl hasn't gained in 4
/// sessions at 10 lb." (the reading goes on).
pub fn short_reading(c: &CoachChange) -> String {
    let r = reading(c);
    let cut = r.find([',', ':', ';']).unwrap_or(r.len());
    let mut s = r[..cut].trim_end_matches('.').to_string();
    s.push('.');
    s
}

/// What sits at a row's right.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Trail {
    /// Not trained yet: it can still be undone before it is tried.
    Undo,
    /// Being watched (the days left of its 14): nothing for him to do or know, so nothing is said.
    Days(i64),
    /// Settled, or undone: the outcome word.
    Word(&'static str),
    /// Nothing (a put-back is itself the outcome).
    None,
}

/// The outcome in a word or two.
pub fn outcome_word(c: &CoachChange) -> &'static str {
    if c.status == "reverted" {
        return "Put back";
    }
    match c.outcome.as_str() {
        "ok" => "Worked",
        "failed" => "Put back",
        "not_followed" => "Not tried",
        _ => "New",
    }
}

/// A change still in its watch window.
pub fn watched(c: &CoachChange) -> bool {
    c.status == "applied" && c.outcome == "pending" && c.watch_until.is_some()
}

pub fn trail(c: &CoachChange, d: &CoachData) -> Trail {
    if c.kind == "revert" {
        return Trail::None;
    }
    if watched(c) {
        if d.tried.contains(&c.id) {
            Trail::Days(c.days_left(d.now).unwrap_or(0))
        } else {
            Trail::Undo
        }
    } else {
        Trail::Word(outcome_word(c))
    }
}

/// The advice's headline and its one line: ("Buy 25 lb dumbbells", "Three lifts are past 20 reps
/// at 20 lb.").
pub fn advice_words(a: &relay_gym::coach::GearAdvice) -> (String, String) {
    let mut parts = a.text.splitn(2, ". ");
    let head = parts.next().unwrap_or_default().trim_end_matches('.').to_string();
    let rest = parts.next().unwrap_or_default();
    let line = rest.split(':').next().unwrap_or_default().trim().to_string();
    (head, if line.is_empty() { String::new() } else { format!("{line}.") })
}

// The parse of `undo_data`: a tiny reader of the one shape it has, through relay-gym's JSON value
// (the app takes no JSON crate of its own).
mod serde_like {
    pub struct Slot {
        pub sets: i64,
        pub reps: String,
    }
    pub fn first_slot(undo: &str) -> Option<Slot> {
        let v = relay_gym::avex::parse_json(undo)?;
        let s = v.get("slots")?.get(0)?;
        Some(Slot { sets: s.get("sets")?.as_i64()?, reps: s.get("reps")?.as_str()?.to_string() })
    }
}

/// What the score is made of, in a sentence.
pub fn fatigue_line(d: &CoachData) -> String {
    let f = &d.fatigue;
    let fired: Vec<String> = f.checks.iter().filter(|c| c.fired).map(|c| c.name.to_lowercase()).collect();
    match (f.score, fired.as_slice()) {
        (None, _) => "Not scored yet: it needs 8 workouts over 14 days, and rests for 10 days after a deload.".into(),
        (Some(_), []) => "Nothing counts now. A build week stands.".into(),
        (Some(s), names) if s < f.threshold => format!("Counting: {}. Under the deload line.", join(names)),
        (Some(_), names) => format!("Counting: {}. At the deload line.", join(names)),
    }
}

fn join(v: &[String]) -> String {
    match v {
        [] => String::new(),
        [one] => one.clone(),
        [rest @ .., last] => format!("{} and {last}", rest.join(", ")),
    }
}

/// The lesson a change points to: the row's own `lesson_id` (an imported Kotlin reason's, or the
/// pass's), else the one its kind explains.
pub fn lesson_of(c: &CoachChange) -> Option<&'static relay_gym::academy::Lesson> {
    c.lesson_id.as_deref().and_then(relay_gym::academy::lesson).or_else(|| relay_gym::academy::lesson_for_change(&c.kind).and_then(relay_gym::academy::lesson))
}
