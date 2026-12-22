//! The workout screen (RS_SPEC.md 3.2), ported from the Kotlin `DayContent` and its parts
//! (`ui/gym/train`): the bar and the comparison line, one exercise open at a time with its set
//! table, the next set's box and its keys, the rest line and its bubble and controls, the effort
//! row, the quiet keys, Up next and Done / skipped, the warm-up page with "Short on time?", and
//! the leave and finish dialogs. Sizes are the Kotlin screen's dp, taken as units.
//!
//! What it prints comes from `day.rs`; what it writes goes to the worker as [`Cmd`]s, and a set
//! logged is drawn at once ([`Local::pending`]) and settled when the worker answers.

use std::collections::HashMap;

use relay_gym::avex::{Load, LogSet, LoggedSet, SetEdit, SlotView, WarmupOff};
use relay_gym::library::{self, ExerciseUnit};
use relay_gym::rest::{self, RestTimer};

use crate::day;
use crate::draw::{Rgba, Text, WIDTH, Weight};
use crate::kit::{self, Ctx, Kb};
use crate::store::Cmd;
use crate::theme::{self as t, upper};
use crate::today::Workout;
use crate::ui::layer;

// The Kotlin type ramp (Type.kt, OpenPanel.kt), sp taken as units.

fn mono(size: f32, lh: f32, track: f32, c: Rgba) -> Text {
    Text::new(size, c)
        .face(Weight::Mono)
        .line(lh / size)
        .track(track)
}
/// `labelSmall` (10/12, 0.5) at `size`.
fn lab(size: f32, c: Rgba) -> Text {
    mono(size, 12.0f32.max(size * 1.2), 0.5, c)
}
/// `labelMedium` (11/14, 0.6).
fn lab_m(c: Rgba) -> Text {
    mono(11.0, 14.0, 0.6, c)
}
/// `labelLarge` (13/16, 0.8, medium).
fn lab_l(c: Rgba) -> Text {
    Text::new(13.0, c)
        .face(Weight::MonoMedium)
        .line(16.0 / 13.0)
        .track(0.8)
}
/// `OpenType.monoS` (11/15, 1.6) and `monoXS` (10/13, 1).
fn mono_s(c: Rgba) -> Text {
    mono(11.0, 15.0, 1.6, c)
}
fn mono_xs(c: Rgba) -> Text {
    mono(10.0, 13.0, 1.0, c)
}
fn serif(size: f32, lh: f32) -> Text {
    Text::new(size, t::INK).face(Weight::Serif).line(lh / size)
}
fn sans(size: f32, lh: f32, c: Rgba) -> Text {
    Text::new(size, c).line(lh / size)
}
/// `bodySmall` italic: Geist has no italic, so the aside face is Noto Sans Italic.
fn italic(c: Rgba) -> Text {
    Text::new(12.0, c).face(Weight::Aside).line(16.0 / 12.0)
}
/// `OpenType.rowTitle` (15/20 semibold).
fn row_title(c: Rgba) -> Text {
    Text::new(15.0, c).semi().line(20.0 / 15.0)
}

/// The table's columns (`SetTable`).
const SET_W: f32 = 36.0;
const REPS_W: f32 = 48.0;
const RPE_W: f32 = 44.0;
const DELTA_W: f32 = 72.0;
/// The card's side margin and width.
const X: f32 = 24.0;
const W: f32 = WIDTH - 48.0;
/// A grouped row's inset and padding (`ForgeGroups`).
const GROUP_X: f32 = 16.0;
const ROW_H: f32 = 18.0;
const SEAM: f32 = 2.0;
/// A hold past this long (ns) on LOG SET repeats the last set (Compose's long press).
pub const HOLD_NS: u64 = 400_000_000;

/// A dialog over the screen.
#[derive(Clone, Debug, PartialEq)]
pub enum Dialog {
    /// Back: Resume later / Discard / Keep going (`LeaveSessionDialog`); `nothing` when no set is
    /// logged ("Nothing logged yet").
    Leave { nothing: bool },
    /// Finish with lifts that have no sets (`FinishUntouchedDialog`).
    Untouched(Vec<String>),
    /// "Done, finish workout" on the last lift before its sets are all in (new: Kotlin finished
    /// on the tap, and a finished workout cannot be reopened). The lift it was tapped on.
    FinishEarly(String),
    /// The rest controls (`RestTimerControlsDialog`).
    Rest,
    /// The card's hold menu (`DayScreen`'s quick actions) for this lift.
    Hold(String),
    /// "Warm-up sets" (`WarmupSuggesterDialog`) for this lift.
    Ramp(String),
    /// The session note (`SessionNoteDialog`).
    SessionNote,
    /// After a swap for every week (`DislikeSwapPromptDialog`): hide the lift swapped out?
    Dislike { id: String, name: String },
}

/// A sheet over the screen.
#[derive(Clone, Debug, PartialEq)]
pub enum Sheet {
    /// The swap picker (`SwapPickerSheet`) for this lift: the scope ("Every week" when true) and
    /// the candidate picked.
    Swap {
        ex: String,
        every: bool,
        picked: Option<String>,
    },
    /// "+ add exercise" (`AddExerciseSheet`).
    Add,
    /// The lift's chart (`ExerciseChartSheet`), from a tap on its strip.
    Chart(String),
}

/// What Undo on the snackbar does.
#[derive(Clone, Debug, PartialEq)]
pub enum Undo {
    /// Put the deleted set back at its place (`restore_set`).
    Restore(i64),
    /// Delete the newest set of this lift (the set just logged).
    Newest(String),
}

#[derive(Clone, Debug, PartialEq)]
pub struct Snack {
    pub text: String,
    /// `None`: a message only (Kotlin's `_messages`).
    pub undo: Option<Undo>,
    pub until_ms: i64,
}

/// The swap refused once the lift has sets, in Kotlin's words (`SWAP_AFTER_SETS_MESSAGE`).
pub const SWAP_AFTER_SETS: &str =
    "Can't swap after logging sets. Delete this exercise's sets first.";
/// How long a sheet or dialog takes to come in (ms).
pub const EASE_MS: i64 = 200;

/// The next set's box: what it holds for (lift, set number).
#[derive(Clone, Debug, PartialEq)]
pub struct Input {
    pub key: (String, usize),
    pub load: Option<Load>,
    pub reps: i32,
    /// The weight and reps as the fields hold them (typed, or the figures of `load` and `reps`).
    pub wtext: String,
    pub rtext: String,
    /// A hold's seconds, and the stopwatch's start while it runs.
    pub hold: i32,
    pub running: Option<i64>,
}

/// A logged row being edited in place.
#[derive(Clone, Debug, PartialEq)]
pub struct Edit {
    pub set: i64,
    pub load: Option<Load>,
    pub reps: i32,
    pub wtext: String,
    pub rtext: String,
}

/// The screen's own state: what is open, what was typed, and what was sent and not answered.
#[derive(Default, Debug)]
pub struct Local {
    /// The card drawn last frame: its place in the list, the side it came in from (0 for the
    /// first one shown) and how many cards have come in (each its own name for the motion).
    pub card_at: Option<(usize, f32, u64)>,
    /// The lift shown (library id); `None` until the first frame picks the first not done.
    pub shown: Option<String>,
    /// "+ Set" taps per lift, past the plan (Kotlin `bonusSets`, in memory as there).
    pub bonus: HashMap<String, usize>,
    pub input: Option<Input>,
    pub editing: Option<Edit>,
    /// The set whose RPE picker is open.
    pub rpe_for: Option<i64>,
    pub up_next: bool,
    pub dialog: Option<Dialog>,
    pub snack: Option<Snack>,
    /// The rest as the screen runs it; the worker's saved one is taken whenever nothing is in
    /// flight. Its instants are on the boot clock: [`rest_now`].
    pub timer: Option<RestTimer>,
    /// The boot clock minus the wall clock (ms), set by the app before each frame: the rest's
    /// time is the page's `now` (wall) plus this ([`rest_now`]).
    pub boot_skew: i64,
    /// Sets logged and not answered yet: drawn at once.
    pub pending: Vec<(String, LoggedSet)>,
    /// Sets deleted and not answered yet.
    pub hidden: Vec<i64>,
    /// Edits not answered yet.
    pub edited: Vec<(i64, Load, i32)>,
    /// A row being swiped: its set and how far.
    pub swipe: Option<(i64, f32)>,
    pub fit_open: bool,
    /// "Start lifting" was pressed (until the worker's answer says so too).
    pub lifting: bool,
    /// Where the inline rest line was drawn this frame (content units: top, height).
    pub rest_line: Option<(f32, f32)>,
    /// The finger now down already repeated the last set.
    pub held: bool,
    /// Where LOG SET was drawn (content units), for the hold.
    pub log_key: Option<[f32; 4]>,
    /// Where the open card's name was drawn (content units), for its hold menu.
    pub name_key: Option<[f32; 4]>,
    pub sheet: Option<Sheet>,
    /// When the sheet or dialog now showing opened (ms), for its ease in; `None` shows it at rest.
    pub shown_at: Option<i64>,
    /// Sheets and dialogs ease in (off with a pinned clock: tests and shots see them open).
    pub animate: bool,
    /// The lifts whose NOTE well is open.
    pub notes_open: Vec<String>,
    /// A lift's note as typed and not answered yet: (lift, text, sent to the store).
    pub note: Option<(String, String, bool)>,
    /// The session note's words while its dialog is open.
    pub session_note: String,
    /// The add-exercise sheet's search.
    pub search: String,
    /// "Warm-up sets": the working load typed.
    pub ramp: String,
    /// The lift shown was picked by a person: the store keeps it (`set_open_lift`).
    pub open_dirty: bool,
    /// The add-exercise sheet's list scroll.
    pub add_scroll: crate::ui::Scroll,
    /// "Not this workout" on the dislike prompt (Kotlin `dislikePromptSuppressedThisSession`).
    pub dislike_muted: bool,
    /// A link a row asked for this frame (VIDEO), passed to [`Out::link`].
    pub link: Option<String>,
}

/// What the screen asked for this frame.
#[derive(Default, Debug)]
pub struct Out {
    pub cmds: Vec<Cmd>,
    /// Back to Train (Resume later, or after Finish or Discard).
    pub leave: bool,
    /// A line in plain words for the page (a load the gear cannot give).
    pub notice: Option<String>,
    /// A link for the host to hand to another app (VIDEO's YouTube search).
    pub link: Option<String>,
}

/// One lift as the card draws it: the store's slot with what is in flight laid over it.
struct Card<'a> {
    slot: &'a SlotView,
    sets: Vec<LoggedSet>,
    prior: Vec<LoggedSet>,
    target: usize,
    done: bool,
}

fn cards<'a>(w: &'a Workout, l: &Local) -> Vec<Card<'a>> {
    let plate = w.gear.plate_lb;
    w.day
        .slots
        .iter()
        .map(|slot| {
            let mut sets: Vec<LoggedSet> = day::sets(slot)
                .into_iter()
                .filter(|s| !l.hidden.contains(&s.id))
                .collect();
            for s in &mut sets {
                if let Some((_, load, reps)) = l.edited.iter().find(|e| e.0 == s.id) {
                    s.weight_lb = day::load_lb(*load, plate);
                    s.plates = match load {
                        Load::Plates(n) => Some(*n),
                        _ => None,
                    };
                    s.reps = *reps;
                }
            }
            sets.extend(
                l.pending
                    .iter()
                    .filter(|p| p.0 == slot.exercise_id)
                    .map(|p| p.1.clone()),
            );
            let target = slot.sets as usize + l.bonus.get(&slot.exercise_id).copied().unwrap_or(0);
            let done = day::is_complete(slot, sets.len(), target);
            Card {
                prior: day::prior(slot),
                slot,
                sets,
                target,
                done,
            }
        })
        .collect()
}

/// The lift shown: the one picked, else the first not done (Kotlin `shownExerciseId`).
fn shown(l: &mut Local, cards: &[Card]) -> usize {
    if let Some(id) = &l.shown
        && let Some(i) = cards.iter().position(|c| &c.slot.exercise_id == id)
    {
        return i;
    }
    let i = cards.iter().position(|c| !c.done).unwrap_or(0);
    // A lift picked and not drawn yet (added, or swapped in, and the store not answered) keeps
    // its pick; the first lift not done stands in until it comes.
    if l.shown.is_none() {
        l.shown = cards.get(i).map(|c| c.slot.exercise_id.clone());
    }
    i
}

fn untouched(cards: &[Card]) -> Vec<String> {
    cards
        .iter()
        .filter(|c| !c.slot.skipped && !c.slot.finished_early && c.sets.is_empty())
        .map(|c| c.slot.name.clone())
        .collect()
}

/// The lifts with no sets, neither skipped nor set aside, other than `ex`.
fn others_untouched(cards: &[Card], ex: &str) -> Vec<String> {
    cards
        .iter()
        .filter(|k| k.slot.exercise_id != ex && !k.slot.skipped && !k.slot.finished_early && k.sets.is_empty())
        .map(|k| k.slot.name.clone())
        .collect()
}

/// "Done, finish workout" carried out: the last lift counts as done with the sets it has, so only
/// the others can stop the finish (they ask first).
fn finish_early(w: &Workout, l: &mut Local, cards: &[Card], ex: &str, out: &mut Out) {
    out.cmds.push(Cmd::DoneWith(w.session, ex.to_string(), true));
    let u = others_untouched(cards, ex);
    if u.is_empty() {
        out.cmds.push(Cmd::Finish(w.session));
        out.leave = true;
    } else {
        l.dialog = Some(Dialog::Untouched(u));
    }
}

/// The confirm before a workout is finished short of its last lift's sets: the act named, what
/// is logged, and that it cannot be taken back.
pub fn finish_early_words(done: usize, total: usize, sets: usize, target: usize) -> (String, String) {
    let lifts = if done == total { format!("All {total} lifts have sets") } else { format!("{done} of {total} lifts have sets") };
    (
        "Finish the workout?".into(),
        format!("{lifts}, this one {sets} of {target}. A finished workout can't be reopened."),
    )
}

/// Finish: straight away when every lift has sets or was set aside; otherwise Kotlin's dialogs.
fn finish(w: &Workout, l: &mut Local, cards: &[Card], out: &mut Out) {
    if cards.iter().all(|c| c.sets.is_empty()) {
        l.dialog = Some(Dialog::Leave { nothing: true });
        return;
    }
    let u = untouched(cards);
    if u.is_empty() {
        out.cmds.push(Cmd::Finish(w.session));
        out.leave = true;
    } else {
        l.dialog = Some(Dialog::Untouched(u));
    }
}

/// Show this lift on the card, picked by a person: the store keeps it for a reopen.
fn show(l: &mut Local, ex: &str) {
    l.shown = Some(ex.to_string());
    l.input = None;
    l.open_dirty = true;
}

/// Open a dialog (eased in unless the clock is pinned).
fn open_dialog(l: &mut Local, d: Dialog, now: i64) {
    l.dialog = Some(d);
    l.shown_at = l.animate.then_some(now);
}

fn open_sheet(l: &mut Local, s: Sheet, now: i64) {
    l.sheet = Some(s);
    l.shown_at = l.animate.then_some(now);
}

/// How far in the sheet or dialog is (0 to 1, eased).
fn eased(l: &Local, now: i64) -> f32 {
    match l.shown_at {
        Some(at) => crate::draw::ease_out(((now - at) as f32 / EASE_MS as f32).clamp(0.0, 1.0)),
        None => 1.0,
    }
}

/// Back on the workout screen: close what is open, else ask how to leave.
pub fn back(w: &Workout, l: &mut Local) {
    if l.sheet.is_some() {
        l.sheet = None;
    } else if l.dialog.is_some() {
        l.dialog = None;
    } else if l.rpe_for.is_some() {
        l.rpe_for = None;
    } else if l.editing.is_some() {
        l.editing = None;
    } else {
        let any = cards(w, l).iter().any(|c| !c.sets.is_empty());
        l.dialog = Some(Dialog::Leave { nothing: !any });
    }
}

/// The worker answered and nothing is in flight: drop what was drawn ahead of it and take its
/// rest.
pub fn settle(w: &Workout, l: &mut Local) {
    l.pending.clear();
    l.hidden.clear();
    l.edited.clear();
    l.timer = w.timer;
    if l.note.as_ref().is_some_and(|n| n.2) {
        l.note = None;
    }
    if !w.warmup_open {
        l.lifting = false;
    }
}

/// The rest's clock (boot ms) at the page's `now` (wall ms).
pub fn rest_now(l: &Local, now_ms: i64) -> i64 {
    now_ms + l.boot_skew
}

/// When the screen next changes on its own (epoch ms), if it does: the rest's next second, the
/// stopwatch's, the snackbar's end.
pub fn next_change(l: &Local, now_ms: i64) -> Option<i64> {
    let mut at: Vec<i64> = Vec::new();
    let rn = rest_now(l, now_ms);
    if let Some(tm) = l.timer
        && !tm.is_paused()
        && !tm.is_finished(rn)
    {
        at.push(now_ms + tm.ms_until_next_tick(rn).max(1));
    }
    if let Some(s) = &l.snack {
        at.push(s.until_ms);
    }
    if let Some(start) = l.input.as_ref().and_then(|i| i.running) {
        at.push(now_ms + 1000 - (now_ms - start).rem_euclid(1000));
    }
    if let Some(open) = l.shown_at
        && now_ms < open + EASE_MS
    {
        at.push(now_ms + 16);
    }
    at.into_iter().min()
}

/// The page, scrolled. Returns its height.
pub fn page(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    now_ms: i64,
    notice: Option<&str>,
    out: &mut Out,
) -> f32 {
    l.rest_line = None;
    l.log_key = None;
    if let Some(s) = &l.snack
        && now_ms >= s.until_ms
    {
        l.snack = None;
    }
    let cards = cards(w, l);
    let plate = w.gear.plate_lb;
    let warmup = w.warmup_open && !l.lifting;
    // The lift picked by a person is kept by the store, so a reopen comes back to it.
    if std::mem::take(&mut l.open_dirty) {
        out.cmds.push(Cmd::OpenLift(w.session, l.shown.clone()));
    }
    // A note typed on a lift no longer shown is saved now (its well is not drawn to do it).
    if let Some((e, text, false)) = l.note.clone()
        && !cx.focus.is(&format!("note:{e}"))
        && l.shown.as_deref() != Some(e.as_str())
        && let Some(c) = cards.iter().find(|c| c.slot.exercise_id == e)
    {
        out.cmds.push(Cmd::Note(
            w.session,
            e.clone(),
            c.slot.slot_key.clone(),
            text.clone(),
        ));
        l.note = Some((e, text, true));
    }
    let all_done = !cards.is_empty() && cards.iter().all(|c| c.done);
    let mut y = cx.c.inset_top + 8.0;

    // The bar (SessionHero): Back, the day's name, the session note, Finish.
    let mid = y + 8.0 + 24.0;
    cx.c.icon("arrow-left", 12.0 + 24.0, mid, 22.0, t::MUTED);
    cx.mark("back", 12.0, mid - 24.0, 48.0, 48.0);
    if cx.tap(12.0, mid - 24.0, 48.0, 48.0) {
        back(w, l);
    }
    let fs = row_title(if all_done { t::accent() } else { t::INK }).right();
    let fw = cx.c.measure("Finish", fs);
    let fx = WIDTH - 12.0;
    let name_w = fx - fw - 24.0 - 48.0 - 8.0 - 64.0;
    let ns = lab(10.0, t::INK);
    cx.c.text_fit(&upper(&w.name), 64.0, mid - ns.lh() / 2.0, name_w, ns);
    // The note's key sits left of Finish (or at the right while Finish is away).
    let note_cx = if warmup {
        fx - 23.0
    } else {
        fx - fw - 24.0 - 25.0
    };
    let tint = if w.journal.trim().is_empty() {
        t::MUTED
    } else {
        t::accent()
    };
    cx.c.icon("note-edit", note_cx, mid, 22.0, tint);
    cx.mark("session-note", note_cx - 24.0, mid - 24.0, 48.0, 48.0);
    if cx.tap(note_cx - 24.0, mid - 24.0, 48.0, 48.0) {
        l.session_note = w.journal.clone();
        open_dialog(l, Dialog::SessionNote, now_ms);
    }
    if !warmup {
        cx.c.text("Finish", fx - 12.0, mid - fs.lh() / 2.0, fs);
        cx.mark("finish", fx - fw - 24.0, mid - 24.0, fw + 24.0, 48.0);
        if cx.tap(fx - fw - 24.0, mid - 24.0, fw + 24.0, 48.0) {
            finish(w, l, &cards, out);
        }
    }
    y += 64.0;
    let pairs: Vec<(Vec<LoggedSet>, Vec<LoggedSet>)> = cards
        .iter()
        .map(|c| (c.sets.clone(), c.prior.clone()))
        .collect();
    let (b, n) = day::ghost(&pairs);
    if let Some(e) = &w.easing {
        // Eased today (back from a break, or a deload week): every eased set would score as a
        // loss to last time, so the line says what today is instead (Kotlin's `easingBackNote`).
        let gs = lab(9.0, t::MUTED);
        cx.c.text_fit(e, X, y + 4.0, W, gs);
        y += gs.lh() + 8.0;
    } else if let Some((line, winning)) = day::ghost_line(b, n) {
        let gs = lab(9.0, if winning { t::GREEN } else { t::MUTED });
        cx.c.text(&line, X, y + 4.0, gs);
        y += gs.lh() + 8.0;
    }

    if warmup {
        y = warm_up(cx, w, l, y, out);
        if cards.iter().all(|c| c.sets.is_empty()) {
            y = time_fit(cx, w, l, y, out);
        }
        return y + 24.0;
    }
    if w.day.fit_minutes.is_some() {
        y = time_fit(cx, w, l, y, out);
    }
    if cards.is_empty() {
        return y + 24.0;
    }

    let i = shown(l, &cards);
    let up: Vec<usize> = day::upcoming(&cards.iter().map(|c| c.done).collect::<Vec<_>>(), i);
    // Another lift: its card slides in from the side it lies on in the list, a quarter of the
    // width, as it fades in (Kotlin's `DaySessionContent`). A set logged moves nothing.
    if l.card_at.is_some_and(|(j, _, _)| j != i) || l.card_at.is_none() {
        let (dir, n) = match l.card_at {
            Some((j, _, n)) => (if i > j { 1.0 } else { -1.0 }, n + 1),
            None => (0.0, 0),
        };
        l.card_at = Some((i, dir, n));
    }
    let (_, dir, n) = l.card_at.unwrap_or((i, 0.0, 0));
    let mark = cx.c.mark();
    y = card(cx, w, l, &cards, i, up.first().copied(), now_ms, y, out);
    if dir != 0.0 {
        let e = cx.m.appear(crate::motion::id("card", n), crate::motion::STANDARD);
        cx.c.move_since(mark, dir * (1.0 - e) * WIDTH / 4.0, 0.0, 1.0, (0.0, 0.0), e);
    }
    if let Some(n) = notice {
        y += 8.0;
        y += cx.c.para(n, X, y, W, t::ty::b_s().color(t::accent()), 3);
    }

    // Up next.
    y += 14.0;
    y = up_next(cx, w, l, &cards, &up, plate, now_ms, y);
    if let Some(k) = l.link.take() {
        out.link = Some(k);
    }
    y += 16.0;

    // Done / skipped.
    let done: Vec<usize> = (0..cards.len())
        .filter(|j| *j != i && cards[*j].done)
        .collect();
    if !done.is_empty() {
        let ls = lab(9.0, t::MUTED);
        y += 14.0;
        cx.c.text("DONE / SKIPPED", X, y, ls);
        y += ls.lh() + 10.0;
        for (k, j) in done.iter().enumerate() {
            if k > 0 {
                y += SEAM;
            }
            let h = collapsed_h(cx, &cards[*j]);
            member(
                cx,
                GROUP_X,
                y,
                WIDTH - 2.0 * GROUP_X,
                h,
                k == 0,
                k + 1 == done.len(),
            );
            match collapsed(cx, &cards[*j], *j, false, plate, y) {
                Some(Fold::Swap) => ask_swap(w, l, &cards[*j], now_ms),
                Some(Fold::Video) => {
                    out.link = Some(day::video_link(&cards[*j].slot.name, cards[*j].slot.unit))
                }
                None => {}
            }
            cx.mark(format!("done:{j}"), GROUP_X, y, WIDTH - 2.0 * GROUP_X, h);
            if cx.tap(GROUP_X, y, WIDTH - 2.0 * GROUP_X, h) {
                show(l, &cards[*j].slot.exercise_id);
            }
            y += h;
        }
        y += 16.0;
    }
    y + 24.0
}

/// A set just logged lands in its row (Kotlin's `SetRow`): it rises 12 units into place as it
/// fades in, from 96% of its size; a record lands harder, from 85% with a small overshoot. Only
/// a row logged a moment ago does it: the rows already there when the card shows stand still.
fn land(cx: &mut Ctx, mark: usize, key: (&String, usize), s: &LoggedSet, now_ms: i64, mid_y: f32) {
    use crate::motion::{self, STANDARD};
    const FRESH_MS: i64 = 900;
    if !(0..FRESH_MS).contains(&(now_ms - s.completed_at)) {
        return;
    }
    let pivot = (WIDTH / 2.0, mid_y);
    if s.is_pr {
        let t = cx.m.since(motion::id("set-lands", key), 420);
        let scale = 0.85 + 0.15 * motion::back_out(t);
        cx.c.move_since(mark, 0.0, 0.0, scale, pivot, (t * 3.0).min(1.0));
    } else {
        let e = cx.m.appear(motion::id("set-lands", key), STANDARD);
        cx.c.move_since(mark, 0.0, (1.0 - e) * 12.0, 0.96 + 0.04 * e, pivot, e);
    }
}

/// The open exercise card (`ExerciseCard`, expanded). Returns the y under its footer.
#[allow(clippy::too_many_arguments)]
fn card(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    i: usize,
    next: Option<usize>,
    now_ms: i64,
    mut y: f32,
    out: &mut Out,
) -> f32 {
    let c = &cards[i];
    let slot = c.slot;
    let plate = w.gear.plate_lb;
    let unit = slot.unit;
    let ex = slot.exercise_id.clone();
    let faded = if slot.skipped { 0.45 } else { 1.0 };
    let ink = t::INK.a(faded);
    let muted = t::MUTED.a(faded);
    y += 8.0;

    // The counter and the rail.
    let cs = lab(9.0, muted);
    cx.c.text(
        &format!("EXERCISE {:02} / {:02}", i + 1, cards.len()),
        X,
        y,
        cs,
    );
    y += cs.lh();
    if cards.len() >= 2 {
        y += 6.0;
        let n = cards.len() as f32;
        let cw = (W - 4.0 * (n - 1.0)) / n;
        for (j, k) in cards.iter().enumerate() {
            let on = k.done || j == i;
            let col = if on { t::accent() } else { t::outline().a(0.25) };
            cx.c.rect(X + j as f32 * (cw + 4.0), y, cw, 3.0, 1.5, col);
        }
        y += 3.0 + 8.0;
    }
    y += 4.0;

    // The name, stepped by length: a tap opens the swap picker, a hold the lift's menu.
    let (size, lh) = day::hero_size(&slot.name);
    let hs = serif(size, lh).color(ink);
    let name_top = y;
    y += cx.c.para(&slot.name, X, y, W, hs, 3);
    let name_r = [X, name_top, W, y - name_top];
    l.name_key = Some(name_r);
    cx.mark("name", name_r[0], name_r[1], name_r[2], name_r[3]);
    let resting = l.dialog.is_none()
        && l.sheet.is_none()
        && !l.held
        && cx
            .ui
            .resting(crate::clock::now_ns())
            .is_some_and(|((px, py), d)| {
                d >= HOLD_NS
                    && (name_r[0]..name_r[0] + name_r[2]).contains(&px)
                    && (name_r[1]..name_r[1] + name_r[3]).contains(&(py - cx.c.dy))
            });
    if resting {
        cx.ui.swallow();
        l.held = true;
        open_dialog(l, Dialog::Hold(ex.clone()), now_ms);
    } else if cx.tap(name_r[0], name_r[1], name_r[2], name_r[3]) {
        ask_swap(w, l, c, now_ms);
    }
    if slot.skipped {
        let nw = cx.c.measure(&slot.name, hs).min(W);
        cx.c.rect(X, y - lh / 2.0, nw, 2.0, 0.0, ink);
    }

    // The plan line (48 tall, centred) with the coach's cue in the accent after it, the pinned
    // cue, the library's note. A tap on the coach's cue fills the box with its target (Kotlin's).
    let ps = italic(muted);
    let py = y + (48.0 - ps.lh()) / 2.0;
    let bw = cx.c.text_fit(&day::plan_line(slot, plate), X, py, W, ps);
    if let Some(cue) = slot.target_cue.as_deref().filter(|q| !q.is_empty() && !slot.skipped) {
        let sep = " · ";
        let sw = cx.c.measure(sep, ps);
        let qs = italic(t::accent().a(faded));
        let qw = cx.c.measure(cue, qs);
        if bw + sw + qw <= W {
            cx.c.text(sep, X + bw, py, ps);
            cx.c.text(cue, X + bw + sw, py, qs);
            let r = [X + bw + sw - 6.0, y, qw + 12.0, 48.0];
            cx.mark("cue", r[0], r[1], r[2], r[3]);
            if cx.tap(r[0], r[1], r[2], r[3]) {
                fill_from_cue(l, c);
            }
        }
    }
    y += 48.0;
    if !slot.pref.pinned_note.trim().is_empty() {
        y += 4.0;
        y += cx.c.para(
            &format!("“{}”", slot.pref.pinned_note.trim()),
            X,
            y,
            W,
            ps,
            3,
        );
    }
    if let Some(cue) = slot
        .form_cue
        .as_deref()
        .filter(|s| !s.is_empty() && !slot.swapped_today)
    {
        y += 4.0;
        y += cx.c.para(cue, X, y, W, italic(muted.a(0.65 * faded)), 3);
    }

    // The strip: the clock, this lift's volume, its sets, a small line against last session.
    y += 12.0;
    let vols: Vec<f64> = c
        .sets
        .iter()
        .map(|s| relay_gym::units::set_volume_lb(s.weight_lb, s.reps, s.duration_seconds))
        .collect();
    let pvols: Vec<f64> = c
        .prior
        .iter()
        .map(|s| relay_gym::units::set_volume_lb(s.weight_lb, s.reps, s.duration_seconds))
        .collect();
    let sh = 11.0 + 14.0 + 11.0;
    cx.c.rect(X, y, W, sh, t::TILE_R, t::tile());
    let fy = y + 11.0;
    let mut fx = X + 14.0;
    let elapsed = ((now_ms - w.started_at) / 1000).max(0);
    let dot = lab(10.0, t::MUTED.a(0.65));
    for (k, (words, col)) in [
        (day::clock_text(elapsed), t::INK),
        // The total counts up to what the set just logged made it (Kotlin's `animateIntAsState`).
        (strip_moved(cx.m.follow(crate::motion::id("strip-volume", &ex), vols.iter().sum::<f64>() as f32, 0.6) as f64, c.sets.iter().map(|s| s.reps.max(0) as i64).sum(), c.slot.unit), t::INK),
        (format!("{} of {} sets", c.sets.len(), c.target), t::MUTED),
    ]
    .into_iter()
    .enumerate()
    {
        if k > 0 {
            fx += 8.0;
            fx += cx.c.text("·", fx, fy + 1.0, dot);
            fx += 8.0;
        }
        fx += cx.c.text(&words, fx, fy, lab_m(col));
    }
    cx.mark("strip", X, y, W, sh);
    if cx.tap(X, y, W, sh) {
        open_sheet(l, Sheet::Chart(ex.clone()), now_ms);
    }
    if !vols.is_empty() {
        sparkline(
            cx,
            &vols,
            &pvols,
            X + W - 14.0 - 60.0,
            y + (sh - 16.0) / 2.0,
        );
    }
    y += sh + 16.0;

    // The table header.
    let hs = lab(9.0, t::MUTED);
    cx.c.text("SET", X, y, hs);
    cx.c.text(day::weight_header(unit), X + SET_W, y, hs);
    let rx = X + W - DELTA_W - RPE_W - REPS_W;
    cx.c.text(if slot.timed { "HOLD" } else { "REPS" }, rx, y, hs);
    cx.c.text("RPE", rx + REPS_W + RPE_W / 2.0, y, hs.center());
    cx.c.text("LAST", X + W, y, hs.right());
    y += hs.lh() + 4.0;
    cx.c.rect(X, y, W, t::HAIR, 0.0, t::outline().a(0.3));
    y += t::HAIR;

    // The logged rows, with the rest taken between them.
    let others: Vec<i64> = cards
        .iter()
        .enumerate()
        .filter(|(j, _)| *j != i)
        .flat_map(|(_, k)| k.sets.iter().map(|s| s.completed_at))
        .collect();
    for (k, s) in c.sets.iter().enumerate() {
        let (mark, y0) = (cx.c.mark(), y);
        y = set_row(cx, w, l, c, k, s, y, out);
        land(cx, mark, (&c.slot.exercise_id, k), s, now_ms, (y0 + y) / 2.0);
        if let Some(r) = day::rested_after(&c.sets, k, &others) {
            y = rested(cx, r, y);
        }
    }

    // The rest, under the last row.
    if let Some(tm) = l.timer {
        y += 10.0;
        l.rest_line = Some((y, 48.0));
        let rn = rest_now(l, now_ms);
        let mark = cx.c.mark();
        inline_rest(cx, l, w, &tm, rn, y, out);
        // The rest's line comes in under the row that started it.
        let e = cx.m.appear(crate::motion::id("rest-line", (&c.slot.exercise_id, c.sets.len())), crate::motion::STANDARD);
        cx.c.move_since(mark, 0.0, (1.0 - e) * -8.0, 1.0, (0.0, 0.0), e);
        y += 48.0 + 4.0;
    }

    // The effort row.
    if !slot.skipped
        && let Some(ask) = day::set_to_ask(&c.sets, c.target, w.prompt)
    {
        y += 10.0;
        let bs = sans(13.0, 19.0, t::MUTED);
        cx.c.text("How many more could you have done?", X, y, bs);
        y += bs.lh() + 8.0;
        let n = 5.0;
        let cw = (W - SEAM * (n - 1.0)) / n;
        for k in 0..5 {
            let bx = X + k as f32 * (cw + SEAM);
            let r = if k == 0 || k == 4 { t::TILE_R } else { 0.0 };
            cx.c.rect(bx, y, cw, 48.0, r, t::tile());
            let words = if k == 4 {
                "4+".to_string()
            } else {
                k.to_string()
            };
            let ts = Text::new(16.0, t::MUTED)
                .medium()
                .line(22.0 / 16.0)
                .center();
            cx.c.text(&words, bx + cw / 2.0, y + (48.0 - ts.lh()) / 2.0, ts);
            cx.mark(format!("effort:{k}"), bx, y, cw, 48.0);
            if cx.tap(bx, y, cw, 48.0) && ask.id > 0 {
                out.cmds.push(Cmd::Rpe(ask.id, Some(10.0 - k as f64)));
            }
        }
        y += 48.0;
    }

    // The next set.
    if !slot.skipped {
        y += 8.0;
        y = next_set(cx, w, l, cards, i, next, now_ms, y, out);
    }

    // The quiet keys (`ExerciseCardFooter`): NOTE, VIDEO, SWAP and SKIP.
    y += 10.0 + 16.0;
    let quarter = W / 4.0;
    let ks = lab(9.0, t::MUTED);
    let skip_words = if slot.skipped { "UN-SKIP" } else { "SKIP" };
    for (q, icon, words, mark) in [
        (0.0, "note", "NOTE", "note"),
        (1.0, "video", "VIDEO", "video"),
        (2.0, "swap", "SWAP", "swap"),
        (3.0, "skip", skip_words, "skip"),
    ] {
        let kx = X + q * quarter + quarter / 2.0;
        let kw = 18.0 + 6.0 + cx.c.measure(words, ks);
        let k0 = kx - kw / 2.0;
        cx.c.icon(icon, k0 + 9.0, y + 24.0, 18.0, t::MUTED);
        cx.c.text(words, k0 + 24.0, y + 24.0 - ks.lh() / 2.0, ks);
        cx.mark(mark, k0 - 8.0, y, kw + 16.0, 48.0);
        if !cx.tap(k0 - 8.0, y, kw + 16.0, 48.0) {
            continue;
        }
        match mark {
            "note" => {
                if let Some(i) = l.notes_open.iter().position(|e| *e == ex) {
                    l.notes_open.remove(i);
                } else {
                    l.notes_open.push(ex.clone());
                }
            }
            "swap" => ask_swap(w, l, c, now_ms),
            "video" => out.link = Some(day::video_link(&slot.name, slot.unit)),
            _ => {
                let on = !slot.skipped;
                out.cmds
                    .push(Cmd::Skip(w.session, ex.clone(), slot.slot_key.clone(), on));
                if on && let Some(nx) = next {
                    show(l, &cards[nx].slot.exercise_id);
                }
            }
        }
    }
    y += 48.0;
    // The NOTE well (`NoteField`): open by itself when the lift has a note.
    let saved = slot
        .logged
        .as_ref()
        .map(|e| e.note.clone())
        .unwrap_or_default();
    let open = l.notes_open.contains(&ex) || !saved.trim().is_empty();
    if open {
        y += 8.0;
        y = note_well(cx, w, l, slot, &saved, y, out);
    }
    y + 8.0
}

/// SWAP and a tap on the name: the picker, or Kotlin's refusal once the lift has sets.
fn ask_swap(w: &Workout, l: &mut Local, c: &Card, now: i64) {
    if !c.sets.is_empty() {
        l.snack = Some(Snack {
            text: SWAP_AFTER_SETS.into(),
            undo: None,
            until_ms: now + 4000,
        });
        return;
    }
    let ex = c.slot.exercise_id.clone();
    let picked = options(w, c.slot).first().map(|d| d.id.to_string());
    open_sheet(
        l,
        Sheet::Swap {
            ex,
            every: false,
            picked,
        },
        now,
    );
}

/// The swap candidates the store gave for this lift's slot.
fn options<'a>(w: &'a Workout, slot: &SlotView) -> &'a [&'static library::ExerciseDef] {
    slot.slot_key
        .as_ref()
        .and_then(|k| w.swap_options.get(k))
        .map_or(&[], |v| v.as_slice())
}

/// The note's one-tap starts (Kotlin `SettingsRepository.defaultNoteTemplates`), in its order.
pub const NOTE_TEMPLATES: [&str; 4] = ["form felt:", "energy:", "pain/discomfort:", "focus cue:"];

/// A note with a template tapped into it (Kotlin `NoteField`'s insert): the template and a space
/// on an empty note, else on a new line under what is there.
pub fn note_with(text: &str, template: &str) -> String {
    if text.trim().is_empty() { format!("{template} ") } else { format!("{}\n{template} ", text.trim_end()) }
}

/// The lift's note well: the template chips over it, "NOTES", the words or the placeholder, and
/// "Pin as cue" / "Unpin cue" under it once there are words. Saved when typing ends.
#[allow(clippy::too_many_arguments)]
fn note_well(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    slot: &SlotView,
    saved: &str,
    mut y: f32,
    out: &mut Out,
) -> f32 {
    let ex = &slot.exercise_id;
    let id = format!("note:{ex}");
    let focused = cx.focus.is(&id);
    if focused {
        l.note = Some((ex.clone(), cx.focus.text.clone(), false));
    }
    let text = match &l.note {
        Some((e, t, _)) if e == ex => t.clone(),
        _ => saved.to_string(),
    };
    // The chips: a tap starts the note (or its next line) with the words and puts the caret after.
    let cs = lab(10.0, t::INK);
    // A tile is 36 tall and 48 to the finger: rows stand 48 apart, so no two targets share a point.
    let (ch, cg, grow) = (36.0, 6.0, 6.0);
    let mut cx0 = X;
    let mut text = text;
    y += grow;
    for tpl in NOTE_TEMPLATES {
        let cw = cx.c.measure(tpl, cs) + 24.0;
        if cx0 + cw > X + W {
            cx0 = X;
            y += ch + 2.0 * grow;
        }
        let hit = [cx0 - cg / 2.0, y - grow, cw + cg, ch + 2.0 * grow];
        let pressed = cx.pressed(hit[0], hit[1], hit[2], hit[3]);
        cx.c.rect(cx0, y, cw, ch, 4.0, if pressed { t::tile2() } else { t::tile() });
        cx.c.text(tpl, cx0 + 12.0, y + (ch - cs.lh()) / 2.0, cs);
        cx.mark(format!("note-tpl:{tpl}"), hit[0], hit[1], hit[2], hit[3]);
        if cx.tap(hit[0], hit[1], hit[2], hit[3]) {
            text = note_with(&text, tpl);
            l.note = Some((ex.clone(), text.clone(), false));
            cx.focus.take(&id, &text, Kb::Prose);
            cx.focus.hit = true;
        }
        cx0 += cw + cg;
    }
    y += ch + grow + 2.0;
    let focused = cx.focus.is(&id);
    let ls = lab(10.0, t::MUTED);
    let bs = sans(14.0, 20.0, t::INK);
    let ph = sans(12.0, 16.0, t::MUTED.a(0.6));
    // Four lines at rest; while typing, every line (the chips make a fifth easy to reach), so the
    // caret and what is typed never go under the "…".
    let cap = if focused { 24 } else { 4 };
    let body_h = if text.is_empty() {
        ph.lh()
    } else {
        cx.c.para_h(&text, W - 2.0 * ROW_H, bs, cap)
    };
    let h = (12.0 + ls.lh() + 4.0 + body_h + 12.0).max(56.0);
    cx.c.rect(X, y, W, h, 4.0, t::tile());
    cx.c.text("NOTES", X + ROW_H, y + 12.0, ls);
    let ty = y + 12.0 + ls.lh() + 4.0;
    if text.is_empty() {
        cx.c.text_fit(
            "Form cues, how it felt, what to try next time…",
            X + ROW_H,
            ty,
            W - 2.0 * ROW_H,
            ph,
        );
        if focused {
            kit::caret(cx, "", X + ROW_H, ty, bs.lh(), bs);
        }
    } else {
        cx.c.para(&text, X + ROW_H, ty, W - 2.0 * ROW_H, bs, cap);
        if focused {
            let lines = cx.c.wrap(&text, W - 2.0 * ROW_H, bs, cap);
            let last = lines.last().cloned().unwrap_or_default();
            let ly = ty + (lines.len().max(1) - 1) as f32 * bs.lh();
            kit::caret(cx, &last, X + ROW_H, ly, bs.lh(), bs);
        }
    }
    cx.mark("note-well", X, y, W, h);
    kit::field(cx, &id, [X, y, W, h], &text, Kb::Prose);
    y += h;
    // Saved once typing ends (Kotlin commits after half a second and when the field goes).
    if !cx.focus.is(&id)
        && let Some((e, t, false)) = l.note.clone()
        && e == *ex
    {
        if t != saved {
            l.note = Some((e, t.clone(), true));
            out.cmds.push(Cmd::Note(
                w.session,
                ex.clone(),
                slot.slot_key.clone(),
                t.clone(),
            ));
        } else {
            l.note = None;
        }
    }
    if !text.trim().is_empty() {
        y += 4.0;
        let pinned = slot.pref.pinned_note.trim() == text.trim();
        let words = if pinned { "Unpin cue" } else { "Pin as cue" };
        let ps = lab_l(t::INK);
        let pw = cx.c.measure(words, ps) + 32.0;
        let px = X + W - pw;
        cx.c.rect(px, y, pw, 40.0, 4.0, t::tile());
        cx.c.text(words, px + 16.0, y + (40.0 - ps.lh()) / 2.0, ps);
        cx.mark("pin", px, y - 4.0, pw, 48.0);
        if cx.tap(px, y - 4.0, pw, 48.0) {
            cx.focus.hit = true;
            out.cmds.push(Cmd::Pin(
                ex.clone(),
                if pinned {
                    String::new()
                } else {
                    text.trim().to_string()
                },
            ));
        }
        y += 40.0;
    }
    y
}

/// One logged set (`SetRow`), or its edit row, and its RPE picker.
#[allow(clippy::too_many_arguments)]
fn set_row(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    c: &Card,
    k: usize,
    s: &LoggedSet,
    mut y: f32,
    out: &mut Out,
) -> f32 {
    let plate = w.gear.plate_lb;
    let unit = c.slot.unit;
    let muted = t::MUTED;
    if let Some(e) = l.editing.clone().filter(|e| e.set == s.id) {
        return edit_row(cx, w, l, c, k, s, e, y, out);
    }
    let prior = c.prior.get(k);
    let plates = unit == ExerciseUnit::Plates && s.weight_lb.is_some();
    // The weight column's height: the figure, its pounds on the stack, the ghost.
    let ws = serif(22.0, 28.0).color(if s.is_pr { t::GOLD } else { t::INK });
    let pound = lab(11.0, muted.a(0.7));
    let ghost = lab(9.0, muted.a(0.65));
    let col_h = ws.lh()
        + if plates { pound.lh() } else { 0.0 }
        + if prior.is_some() { ghost.lh() } else { 0.0 };
    let h = 6.0 + col_h.max(48.0) + 6.0;
    let top = y;

    // The swipe: a row dragged left past a third of its width is deleted, with Undo.
    let mut dx = 0.0;
    let dy = cx.c.dy;
    if cx.ui.swiping_in(X, top + dy, W, h) {
        let cur = l.swipe.filter(|x| x.0 == s.id).map_or(0.0, |x| x.1);
        let nx = (cur + cx.ui.drag_dx).min(0.0);
        if cx.ui.fling_x.is_some() {
            l.swipe = None;
            if nx < -W / 3.0 && s.id > 0 {
                delete(l, s, out);
                return y;
            }
        } else {
            l.swipe = Some((s.id, nx));
            dx = nx;
        }
    } else if l.swipe.is_some_and(|x| x.0 == s.id) && !cx.ui.busy() {
        l.swipe = None;
    }
    if dx < 0.0 {
        cx.c.rect(
            X,
            top,
            W,
            h,
            0.0,
            t::accent().a(if dx < -W / 3.0 { 1.0 } else { 0.0 }),
        );
    }
    let x0 = X + dx;
    let mid = top + h / 2.0;
    let ns = lab(9.0, muted);
    cx.c.text(&format!("{:02}", k + 1), x0, mid - ns.lh() / 2.0, ns);
    let mut cy = mid - col_h / 2.0;
    let wx = x0 + SET_W;
    // A record carries the red PR tag after its weight (Relay design 52; Kotlin drew a gold star
    // by the set's number), on the figure's line while it fits before the reps.
    let figure_y = cy;
    let figure_w;
    if plates {
        let lb = s.weight_lb.unwrap_or(0.0);
        figure_w = cx.c.text(
            &format!(
                "{} plates",
                relay_gym::units::format_plate_count(lb / plate)
            ),
            wx,
            cy,
            ws,
        );
        cy += ws.lh();
        cx.c.text(
            &format!("({})", relay_gym::units::format_weight(lb)),
            wx,
            cy,
            pound,
        );
        cy += pound.lh();
    } else {
        let words = relay_gym::units::set_row_weight(s.weight_lb, &s.weight_text, unit, plate);
        figure_w = cx.c.text(&words, wx, cy, ws);
        cy += ws.lh();
    }
    let rx = x0 + W - DELTA_W - RPE_W - REPS_W;
    if s.is_pr {
        let (tw, th) = kit::tag_size(cx.c, "PR");
        let tx = (wx + figure_w + 8.0).min(rx - 8.0 - tw);
        kit::tag(cx.c, tx, figure_y + (ws.lh() - th) / 2.0 + 1.0, "PR");
        cx.mark(format!("pr:{k}"), tx, figure_y, tw, ws.lh());
    }
    if let Some(p) = prior {
        let g = if c.slot.timed {
            day::clock_text(p.duration_seconds.unwrap_or(0) as i64)
        } else {
            format!(
                "{} × {}",
                relay_gym::units::short_load(p.weight_lb, &p.weight_text, unit, plate),
                p.reps
            )
        };
        cx.c.text(&format!("last {g}"), wx, cy, ghost);
    }
    let rs = serif(22.0, 28.0);
    let reps = if c.slot.timed {
        day::clock_text(s.duration_seconds.unwrap_or(0) as i64)
    } else {
        s.reps.to_string()
    };
    cx.c.text(&reps, rx, mid - rs.lh() / 2.0, rs);
    // The RPE chip.
    let chip = lab(
        11.0,
        if s.rpe.is_some() {
            t::INK
        } else {
            t::MUTED.a(0.35)
        },
    )
    .center();
    let words = s.rpe.map_or("—".to_string(), day::rpe_label);
    let cw = cx.c.measure(&words, chip) + 20.0;
    let ch = chip.lh() + 8.0;
    let ccx = rx + REPS_W + RPE_W / 2.0;
    cx.c.rect(ccx - cw / 2.0, mid - ch / 2.0, cw, ch, 4.0, t::tile());
    cx.c.text(&words, ccx, mid - chip.lh() / 2.0, chip);
    cx.mark(format!("rpe:{k}"), ccx - 24.0, mid - 24.0, 48.0, 48.0);
    let chip_tap = cx.tap(ccx - 24.0, mid - 24.0, 48.0, 48.0);
    if chip_tap && s.id > 0 {
        l.rpe_for = if l.rpe_for == Some(s.id) {
            None
        } else {
            Some(s.id)
        };
    }
    // LAST.
    if !c.slot.timed
        && let Some((words, dir)) = day::delta(s, prior.or(c.prior.last()), unit, plate)
    {
        let col = match dir {
            1 => t::GREEN,
            -1 => muted.a(0.7),
            _ => muted.a(0.65),
        };
        let ds = lab(9.0, col).right();
        let right = x0 + W;
        let tw = cx.c.text(&words, right, mid - ds.lh() / 2.0, ds);
        if dir != 0 {
            cx.c.icon(
                if dir > 0 { "trend-up" } else { "trend-down" },
                right - tw - 2.0 - 6.5,
                mid,
                13.0,
                col,
            );
        }
    }
    // A tap on the row edits it in place (a hold's row is not edited, as in Kotlin).
    cx.mark(format!("row:{k}"), X, top, W, h);
    if !chip_tap && cx.tap(X, top, W, h) && s.id > 0 && !c.slot.timed {
        l.editing = Some(edit_of(s, unit, plate));
        l.rpe_for = None;
    }
    y += h;
    if l.rpe_for == Some(s.id) {
        y = rpe_picker(cx, l, s, y, out);
    }
    y
}

fn delete(l: &mut Local, s: &LoggedSet, out: &mut Out) {
    l.hidden.push(s.id);
    out.cmds.push(Cmd::Delete(s.id));
    l.snack = Some(Snack {
        text: "Set deleted".into(),
        undo: Some(Undo::Restore(s.id)),
        until_ms: i64::MAX,
    });
}

/// A logged row opened for its edit: its figures in the two fields.
fn edit_of(s: &LoggedSet, unit: ExerciseUnit, plate: f64) -> Edit {
    let load = day::load_of(s, unit, plate);
    Edit {
        set: s.id,
        load: Some(load),
        reps: s.reps,
        wtext: day::load_figure(Some(load)),
        rtext: s.reps.to_string(),
    }
}

/// What a typed weight means for this lift: a plate count on the stack, pounds otherwise (Kotlin
/// `WeightParser.parse`); "BW" or nothing is no load.
pub fn typed_load(text: &str, unit: ExerciseUnit, plate: f64) -> Option<Load> {
    let lb = relay_gym::units::parse_weight(text, unit, plate)?;
    Some(match unit {
        ExerciseUnit::Plates => Load::Plates(lb / plate),
        ExerciseUnit::Bodyweight => Load::Bodyweight,
        _ => Load::Lb(lb),
    })
}

/// Kotlin `onWeightChange`: a number then "x" moves to the reps (true); a whole "20x12" fills
/// both. Returns (weight text, reps text if the shorthand gave it, move to the reps).
pub fn weight_typed(new: &str) -> (String, Option<String>, bool) {
    let num = |s: &str| {
        relay_gym::units::normalize_decimal_input(s)
            .parse::<f64>()
            .is_ok()
    };
    if let Some(head) = new.strip_suffix(['x', 'X'])
        && !head.is_empty()
        && num(head)
    {
        return (head.to_string(), None, true);
    }
    let t = new.trim();
    if let Some((a, b)) = t.split_once(['x', 'X']) {
        let (a, b) = (a.trim(), b.trim());
        if num(a) && !b.is_empty() && b.chars().all(|c| c.is_ascii_digit()) {
            return (a.to_string(), Some(b.to_string()), false);
        }
    }
    (new.to_string(), None, false)
}

/// The reps field keeps digits only, three at most (Kotlin `MAX_REPS_DIGITS`).
pub fn reps_typed(new: &str) -> String {
    new.chars().filter(|c| c.is_ascii_digit()).take(3).collect()
}

/// The row edited in place (`InlineEditField`): the weight and the reps as fields (tap to type),
/// each with − and + at its right, confirm and cancel. Enter in the weight moves to the reps;
/// Enter in the reps confirms.
#[allow(clippy::too_many_arguments)]
fn edit_row(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    c: &Card,
    k: usize,
    s: &LoggedSet,
    mut e: Edit,
    y: f32,
    out: &mut Out,
) -> f32 {
    let unit = c.slot.unit;
    let plate = w.gear.plate_lb;
    let h = 56.0;
    let top = y + 4.0;
    let ns = lab(10.0, t::MUTED);
    cx.c.text(&format!("{:02}", k + 1), X, top + (h - ns.lh()) / 2.0, ns);
    // The reps box is wide enough that three digits clear its "−" (the last pass's collision).
    let rw = 108.0;
    let ww = W - SET_W - SEAM - rw - 6.0 - 72.0;
    // What the keyboard holds, into the fields.
    if cx.focus.is("edit:w") {
        let (wt, rt, next) = weight_typed(&cx.focus.text.clone());
        e.wtext = wt.clone();
        if let Some(r) = rt {
            e.rtext = r;
        }
        if next || cx.focus.entered("edit:w") {
            let r = if next { String::new() } else { e.rtext.clone() };
            cx.focus.take("edit:r", &r, Kb::Number);
            e.rtext = r;
        } else if cx.focus.text != wt {
            cx.focus.text = wt;
        }
    } else if cx.focus.is("edit:r") {
        e.rtext = reps_typed(&cx.focus.text);
    }
    e.load = if unit == ExerciseUnit::Bodyweight {
        Some(Load::Bodyweight)
    } else {
        typed_load(&e.wtext, unit, plate)
    };
    e.reps = e.rtext.parse().unwrap_or(0);
    let vs = sans(16.0, 22.0, t::INK).medium();
    let fields = [
        ("WEIGHT", "edit:w", e.wtext.clone(), X + SET_W, ww, true),
        (
            "REPS",
            "edit:r",
            e.rtext.clone(),
            X + SET_W + ww + SEAM,
            rw,
            false,
        ),
    ];
    for (label, id, value, fx, fw, weight) in fields {
        cx.c.rect(fx, top, fw, h, 4.0, t::tile());
        cx.c.text(label, fx + 12.0, top + 8.0, ns);
        let vy = top + 8.0 + ns.lh();
        let steps = !(weight && unit == ExerciseUnit::Bodyweight);
        let tw = if steps { fw - 12.0 - 56.0 } else { fw - 24.0 };
        cx.c.text_fit(&value, fx + 12.0, vy, tw, vs);
        if cx.focus.is(id) {
            kit::caret(cx, &value, fx + 12.0, vy, vs.lh(), vs);
        }
        cx.mark(format!("edit:{label}"), fx, top, tw + 12.0, h);
        if steps {
            kit::field(
                cx,
                id,
                [fx, top, tw + 12.0, h],
                &value,
                if weight { Kb::Text } else { Kb::Number },
            );
        } else {
            continue;
        }
        let ps = sans(16.0, 22.0, t::MUTED).center();
        let (mx, px) = (fx + fw - 42.0, fx + fw - 14.0);
        cx.c.text("−", mx, top + (h - ps.lh()) / 2.0, ps);
        cx.c.text("+", px, top + (h - ps.lh()) / 2.0, ps);
        for (bx, up) in [(mx, false), (px, true)] {
            cx.mark(
                format!("edit:{label}{}", if up { "+" } else { "-" }),
                bx - 14.0,
                top,
                28.0,
                h,
            );
            if cx.tap(bx - 14.0, top, 28.0, h) {
                if weight {
                    if let Some(n) = day::step(unit, &w.gear, e.load, up) {
                        e.load = Some(n);
                        e.wtext = day::load_figure(Some(n));
                    }
                } else {
                    e.reps = (e.reps + if up { 1 } else { -1 }).clamp(1, 999);
                    e.rtext = e.reps.to_string();
                }
            }
        }
    }
    let ok = e.reps > 0 && e.load.is_some();
    let bx = X + W - 72.0;
    cx.c.icon(
        "check",
        bx + 18.0,
        top + h / 2.0,
        24.0,
        if ok { t::accent() } else { t::MUTED.a(0.4) },
    );
    cx.c.icon("close", bx + 54.0, top + h / 2.0, 24.0, t::MUTED);
    cx.mark("edit:ok", bx, top + h / 2.0 - 18.0, 36.0, 36.0);
    let confirm = cx.tap(bx, top + h / 2.0 - 18.0, 36.0, 36.0) || cx.focus.entered("edit:r");
    if confirm
        && ok
        && let Some(load) = e.load
    {
        let changed = SetEdit {
            load: Some(load),
            reps: Some(e.reps),
            ..Default::default()
        };
        l.edited.push((s.id, load, e.reps));
        out.cmds.push(Cmd::Edit(s.id, changed));
        l.editing = None;
        cx.focus.blur();
        return y + h + 8.0;
    }
    cx.mark("edit:cancel", bx + 36.0, top + h / 2.0 - 18.0, 36.0, 36.0);
    if cx.tap(bx + 36.0, top + h / 2.0 - 18.0, 36.0, 36.0) {
        l.editing = None;
        cx.focus.blur();
        return y + h + 8.0;
    }
    l.editing = Some(e);
    y + h + 8.0
}

/// The RPE picker under a row (`InlineEffortPicker`): 6 to 10 in halves.
fn rpe_picker(cx: &mut Ctx, l: &mut Local, s: &LoggedSet, mut y: f32, out: &mut Out) -> f32 {
    y += 6.0;
    let hs = lab(9.0, t::MUTED);
    let row = 48.0;
    cx.c.text(
        "EFFORT · RPE / REPS IN RESERVE",
        X,
        y + (row - hs.lh()) / 2.0,
        hs,
    );
    let word = if s.rpe.is_some() { "clear" } else { "close" };
    let ws = lab(10.0, t::MUTED).right();
    let cw = cx.c.measure(word, ws) + 24.0;
    cx.c.rect(X + W - cw, y + 6.0, cw, row - 12.0, 4.0, t::tile());
    cx.c.text(word, X + W - 12.0, y + (row - ws.lh()) / 2.0, ws);
    if cx.tap(X + W - cw, y, cw, row) {
        if s.rpe.is_some() {
            out.cmds.push(Cmd::Rpe(s.id, None));
        }
        l.rpe_for = None;
    }
    y += row;
    let mut x = X;
    let big = sans(16.0, 24.0, t::MUTED).center();
    let small = lab(8.0, t::MUTED.a(0.6)).center();
    let th = 6.0 + big.lh() + small.lh() + 6.0;
    for k in 0..9 {
        let v = 6.0 + k as f64 * 0.5;
        let words = day::rpe_label(v);
        let tw = (cx.c.measure(&words, big) + 20.0).max(44.0);
        if x + tw > X + W {
            x = X;
            y += th + 6.0;
        }
        let on = s.rpe.is_some_and(|r| (r - v).abs() < 0.01);
        cx.c.rect(x, y, tw, th, 4.0, t::tile());
        if on {
            cx.c.rect(x, y, tw, th, 4.0, t::accent().a(0.15));
            cx.c.outline(x, y, tw, th, 4.0, 1.5, t::accent());
        }
        cx.c.text(
            &words,
            x + tw / 2.0,
            y + 6.0,
            big.color(if on { t::INK } else { t::MUTED }),
        );
        cx.c.text(
            &format!("{} RIR", day::rir_label(v)),
            x + tw / 2.0,
            y + 6.0 + big.lh(),
            small,
        );
        cx.mark(format!("rpe={words}"), x, y, tw, th);
        if cx.tap(x, y, tw, th) {
            out.cmds.push(Cmd::Rpe(s.id, Some(v)));
            l.rpe_for = None;
        }
        x += tw + 6.0;
    }
    y + th + 6.0
}

/// "rested 1:45" under a row (`RestBetweenSets`), the last one included once its rest ended.
fn rested(cx: &mut Ctx, secs: i64, y: f32) -> f32 {
    let ls = lab(9.0, t::GREEN);
    let words = format!("rested {}", day::clock_text(secs));
    let tw = cx.c.measure(&words, ls);
    let h = 4.0 + ls.lh().max(7.0) + 4.0;
    let mid = y + h / 2.0;
    let inner = 7.0 + 8.0 + tw;
    let side = (W - inner - 16.0) / 2.0;
    cx.c.rect(X, mid, side, t::HAIR, 0.0, t::GREEN.a(0.25));
    cx.c.circle(X + side + 8.0 + 3.5, mid, 3.5, t::GREEN);
    cx.c.text(&words, X + side + 8.0 + 7.0 + 8.0, mid - ls.lh() / 2.0, ls);
    cx.c.rect(X + W - side, mid, side, t::HAIR, 0.0, t::GREEN.a(0.25));
    cx.mark(words, X, y, W, h);
    y + h
}

/// The rest as one line under the last row (`InlineRestTimer`): "REST 1:24 / 2:00 … done".
#[allow(clippy::too_many_arguments)]
fn inline_rest(
    cx: &mut Ctx,
    l: &mut Local,
    w: &Workout,
    tm: &RestTimer,
    now: i64,
    y: f32,
    out: &mut Out,
) {
    let ready = tm.is_finished(now);
    let col = if ready { t::GREEN } else { t::MUTED };
    let mid = y + 24.0;
    let word = lab(9.0, col).track(1.0);
    let fig = lab_l(col);
    let tot = lab(9.0, t::MUTED.a(0.65));
    let a = if ready { "READY" } else { "REST" };
    let b = day::timer_label(tm.remaining_seconds(now));
    let c = format!("/ {}", day::timer_label(tm.total_seconds));
    let inner = 10.0
        + 6.0
        + cx.c.measure(a, word)
        + 6.0
        + cx.c.measure(&b, fig)
        + 6.0
        + cx.c.measure(&c, tot);
    let done = lab(9.0, col).track(1.0);
    let done_w = 48.0f32.max(cx.c.measure("done", done) + 16.0);
    let side = (W - done_w - inner - 3.0 * 10.0) / 2.0;
    cx.c.rect(X, mid, side, t::HAIR, 0.0, t::MUTED.a(0.25));
    let mut x = X + side + 10.0;
    if ready {
        cx.c.circle(x + 5.0, mid, 5.0, t::GREEN);
    } else {
        cx.c.outline(x, mid - 5.0, 10.0, 10.0, 5.0, 1.0, col);
    }
    x += 16.0;
    x += cx.c.text(a, x, mid - word.lh() / 2.0, word) + 6.0;
    x += cx.c.text(&b, x, mid - fig.lh() / 2.0, fig) + 6.0;
    x += cx.c.text(&c, x, mid - tot.lh() / 2.0, tot) + 10.0;
    cx.c.rect(x, mid, side, t::HAIR, 0.0, t::MUTED.a(0.25));
    let dx = X + W - done_w;
    cx.c.text(
        "done",
        dx + done_w / 2.0,
        mid - done.lh() / 2.0,
        done.center(),
    );
    cx.mark("rest:done", dx, y, done_w, 48.0);
    cx.mark("rest:line", X, y, W - done_w, 48.0);
    if cx.tap(dx, y, done_w, 48.0) {
        out.cmds.push(Cmd::EndRest(w.session, *tm));
        l.timer = None;
    } else if cx.tap(X, y, W - done_w, 48.0) {
        l.dialog = Some(Dialog::Rest);
    }
}

/// The coach's cue tapped: the next set's box takes that set's target, load and reps.
fn fill_from_cue(l: &mut Local, c: &Card) {
    let slot = c.slot;
    let n = c.sets.len();
    let Some(tg) = slot.targets.get(n).or(slot.targets.last()) else { return };
    let reps = tg.reps.unwrap_or_else(|| l.input.as_ref().map_or(0, |i| i.reps));
    l.input = Some(Input {
        key: (slot.exercise_id.clone(), n),
        load: tg.load,
        reps,
        wtext: if tg.load.is_some() { day::load_figure(tg.load) } else { String::new() },
        rtext: reps.to_string(),
        hold: day::seed_hold(slot, n),
        running: None,
    });
}

/// The next set's box, its steppers, the keys under it (`SetInputRow`).
#[allow(clippy::too_many_arguments)]
fn next_set(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    i: usize,
    next: Option<usize>,
    now_ms: i64,
    mut y: f32,
    out: &mut Out,
) -> f32 {
    let c = &cards[i];
    let slot = c.slot;
    let unit = slot.unit;
    let plate = w.gear.plate_lb;
    let n = c.sets.len();
    let met = n >= c.target;
    let key = (slot.exercise_id.clone(), n);
    if l.input.as_ref().is_none_or(|x| x.key != key) {
        let (load, reps) = day::seed(slot, &c.sets, plate);
        l.input = Some(Input {
            key,
            load,
            reps,
            wtext: if load.is_some() {
                day::load_figure(load)
            } else {
                String::new()
            },
            rtext: reps.to_string(),
            hold: day::seed_hold(slot, n),
            running: None,
        });
    }
    let mut inp = l.input.clone().unwrap_or_else(|| unreachable!());
    // What the keyboard holds, into the box (Kotlin `onWeightChange`): "20x" moves to the reps,
    // "20x12" fills both, Enter in the weight moves on and Enter in the reps logs the set.
    let mut submit = false;
    if cx.focus.is("w") {
        let (wt, rt, next) = weight_typed(&cx.focus.text.clone());
        inp.wtext = wt.clone();
        if let Some(r) = rt {
            inp.rtext = r;
        }
        if next || cx.focus.entered("w") {
            let r = if next {
                String::new()
            } else {
                inp.rtext.clone()
            };
            cx.focus.take("r", &r, Kb::Number);
            inp.rtext = r;
        } else if cx.focus.text != wt {
            cx.focus.text = wt;
        }
    } else if cx.focus.is("r") {
        inp.rtext = reps_typed(&cx.focus.text);
        submit = cx.focus.entered("r");
    }
    if cx.focus.is("w") || cx.focus.is("r") {
        inp.load = if unit == ExerciseUnit::Bodyweight {
            inp.load
        } else {
            typed_load(&inp.wtext, unit, plate)
        };
        inp.reps = inp.rtext.parse().unwrap_or(0);
    }
    let hold_now = inp.hold + inp.running.map_or(0, |s| ((now_ms - s) / 1000) as i32);
    let muted = t::MUTED;
    let prior = c.prior.get(n);
    if !met {
        // The box.
        let ls = lab(9.0, muted);
        let big = serif(28.0, 34.0);
        // "PR at 9 reps" under the weight (Kotlin `BigNumberField`'s supporting text): the box
        // grows by its line when there is one.
        let hint = if slot.timed { None } else { pr_hint(w.pr_bests.get(&slot.exercise_id), inp.load, plate) };
        let hs = lab(9.0, t::accent());
        let bh = 10.0 + ls.lh() + 2.0 + big.lh() + hint.as_ref().map_or(0.0, |_| 2.0 + hs.lh()) + 10.0;
        cx.c.rect(X, y, W, bh, 4.0, t::tile());
        let bottom = y + bh - 10.0;
        let ix = X + 12.0;
        let iw = W - 24.0;
        cx.c.text(
            &format!("{n:02}", n = n + 1),
            ix,
            bottom - 4.0 - ls.lh(),
            ls,
        );
        let wx = ix + SET_W;
        let ty = y + 10.0;
        if slot.timed {
            cx.c.text("HOLD", wx, ty, ls);
            cx.c.text(
                &day::clock_text(hold_now as i64),
                wx,
                ty + ls.lh() + 2.0,
                big.color(if inp.running.is_some() {
                    t::accent()
                } else {
                    t::INK
                }),
            );
            if let Some(p) = prior.and_then(|p| p.duration_seconds) {
                let gs = lab(9.0, t::INK.a(0.7)).right();
                cx.c.text(
                    &format!("beat {}", day::clock_text(p as i64)),
                    ix + iw,
                    bottom - gs.lh(),
                    gs,
                );
            }
        } else {
            if unit == ExerciseUnit::Bodyweight {
                cx.c.text("BODYWEIGHT", wx, ty, ls);
                cx.c.text("BW", wx, ty + ls.lh() + 2.0, big);
            } else {
                cx.c.text(day::weight_header(unit), wx, ty, ls);
                let fy = ty + ls.lh() + 2.0;
                let rx = ix + iw - DELTA_W - RPE_W - REPS_W + 4.0;
                let fw = rx - wx - 8.0;
                if inp.wtext.is_empty() {
                    cx.c.text("0", wx, fy, big.color(t::MUTED.a(0.4)));
                } else {
                    cx.c.text_fit(&inp.wtext, wx, fy, fw, big);
                }
                if cx.focus.is("w") {
                    kit::caret(cx, &inp.wtext, wx, fy, big.lh(), big);
                }
                if let Some(words) = &hint {
                    cx.c.text(words, wx, fy + big.lh() + 2.0, hs);
                    cx.mark("pr-hint", wx, fy + big.lh() + 2.0, fw, hs.lh());
                }
                cx.mark("field:w", wx, y, fw, bh);
                kit::field(cx, "w", [wx, y, fw, bh], &inp.wtext, Kb::Text);
            }
            let rx = ix + iw - DELTA_W - RPE_W - REPS_W + 4.0;
            cx.c.text("REPS", rx, ty, ls);
            let fy = ty + ls.lh() + 2.0;
            if inp.rtext.is_empty() {
                cx.c.text("0", rx, fy, big.color(t::MUTED.a(0.4)));
            } else {
                cx.c.text(&inp.rtext, rx, fy, big);
            }
            if cx.focus.is("r") {
                kit::caret(cx, &inp.rtext, rx, fy, big.lh(), big);
            }
            cx.mark("field:r", rx - 4.0, y, REPS_W + 4.0, bh);
            kit::field(
                cx,
                "r",
                [rx - 4.0, y, REPS_W + 4.0, bh],
                &inp.rtext,
                Kb::Number,
            );
            let dash = lab(11.0, muted.a(0.3)).center();
            cx.c.text(
                "—",
                ix + iw - DELTA_W - RPE_W / 2.0,
                bottom - dash.lh(),
                dash,
            );
            if let Some(p) = prior {
                let gs = lab(9.0, muted).right();
                let gv = lab(9.0, t::INK.a(0.7)).right();
                let words = format!(
                    "{} × {}",
                    match (unit, p.weight_lb) {
                        (ExerciseUnit::Plates, Some(lb)) =>
                            format!("{} pl", relay_gym::units::format_plate_count(lb / plate)),
                        (_, Some(lb)) => relay_gym::units::trim_decimal(lb),
                        _ => p.weight_text.clone(),
                    },
                    p.reps
                );
                cx.c.text(&words, ix + iw, bottom - gv.lh(), gv);
                cx.c.text("beat", ix + iw, bottom - gv.lh() - gs.lh(), gs);
                if cx.tap(ix + iw - DELTA_W, bottom - 48.0, DELTA_W, 48.0)
                    && unit != ExerciseUnit::Bodyweight
                {
                    // Autofill last session's weight, owned or the nearest owned.
                    inp.load = p
                        .weight_lb
                        .and_then(|lb| w.gear.nearest(unit, lb))
                        .map(|lb| match unit {
                            ExerciseUnit::Plates => Load::Plates((lb / plate).round()),
                            _ => Load::Lb(lb),
                        })
                        .or(inp.load);
                    inp.wtext = day::load_figure(inp.load);
                }
            }
        }
        y += bh + 10.0;

        // The steppers and + SET.
        let mut x = X;
        let pill = |cx: &mut Ctx, x: f32, label: &str| -> (f32, i8) {
            let ps = lab(9.0, muted);
            let lw = cx.c.measure(label, ps);
            let pw = 48.0 + lw + 48.0;
            cx.c.rect(x, y, pw, 48.0, 4.0, t::tile());
            let sym = sans(16.0, 22.0, t::INK).medium().center();
            cx.c.text("−", x + 24.0, y + 13.0, sym);
            cx.c.text(label, x + 48.0, y + 24.0 - ps.lh() / 2.0, ps);
            cx.c.text("+", x + 48.0 + lw + 24.0, y + 13.0, sym);
            let mut hit = 0;
            cx.mark(format!("{label}-"), x, y, 48.0, 48.0);
            cx.mark(format!("{label}+"), x + 48.0 + lw, y, 48.0, 48.0);
            if cx.tap(x, y, 48.0, 48.0) {
                hit = -1;
            }
            if cx.tap(x + 48.0 + lw, y, 48.0, 48.0) {
                hit = 1;
            }
            (pw, hit)
        };
        if slot.timed {
            let sw = 96.0;
            let on = inp.running.is_some();
            cx.c.rect(x, y + 2.0, sw, 44.0, 4.0, t::tile());
            if on {
                cx.c.rect(x, y + 2.0, sw, 44.0, 4.0, t::accent().a(0.15));
                cx.c.outline(x, y + 2.0, sw, 44.0, 4.0, 1.0, t::accent());
            }
            let ss = lab_l(if on { t::accent() } else { t::INK }).center();
            cx.c.text(
                if on { "Stop" } else { "Start hold" },
                x + sw / 2.0,
                y + 24.0 - ss.lh() / 2.0,
                ss,
            );
            cx.mark("stopwatch", x, y, sw, 48.0);
            if cx.tap(x, y, sw, 48.0) {
                match inp.running {
                    Some(_) => {
                        inp.hold = hold_now;
                        inp.running = None;
                    }
                    None => inp.running = Some(now_ms),
                }
            }
            x += sw + 8.0;
            let (pw, hit) = pill(cx, x, "5 SEC");
            if hit != 0 {
                inp.hold = (hold_now + 5 * hit as i32).clamp(0, 3600);
                inp.running = None;
            }
            x += pw + 8.0;
        } else {
            if unit != ExerciseUnit::Bodyweight {
                let (pw, hit) = pill(
                    cx,
                    x,
                    if unit == ExerciseUnit::Plates {
                        "PL"
                    } else {
                        "LB"
                    },
                );
                if hit != 0
                    && let Some(n) = day::step(unit, &w.gear, inp.load, hit > 0)
                {
                    inp.load = Some(n);
                    inp.wtext = day::load_figure(Some(n));
                }
                x += pw + 8.0;
            }
            let (pw, hit) = pill(cx, x, "REPS");
            if hit != 0 {
                inp.reps = (inp.reps + hit as i32).max(0);
                inp.rtext = inp.reps.to_string();
            }
            x += pw + 8.0;
        }
        let aw = 18.0 + cx.c.measure("+ SET", lab_m(muted)) + 18.0;
        cx.c.rect(x, y, aw, 48.0, 4.0, t::tile());
        cx.c.text("+ SET", x + 18.0, y + 24.0 - 7.0, lab_m(muted));
        cx.mark("+set", x, y, aw, 48.0);
        if cx.tap(x, y, aw, 48.0) {
            *l.bonus.entry(slot.exercise_id.clone()).or_default() += 1;
        }
        y += 48.0 + 12.0;
    }
    l.input = Some(inp.clone());

    let cta = |cx: &mut Ctx, y: f32, words: &str, fill: Rgba, ink: Rgba| -> (f32, bool) {
        let s = lab_l(ink).face(Weight::MonoMedium).center();
        let h = 16.0 + s.lh() + 16.0;
        cx.c.rect(X, y, W, h, 4.0, fill);
        // Geist Mono has no "→": the words are set without it and the arrow is drawn after them.
        match words.strip_suffix(" →") {
            Some(bare) => {
                let tw = cx.c.measure(bare, s);
                let gap = cx.c.measure(" ", s);
                let x0 = X + W / 2.0 - (tw + gap + 12.0) / 2.0;
                cx.c.text(bare, x0, y + 16.0, lab_l(ink).face(Weight::MonoMedium));
                cx.c.icon(
                    "arrow-right",
                    x0 + tw + gap + 6.0,
                    y + 16.0 + s.lh() / 2.0,
                    12.0,
                    ink,
                );
            }
            None => {
                cx.c.text(words, X + W / 2.0, y + 16.0, s);
            }
        }
        cx.mark(words, X, y, W, h);
        (h, cx.tap(X, y, W, h))
    };
    let tile = |cx: &mut Ctx, y: f32, words: &str, ink: Rgba| -> (f32, bool) {
        let s = lab_m(ink).center();
        let h = 14.0 + s.lh() + 14.0;
        cx.c.rect(X, y, W, h, 4.0, t::tile());
        cx.c.text(words, X + W / 2.0, y + 14.0, s);
        cx.mark(words, X, y, W, h);
        (h, cx.tap(X, y, W, h))
    };
    let go_next = |l: &mut Local, out: &mut Out| -> bool {
        match next {
            Some(nx) => {
                show(l, &cards[nx].slot.exercise_id);
                false
            }
            None => {
                let _ = out;
                true
            }
        }
    };
    if met {
        let (h, add) = tile(cx, y, "+ ADD A SET", muted);
        if add {
            *l.bonus.entry(slot.exercise_id.clone()).or_default() += 1;
        }
        y += h + 10.0;
        let words = if next.is_some() {
            "MOVE TO NEXT →"
        } else {
            "FINISH WORKOUT →"
        };
        let (h, go) = cta(cx, y, words, t::accent(), t::on_accent());
        if go && go_next(l, out) {
            finish(w, l, cards, out);
        }
        return y + h;
    }
    if n > 0 {
        let words = if next.is_some() {
            "DONE WITH THIS EXERCISE"
        } else {
            "DONE, FINISH WORKOUT"
        };
        let (h, tapped) = tile(cx, y, words, t::INK);
        if tapped {
            if next.is_some() {
                out.cmds
                    .push(Cmd::DoneWith(w.session, slot.exercise_id.clone(), true));
                go_next(l, out);
            } else if others_untouched(cards, &slot.exercise_id).is_empty() {
                // The last lift, cut short: one tap must not end the workout for good.
                l.dialog = Some(Dialog::FinishEarly(slot.exercise_id.clone()));
            } else {
                // Lifts with no sets already ask before the finish.
                finish_early(w, l, cards, &slot.exercise_id, out);
            }
        }
        // The key that ends the workout stands clear of LOG SET.
        y += h + if next.is_some() { 10.0 } else { 22.0 };
    }
    let can_submit = if slot.timed {
        hold_now > 0
    } else {
        inp.reps > 0 && inp.load.is_some()
    };
    let last = c.sets.last().cloned();
    let (bg, fg) = match (can_submit, last.is_some()) {
        (true, _) => (1.0, 1.0),
        (false, true) => (0.55, 0.75),
        _ => (0.3, 0.5),
    };
    let words = format!("LOG SET {}", n + 1);
    let (h, tapped) = cta(cx, y, &words, t::accent().a(bg), t::on_accent().a(fg));
    l.log_key = Some([X, y, W, h]);
    if cx.focus.is("w") || cx.focus.is("r") {
        cx.focus.grow([X, y, W, h]);
    }
    // Hold to repeat the last set.
    let held = last.is_some()
        && !l.held
        && cx
            .ui
            .resting(crate::clock::now_ns())
            .is_some_and(|((px, py), d)| {
                d >= HOLD_NS && (X..X + W).contains(&px) && (y..y + h).contains(&(py - cx.c.dy))
            });
    if !cx.ui.busy() {
        l.held = false;
    }
    if held && let Some(s) = &last {
        cx.ui.swallow();
        l.held = true;
        log(
            w,
            l,
            c,
            day::load_of(s, unit, plate),
            s.reps,
            s.duration_seconds,
            now_ms,
            i,
            out,
        );
    } else if (tapped || submit) && can_submit {
        cx.focus.blur();
        let (reps, dur) = if slot.timed {
            (hold_now, Some(hold_now))
        } else {
            (inp.reps, None)
        };
        let load = if slot.timed && unit == ExerciseUnit::Bodyweight {
            Load::Bodyweight
        } else {
            inp.load.unwrap_or(Load::Bodyweight)
        };
        log(w, l, c, load, reps, dur, now_ms, i, out);
    } else if (tapped || submit) && inp.load.is_none() && !slot.timed {
        out.notice = Some(
            if inp.wtext.trim().is_empty()
                || unit == ExerciseUnit::Dumbbell && w.gear.dumbbells().is_empty()
            {
                "You have no dumbbells for this lift. Add a pair on the Gear page.".into()
            } else {
                format!("“{}” is not a weight.", inp.wtext.trim())
            },
        );
    }
    y += h;
    if last.is_some() {
        y += 6.0;
        let cs = lab(10.0, muted.a(0.7)).center();
        cx.c.text("Hold to repeat your last set", X + W / 2.0, y, cs);
        y += cs.lh();
    }
    y
}

/// Log a set: drawn at once, the rest started at once from the slot's next rest, sent to the
/// worker (which logs the rest that ended, the set, and saves the new rest).
#[allow(clippy::too_many_arguments)]
fn log(
    w: &Workout,
    l: &mut Local,
    c: &Card,
    load: Load,
    reps: i32,
    dur: Option<i32>,
    now: i64,
    i: usize,
    out: &mut Out,
) {
    let plate = w.gear.plate_lb;
    let set = LogSet {
        session: w.session,
        exercise_id: c.slot.exercise_id.clone(),
        slot_key: c.slot.slot_key.clone(),
        uid: None,
        load,
        reps,
        rpe: None,
        to_failure: false,
        duration_seconds: dur,
        assisted: false,
        warmup: false,
        completed_at: now,
    };
    let id = -(l.pending.len() as i64) - 1;
    l.pending.push((
        c.slot.exercise_id.clone(),
        LoggedSet {
            id,
            uid: String::new(),
            set_index: c.sets.len() as i64,
            weight_text: day::load_figure(Some(load)),
            weight_lb: day::load_lb(load, plate),
            plates: match load {
                Load::Plates(n) => Some(n),
                _ => None,
            },
            reps,
            rpe: None,
            to_failure: false,
            duration_seconds: dur,
            assisted: false,
            set_type: None,
            completed_at: now,
            is_pr: false,
            rested_seconds: None,
        },
    ));
    l.timer = Some(RestTimer::start(
        rest_now(l, now),
        w.next_rest
            .get(i)
            .copied()
            .unwrap_or(rest::DEFAULT_REST_SECONDS),
    ));
    l.snack = Some(Snack {
        text: "Set logged".into(),
        undo: Some(Undo::Newest(c.slot.exercise_id.clone())),
        until_ms: now + 4000,
    });
    out.cmds.push(Cmd::Log(Box::new(set)));
}

/// Up next (`UpNextBubble`): one row, and when open the lifts that remain and "+ add exercise",
/// one group (its first and last members rounded, 2-unit seams).
#[allow(clippy::too_many_arguments)]
fn up_next(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    up: &[usize],
    plate: f64,
    now: i64,
    mut y: f32,
) -> f32 {
    let x = GROUP_X;
    let gw = WIDTH - 2.0 * GROUP_X;
    let ls = lab(9.0, t::MUTED);
    let bs = sans(14.0, 20.0, t::INK);
    let h = 14.0 + ls.lh() + bs.lh() + 14.0;
    member(cx, x, y, gw, h, true, !l.up_next);
    cx.c.text("UP NEXT", x + ROW_H, y + 14.0, ls);
    let words = match up.first() {
        Some(j) => format!(
            "{} · {}",
            cards[*j].slot.name,
            format!("{} × {}", cards[*j].slot.sets, cards[*j].slot.reps).replace(' ', "\u{a0}")
        ),
        None => "Last exercise · finish or add another".to_string(),
    };
    cx.c.text_fit(
        &words,
        x + ROW_H,
        y + 14.0 + ls.lh(),
        gw - 2.0 * ROW_H - 34.0,
        bs,
    );
    let caret = if l.up_next {
        "chevron-up"
    } else {
        "chevron-down"
    };
    cx.c.icon(caret, x + gw - ROW_H - 12.0, y + h / 2.0, 24.0, t::MUTED);
    cx.mark("upnext", x, y, gw, h);
    if cx.tap(x, y, gw, h) {
        l.up_next = !l.up_next;
    }
    y += h;
    if let Some(rv) = kit::reveal(cx, "upnext", l.up_next, y) {
        for j in up {
            y += SEAM;
            let rh = collapsed_h(cx, &cards[*j]);
            member(cx, x, y, gw, rh, false, false);
            match collapsed(cx, &cards[*j], *j, false, plate, y) {
                Some(Fold::Swap) => ask_swap(w, l, &cards[*j], now),
                Some(Fold::Video) => {
                    l.link = Some(day::video_link(&cards[*j].slot.name, cards[*j].slot.unit))
                }
                None => {}
            }
            cx.mark(format!("upnext:{j}"), x, y, gw, rh);
            if cx.tap(x, y, gw, rh) {
                show(l, &cards[*j].slot.exercise_id);
                l.up_next = false;
            }
            y += rh;
        }
        y += SEAM;
        let rs = sans(14.0, 20.0, t::MUTED);
        let rh = 16.0 + rs.lh() + 16.0;
        member(cx, x, y, gw, rh, false, true);
        cx.c.text("+ add exercise", x + ROW_H, y + 16.0, rs);
        cx.mark("add", x, y, gw, rh);
        if cx.tap(x, y, gw, rh) {
            l.search.clear();
            open_sheet(l, Sheet::Add, now);
        }
        y += rh;
        y = kit::reveal_end(cx, rv, y);
    }
    y
}

/// One member of a group (`groupMember`): the group's top corners on its first member, its
/// bottom corners on its last, square between.
pub fn member(cx: &mut Ctx, x: f32, y: f32, w: f32, h: f32, first: bool, last: bool) {
    member_fill(cx, x, y, w, h, first, last, t::tile());
}

#[allow(clippy::too_many_arguments)]
fn member_fill(cx: &mut Ctx, x: f32, y: f32, w: f32, h: f32, first: bool, last: bool, col: Rgba) {
    let r = t::TILE_R;
    match (first, last) {
        (true, true) => cx.c.rect(x, y, w, h, r, col),
        (false, false) => cx.c.rect(x, y, w, h, 0.0, col),
        (true, false) => {
            cx.c.rect(x, y, w, h.min(2.0 * r + 1.0), r, col);
            cx.c.rect(x, y + r, w, h - r, 0.0, col);
        }
        (false, true) => {
            cx.c.rect(x, y, w, h - r, 0.0, col);
            let hh = h.min(2.0 * r + 1.0);
            cx.c.rect(x, y + h - hh, w, hh, r, col);
        }
    }
}

/// The folded row's name column: what is left of the row past its number and its two keys.
/// The folded name's width: up to the video key's 48-unit box, 8 clear of it.
const FOLD_NAME_W: f32 = WIDTH - 2.0 * GROUP_X - 2.0 * ROW_H - 28.0 - 112.0;

fn collapsed_h(cx: &mut Ctx, c: &Card) -> f32 {
    let ns = serif(22.0, 28.0);
    let lines = cx.c.wrap(&c.slot.name, FOLD_NAME_W, ns, 3).len() as f32;
    let mut h = 14.0 + lines * ns.lh() + 16.0;
    if !c.sets.is_empty() {
        h += 4.0 + 12.0;
    }
    h + 14.0
}

/// A folded row's two keys.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Fold {
    Video,
    Swap,
}

/// A lift folded to one row (`CollapsedRow`): its number, name, plan, and "3 / 3 · PR", and the
/// video and swap keys at its right (18 glyphs on 48 targets, 12 apart, as Kotlin's trailing row).
/// Which key was tapped, if one was.
fn collapsed(cx: &mut Ctx, c: &Card, j: usize, now: bool, plate: f64, y0: f32) -> Option<Fold> {
    let x = GROUP_X + ROW_H;
    let mut y = y0 + 14.0;
    cx.c.text(&format!("{:02}", j + 1), x, y + 5.0, lab(9.0, t::MUTED));
    let nx = x + 28.0;
    let ns = serif(22.0, 28.0);
    let h = cx.c.para(&c.slot.name, nx, y, FOLD_NAME_W, ns, 3);
    if c.slot.skipped {
        let nw = cx.c.measure(&c.slot.name, ns).min(FOLD_NAME_W);
        cx.c.rect(nx, y + h - ns.lh() / 2.0, nw, 1.5, 0.0, t::INK);
    }
    if now {
        let nw = cx.c.measure(&c.slot.name, ns);
        cx.c.text("  ● NOW", nx + nw, y + 9.0, lab(10.0, t::accent()));
    }
    // The video and swap keys, centred on the name's first line.
    let sx = WIDTH - GROUP_X - ROW_H - 22.0;
    let sy = y + ns.lh() / 2.0;
    // Kotlin: 18 glyphs in 48 boxes 12 apart, muted at 0.65.
    let key_c = t::MUTED.a(0.65);
    cx.c.icon("swap", sx, sy, 18.0, key_c);
    cx.mark(format!("fold-swap:{j}"), sx - 22.0, sy - 22.0, 44.0, 44.0);
    let vx = sx - 60.0;
    cx.c.icon("video", vx, sy, 18.0, key_c);
    cx.mark(format!("fold-video:{j}"), vx - 22.0, sy - 22.0, 44.0, 44.0);
    let swap = if cx.tap(sx - 22.0, sy - 22.0, 44.0, 44.0) {
        Some(Fold::Swap)
    } else if cx.tap(vx - 22.0, sy - 22.0, 44.0, 44.0) {
        Some(Fold::Video)
    } else {
        None
    };
    y += h;
    cx.c.text_fit(
        &day::collapsed_line(c.slot, plate),
        nx,
        y,
        FOLD_NAME_W,
        italic(t::MUTED),
    );
    y += 16.0;
    if !c.sets.is_empty() {
        y += 4.0;
        let pr = c.slot.logged.as_ref().is_some_and(|e| e.was_pr) || c.sets.iter().any(|s| s.is_pr);
        let words = format!(
            "{} / {}{}",
            c.sets.len(),
            c.target,
            if pr { "  · PR" } else { "" }
        );
        cx.c.text(&words, nx, y, lab(10.0, t::accent()).face(Weight::MonoMedium));
    }
    swap
}

/// The strip's small line: this session's set volumes over last session's (dashed).
fn sparkline(cx: &mut Ctx, cur: &[f64], prev: &[f64], x: f32, y: f32) {
    let all: Vec<f64> = cur.iter().chain(prev.iter()).copied().collect();
    let lo = all.iter().copied().fold(f64::MAX, f64::min);
    let hi = all.iter().copied().fold(f64::MIN, f64::max);
    let range = (hi - lo).max(1.0);
    let (w, h) = (60.0f32, 16.0f32);
    let yf = |v: f64| 1.0 - ((v - lo) / range) as f32;
    let pts = |v: &[f64]| -> Vec<(f32, f32)> {
        v.iter()
            .enumerate()
            .map(|(i, x)| (i as f32 / (v.len() - 1).max(1) as f32, yf(*x)))
            .collect()
    };
    // Last session: dashes along its line.
    if prev.len() >= 2 {
        let p = pts(prev);
        for s in p.windows(2) {
            let (a, b) = (s[0], s[1]);
            let len = (((b.0 - a.0) * w).powi(2) + ((b.1 - a.1) * h).powi(2)).sqrt();
            let n = (len / 5.5).floor() as i32;
            for k in 0..n.max(1) {
                let t0 = k as f32 / n.max(1) as f32;
                if k % 2 == 1 {
                    continue;
                }
                let px = x + (a.0 + (b.0 - a.0) * t0) * w;
                let py = y + (a.1 + (b.1 - a.1) * t0) * h;
                cx.c.rect(px, py - 0.5, 3.0, 1.0, 0.0, t::MUTED.a(0.65));
            }
        }
    } else if let Some(v) = prev.first() {
        cx.c.circle(x + w / 2.0, y + yf(*v) * h, 1.5, t::MUTED.a(0.65));
    }
    if cur.len() >= 2 {
        let key = format!("vol:{cur:?}:{prev:?}");
        cx.c.stroke_path(&key, &pts(cur), x, y, w, h, 1.5, t::accent());
    } else if let Some(v) = cur.first() {
        cx.c.circle(x + w / 2.0, y + yf(*v) * h, 2.0, t::accent());
    }
}

/// The warm-up page (`WarmupFlow`): the day's drills, "Start lifting", and the two ways past it,
/// worded as what they skip ("Not today" under Start lifting read as skipping the workout).
fn warm_up(cx: &mut Ctx, w: &Workout, l: &mut Local, mut y: f32, out: &mut Out) -> f32 {
    let items = &w.day.warmup;
    let done = items
        .iter()
        .filter(|d| w.day.warmup_done.contains(&d.uid))
        .count();
    y += 24.0;
    let ls = mono_s(t::MUTED);
    cx.c.text("WARM-UP", X, y, ls);
    if !items.is_empty() {
        let col = if done > 0 { t::INK } else { t::MUTED };
        cx.c.text(
            &format!("{done} OF {} DONE", items.len()),
            X + W,
            y,
            mono_s(col).right(),
        );
    }
    y += ls.lh();
    if !items.is_empty() {
        y += 20.0;
        for (k, d) in items.iter().enumerate() {
            if k > 0 {
                y += 20.0;
            }
            let on = w.day.warmup_done.contains(&d.uid);
            let ts = row_title(if on { t::MUTED } else { t::INK });
            let ms = mono_xs(t::MUTED);
            let h = (ts.lh()
                + if d.duration_hint.is_empty() {
                    0.0
                } else {
                    3.0 + ms.lh()
                })
            .max(24.0);
            let mid = y + h / 2.0;
            if on {
                cx.c.circle(X + 12.0, mid, 12.0, t::accent());
                cx.c.icon("check", X + 12.0, mid, 16.0, t::ON_ACCENT_LARGE);
            } else {
                cx.c.outline(X, mid - 12.0, 24.0, 24.0, 12.0, 1.5, t::RULE);
            }
            let tx = X + 24.0 + 16.0;
            let mut ty = mid - h / 2.0;
            cx.c.text_fit(&d.label, tx, ty, W - 40.0, ts);
            ty += ts.lh() + 3.0;
            if !d.duration_hint.is_empty() {
                cx.c.text_fit(&upper(&d.duration_hint), tx, ty, W - 40.0, ms);
            }
            cx.mark(format!("tick:{k}"), X, y, W, h);
            if cx.tap(X, y, W, h) {
                out.cmds.push(Cmd::Tick(w.session, d.uid.clone(), !on));
            }
            y += h;
        }
    }
    y += 32.0;
    // The primary key: accent, its words bold at the left, an arrow at the right.
    let bs = Text::new(19.0, t::ON_ACCENT_LARGE)
        .face(Weight::Bold)
        .line(24.0 / 19.0);
    let h = 56.0;
    let pressed = cx.pressed(X, y, W, h);
    cx.c.rect(
        X,
        y,
        W,
        h,
        4.0,
        if pressed {
            t::accent().mix(t::ground(), 0.12)
        } else {
            t::accent()
        },
    );
    cx.c.text("Start lifting", X + 20.0, y + (h - bs.lh()) / 2.0, bs);
    cx.c.icon(
        "arrow-right",
        X + W - 8.0 - 20.0,
        y + h / 2.0,
        22.0,
        t::ON_ACCENT_LARGE,
    );
    cx.mark("lift", X, y, W, h);
    if cx.tap(X, y, W, h) {
        l.lifting = true;
        out.cmds.push(Cmd::StartLifting(w.session));
    }
    y += h + 8.0;
    let os = mono_s(t::MUTED);
    let a = cx.c.measure(SKIP_TODAY, os) + 16.0;
    let b = cx.c.measure(SKIP_WEEK, os) + 16.0;
    let ax = X + (W - a - b - 24.0) / 2.0;
    cx.c.text(SKIP_TODAY, ax + 8.0, y + (48.0 - os.lh()) / 2.0, os);
    cx.c.text(
        SKIP_WEEK,
        ax + a + 24.0 + 8.0,
        y + (48.0 - os.lh()) / 2.0,
        os,
    );
    cx.mark("not-today", ax, y, a, 48.0);
    cx.mark("not-week", ax + a + 24.0, y, b, 48.0);
    if cx.tap(ax, y, a, 48.0) {
        l.lifting = true;
        out.cmds.push(Cmd::WarmupOff(w.session, WarmupOff::Today));
    }
    if cx.tap(ax + a + 24.0, y, b, 48.0) {
        l.lifting = true;
        out.cmds
            .push(Cmd::WarmupOff(w.session, WarmupOff::ThisWeek));
    }
    y + 48.0 + 8.0
}

/// "Short on time?" (`TimeFitRow`).
fn time_fit(cx: &mut Ctx, w: &Workout, l: &mut Local, mut y: f32, out: &mut Out) -> f32 {
    y += 6.0;
    let muted = t::MUTED;
    let fit = w.day.fit_minutes;
    if fit.is_none() && !l.fit_open {
        let s = sans(12.0, 16.0, muted);
        let words = "Short on time? Fit this workout to the minutes you have →";
        cx.c.text_fit(words, X, y + 10.0, W, s);
        cx.mark("fit", X, y, W, 36.0);
        if cx.tap(X, y, W, 36.0) {
            l.fit_open = true;
        }
        return y + 36.0 + 6.0;
    }
    let ls = lab(10.0, muted);
    cx.c.text("SHORT ON TIME?", X, y, ls);
    y += ls.lh() + 4.0;
    let words = match fit {
        None => "Say how long you have. The session keeps the work that matters most and skips the rest."
            .to_string(),
        Some(m) => {
            let names: Vec<String> = w
                .day
                .slots
                .iter()
                .filter(|s| s.fit_skipped)
                .map(|s| s.name.clone())
                .collect();
            day::fit_summary(m, &names)
        }
    };
    y += cx.c.para(
        &words,
        X,
        y,
        W,
        sans(12.0, 16.0, if fit.is_none() { muted } else { t::INK }),
        4,
    );
    y += 6.0;
    let mut x = X;
    let chips: Vec<(String, Option<u32>, bool)> = [15u32, 20, 30, 45, 60]
        .iter()
        .map(|m| (format!("{m} min"), Some(*m), fit == Some(*m as i64)))
        .chain(fit.map(|_| ("Undo".to_string(), None, false)))
        .collect();
    for (words, m, on) in chips {
        let s = lab_l(if on {
            t::accent()
        } else if m.is_none() {
            muted
        } else {
            t::INK
        });
        let cw = cx.c.measure(&words, s) + 28.0;
        if x + cw > X + W {
            x = X;
            y += 48.0 + 8.0;
        }
        cx.c.rect(x, y, cw, 48.0, 4.0, t::tile());
        cx.c.text(&words, x + 14.0, y + (48.0 - s.lh()) / 2.0, s);
        cx.mark(format!("fit:{words}"), x, y, cw, 48.0);
        if cx.tap(x, y, cw, 48.0) && !on {
            out.cmds.push(Cmd::Fit(w.session, m));
        }
        x += cw + 8.0;
    }
    y + 48.0 + 6.0
}

/// What floats over the page, in screen units: the rest bubble (only while the rest line is off
/// screen), the snackbar, and the dialogs. `off` is the page's scroll, `bottom` the view's foot.
pub fn overlay(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    now_ms: i64,
    off: f32,
    bottom: f32,
    out: &mut Out,
) {
    let cards = cards(w, l);
    // The bubble.
    if let Some(tm) = l.timer
        && l.dialog.is_none()
    {
        let on_screen = l.rest_line.is_some_and(|(top, h)| {
            let s = top - off;
            let seen = (s + h).min(bottom) - s.max(0.0);
            seen >= h / 2.0
        });
        if !on_screen {
            let rn = rest_now(l, now_ms);
            let mark = cx.c.mark();
            bubble(cx, l, &tm, rn, bottom);
            // It pops in with the Kotlin bubble's small overshoot.
            let t = cx.m.since(crate::motion::id("rest-bubble", 0), 280);
            let (r, s) = (32.0, 0.6 + 0.4 * crate::motion::back_out(t));
            cx.c.move_since(mark, 0.0, 0.0, s, (WIDTH - 16.0 - r, bottom - 16.0 - r), (t * 3.0).min(1.0));
        }
    }
    // The snackbar.
    if let Some(s) = l.snack.clone()
        && l.dialog.is_none()
    {
        let h = 48.0;
        let y = bottom
            - 12.0
            - h
            - if l.timer.is_some() && l.rest_line.is_none() {
                80.0
            } else {
                0.0
            };
        kit::above(cx, layer::POPUP, [12.0, y, WIDTH - 24.0, h]);
        let snack_mark = cx.c.mark();
        cx.c.region("snack", crate::draw::Exit::Fade { scrim: crate::draw::Rgba::CLEAR });
        cx.c.rect(12.0, y, WIDTH - 24.0, h, 4.0, t::tile2());
        let ts = sans(14.0, 20.0, t::INK);
        let us = lab_l(t::accent()).right();
        let undo_w = if s.undo.is_some() { 88.0 } else { 0.0 };
        cx.c.text_fit(
            &s.text,
            28.0,
            y + (h - ts.lh()) / 2.0,
            WIDTH - 56.0 - undo_w,
            ts,
        );
        if s.undo.is_some() {
            cx.c.text("Undo", WIDTH - 28.0, y + (h - us.lh()) / 2.0, us);
            cx.mark("undo", WIDTH - 100.0, y, 88.0, h);
        }
        if s.undo.is_some() && cx.tap(WIDTH - 100.0, y, 88.0, h) {
            l.snack = None;
            match s.undo.unwrap_or_else(|| unreachable!()) {
                Undo::Restore(id) => out.cmds.push(Cmd::Restore(id)),
                Undo::Newest(ex) => {
                    if let Some(id) = cards
                        .iter()
                        .find(|c| c.slot.exercise_id == ex)
                        .and_then(|c| {
                            c.sets
                                .iter()
                                .filter(|s| s.id > 0)
                                .max_by_key(|s| s.completed_at)
                        })
                        .map(|s| s.id)
                    {
                        l.hidden.push(id);
                        out.cmds.push(Cmd::Delete(id));
                        out.cmds.push(Cmd::Timer(w.session, None));
                        l.timer = None;
                    }
                }
            }
        }
        cx.c.region_end("snack");
        // It rises into place as it fades in.
        let e = cx.m.appear(crate::motion::id("workout-snack", &s.text), crate::motion::STANDARD);
        cx.c.move_since(snack_mark, 0.0, (1.0 - e) * 16.0, 1.0, (0.0, 0.0), e);
        cx.ui.layer = layer::CONTENT;
    }
    let e = eased(l, now_ms);
    if l.sheet.is_some() {
        sheet(cx, w, l, &cards, now_ms, bottom, e, out);
    }
    match l.dialog.clone() {
        Some(Dialog::Hold(ex)) => hold_menu(cx, w, l, &cards, &ex, now_ms, bottom, e, out),
        Some(Dialog::Ramp(ex)) => ramp_dialog(cx, w, l, &cards, &ex, bottom, e),
        Some(Dialog::SessionNote) => session_note(cx, w, l, bottom, e, out),
        Some(Dialog::Dislike { id, name }) => dislike(cx, l, &id, &name, now_ms, bottom, e, out),
        Some(Dialog::Rest) => match l.timer {
            Some(tm) => {
                let rn = rest_now(l, now_ms);
                rest_controls(cx, w, l, &tm, rn, bottom, out)
            }
            None => l.dialog = None,
        },
        Some(Dialog::Leave { nothing }) => {
            let (title, body, keys): (&str, &str, Vec<&str>) = if nothing {
                (
                    "Nothing logged yet",
                    "This workout has no sets to save. Keep going, or discard it.",
                    vec!["Discard workout", "Keep going"],
                )
            } else {
                (
                    "Leave this workout?",
                    "Your logged sets are saved. Resume this workout later from its day, or discard what you've logged.",
                    vec!["Discard", "Keep going", "Resume later"],
                )
            };
            match alert(cx, title, body, &keys, bottom, e) {
                Some("Resume later") => {
                    l.dialog = None;
                    out.leave = true;
                }
                Some("Discard") | Some("Discard workout") => {
                    l.dialog = None;
                    out.cmds.push(Cmd::Discard(w.session));
                    out.leave = true;
                }
                Some(_) => l.dialog = None,
                None => {}
            }
        }
        Some(Dialog::FinishEarly(ex)) => {
            let done = cards.iter().filter(|c| !c.sets.is_empty()).count();
            let (sets, target) = cards.iter().find(|c| c.slot.exercise_id == ex).map_or((0, 0), |c| (c.sets.len(), c.target));
            let (title, body) = finish_early_words(done, cards.len(), sets, target);
            match alert(cx, &title, &body, &["Finish workout", "Keep going"], bottom, e) {
                Some("Finish workout") => {
                    l.dialog = None;
                    finish_early(w, l, &cards, &ex, out);
                }
                Some(_) => l.dialog = None,
                None => {}
            }
        }
        Some(Dialog::Untouched(names)) => {
            let (title, body) = day::untouched_words(&names);
            match alert(
                cx,
                &title,
                &body,
                &["Finish anyway", "Keep going"],
                bottom,
                e,
            ) {
                Some("Finish anyway") => {
                    l.dialog = None;
                    out.cmds.push(Cmd::Finish(w.session));
                    out.leave = true;
                }
                Some(_) => l.dialog = None,
                None => {}
            }
        }
        None => {}
    }
}

/// The warm-up page's two ways past it.
pub const SKIP_TODAY: &str = "SKIP WARM-UP TODAY";
pub const SKIP_WEEK: &str = "SKIP THIS WEEK";

/// The round bubble at the bottom right (`RestTimerBubble`).
fn bubble(cx: &mut Ctx, l: &mut Local, tm: &RestTimer, now: i64, bottom: f32) {
    let r = 32.0;
    let (bx, by) = (WIDTH - 16.0 - r, bottom - 16.0 - r);
    kit::above(cx, layer::POPUP, [bx - r, by - r, 2.0 * r, 2.0 * r]);
    cx.c.shadow(
        bx - r,
        by - r + 4.0,
        2.0 * r,
        2.0 * r,
        r,
        12.0,
        Rgba::argb(0x66000000),
    );
    cx.c.rect(
        bx - r,
        by - r,
        2.0 * r,
        2.0 * r,
        r,
        t::surface().mix(t::tile(), 0.5),
    );
    cx.c.outline(bx - r, by - r, 2.0 * r, 2.0 * r, r, 1.0, t::INK.a(0.15));
    let ring = r - 1.0 - 2.0 - 1.0;
    cx.c.arc(bx, by, ring, 4.0, 0.0, 1.0, t::INK.a(0.15), false);
    let fin = tm.is_finished(now);
    let paused = tm.is_paused() && !fin;
    let frac = tm.ring_progress(now);
    if fin {
        cx.c.arc(bx, by, ring, 4.0, 0.0, 1.0, t::accent(), false);
        cx.c.icon("check", bx, by, 22.0, t::accent());
    } else {
        // Kotlin eases the ring from the accent to `error` in the last ten seconds; in this theme
        // both are the one red.
        let col = if paused { t::accent().a(0.6) } else { t::accent() };
        cx.c.arc(bx, by, ring, 4.0, 0.0, frac, col, false);
        let fs = Text::new(16.0, if paused { t::INK.a(0.6) } else { t::INK })
            .semi()
            .line(22.0 / 16.0)
            .center();
        let ls = lab(8.0, t::MUTED).track(1.5).center();
        let top = by - (fs.lh() + ls.lh()) / 2.0;
        cx.c.text(&rest::mm_ss(tm.remaining_seconds(now) as i64), bx, top, fs);
        cx.c.text(
            if paused { "PAUSED" } else { "REST" },
            bx,
            top + fs.lh(),
            ls,
        );
    }
    cx.mark("bubble", bx - r, by - r, 2.0 * r, 2.0 * r);
    if cx.tap(bx - r, by - r, 2.0 * r, 2.0 * r) {
        l.dialog = Some(Dialog::Rest);
    }
    cx.ui.layer = layer::CONTENT;
}

/// The rest controls (`RestTimerControlsDialog`).
fn rest_controls(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    tm: &RestTimer,
    now: i64,
    bottom: f32,
    out: &mut Out,
) {
    let muted = t::MUTED;
    let x = 24.0;
    let dw = WIDTH - 48.0;
    let px = x + 24.0;
    let iw = dw - 48.0;
    let ls = lab(10.0, muted).track(1.5);
    let big = serif(52.0, 58.0);
    let reason = if w.rest_reason.is_empty() {
        None
    } else {
        let mut r = w.rest_reason.clone();
        if let Some(f) = r.get_mut(0..1) {
            f.make_ascii_uppercase();
        }
        Some(format!("{r}."))
    };
    let rs = Text::new(10.0, muted.a(0.7))
        .face(Weight::SerifItalic)
        .line(1.3);
    let reason_h = reason
        .as_ref()
        .map_or(0.0, |r| cx.c.para_h(r, iw, rs, 4) + 16.0);
    let ex = w.rest_exercise.clone();
    let ex_name = ex
        .as_ref()
        .and_then(|e| w.day.slots.iter().find(|s| &s.exercise_id == e))
        .map(|s| (s.name.clone(), s.pref.rest_seconds.is_some()));
    let actions = ex_name.is_some() as usize + ex_name.as_ref().is_some_and(|n| n.1) as usize;
    let cap0 = lab(10.0, muted);
    let mut preset_rows = 1;
    let mut run = 0.0;
    for secs in rest::PRESETS {
        let cw = cx.c.measure(&rest::mm_ss(secs as i64), cap0) + 24.0;
        if run > 0.0 && run + cw > iw {
            preset_rows += 1;
            run = 0.0;
        }
        run += cw + 8.0;
    }
    let h = 20.0
        + ls.lh()
        + 16.0
        + big.lh()
        + reason_h
        + 16.0
        + ls.lh()
        + 16.0
        + (preset_rows as f32 * 56.0 - 8.0)
        + 16.0
        + 48.0
        + 16.0
        + actions as f32 * (48.0 + 16.0)
        + 48.0
        + 20.0;
    let y0 = ((bottom - h) / 2.0).max(cx.c.inset_top + 24.0);
    kit::above(cx, layer::DIALOG, [-1000.0, -1000.0, 3000.0, 3000.0]);
    cx.c.rect(-1000.0, -1000.0, 3000.0, 3000.0, 0.0, t::SCRIM);
    cx.c.rect(x, y0, dw, h, 16.0, t::surface());
    let mut y = y0 + 20.0;
    cx.c.text("REST TIMER", px, y, ls);
    y += ls.lh() + 16.0;
    let rem = tm.remaining_seconds(now);
    let bw = cx.c.text(&rest::mm_ss(rem as i64), px, y, big);
    let suffix = if tm.is_finished(now) {
        " done.".to_string()
    } else if tm.is_paused() {
        " paused.".to_string()
    } else {
        format!(" of {}", rest::mm_ss(tm.total_seconds as i64))
    };
    let ss = Text::new(22.0, muted)
        .face(Weight::SerifItalic)
        .line(28.0 / 22.0);
    cx.c.text(&suffix, px + bw + 4.0, y + big.lh() - 6.0 - ss.lh(), ss);
    y += big.lh();
    if let Some(r) = &reason {
        y += 16.0;
        y += cx.c.para(r, px, y, iw, rs, 4);
    }
    y += 16.0;
    cx.c.text("REST FOR", px, y, lab(10.0, muted).track(1.0));
    y += ls.lh() + 16.0;
    let cap = lab(10.0, muted).center();
    let capsule = |cx: &mut Ctx, x: f32, y: f32, words: &str| -> (f32, bool) {
        let cw = cx.c.measure(words, cap) + 24.0;
        cx.c.rect(x, y, cw, 48.0, 24.0, t::tile());
        cx.c.text(words, x + cw / 2.0, y + (48.0 - cap.lh()) / 2.0, cap);
        cx.mark(words, x, y, cw, 48.0);
        (cw, cx.tap(x, y, cw, 48.0))
    };
    let mut cx0 = px;
    let mut cy = y;
    for secs in rest::PRESETS {
        let words = rest::mm_ss(secs as i64);
        let cw = cx.c.measure(&words, cap) + 24.0;
        if cx0 + cw > px + iw {
            cx0 = px;
            cy += 48.0 + 8.0;
        }
        let (cw, hit) = capsule(cx, cx0, cy, &words);
        if hit {
            let nt = RestTimer::start(now, secs);
            l.timer = Some(nt);
            out.cmds.push(Cmd::Preset(w.session, nt));
        }
        cx0 += cw + 8.0;
    }
    y = cy + 48.0 + 16.0;
    let mut nx = px;
    for (words, d) in [
        ("−30s", -rest::NUDGE_SECONDS),
        ("+30s", rest::NUDGE_SECONDS),
    ] {
        let (cw, hit) = capsule(cx, nx, y, words);
        if hit {
            let nt = tm.add_seconds(now, d);
            l.timer = Some(nt);
            out.cmds.push(Cmd::Nudge(w.session, nt, d));
        }
        nx += cw + 8.0;
    }
    y += 48.0 + 16.0;
    let act = lab(10.0, muted);
    if let (Some(e), Some((name, saved))) = (ex.as_ref(), ex_name.as_ref()) {
        let words = format!(
            "Always rest {} on {name}",
            rest::mm_ss(tm.total_seconds as i64)
        );
        cx.c.text_fit(&words, px + 4.0, y + (48.0 - act.lh()) / 2.0, iw - 8.0, act);
        cx.mark("always", px, y, iw, 48.0);
        if cx.tap(px, y, iw, 48.0) {
            out.cmds
                .push(Cmd::SaveRest(e.clone(), Some(tm.total_seconds)));
        }
        y += 48.0 + 16.0;
        if *saved {
            cx.c.text(
                "Use the automatic rest again",
                px + 4.0,
                y + (48.0 - act.lh()) / 2.0,
                act,
            );
            cx.mark("auto", px, y, iw, 48.0);
            if cx.tap(px, y, iw, 48.0) {
                out.cmds.push(Cmd::SaveRest(e.clone(), None));
            }
            y += 48.0 + 16.0;
        }
    }
    // reset · end rest · pause →, at the right.
    let go = sans(14.0, 20.0, t::INK);
    let pw = if tm.is_paused() {
        "resume →"
    } else {
        "pause →"
    };
    let gw = cx.c.measure(pw, go) + 8.0;
    let ew = cx.c.measure("end rest", act) + 8.0;
    let rw = cx.c.measure("reset", act) + 8.0;
    let right = px + iw;
    let gx = right - gw;
    let ex_ = gx - 12.0 - ew;
    let rx = ex_ - 12.0 - rw;
    cx.c.text("reset", rx + 4.0, y + (48.0 - act.lh()) / 2.0, act);
    cx.c.text("end rest", ex_ + 4.0, y + (48.0 - act.lh()) / 2.0, act);
    let tw = cx.c.text(pw, gx + 4.0, y + (48.0 - go.lh()) / 2.0, go);
    // Geist has no "→": the arrow is drawn.
    cx.c.icon(
        "arrow-right",
        gx + 4.0 + tw + 4.0 + 8.0,
        y + 24.0,
        16.0,
        t::INK,
    );
    cx.mark("reset", rx, y, rw, 48.0);
    cx.mark("end rest", ex_, y, ew, 48.0);
    cx.mark("pause", gx, y, gw, 48.0);
    if cx.tap(rx, y, rw, 48.0) {
        let nt = tm.reset();
        l.timer = Some(nt);
        out.cmds.push(Cmd::Timer(w.session, Some(nt)));
    }
    if cx.tap(ex_, y, ew, 48.0) {
        out.cmds.push(Cmd::EndRest(w.session, *tm));
        l.timer = None;
        l.dialog = None;
    }
    if cx.tap(gx, y, gw, 48.0) {
        let nt = if tm.is_paused() {
            tm.resume(now)
        } else {
            Some(tm.pause(now))
        };
        l.timer = nt;
        out.cmds.push(Cmd::Timer(w.session, nt));
    }
    // A tap outside closes it.
    let _inside = cx.tap(x, y0, dw, h);
    if cx.tap(-1000.0, -1000.0, 3000.0, 3000.0) {
        l.dialog = None;
    }
    cx.ui.layer = layer::CONTENT;
}

/// A Material alert dialog: title, words, keys at the right (the last is the primary). Returns the
/// key tapped; a tap outside answers "Keep going".
fn alert<'k>(
    cx: &mut Ctx,
    title: &str,
    body: &str,
    keys: &[&'k str],
    bottom: f32,
    e: f32,
) -> Option<&'k str> {
    let x = 24.0;
    let dw = WIDTH - 48.0;
    let iw = dw - 48.0;
    let ts = serif(22.0, 28.0);
    let bs = sans(14.0, 20.0, t::MUTED);
    let th = cx.c.para_h(title, iw, ts, 3);
    let bh = cx.c.para_h(body, iw, bs, 6);
    let h = 24.0 + th + 16.0 + bh + 24.0 + 40.0 + 24.0;
    let y0 = dialog_frame(cx, h, bottom, e);
    let mut y = y0 + 24.0;
    y += cx.c.para(title, x + 24.0, y, iw, ts, 3) + 16.0;
    y += cx.c.para(body, x + 24.0, y, iw, bs, 6) + 24.0;
    let mut right = x + dw - 24.0;
    let mut hit = None;
    for (k, words) in keys.iter().enumerate().rev() {
        let primary = k == keys.len() - 1;
        let ks = Text::new(14.0, if primary { t::on_accent() } else { t::INK })
            .medium()
            .line(20.0 / 14.0);
        let kw = cx.c.measure(words, ks) + if primary { 48.0 } else { 24.0 };
        let kx = right - kw;
        if primary {
            cx.c.rect(kx, y, kw, 40.0, 4.0, t::accent());
        }
        cx.c.text(words, kx + kw / 2.0, y + 10.0, ks.center());
        cx.mark(*words, kx, y, kw, 40.0);
        if cx.tap(kx, y, kw, 40.0) {
            hit = Some(*words);
        }
        right = kx - 8.0;
    }
    let _inside = cx.tap(x, y0, dw, h);
    if hit.is_none() && cx.tap(-1000.0, -1000.0, 3000.0, 3000.0) {
        hit = keys.iter().find(|k| **k == "Keep going").copied();
    }
    cx.ui.layer = layer::CONTENT;
    hit
}

/// A dialog's scrim and body (`AlertDialog`: 28-unit corners on the raised surface), centred in
/// the view and eased in by `e`. Covers the screen, so no tap falls through it. Returns its top.
pub(crate) fn dialog_frame(cx: &mut Ctx, h: f32, bottom: f32, e: f32) -> f32 {
    // Every dialog eases in (one shows at a time, so they share the name).
    let e = e.min(cx.m.appear(crate::motion::id("dialog", 0), crate::motion::STANDARD));
    let y0 = ((bottom - h) / 2.0).max(cx.c.inset_top + 24.0) + (1.0 - e) * 24.0;
    kit::above(cx, layer::DIALOG, [-1000.0, -1000.0, 3000.0, 3000.0]);
    cx.c.rect(-1000.0, -1000.0, 3000.0, 3000.0, 0.0, t::SCRIM.a(e));
    // A dialog answered or dismissed fades out; it ends where the page's drawing does.
    cx.c.region("dialog", crate::draw::Exit::Fade { scrim: t::SCRIM.a(e) });
    cx.c.rect(24.0, y0, WIDTH - 48.0, h, 28.0, t::tile().a(e));
    y0
}

/// A dialog's text key (`TextButton`): its words in the accent, mono, centred in `w`. True when
/// tapped.
fn text_key(cx: &mut Ctx, x: f32, y: f32, w: f32, words: &str) -> bool {
    let ks = lab_l(t::accent()).center();
    cx.c.text(words, x + w / 2.0, y + (48.0 - ks.lh()) / 2.0, ks);
    cx.mark(words, x, y, w, 48.0);
    cx.tap(x, y, w, 48.0)
}

/// The text key at the dialog's right, ending at `right`. Returns its left edge and the tap.
pub(crate) fn end_key(cx: &mut Ctx, right: f32, y: f32, words: &str) -> (f32, bool) {
    let ks = lab_l(t::accent());
    let kw = cx.c.measure(words, ks) + 24.0;
    (right - kw, text_key(cx, right - kw, y, kw, words))
}

/// Taps inside the dialog stay in it; one outside closes it (true).
pub fn outside(cx: &mut Ctx, r: [f32; 4]) -> bool {
    let _inside = cx.tap(r[0], r[1], r[2], r[3]);
    let out = cx.tap(-1000.0, -1000.0, 3000.0, 3000.0);
    cx.ui.layer = layer::CONTENT;
    out
}

/// "PR at 9 reps" (Kotlin `prAtRepsLabel`): the reps that make the weight in the box a record.
pub fn pr_at_reps_label(reps: i32) -> String {
    if reps == 1 { "PR at 1 rep".into() } else { format!("PR at {reps} reps") }
}

/// The hint under the weight: the fewest reps at which the load in the box would be a record
/// against the lift's bests (`Workout::pr_bests`), worded. None for a lift never logged before
/// today, a box with no load (bodyweight, nothing typed), or a load no rep count inside the
/// hint's reach makes a record. Plates are read in pounds here, so the stack gets the hint too
/// (Kotlin's table hid it there for a bug its field had).
pub fn pr_hint(bests: Option<&Vec<(i32, f64)>>, load: Option<Load>, plate_lb: f64) -> Option<String> {
    let lb = match load? {
        Load::Lb(w) => w,
        Load::Plates(n) => n * plate_lb,
        Load::Bodyweight => return None,
    };
    relay_gym::records::reps_for_pr(bests?, lb).map(pr_at_reps_label)
}

/// What the strip says a lift has moved so far: its pounds, or its reps when it carries no load
/// (a bodyweight lift moves no pounds, and "0 lb" under sets done read as nothing done).
pub fn strip_moved(volume_lb: f64, reps: i64, unit: ExerciseUnit) -> String {
    if volume_lb <= 0.0 && (reps > 0 || unit == ExerciseUnit::Bodyweight) {
        format!("{reps} rep{}", if reps == 1 { "" } else { "s" })
    } else {
        format!("{} lb", volume_lb.round() as i64)
    }
}

/// The card's hold menu (`DayScreen` quick actions): the lift's name, "Warm-up sets" on a loaded
/// lift, "Swap exercise", "Skip exercise" / "Unskip exercise", and Cancel. ("Set a goal" and
/// "Plate math" are left out of Avex RS.)
#[allow(clippy::too_many_arguments)]
fn hold_menu(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    ex: &str,
    now: i64,
    bottom: f32,
    e: f32,
    out: &mut Out,
) {
    let Some(c) = cards.iter().find(|c| c.slot.exercise_id == ex) else {
        l.dialog = None;
        return;
    };
    let loaded = c.slot.unit != ExerciseUnit::Bodyweight;
    let mut rows: Vec<&str> = Vec::new();
    if loaded {
        rows.push("Warm-up sets");
    }
    rows.push("Swap exercise");
    rows.push(if c.slot.skipped {
        "Unskip exercise"
    } else {
        "Skip exercise"
    });
    let iw = WIDTH - 48.0 - 48.0;
    let ts = serif(24.0, 32.0);
    let th = cx.c.para_h(&c.slot.name, iw, ts, 3);
    let h = 24.0 + th + 16.0 + rows.len() as f32 * 54.0 + 6.0 + 48.0 + 24.0;
    let y0 = dialog_frame(cx, h, bottom, e);
    let mut y = y0 + 24.0;
    y += cx.c.para(&c.slot.name, 48.0, y, iw, ts, 3) + 16.0;
    let mut hit = None;
    for r in &rows {
        if text_key(cx, 48.0, y, iw, r) {
            hit = Some(*r);
        }
        y += 54.0;
    }
    y += 6.0;
    let (_, cancel) = end_key(cx, WIDTH - 48.0, y, "Cancel");
    let gone = outside(cx, [24.0, y0, WIDTH - 48.0, h]);
    match hit {
        Some("Warm-up sets") => {
            l.ramp = ramp_seed(w, c);
            open_dialog(l, Dialog::Ramp(ex.to_string()), now);
        }
        Some("Swap exercise") => {
            l.dialog = None;
            ask_swap(w, l, c, now);
        }
        Some(_) => {
            l.dialog = None;
            let on = !c.slot.skipped;
            out.cmds.push(Cmd::Skip(
                w.session,
                ex.to_string(),
                c.slot.slot_key.clone(),
                on,
            ));
            if on
                && let Some(nx) = cards
                    .iter()
                    .position(|k| !k.done && k.slot.exercise_id != ex)
            {
                show(l, &cards[nx].slot.exercise_id);
            }
        }
        None if cancel || gone => l.dialog = None,
        None => {}
    }
}

/// "Warm-up sets"' field seed: today's target, else today's last set, else last time's heaviest
/// (`suggester_working_lb`), as a plate count on the stack.
fn ramp_seed(w: &Workout, c: &Card) -> String {
    let plate = w.gear.plate_lb;
    let target = c
        .slot
        .targets
        .get(c.sets.len())
        .and_then(|t| t.load)
        .and_then(|x| day::load_lb(x, plate));
    let last_today = c.sets.last().and_then(|s| s.weight_lb);
    let prior_max = c.prior.iter().filter_map(|s| s.weight_lb).reduce(f64::max);
    relay_gym::warmup::suggester_working_lb(target, last_today, prior_max)
        .map(|lb| relay_gym::warmup::suggester_seed_text(lb, c.slot.unit, plate))
        .unwrap_or_default()
}

/// Kotlin `SessionEstimate.isCompound` from the library: its tags when it has any, else a big
/// muscle.
fn is_compound(id: &str) -> bool {
    use relay_gym::library::{ExerciseTag, MuscleGroup as M};
    library::by_id(id).is_some_and(|d| {
        if d.tags.is_empty() {
            matches!(
                d.muscle,
                M::Chest | M::Back | M::Quads | M::Hamstrings | M::Glutes
            )
        } else {
            d.has_tag(ExerciseTag::Compound)
        }
    })
}

/// "Warm-up sets" (`WarmupSuggesterDialog`): the working load as a field, then the ramp from
/// `relay_gym::warmup::ramp_for` (only loads the owner has), "SET n · load × reps · % · rest".
/// A row's tap fills the next set's box with its load and reps.
fn ramp_dialog(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    ex: &str,
    bottom: f32,
    e: f32,
) {
    let Some((i, c)) = cards
        .iter()
        .enumerate()
        .find(|(_, c)| c.slot.exercise_id == ex)
    else {
        l.dialog = None;
        return;
    };
    let unit = c.slot.unit;
    let plate = w.gear.plate_lb;
    if cx.focus.is("ramp") {
        l.ramp = cx.focus.text.clone();
    }
    let typed = relay_gym::units::normalize_decimal_input(&l.ramp)
        .parse::<f64>()
        .ok();
    let working = typed
        .map(|v| {
            if unit == ExerciseUnit::Plates {
                v * plate
            } else {
                v
            }
        })
        .filter(|v| *v > 0.0);
    let warm = relay_gym::warmup::already_warm(
        c.slot
            .muscle
            .unwrap_or(relay_gym::library::MuscleGroup::Chest),
        cards[..i]
            .iter()
            .filter_map(|k| k.slot.muscle.map(|m| (m, !k.sets.is_empty()))),
    ) && c.slot.muscle.is_some();
    let ramp = match working {
        Some(lb) => relay_gym::warmup::ramp_for(
            &relay_gym::warmup::WarmupLift {
                id: "suggester".into(),
                name: c.slot.name.clone(),
                muscle: c
                    .slot
                    .muscle
                    .unwrap_or(relay_gym::library::MuscleGroup::Chest),
                unit,
                is_compound: is_compound(ex),
                working_lb: Some(lb),
                target_reps: relay_gym::warmup::min_reps_of(&c.slot.reps),
            },
            &w.gear,
            warm,
        ),
        None => Vec::new(),
    };
    let iw = WIDTH - 48.0 - 48.0;
    let ts = serif(24.0, 32.0);
    let ls = lab(10.0, t::MUTED);
    let fs = sans(16.0, 22.0, t::INK);
    let empty = working.is_some() && ramp.is_empty();
    let rows_h = if empty {
        32.0
    } else {
        ramp.len() as f32 * 48.0
    };
    let h = 24.0 + ts.lh() + 16.0 + 56.0 + 12.0 + rows_h + 8.0 + 48.0 + 16.0;
    let y0 = dialog_frame(cx, h, bottom, e);
    let mut y = y0 + 24.0;
    cx.c.text("Warm-up sets", 48.0, y, ts);
    y += ts.lh() + 16.0;
    // The field (`OutlinedTextField`): its label over the value, an outline the accent while typing.
    let focused = cx.focus.is("ramp");
    cx.c.outline(
        48.0,
        y,
        iw,
        56.0,
        4.0,
        1.0,
        if focused { t::accent() } else { t::outline() },
    );
    let label = if unit == ExerciseUnit::Plates {
        "Working plates"
    } else {
        "Working weight (lb)"
    };
    cx.c.text(label, 64.0, y + 6.0, ls);
    let vy = y + 6.0 + ls.lh() + 2.0;
    cx.c.text_fit(&l.ramp, 64.0, vy, iw - 32.0, fs);
    if focused {
        kit::caret(cx, &l.ramp, 64.0, vy, fs.lh(), fs);
    }
    cx.mark("ramp-field", 48.0, y, iw, 56.0);
    kit::field(cx, "ramp", [48.0, y, iw, 56.0], &l.ramp.clone(), Kb::Text);
    y += 56.0 + 12.0;
    let mut fill = None;
    if empty {
        cx.c.para(
            relay_gym::warmup::suggester_empty_line(warm),
            48.0,
            y,
            iw,
            sans(12.0, 16.0, t::MUTED),
            2,
        );
    }
    for (k, r) in ramp.iter().enumerate() {
        let (a, b, c3) = relay_gym::warmup::ramp_row(k, r, plate);
        let mid = y + 24.0;
        let m = lab_m(t::MUTED);
        cx.c.text(&a, 48.0, mid - m.lh() / 2.0, m);
        let big = sans(16.0, 22.0, t::INK).medium().center();
        cx.c.text(&b, 48.0 + iw / 2.0, mid - big.lh() / 2.0, big);
        cx.c.text(&c3, 48.0 + iw, mid - m.lh() / 2.0, m.right());
        cx.mark(format!("ramp:{k}"), 48.0, y, iw, 48.0);
        if cx.tap(48.0, y, iw, 48.0) {
            fill = Some(r.clone());
        }
        y += 48.0;
    }
    y += 8.0;
    let (_, done) = end_key(cx, WIDTH - 48.0, y, "Done");
    let gone = outside(cx, [24.0, y0, WIDTH - 48.0, h]);
    if let Some(r) = fill {
        // The row into the entry box: its load and reps, as the steppers would leave them.
        let load = match (unit, r.load_lb) {
            (_, None) => Load::Bodyweight,
            (ExerciseUnit::Plates, Some(lb)) => Load::Plates((lb / plate).round()),
            (_, Some(lb)) => Load::Lb(lb),
        };
        show(l, ex);
        let n = c.sets.len();
        l.input = Some(Input {
            key: (ex.to_string(), n),
            load: Some(load),
            reps: r.reps as i32,
            wtext: day::load_figure(Some(load)),
            rtext: r.reps.to_string(),
            hold: 0,
            running: None,
        });
        l.dialog = None;
        cx.focus.blur();
    } else if done || gone {
        l.dialog = None;
        cx.focus.blur();
    }
}

/// The session note (`SessionNoteDialog`): "Session note", the well (three lines at least), Cancel
/// and Save.
fn session_note(cx: &mut Ctx, w: &Workout, l: &mut Local, bottom: f32, e: f32, out: &mut Out) {
    if cx.focus.is("session-note") {
        l.session_note = cx.focus.text.clone();
    }
    let iw = WIDTH - 48.0 - 48.0;
    let ts = serif(24.0, 32.0);
    let bs = sans(14.0, 20.0, t::INK);
    let body = if l.session_note.is_empty() {
        3.0 * bs.lh()
    } else {
        cx.c.para_h(&l.session_note, iw - 2.0 * 14.0, bs, 8)
            .max(3.0 * bs.lh())
    };
    let wh = 14.0 + body + 14.0 + 3.0 * 6.0;
    let h = 24.0 + ts.lh() + 16.0 + wh + 16.0 + 48.0 + 24.0;
    let y0 = dialog_frame(cx, h, bottom, e);
    let mut y = y0 + 24.0;
    cx.c.text("Session note", 48.0, y, ts);
    y += ts.lh() + 16.0;
    let focused = cx.focus.is("session-note");
    cx.c.rect(48.0, y, iw, wh, 4.0, t::tile2());
    if focused {
        cx.c.outline(48.0, y, iw, wh, 4.0, 1.0, t::accent());
    }
    let tx = 48.0 + 14.0;
    if l.session_note.is_empty() {
        cx.c.para(
            "Anything to remember about today's session…",
            tx,
            y + 14.0,
            iw - 28.0,
            bs.color(t::MUTED.a(0.6)),
            3,
        );
        if focused {
            kit::caret(cx, "", tx, y + 14.0, bs.lh(), bs);
        }
    } else {
        cx.c.para(&l.session_note, tx, y + 14.0, iw - 28.0, bs, 8);
        if focused {
            let lines = cx.c.wrap(&l.session_note, iw - 28.0, bs, 8);
            let last = lines.last().cloned().unwrap_or_default();
            kit::caret(
                cx,
                &last,
                tx,
                y + 14.0 + (lines.len().max(1) - 1) as f32 * bs.lh(),
                bs.lh(),
                bs,
            );
        }
    }
    cx.mark("session-note-well", 48.0, y, iw, wh);
    kit::field(
        cx,
        "session-note",
        [48.0, y, iw, wh],
        &l.session_note.clone(),
        Kb::Prose,
    );
    y += wh + 16.0;
    let (sx, save) = end_key(cx, WIDTH - 48.0, y, "Save");
    let (_, cancel) = end_key(cx, sx - 8.0, y, "Cancel");
    let gone = outside(cx, [24.0, y0, WIDTH - 48.0, h]);
    if save {
        out.cmds.push(Cmd::SessionNote(
            w.session,
            l.session_note.trim_end().to_string(),
        ));
        l.dialog = None;
        cx.focus.blur();
    } else if cancel || gone {
        l.dialog = None;
        cx.focus.blur();
    }
}

/// The room a sheet's grab bar takes above its content.
pub const SHEET_GRAB: f32 = 10.0;
/// A sheet let go while moving down this fast (units a second) closes, and so does one let go
/// with this much of it already off the screen. Nothing else does: a sheet pulled down to see
/// what is behind it and let go with the finger still goes back up (the owner, 2026-12-05).
const SHEET_FLICK: f32 = 320.0;
const SHEET_GONE: f32 = 0.8;

/// A sheet from the bottom (`ModalBottomSheet`): the scrim, the surface with its top corners
/// rounded, eased up by `e`, and its grab bar: a drag that starts on the sheet's head pulls it
/// down with the finger; flicked down it closes ([`sheet_out`]), let go still it springs back.
/// However it closes, it leaves by sliding off the bottom ([`crate::draw::Canvas::region`]).
/// Returns the top of its content.
pub fn sheet_frame(cx: &mut Ctx, h: f32, bottom: f32, e: f32) -> f32 {
    // Every sheet rises (one shows at a time, so they share the name); the workout's own pass
    // their older ease as `e`, the rest pass 1.
    let e = e.min(cx.m.appear(crate::motion::id("sheet", 0), crate::motion::STANDARD));
    // A sheet whose content grows or shrinks (details opened, an error said) follows it at the
    // pace things open in place ([`kit::reveal`]), so the two move as one.
    let h = cx.m.follow(crate::motion::id("sheet-h", 0), h, 0.26);
    let rest = (bottom - h - SHEET_GRAB).max(cx.c.inset_top + 24.0);
    kit::above(cx, layer::SHEET, [-1000.0, -1000.0, 3000.0, 3000.0]);
    // A pull that closed a sheet whose page never asked ([`sheet_out`]) is not this one's.
    if std::mem::take(&mut cx.ui.sheet_closed) {
        cx.ui.sheet_pull = 0.0;
    }
    // The head: the bar and the title's line under it.
    let head = [0.0, rest - 12.0, WIDTH, SHEET_GRAB + 58.0];
    let mine = !cx.ui.horizontal
        && cx.ui.drag_from.is_some_and(|(x, y)| x >= head[0] && x < head[0] + head[2] && y >= head[1] && y < head[1] + head[3]);
    let back = crate::motion::id("sheet-back", 0);
    if mine {
        cx.ui.sheet_pull = (cx.ui.sheet_pull + cx.ui.drag_dy).max(0.0);
        cx.ui.drag_dy = 0.0;
        if let Some(v) = cx.ui.fling.take() {
            let pull = cx.ui.sheet_pull;
            if (v > SHEET_FLICK && pull > 8.0) || pull > SHEET_GONE * h {
                // Left where the finger let it go: it slides out from there.
                cx.ui.sheet_closed = true;
            } else {
                cx.m.set(back, pull);
            }
        }
    } else if cx.ui.sheet_pull > 0.0 {
        // Let go: back up from where it was, and a finger that takes it again takes it there.
        let p = cx.m.follow(back, 0.0, 0.3);
        cx.ui.sheet_pull = if p < 0.05 { 0.0 } else { p };
    }
    let pull = cx.ui.sheet_pull;
    let top = rest + pull + (1.0 - e) * h;
    let scrim = t::SCRIM.a(e * (1.0 - (pull / h.max(1.0)).min(1.0) * 0.6));
    cx.c.rect(-1000.0, -1000.0, 3000.0, 3000.0, 0.0, scrim);
    cx.c.region("sheet", crate::draw::Exit::Down { scrim });
    cx.c.rect(
        0.0,
        top,
        WIDTH,
        bottom - top + 28.0 + cx.c.inset_bottom + pull,
        28.0,
        t::surface(),
    );
    cx.c.rect(WIDTH / 2.0 - 18.0, top + 8.0, 36.0, 4.0, 2.0, t::CAP.a(0.8));
    cx.mark("sheet-grab", WIDTH / 2.0 - 40.0, top, 80.0, SHEET_GRAB + 12.0);
    // A tap on the bar's strip is the sheet's, not "outside".
    let _ = cx.tap(0.0, top, WIDTH, SHEET_GRAB);
    top + SHEET_GRAB
}

/// The sheet whose content starts at `top` was dismissed: a tap above it, or a flick on its bar.
/// Call it once the sheet's content is drawn: what is drawn until here leaves with the sheet.
pub fn sheet_out(cx: &mut Ctx, top: f32) -> bool {
    cx.c.region_end("sheet");
    let pulled = std::mem::take(&mut cx.ui.sheet_closed);
    if pulled {
        cx.ui.sheet_pull = 0.0;
    }
    outside(cx, [0.0, top - SHEET_GRAB, WIDTH, 3000.0]) || pulled
}

#[allow(clippy::too_many_arguments)]
fn sheet(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    now: i64,
    bottom: f32,
    e: f32,
    out: &mut Out,
) {
    match l.sheet.clone() {
        Some(Sheet::Swap { ex, every, picked }) => {
            swap_sheet(cx, w, l, cards, &ex, every, picked, now, bottom, e, out)
        }
        Some(Sheet::Add) => add_sheet(cx, w, l, cards, bottom, e, out),
        Some(Sheet::Chart(ex)) => chart_sheet(cx, w, l, cards, &ex, bottom, e),
        None => {}
    }
}

/// The swap picker (`SwapPickerSheet`): "SWAP · NAME", the one caption, Today / Every week, the
/// candidates (each with what it trains; the first with its guidance), the pick lit, and one accent
/// key naming the swap and its scope.
#[allow(clippy::too_many_arguments)]
fn swap_sheet(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    ex: &str,
    every: bool,
    picked: Option<String>,
    now: i64,
    bottom: f32,
    e: f32,
    out: &mut Out,
) {
    let Some(c) = cards.iter().find(|c| c.slot.exercise_id == ex) else {
        l.sheet = None;
        return;
    };
    let cands = options(w, c.slot);
    let gx = 16.0;
    let gw = WIDTH - 32.0;
    let hs = mono(13.0, 18.0, 3.0, t::MUTED);
    let cap = sans(13.0, 19.0, t::MUTED);
    let name_s = sans(16.0, 22.0, t::INK);
    let tgt = sans(13.0, 18.0, t::MUTED);
    let guide = Text::new(13.0, t::MUTED.a(0.7))
        .face(Weight::Aside)
        .line(19.0 / 13.0);
    let text_w = gw - 2.0 * ROW_H - 34.0 - 14.0;
    let header = format!("SWAP · {}", upper(&c.slot.name));
    let caption = "Today swaps this session. Every week replaces it in your plan.";
    let cap_h = cx.c.para_h(caption, gw - 16.0, cap, 3);
    let mut rows_h = Vec::new();
    for (k, d) in cands.iter().enumerate() {
        let mut h = 2.0 + cx.c.para_h(d.name, text_w, name_s, 3);
        if let Some(t) = d.muscle_target {
            h += 2.0 + cx.c.para_h(t, text_w, tgt, 3);
        }
        if k == 0
            && let Some(g) = d.when_to_use.or(d.why)
        {
            h += 8.0 + cx.c.para_h(g, text_w, guide, 4);
        }
        rows_h.push(14.0 + h.max(34.0) + 14.0);
    }
    let empty_line = format!(
        "No other {} moves your equipment can do. Add gear in Settings to widen the pool.",
        c.slot
            .muscle
            .map_or("matching", |m| m.display_name())
            .to_lowercase()
    );
    let list_h = if cands.is_empty() {
        cx.c.para_h(&empty_line, gw - 16.0, cap, 3)
    } else {
        rows_h.iter().sum::<f32>() + SEAM * (cands.len() as f32 - 1.0)
    };
    let pick = picked
        .as_deref()
        .and_then(|p| cands.iter().find(|d| d.id == p))
        .copied();
    let key_h = 50.0;
    // "Back to <lift>" (Kotlin's `hasPersistentSwap`): the slot is swapped for every week.
    let back_to = c
        .slot
        .original
        .as_deref()
        .map(|id| (id.to_string(), library::by_id(id).map_or_else(|| id.to_string(), |d| d.name.to_string())));
    let h = 22.0
        + hs.lh()
        + 10.0
        + cap_h
        + 14.0
        + 44.0
        + 16.0
        + list_h
        + if pick.is_some() { 16.0 + key_h } else { 0.0 }
        + if back_to.is_some() { (if pick.is_some() { 8.0 } else { 16.0 }) + key_h } else { 0.0 }
        + 24.0;
    let top = sheet_frame(cx, h, bottom, e);
    let mut y = top + 22.0;
    cx.c.text_fit(&header, gx + 8.0, y, gw - 16.0, hs);
    y += hs.lh() + 10.0;
    y += cx.c.para(caption, gx + 8.0, y, gw - 16.0, cap, 3) + 14.0;
    // Today / Every week (`ForgeSlidingSegments`).
    cx.c.rect(gx, y, gw, 44.0, 4.0, t::ground());
    let half = gw / 2.0;
    let on_x = if every { gx + half } else { gx };
    cx.c.rect(
        on_x + 3.0,
        y + 3.0,
        half - 6.0,
        38.0,
        3.0,
        t::accent().mix(t::ground(), 0.82),
    );
    cx.c.outline(on_x + 3.0, y + 3.0, half - 6.0, 38.0, 3.0, 1.0, t::accent());
    let mut scope = every;
    for (k, words) in ["Today", "Every week"].iter().enumerate() {
        let sx = gx + k as f32 * half;
        let ss = sans(
            15.0,
            20.0,
            if (k == 1) == every { t::INK } else { t::MUTED },
        )
        .center();
        cx.c.text(words, sx + half / 2.0, y + (44.0 - ss.lh()) / 2.0, ss);
        cx.mark(*words, sx, y, half, 44.0);
        if cx.tap(sx, y, half, 44.0) {
            scope = k == 1;
        }
    }
    y += 44.0 + 16.0;
    let mut now_pick = picked.clone();
    if cands.is_empty() {
        cx.c.para(
            &empty_line,
            gx + 8.0,
            y,
            gw - 16.0,
            cap.color(t::MUTED.a(0.65)),
            3,
        );
    }
    for (k, d) in cands.iter().enumerate() {
        if k > 0 {
            y += SEAM;
        }
        let rh = rows_h[k];
        let on = pick.is_some_and(|p| p.id == d.id);
        if on {
            cx.c.rect(gx, y, gw, rh, t::TILE_R, t::accent().mix(t::tile(), 0.82));
            cx.c.outline(gx, y, gw, rh, t::TILE_R, 1.0, t::accent());
        } else {
            member(cx, gx, y, gw, rh, k == 0, k + 1 == cands.len());
        }
        let bx = gx + ROW_H;
        cx.c.rect(
            bx,
            y + 14.0,
            34.0,
            34.0,
            8.0,
            if on { t::accent().a(0.25) } else { t::tile2() },
        );
        let glyph = match d.unit {
            ExerciseUnit::Dumbbell => "dumbbell",
            ExerciseUnit::Bodyweight => "body",
            _ => "machine",
        };
        cx.c.icon(
            glyph,
            bx + 17.0,
            y + 14.0 + 17.0,
            18.0,
            if on { t::accent() } else { t::MUTED },
        );
        let tx = bx + 34.0 + 14.0;
        let mut ty = y + 14.0 + 2.0;
        ty += cx.c.para(d.name, tx, ty, text_w, name_s, 3);
        if d.timed {
            cx.c.text(
                "HOLD",
                gx + gw - ROW_H,
                y + 16.0,
                lab(10.0, t::MUTED).right(),
            );
        }
        if let Some(tg) = d.muscle_target {
            ty += 2.0;
            ty += cx.c.para(tg, tx, ty, text_w, tgt, 3);
        }
        if k == 0
            && let Some(g) = d.when_to_use.or(d.why)
        {
            ty += 8.0;
            cx.c.para(g, tx, ty, text_w, guide, 4);
        }
        cx.mark(format!("cand:{}", d.id), gx, y, gw, rh);
        if cx.tap(gx, y, gw, rh) {
            now_pick = Some(d.id.to_string());
        }
        y += rh;
    }
    let mut commit = false;
    if let Some(p) = pick {
        y += 16.0;
        cx.c.rect(gx, y, gw, key_h, 4.0, t::accent());
        let words = format!(
            "Swap to {} {}",
            p.name,
            if every { "every week" } else { "for today" }
        );
        let ks = sans(15.0, 20.0, t::on_accent()).medium().center();
        cx.c.text_fit(
            &words,
            gx + gw / 2.0,
            y + (key_h - ks.lh()) / 2.0,
            gw - 24.0,
            ks,
        );
        cx.mark("swap-go", gx, y, gw, key_h);
        commit = cx.tap(gx, y, gw, key_h);
        y += key_h;
    }
    // The way back out of an every-week swap (`ForgeSecondaryCapsule`): a filled secondary key.
    let mut restore = false;
    if let Some((_, name)) = &back_to {
        y += if pick.is_some() { 8.0 } else { 16.0 };
        cx.c.rect(gx, y, gw, key_h, 4.0, t::tile2());
        let ks = sans(15.0, 20.0, t::INK).medium().center();
        cx.c.text_fit(
            &format!("Back to {name}"),
            gx + gw / 2.0,
            y + (key_h - ks.lh()) / 2.0,
            gw - 24.0,
            ks,
        );
        cx.mark("swap-back", gx, y, gw, key_h);
        restore = cx.tap(gx, y, gw, key_h);
    }
    let gone = sheet_out(cx, top);
    if restore && let (Some((id, _)), Some(slot)) = (&back_to, c.slot.slot_key.clone()) {
        out.cmds.push(Cmd::RestoreSlot(w.session, slot));
        show(l, id);
        l.sheet = None;
        return;
    }
    if commit && let (Some(p), Some(slot)) = (pick, c.slot.slot_key.clone()) {
        out.cmds
            .push(Cmd::Swap(w.session, slot, p.id.to_string(), every));
        show(l, p.id);
        l.sheet = None;
        // Kotlin `maybeShowDislikePrompt`, after a swap for every week only.
        let from = &c.slot.exercise_id;
        if every
            && w.dislike_prompt
            && !l.dislike_muted
            && from != p.id
            && c.slot.pref.liking != Some(relay_gym::avex::Liking::Disliked)
        {
            open_dialog(
                l,
                Dialog::Dislike {
                    id: from.clone(),
                    name: c.slot.name.clone(),
                },
                now,
            );
        }
        return;
    }
    if gone {
        l.sheet = None;
        return;
    }
    l.sheet = Some(Sheet::Swap {
        ex: ex.to_string(),
        every: scope,
        picked: now_pick,
    });
}

/// "+ add exercise" (`AddExerciseSheet`): ADD EXERCISE, a search, and the pool by muscle (A to Z),
/// one group each; a lift already in the day is dimmed and marked ADDED. A tap adds it for today.
fn add_sheet(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    bottom: f32,
    e: f32,
    out: &mut Out,
) {
    if cx.focus.is("search") {
        l.search = cx.focus.text.clone();
    }
    let top_room = cx.c.inset_top + 64.0;
    let h = bottom - top_room;
    let top = sheet_frame(cx, h, bottom, e);
    let gx = 16.0;
    let gw = WIDTH - 32.0;
    let title = Text::new(16.0, t::INK).face(Weight::Bold).line(24.0 / 16.0);
    let mut y = top + 12.0;
    cx.c.text("ADD EXERCISE", 20.0, y, title);
    y += title.lh() + 12.0;
    // The search row (`ForgeSearchRow`).
    let focused = cx.focus.is("search");
    cx.c.rect(gx, y, gw, 48.0, 24.0, t::tile());
    cx.c.icon("search", gx + 24.0, y + 24.0, 20.0, t::MUTED);
    let qs = sans(15.0, 20.0, t::INK);
    if l.search.is_empty() {
        cx.c.text(
            "Search exercises",
            gx + 48.0,
            y + 14.0,
            qs.color(t::MUTED.a(0.6)),
        );
    } else {
        cx.c.text_fit(&l.search, gx + 48.0, y + 14.0, gw - 64.0, qs);
    }
    if focused {
        kit::caret(cx, &l.search, gx + 48.0, y + 14.0, qs.lh(), qs);
    }
    cx.mark("search", gx, y, gw, 48.0);
    kit::field(
        cx,
        "search",
        [gx, y, gw, 48.0],
        &l.search.clone(),
        Kb::Search,
    );
    if cx.focus.entered("search") {
        cx.focus.blur();
    }
    y += 48.0 + 4.0;
    // The list, scrolled inside the sheet.
    let list_top = y;
    let view = [0.0, list_top, WIDTH, bottom - list_top];
    l.add_scroll.update(cx.ui, view, 1.0 / 60.0);
    cx.c.push_clip(view[0], view[1], view[2], view[3]);
    let mut y = list_top - l.add_scroll.off;
    let q = l.search.trim().to_lowercase();
    let mut groups: Vec<(&str, Vec<&'static library::ExerciseDef>)> = Vec::new();
    for d in library::POOL.iter() {
        if !q.is_empty() && !d.name.to_lowercase().contains(&q) {
            continue;
        }
        let m = d.muscle.display_name();
        match groups.iter_mut().find(|g| g.0 == m) {
            Some(g) => g.1.push(d),
            None => groups.push((m, vec![d])),
        }
    }
    groups.sort_by(|a, b| a.0.cmp(b.0));
    let gs = lab(10.0, t::MUTED).track(1.5);
    let rs = sans(16.0, 22.0, t::INK);
    let mut pick = None;
    for (m, defs) in &groups {
        y += 18.0;
        cx.c.text(&upper(m), gx + 4.0, y, gs);
        y += gs.lh() + 10.0;
        for (k, d) in defs.iter().enumerate() {
            if k > 0 {
                y += SEAM;
            }
            let added = cards.iter().any(|c| c.slot.exercise_id == d.id);
            let rh = 14.0 + rs.lh().max(24.0) + 14.0;
            member(cx, gx, y, gw, rh, k == 0, k + 1 == defs.len());
            cx.c.text_fit(
                d.name,
                gx + ROW_H,
                y + 14.0,
                gw - 2.0 * ROW_H - 60.0,
                rs.color(t::INK.a(if added { 0.35 } else { 1.0 })),
            );
            if added {
                cx.c.text(
                    "ADDED",
                    gx + gw - ROW_H,
                    y + (rh - 12.0) / 2.0,
                    lab(10.0, t::MUTED).right(),
                );
            } else {
                cx.mark(format!("add:{}", d.id), gx, y, gw, rh);
                if y + rh > list_top && cx.tap(gx, y, gw, rh) {
                    pick = Some(d.id);
                }
            }
            y += rh;
        }
    }
    y += 24.0;
    cx.c.pop_clip();
    l.add_scroll.max = y + l.add_scroll.off - bottom;
    let gone = sheet_out(cx, top);
    if let Some(id) = pick {
        out.cmds.push(Cmd::Add(w.session, id.to_string()));
        show(l, id);
        l.sheet = None;
        cx.focus.blur();
    } else if gone {
        l.sheet = None;
        cx.focus.blur();
    }
}

/// The lift's chart sheet (`ExerciseChartSheet`), closed by a tap outside it.
#[allow(clippy::too_many_arguments)]
fn chart_sheet(
    cx: &mut Ctx,
    w: &Workout,
    l: &mut Local,
    cards: &[Card],
    ex: &str,
    bottom: f32,
    e: f32,
) {
    let Some(c) = cards.iter().find(|c| c.slot.exercise_id == ex) else {
        l.sheet = None;
        return;
    };
    let h = w.history.get(ex).map_or(&[][..], |v| v.as_slice());
    let height = crate::chart::height(cx.c, &c.slot.name, h);
    let top = sheet_frame(cx, height, bottom, e);
    crate::chart::content(cx, &c.slot.name, h, top);
    cx.c.rect(WIDTH / 2.0 - 16.0, top + 11.0, 32.0, 4.0, 2.0, t::MUTED.a(0.4));
    if sheet_out(cx, top) {
        l.sheet = None;
    }
}

/// `DislikeSwapPromptDialog`: "Hide <lift>?", why, "Not this workout" and "Never ask" (they mute
/// the prompt), then Keep it and Hide. A tap outside keeps it.
#[allow(clippy::too_many_arguments)]
fn dislike(
    cx: &mut Ctx,
    l: &mut Local,
    id: &str,
    name: &str,
    now: i64,
    bottom: f32,
    e: f32,
    out: &mut Out,
) {
    let x = 24.0;
    let dw = WIDTH - 48.0;
    let iw = dw - 48.0;
    let ts = serif(22.0, 28.0);
    let bs = sans(14.0, 20.0, t::MUTED);
    let title = format!("Hide {name}?");
    let body = "You swapped it out. Dislike it and it won't come up in swaps or new programs.";
    let th = cx.c.para_h(&title, iw, ts, 3);
    let bh = cx.c.para_h(body, iw, bs, 6);
    let h = 24.0 + th + 16.0 + bh + 12.0 + 40.0 + 24.0 + 40.0 + 24.0;
    let y0 = dialog_frame(cx, h, bottom, e);
    let mut y = y0 + 24.0;
    y += cx.c.para(&title, x + 24.0, y, iw, ts, 3) + 16.0;
    y += cx.c.para(body, x + 24.0, y, iw, bs, 6) + 12.0;
    let mut hit = None;
    let small = lab(10.0, t::accent()).center();
    let half = (iw - 8.0) / 2.0;
    for (k, words) in ["Not this workout", "Never ask"].into_iter().enumerate() {
        let kx = x + 24.0 + k as f32 * (half + 8.0);
        cx.c.text(words, kx + half / 2.0, y + (40.0 - small.lh()) / 2.0, small);
        cx.mark(words, kx, y, half, 40.0);
        if cx.tap(kx, y, half, 40.0) {
            hit = Some(words);
        }
    }
    y += 40.0 + 24.0;
    let mut right = x + dw - 24.0;
    for (k, words) in ["Keep it", "Hide"].into_iter().enumerate().rev() {
        let primary = k == 1;
        let ks = Text::new(14.0, if primary { t::on_accent() } else { t::INK })
            .medium()
            .line(20.0 / 14.0);
        let kw = cx.c.measure(words, ks) + if primary { 48.0 } else { 24.0 };
        let kx = right - kw;
        if primary {
            cx.c.rect(kx, y, kw, 40.0, 4.0, t::accent());
        }
        cx.c.text(words, kx + kw / 2.0, y + 10.0, ks.center());
        cx.mark(words, kx, y, kw, 40.0);
        if cx.tap(kx, y, kw, 40.0) {
            hit = Some(words);
        }
        right = kx - 8.0;
    }
    let _inside = cx.tap(x, y0, dw, h);
    if hit.is_none() && cx.tap(-1000.0, -1000.0, 3000.0, 3000.0) {
        hit = Some("Keep it");
    }
    cx.ui.layer = layer::CONTENT;
    let say = |l: &mut Local, text: String| {
        l.snack = Some(Snack {
            text,
            undo: None,
            until_ms: now + 4000,
        })
    };
    match hit {
        Some("Hide") => {
            out.cmds.push(Cmd::Dislike(id.to_string()));
            say(l, format!("Won't suggest {name} again."));
        }
        Some("Never ask") => {
            out.cmds.push(Cmd::NeverAskDislike);
            say(l, "Turned off.".into());
        }
        Some("Not this workout") => l.dislike_muted = true,
        _ => {}
    }
    if hit.is_some() {
        l.dialog = None;
    }
}

/// Shots (`--then`): a named step done as the matching tap does it, on the lift shown. Returns
/// false for a step this screen does not know.
pub fn script(w: &Workout, l: &mut Local, step: &str, now_ms: i64, out: &mut Out) -> bool {
    let cards = cards(w, l);
    if cards.is_empty() {
        return false;
    }
    let i = shown(l, &cards);
    let c = &cards[i];
    let plate = w.gear.plate_lb;
    let up = day::upcoming(&cards.iter().map(|c| c.done).collect::<Vec<_>>(), i);
    match step {
        "lift" => {
            l.lifting = true;
            out.cmds.push(Cmd::StartLifting(w.session));
        }
        "tick" => {
            if let Some(d) = w
                .day
                .warmup
                .iter()
                .find(|d| !w.day.warmup_done.contains(&d.uid))
            {
                out.cmds.push(Cmd::Tick(w.session, d.uid.clone(), true));
            }
        }
        "fit" => l.fit_open = true,
        "log" => {
            let (load, reps) = match l
                .input
                .as_ref()
                .filter(|x| x.key == (c.slot.exercise_id.clone(), c.sets.len()))
            {
                Some(x) => (x.load, x.reps),
                None => day::seed(c.slot, &c.sets, plate),
            };
            let reps = c.prior.get(c.sets.len()).map_or(reps, |p| p.reps + 1);
            let dur = c.slot.timed.then(|| day::seed_hold(c.slot, c.sets.len()));
            log(
                w,
                l,
                c,
                load.unwrap_or(Load::Bodyweight),
                dur.unwrap_or(reps),
                dur,
                now_ms,
                i,
                out,
            );
            l.snack = None;
        }
        "edit" => {
            if let Some(s) = c.sets.first() {
                l.editing = Some(edit_of(s, c.slot.unit, plate));
            }
        }
        "rpe" => l.rpe_for = c.sets.first().map(|s| s.id),
        "note" => {
            if !l.notes_open.contains(&c.slot.exercise_id) {
                l.notes_open.push(c.slot.exercise_id.clone());
            }
        }
        "sessnote" => {
            l.session_note = w.journal.clone();
            open_dialog(l, Dialog::SessionNote, now_ms);
        }
        "swap" => ask_swap(w, l, c, now_ms),
        "chart" => open_sheet(l, Sheet::Chart(c.slot.exercise_id.clone()), now_ms),
        "video" => out.link = Some(day::video_link(&c.slot.name, c.slot.unit)),
        // The lift shown swapped for every week to its first candidate, straight to the store.
        "swap-week-first" => {
            if let (Some(slot), Some(to)) = (c.slot.slot_key.clone(), options(w, c.slot).first()) {
                out.cmds.push(Cmd::Swap(w.session, slot, to.id.to_string(), true));
                show(l, to.id);
            }
        }
        "swap-week" => {
            if let Some(Sheet::Swap { every, .. }) = &mut l.sheet {
                *every = true;
            }
        }
        "hold" => open_dialog(l, Dialog::Hold(c.slot.exercise_id.clone()), now_ms),
        "ramp" => {
            l.ramp = ramp_seed(w, c);
            open_dialog(l, Dialog::Ramp(c.slot.exercise_id.clone()), now_ms);
        }
        "add" => {
            l.up_next = true;
            open_sheet(l, Sheet::Add, now_ms);
        }
        "upnext" => l.up_next = true,
        "restctl" => l.dialog = Some(Dialog::Rest),
        "skip" => {
            out.cmds.push(Cmd::Skip(
                w.session,
                c.slot.exercise_id.clone(),
                c.slot.slot_key.clone(),
                true,
            ));
            if let Some(nx) = up.first() {
                l.shown = Some(cards[*nx].slot.exercise_id.clone());
            }
        }
        "next" => {
            if let Some(nx) = up.first() {
                show(l, &cards[*nx].slot.exercise_id);
            }
        }
        "top" => {
            l.shown = cards.first().map(|c| c.slot.exercise_id.clone());
            l.input = None;
        }
        "back" => back(w, l),
        "finish" => finish(w, l, &cards, out),
        "nosnack" => l.snack = None,
        "endrest" => {
            if let Some(tm) = l.timer.take() {
                out.cmds.push(Cmd::EndRest(w.session, tm));
            }
        }
        s if s.starts_with("effort:") => {
            let k: u32 = s[7..].parse().unwrap_or(1);
            if let Some(ask) = day::set_to_ask(&c.sets, c.target, w.prompt) {
                out.cmds
                    .push(Cmd::Rpe(ask.id, Some(10.0 - k.min(4) as f64)));
            }
        }
        _ => return false,
    }
    true
}

/// Shots: (the lift shown is done, every lift is done).
pub fn progress(w: &Workout, l: &mut Local) -> (bool, bool) {
    let cards = cards(w, l);
    if cards.is_empty() {
        return (true, true);
    }
    let i = shown(l, &cards);
    (cards[i].done, cards.iter().all(|c| c.done))
}
