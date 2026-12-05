//! The Academy (stage 6, RS_SPEC section 5, Relay design 48's `academy--academy` and
//! `academy--lesson`): the tab, with "For you" (the lessons the coach's recent changes point to),
//! the hub and its tracks; and the reader, with the lesson's drawing, its blocks and figures,
//! "Your numbers" (the owner's own readings for what it teaches), its sources, and the next
//! lesson. A lesson is marked opened when the reader opens and finished when its end is on screen
//! (`lesson_event`, through the worker).

use crate::draw::{Canvas, Text, WIDTH};
use crate::kit::{Col, Ctx};
use crate::sketch::{self, Sketch};
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use crate::today::CoachData;
use crate::ui::Scroll;
use relay_gym::academy::{self as ac, Block, EventKind, Lesson, Rules, Track};
use relay_gym::avex::{AcademyReads, CoachChange};

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// Everything the Academy reads, as the worker last answered.
#[derive(Clone, Copy)]
pub struct Data<'a> {
    pub reads: Option<&'a AcademyReads>,
    pub coach: Option<&'a CoachData>,
}

impl<'a> Data<'a> {
    pub fn events(&self) -> &'a [ac::Event] {
        self.reads.map_or(&[], |r| r.events.as_slice())
    }
    /// The coach's changes on record, newest weeks first.
    fn changes(&self) -> Vec<&'a CoachChange> {
        let Some(d) = self.coach else { return Vec::new() };
        let mut v: Vec<&CoachChange> = d.record.iter().flat_map(|w| &w.changes).collect();
        if let Some(w) = &d.week {
            for c in &w.changes {
                if !v.iter().any(|x| x.id == c.id) {
                    v.push(c);
                }
            }
        }
        v
    }
    /// The rules the lessons' numbers are read from: the coach's thresholds and the owned pairs.
    pub fn rules(&self) -> Rules {
        let mut r = Rules::default();
        if let Some(h) = self.coach.and_then(|d| d.gear.heaviest_dumbbell()) {
            r.heaviest_lb = h;
        }
        r
    }
    pub fn for_you(&self) -> Vec<ac::ForYou> {
        let now = self.coach.map_or(0, |d| d.now);
        let reports = self.coach.map(|d| d.record.iter().chain(d.week.iter()).collect::<Vec<_>>()).unwrap_or_default();
        let changes = self.changes();
        let refs: Vec<ac::ChangeRef> = changes
            .iter()
            .map(|c| ac::ChangeRef {
                kind: &c.kind,
                lesson_id: c.lesson_id.as_deref(),
                status: &c.status,
                at_ms: c.applied_at.unwrap_or_else(|| reports.iter().find(|w| w.week_id == c.week_id).map_or(0, |w| w.ran_at)),
            })
            .collect();
        ac::for_you(&refs, self.events(), now)
    }
}

/// What a tap on the tab asks for.
#[derive(Clone, Debug, PartialEq)]
pub enum Act {
    Open(&'static str),
}

/// Words in capitals with a drawn arrow after them (the faces have no "→"): a link. Its width.
pub fn link(c: &mut Canvas, words: &str, x: f32, y: f32, max_w: f32, style: Text, back: bool) -> f32 {
    let size = style.size * 1.25;
    let gap = 6.0;
    let (ix, tx) = if back { (x + size / 2.0, x + size + gap) } else { (0.0, x) };
    let w = c.text_fit(&upper(words), tx, y, max_w - size - gap, style);
    let cy = y + style.lh() / 2.0;
    if back {
        c.icon("arrow-left", ix, cy, size, style.color);
    } else {
        c.icon("arrow-right", x + w + gap + size / 2.0, cy, size, style.color);
    }
    w + gap + size
}

/// How many lessons the opening drawing turns through (Kotlin `FEATURE_CAP`).
pub const FEATURE_CAP: usize = 4;
/// How long one lesson holds the opening slot (Kotlin `FEATURE_HOLD_MS`): time to read its title
/// and answer under the drawing.
pub const HOLD_NS: u64 = 10_000_000_000;

/// The opening slot's turn: which featured lesson shows, since when, and the tab's last frame. A
/// tab left for longer than a turn starts again on the first lesson. It holds still while the page
/// is scrolled or a finger is down, so nothing below it moves under a reader.
#[derive(Clone, Copy, Debug, Default)]
pub struct Hub {
    shown: usize,
    at: Option<u64>,
    last: u64,
}

impl Hub {
    /// Which of `n` featured lessons shows at `now`, and when the next one is due (`None` while
    /// held or with one lesson).
    pub fn turn(&mut self, now: u64, n: usize, hold: bool) -> (usize, Option<u64>) {
        let gone = now.saturating_sub(self.last) > HOLD_NS + 2_000_000_000 || now < self.last;
        if self.at.is_none() || gone {
            self.shown = 0;
            self.at = Some(now);
        }
        self.last = now;
        if n < 2 {
            self.shown = 0;
            return (0, None);
        }
        self.shown %= n;
        let mut at = self.at.unwrap_or(now);
        if hold {
            self.at = Some(now);
            return (self.shown, None);
        }
        while now >= at + HOLD_NS {
            self.shown = (self.shown + 1) % n;
            at += HOLD_NS;
        }
        self.at = Some(at);
        (self.shown, Some(at + HOLD_NS))
    }
}

impl<'a> Data<'a> {
    /// New for you (Kotlin `isNew`): the coach's changes point to it and it has not been opened.
    /// The tab's badge counts these.
    pub fn fresh(&self) -> Vec<&'static Lesson> {
        let events = self.events();
        self.for_you().into_iter().map(|f| f.lesson).filter(|l| !ac::state_of(l.id, events).opened).collect()
    }

    /// The lessons the page opens on, in order (Kotlin `featured`): what the coach points to, then
    /// what has not been opened, in page order; with everything opened, each track's first.
    pub fn featured(&self) -> Vec<&'static Lesson> {
        let events = self.events();
        let states = ac::states(events);
        let mut out: Vec<&'static Lesson> = self.for_you().into_iter().map(|f| f.lesson).collect();
        for (i, l) in ac::LESSONS.iter().enumerate() {
            if out.len() >= FEATURE_CAP {
                break;
            }
            if !states[i].opened && !out.iter().any(|x| x.id == l.id) {
                out.push(l);
            }
        }
        if out.is_empty() {
            out.extend(Track::ALL.iter().filter_map(|t| ac::by_track(*t).next()));
        }
        out.truncate(FEATURE_CAP);
        out
    }
}

/// The badge on the Academy tab: lessons new for you.
pub fn badge(d: Data) -> usize {
    d.fresh().len()
}

/// A track's one line under its name (Kotlin `chapterLine`; Your gear is new).
pub fn track_line(t: Track) -> &'static str {
    match t {
        Track::Training => "How lifting works. Best read in order.",
        Track::Coach => "What the coach decides, and how to overrule it.",
        Track::Cardio => "Conditioning that helps your lifting.",
        Track::Gear => "Training with the weights you own.",
    }
}

/// The opening drawing's box, and a row's tile (Kotlin `THUMB_WIDTH`, its padding 6 and 8).
pub const FEATURE_H: f32 = 244.0;
pub const THUMB_W: f32 = 84.0;
pub const THUMB_H: f32 = (THUMB_W - 12.0) * sketch::BOX_H / sketch::BOX_W + 16.0;

/// "NEW", filled red with dark ink, at (`x`, `y`). Its width and height.
fn new_tag(c: &mut Canvas, x: f32, y: f32) -> (f32, f32) {
    let s = ty::lab_s().face(crate::draw::Weight::MonoMedium).color(t::on_accent());
    let w = c.measure("NEW", s) + 10.0;
    let h = s.lh() + 4.0;
    c.rect(x, y, w, h, 2.0, t::accent());
    c.text("NEW", x + 5.0, y + 2.0, s);
    (w, h)
}

/// The tab: the masthead, the opening drawing turning through the featured lessons, then each
/// track with its lessons as rows. Returns its height, what was tapped and when the opening slot
/// turns next.
pub fn tab(cx: &mut Ctx, d: Data, hub: &mut Hub, now: u64) -> (f32, Option<Act>, Option<u64>) {
    let mut act = None;
    let events = d.events();
    let rules = d.rules();
    let states = ac::states(events);
    let fresh: Vec<&str> = d.fresh().iter().map(|l| l.id).collect();
    let for_you: Vec<&str> = d.for_you().iter().map(|f| f.lesson.id).collect();
    let mut col = Col::page(crate::train::TOP);
    col.text(cx.c, "Academy", ty::display().size_to(42.0));
    col.gap(8.0);
    let minutes: u32 = ac::LESSONS.iter().map(|l| l.minutes()).sum();
    let mut line = format!("{} lessons · {minutes} min of reading", ac::LESSONS.len());
    if !fresh.is_empty() {
        line += &format!(" · {} new for you", fresh.len());
    }
    col.text(cx.c, &line, ty::b_m().color(t::MUTED));

    // The opening drawing, its title, its answer, and the line under them, turning while the page
    // is at its top.
    let feat = d.featured();
    let hold = cx.c.dy < -1.0 || cx.ui.finger().is_some();
    let (at, wake) = hub.turn(now, feat.len(), hold);
    if let Some(l) = feat.get(at).copied() {
        col.gap(28.0);
        // The title on one line (a long one steps down a size before it is cut), the answer on two.
        let title = [30.0, 27.0, 24.0, 22.0]
            .map(|z| ty::h_m().size_to(z))
            .into_iter()
            .find(|z| cx.c.measure(l.title, *z) <= col.w)
            .unwrap_or(ty::h_m().size_to(22.0));
        let sum = ty::b_l().size_to(16.0).color(t::MUTED);
        let meta = ty::lab_m().size_to(12.0);
        let top = col.y;
        let summary = rules.text(l.summary);
        // Two lines' room whatever the answer's length, so the tracks below do not move as the
        // slot turns.
        let title_h = ty::h_m().size_to(30.0).lh();
        let h = FEATURE_H + 18.0 + title_h + 8.0 + 2.0 * sum.lh() + 12.0 + meta.lh();
        if cx.pressed(col.x, top, col.w, h) {
            cx.c.rect(col.x - 8.0, top - 8.0, col.w + 16.0, h + 16.0, t::KEY_R, t::WASH);
        }
        // The drawing runs from the title's left edge to the column's right one.
        if let Some(s) = crate::sketches::for_lesson(l.id) {
            sketch::draw_wide(cx.c, &format!("hero:{}", l.id), &s, col.x, top, col.w, FEATURE_H);
        }
        let mut y = top + FEATURE_H + 18.0;
        cx.c.text_fit(l.title, col.x, y + (title_h - title.lh()) / 2.0, col.w, title);
        y += title_h + 8.0;
        // The line under it follows the answer; the room a second line would take is kept below.
        y += cx.c.para(&summary, col.x, y, col.w, sum, 2) + 12.0;
        // ● FOR YOU   2 OF 4 · 2 MIN. No key: the whole block opens the lesson.
        let mut x = col.x;
        if for_you.contains(&l.id) {
            cx.c.circle(x + 3.0, y + meta.lh() / 2.0, 3.0, t::accent());
            x += 12.0;
            x += cx.c.text(&upper("For you"), x, y, meta.color(t::MUTED)) + 16.0;
        }
        let place = if feat.len() > 1 { format!("{} of {} · ", at + 1, feat.len()) } else { String::new() };
        cx.c.text(&upper(&format!("{place}{} min", l.minutes())), x, y, meta);
        cx.mark("featured", col.x, top, col.w, h);
        if cx.tap(col.x, top, col.w, h) {
            act = Some(Act::Open(l.id));
        }
        col.y = top + h;
    }

    // Each track: its name, its line, then its lessons in page order (Training's is its reading
    // order). A lesson opened steps back to muted, the visited-link convention.
    for tr in Track::ALL {
        col.gap(40.0);
        col.text(cx.c, &upper(tr.name()), ty::lab_l().size_to(16.0).color(t::NAME_QUIET));
        col.gap(2.0);
        col.text(cx.c, track_line(tr), ty::b_m().size_to(13.5).color(t::MUTED));
        col.gap(8.0);
        for (i, l) in ac::LESSONS.iter().enumerate().filter(|(_, l)| l.track == tr) {
            if row(cx, &mut col, l, &rules, states[i].opened, fresh.contains(&l.id)) {
                act = Some(Act::Open(l.id));
            }
        }
    }
    (col.y + 40.0, act, wake)
}

/// One lesson's row: its miniature on a tile, its title, its answer, NEW and its minutes. The
/// whole row is the tap.
fn row(cx: &mut Ctx, col: &mut Col, l: &'static Lesson, rules: &Rules, opened: bool, fresh: bool) -> bool {
    let pad = 12.0;
    let tx = col.x + THUMB_W + 16.0;
    let tw = col.x + col.w - tx;
    let title = ty::t_l().size_to(16.0).color(if opened { t::MUTED } else { t::INK });
    let sum = ty::b_m().size_to(13.0).line(1.4).color(if opened { t::CAP } else { t::MUTED });
    let meta = ty::lab_m();
    let summary = rules.text(l.summary);
    let top = col.y;
    // One line of title, two of answer: every row the same height, the list an even rhythm.
    let th = title.lh();
    let sh = cx.c.para_h(&summary, tw, sum, 2);
    let inner = th + 4.0 + sh + 8.0 + meta.lh();
    let h = inner.max(THUMB_H + 2.0) + 2.0 * pad;
    let y0 = top + pad;
    cx.c.rect(col.x, y0 + 2.0, THUMB_W, THUMB_H, 12.0, if cx.pressed(col.x, top, col.w, h) { t::tile2() } else { t::tile() });
    if let Some(s) = crate::sketches::thumb(l.id) {
        sketch::draw(cx.c, &format!("thumb:{}", l.id), &s, col.x + 6.0, y0 + 2.0 + 8.0, THUMB_W - 12.0, THUMB_H - 16.0, sketch::THUMB);
    }
    cx.c.text_fit(l.title, tx, y0, tw, title);
    cx.c.para(&summary, tx, y0 + th + 4.0, tw, sum, 2);
    let my = y0 + th + 4.0 + sh + 8.0;
    let mut mx = tx;
    if fresh {
        let (w, _) = new_tag(cx.c, mx, my + (meta.lh() - (ty::lab_s().lh() + 4.0)) / 2.0);
        mx += w + 10.0;
    }
    cx.c.text(&upper(&format!("{} min", l.minutes())), mx, my, meta);
    cx.mark(format!("lesson:{}", l.id), col.x, top, col.w, h);
    let tapped = cx.tap(col.x, top, col.w, h);
    col.y = top + h;
    tapped
}

// ── The reader ───────────────────────────────────────────────────────────────

/// Where Back returns the reader to.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum From {
    Academy,
    Coach,
    Gear,
}

/// An open lesson.
#[derive(Clone, Debug)]
pub struct Reader {
    pub id: &'static str,
    pub from: From,
    pub scroll: Scroll,
    /// "Finished" was sent (the end came on screen).
    pub finished: bool,
    /// The instruments' values: reps left, sets a week, working plates, bodyweight in pounds.
    pub rir: i32,
    pub sets: i32,
    pub plates: i32,
    pub body: i32,
}

impl Reader {
    pub fn new(id: &str, from: From) -> Option<Reader> {
        let l = ac::lesson(id)?;
        Some(Reader { id: l.id, from, scroll: Scroll::default(), finished: false, rir: 2, sets: 12, plates: 7, body: 175 })
    }
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// Another lesson to open (next, previous).
    pub open: Option<&'static str>,
}

/// The owner's numbers for a lesson: a label for the right of the heading, rows, and a line.
#[derive(Clone, Debug, PartialEq)]
pub struct Numbers {
    pub right: String,
    pub rows: Vec<(String, String)>,
    pub line: String,
}

/// Which lessons carry "Your numbers" (the readiness lesson has its own Example block).
pub const WITH_NUMBERS: [&str; 7] = [
    "training.effort",
    "training.volume",
    "training.plateaus",
    "coach.blocks",
    ac::GEAR_LIGHT,
    ac::GEAR_FIXED,
    ac::GEAR_BUY,
];

fn lb(v: f64) -> String {
    if v.fract().abs() < 1e-9 { format!("{} lb", v as i64) } else { format!("{v:.1} lb") }
}

fn number_word(n: i64) -> String {
    let w = ac::words(n);
    let mut c = w.chars();
    c.next().map(|f| f.to_uppercase().collect::<String>() + c.as_str()).unwrap_or_default()
}

/// Reps left on a set: none when taken to failure or past it; `None` with no effort logged.
fn reps_left(s: &relay_gym::avex::LoggedSet) -> Option<i32> {
    let past = s.to_failure || s.set_type.as_deref().is_some_and(|t| matches!(t, "drop" | "myo" | "rest_pause" | "negative"));
    if past {
        return Some(0);
    }
    s.rpe.map(|r| (10.0 - r).max(0.0).floor() as i32)
}

/// "Your numbers" for a lesson, from the store's reads and the coach's; `None` for a lesson that
/// carries none. Honest at zero: with nothing logged it says so, and what will show.
pub fn numbers(id: &str, d: Data, rules: &Rules) -> Option<Numbers> {
    let reads = d.reads;
    let coach = d.coach;
    let n = |right: &str, rows: Vec<(String, String)>, line: String| Some(Numbers { right: upper(right), rows, line });
    match ac::lesson(id)?.id {
        ac::GEAR_LIGHT => {
            let last = reads.and_then(|r| r.last_dumbbell.as_ref());
            let lift = last.and_then(|w| {
                w.exercises
                    .iter()
                    .filter(|e| e.logged.unit == "db" && !e.logged.skipped)
                    .max_by(|a, b| a.top_weight_lb.unwrap_or(0.0).total_cmp(&b.top_weight_lb.unwrap_or(0.0)).then(b.logged.order_index.cmp(&a.logged.order_index)))
            });
            let Some(e) = lift else {
                return n("Last workout", vec![], "No dumbbell sets logged yet. Your next one shows here, with how many reps it left in hand.".into());
            };
            let work: Vec<&relay_gym::avex::LoggedSet> = e.logged.sets.iter().filter(|s| !s.is_warmup()).collect();
            let top = e.top_weight_lb.unwrap_or(0.0);
            let at_top: Vec<String> = work.iter().filter(|s| s.weight_lb.is_some_and(|w| (w - top).abs() < 0.01)).map(|s| s.reps.to_string()).collect();
            let value = format!("{} × {}", lb(top), at_top.join(", "));
            let line = match work.last() {
                None => "No working sets on it yet.".to_string(),
                Some(s) => match reps_left(s) {
                    None => "No effort logged on the last set, so the coach counts it as taken to failure.".to_string(),
                    Some(left) if s.reps + left >= rules.gear.outgrown_reps => format!(
                        "The last set could have gone to {}: past {}, so this weight has run out of range for it.",
                        s.reps + left,
                        rules.gear.outgrown_reps
                    ),
                    Some(0) => "None left on the last set: it went to failure.".to_string(),
                    Some(left) if left as f64 >= 10.0 - rules.adapt.rpe_easy_max => {
                        format!("{} left on the last set, so the range still has room.", number_word(left as i64))
                    }
                    Some(left) => format!("{} left on the last set: near the top of what this range asks.", number_word(left as i64)),
                },
            };
            n("Last workout", vec![(e.logged.name.clone(), value)], line)
        }
        ac::GEAR_FIXED => {
            let mut ch: Vec<&CoachChange> = d.changes().into_iter().filter(|c| matches!(c.kind.as_str(), "band_up" | "harder_variant" | "tempo")).collect();
            ch.sort_by_key(|c| std::cmp::Reverse(c.applied_at.unwrap_or(0)));
            if ch.is_empty() {
                return n(
                    "What the coach changed",
                    vec![],
                    "The coach has not needed any of this yet. When a lift stalls at your heaviest pair, the step it takes shows here.".into(),
                );
            }
            let rows: Vec<(String, String)> = ch.iter().take(3).map(|c| (c.target_name.clone(), crate::coach::figure(c))).collect();
            let more = ch.len().saturating_sub(3);
            let line = if more > 0 { format!("And {more} more on the Coach page's record.") } else { "Each is watched for two weeks, like any change.".into() };
            n("What the coach changed", rows, line)
        }
        ac::GEAR_BUY => match coach.and_then(|c| c.advice.as_ref()) {
            Some(a) => {
                let rows: Vec<(String, String)> = a.lifts.iter().take(4).map(|(name, at, reps, _)| (name.clone(), format!("{reps} reps at {}", lb(*at)))).collect();
                let (head, _) = crate::coach::advice_words(a);
                n("At your heaviest pair", rows, format!("{head}. The Gear page has the whole reading."))
            }
            None => n(
                "At your heaviest pair",
                vec![],
                format!(
                    "No advice now: fewer than {} lifts are past {} reps at your heaviest pair, counting the reps you had left.",
                    rules.gear.advice_min_lifts, rules.gear.outgrown_reps
                ),
            ),
        },
        "training.effort" => {
            let Some(w) = reads.and_then(|r| r.last_workout.as_ref()) else {
                return n("Last workout", vec![], "No workout logged yet. Your last one shows here, set by set.".into());
            };
            let sets: Vec<&relay_gym::avex::LoggedSet> =
                w.exercises.iter().filter(|e| !e.logged.skipped).flat_map(|e| e.logged.sets.iter()).filter(|s| !s.is_warmup()).collect();
            let mut b = [0usize; 4];
            for s in &sets {
                match reps_left(s) {
                    None => b[3] += 1,
                    Some(0) => b[2] += 1,
                    Some(1..=3) => b[1] += 1,
                    Some(_) => b[0] += 1,
                }
            }
            let names = ["4 or more left", "1 to 3 left", "To failure", "No effort logged"];
            let rows: Vec<(String, String)> =
                (0..4).filter(|i| b[*i] > 0).map(|i| (names[i].to_string(), format!("{} set{}", b[i], if b[i] == 1 { "" } else { "s" }))).collect();
            let line = format!("{} of {} working sets ended 1 to 3 reps from failure, where most of them belong.", b[1], sets.len());
            n("Last workout", rows, line)
        }
        "training.volume" => {
            let ws = reads.map(|r| r.week_sets.as_slice()).unwrap_or_default();
            if ws.is_empty() {
                return n("This week", vec![], "No sets logged this week yet. Each muscle's hard sets add up here as the week goes.".into());
            }
            let rows: Vec<(String, String)> = ws.iter().take(4).map(|(m, s)| (m.clone(), format!("{s} sets"))).collect();
            let total: i64 = ws.iter().map(|x| x.1).sum();
            let line = if ws.len() > 4 {
                format!("{total} working sets so far this week, across {} muscles.", ws.len())
            } else {
                format!("{total} working sets so far this week.")
            };
            n("This week", rows, line)
        }
        "training.plateaus" => {
            let rv = coach.and_then(|c| c.week.as_ref()).and_then(|w| w.report.get("review"));
            let num = |k: &str| rv.and_then(|r| r.get(k)).and_then(|v| v.as_i64());
            let (Some(tracked), Some(stalled)) = (num("tracked_lifts"), num("stalled_lifts")) else {
                return n("Monday's pass", vec![], "The coach has not run a week yet. Monday's pass counts your stalled lifts here.".into());
            };
            let rows = vec![("Lifts tracked".to_string(), tracked.to_string()), ("Stalled".to_string(), stalled.to_string())];
            let mut ch: Vec<&CoachChange> =
                d.changes().into_iter().filter(|c| matches!(c.kind.as_str(), "rep_shift" | "swap" | "band_up" | "harder_variant" | "tempo")).collect();
            ch.sort_by_key(|c| std::cmp::Reverse(c.applied_at.unwrap_or(0)));
            let line = match ch.first() {
                Some(c) => format!("The latest step on the ladder: {}, {}.", c.target_name, crate::coach::figure(c)),
                None => "No lift has needed a step on the ladder yet.".to_string(),
            };
            n("Monday's pass", rows, line)
        }
        "coach.blocks" => {
            let c = coach?;
            let f = &c.fatigue;
            let mut rows = vec![("Fatigue".to_string(), f.score.map_or("Not read yet".to_string(), |s| format!("{s} of {}", f.threshold)))];
            rows.extend(f.checks.iter().filter(|k| k.fired).take(3).map(|k| (k.name.clone(), format!("+{}", k.points))));
            let line = match &c.block {
                Some(b) => format!("{} {}", b.describe, crate::coach::fatigue_line(c)),
                None => crate::coach::fatigue_line(c),
            };
            n("Last 14 days", rows, line)
        }
        _ => None,
    }
}

/// The readiness lesson's Example block: today's number, or what it waits for.
fn example(d: Data, label: &str, fallback: &str) -> (String, Option<String>, String) {
    match d.coach.and_then(|c| c.today.readiness.as_ref()) {
        Some(r) => {
            let v = if r.percent > 0 { format!("+{}%", r.percent) } else { format!("{}%", r.percent) };
            (label.to_string(), Some(v), r.reason.clone())
        }
        None => (label.to_string(), None, fallback.to_string()),
    }
}

fn source_line(s: &ac::Source) -> String {
    match s.journal {
        Some(j) => format!("{} {}. {}, {}.", s.authors.trim_end_matches('.'), s.title, j, s.year),
        None => format!("{} {}. {}.", s.authors.trim_end_matches('.'), s.title, s.year),
    }
}

/// The hero's box and a figure's box (units): the 160 × 110 design box at the column's width.
pub const HERO_H: f32 = 170.0;
pub const FIG_H: f32 = W * sketch::BOX_H / sketch::BOX_W;

/// The reader. Returns the content's height.
pub fn reader(cx: &mut Ctx, r: &mut Reader, d: Data, view_h: f32, out: &mut Out) -> f32 {
    let Some(l) = ac::lesson(r.id) else {
        out.back = true;
        return 0.0;
    };
    let rules = d.rules();
    let mut y = cx.c.inset_top + 4.0;
    if crate::open::bar_icon(cx, "arrow-left", "back", crate::open::ICON_IN, y + crate::open::BAR_H / 2.0) {
        out.back = true;
    }
    y += crate::open::BAR_H + 6.0;
    if let Some(s) = crate::sketches::for_lesson(l.id) {
        sketch::draw(cx.c, &format!("hero:{}", l.id), &s, X, y, W, HERO_H, sketch::FULL);
    }
    y += HERO_H + 18.0;
    let mut col = Col { x: X, w: W, y };
    let (place, of) = ac::place(l.id).unwrap_or((1, 1));
    col.text(cx.c, &upper(&format!("{} · {place} of {of} · {} min", l.track.name(), l.minutes())), ty::lab_m().size_to(12.0));
    col.gap(14.0);
    col.para(cx.c, l.title, ty::h_l().size_to(34.0), 4);
    col.gap(14.0);
    col.para(cx.c, &rules.text(l.summary), ty::b_l().size_to(16.5).color(t::MUTED), 5);
    let body = ty::b_l().size_to(15.0).color(t::MUTED).line(1.5);
    let mut fig_n = 0;
    for (i, b) in l.blocks.iter().enumerate() {
        match b {
            Block::H(s) => {
                col.gap(30.0);
                col.para(cx.c, &rules.text(s), ty::t_l().size_to(17.0), 3);
                col.gap(4.0);
            }
            Block::P(s) => {
                col.gap(16.0);
                col.para(cx.c, &rules.text(s), body, 20);
            }
            Block::Bullets(items) => {
                col.gap(12.0);
                for it in items.iter() {
                    col.gap(8.0);
                    let top = col.y;
                    cx.c.circle(col.x + 3.0, top + body.lh() / 2.0, 2.5, t::CAP);
                    let h = cx.c.para(&rules.text(it), col.x + 18.0, top, col.w - 18.0, body, 8);
                    col.y = top + h;
                }
            }
            Block::Callout(s) => {
                col.gap(28.0);
                let cs = ty::t_m().size_to(16.0).line(1.45);
                let pad = 18.0;
                let h = cx.c.para_h(&rules.text(s), col.w - 2.0 * pad, cs, 6);
                let top = col.y;
                cx.c.rect(col.x, top, col.w, h + 2.0 * pad, 12.0, t::tile());
                cx.c.para(&rules.text(s), col.x + pad, top + pad, col.w - 2.0 * pad, cs, 6);
                col.y = top + h + 2.0 * pad;
            }
            Block::Figure(key, caption) => {
                col.gap(24.0);
                let top = col.y;
                figure(cx, &mut col, r, d, key, i);
                col.gap(10.0);
                col.para(cx.c, &rules.text(caption), ty::aside().size_to(14.0), 4);
                fig_n += 1;
                // The figure with its caption, by its place in the lesson (shots scroll to it).
                cx.mark(format!("figure:{fig_n}"), col.x, top, col.w, col.y - top);
            }
            Block::Example { label, fallback, .. } => {
                col.gap(24.0);
                let (lab, value, line) = example(d, label, fallback);
                numbers_block(cx, &mut col, &Numbers { right: upper("Today"), rows: value.map(|v| vec![(lab, v)]).unwrap_or_default(), line });
            }
        }
    }
    if let Some(nb) = numbers(l.id, d, &rules) {
        col.gap(34.0);
        numbers_block(cx, &mut col, &nb);
    }
    if !l.sources.is_empty() {
        col.gap(34.0);
        col.text(cx.c, &upper("Sources"), ty::lab_l());
        for s in l.sources {
            col.gap(8.0);
            col.para(cx.c, &source_line(s), ty::b_m().size_to(14.0).color(t::MUTED), 6);
        }
    }
    // Next in the track, and the one before.
    if let Some(next) = ac::next_in_track(l.id) {
        col.gap(34.0);
        let top = col.y;
        let pad = 18.0;
        let ls = ty::lab_m();
        let ts = ty::t_l().size_to(17.0);
        let th = cx.c.para_h(next.title, col.w - 2.0 * pad - 30.0, ts, 2);
        let h = 2.0 * pad + ls.lh() + 6.0 + th;
        cx.c.rect(col.x, top, col.w, h, 12.0, if cx.pressed(col.x, top, col.w, h) { t::tile2() } else { t::tile() });
        cx.c.text(&upper(&format!("Next in {}", l.track.name().to_lowercase())), col.x + pad, top + pad, ls);
        cx.c.para(next.title, col.x + pad, top + pad + ls.lh() + 6.0, col.w - 2.0 * pad - 30.0, ts, 2);
        cx.c.icon("arrow-right", col.x + col.w - pad - 10.0, top + h / 2.0, 20.0, t::MUTED);
        cx.mark("next", col.x, top, col.w, h);
        if cx.tap(col.x, top, col.w, h) {
            out.open = Some(next.id);
        }
        col.y = top + h;
    }
    if let Some(prev) = ac::previous_in_track(l.id) {
        col.gap(18.0);
        let top = col.y;
        let ls = ty::lab_m().size_to(12.0);
        let w = link(cx.c, prev.title, col.x, top, col.w, ls, true);
        cx.mark("previous", col.x, top - 12.0, w.max(80.0), ls.lh() + 24.0);
        if cx.tap(col.x, top - 12.0, w.max(80.0), ls.lh() + 24.0) {
            out.open = Some(prev.id);
        }
        col.y = top + ls.lh();
    }
    let height = col.y + 48.0;
    // The end on screen: finished, once.
    if !r.finished && r.scroll.off + view_h >= height - 60.0 {
        r.finished = true;
        out.cmds.push(Cmd::Lesson(l.id.to_string(), EventKind::Completed));
    }
    height
}

/// "Your numbers": the heading and its right-hand label, the rows (a name and a serif figure),
/// the line. No box: it is data.
fn numbers_block(cx: &mut Ctx, col: &mut Col, n: &Numbers) {
    col.pair(cx.c, &upper("Your numbers"), ty::lab_l(), &n.right, ty::lab_m().size_to(12.0));
    let name = ty::t_m().size_to(17.0);
    // The figures step down a size when a lift's name would not fit beside one.
    let fits = |c: &mut Canvas, fig: Text| n.rows.iter().all(|(k, v)| c.measure(k, name) + 16.0 + c.measure(v, fig) <= col.w);
    let big = ty::figure().size_to(24.0);
    let fig = if fits(cx.c, big) { big } else { ty::figure().size_to(18.0) };
    for (k, v) in &n.rows {
        col.gap(10.0);
        let top = col.y;
        let fw = cx.c.measure(v, fig);
        cx.c.text_fit(k, col.x, top + (fig.lh() - name.lh()) / 2.0, col.w - fw - 16.0, name);
        cx.c.text(v, col.x + col.w, top, fig.right());
        col.y = top + fig.lh();
    }
    col.gap(if n.rows.is_empty() { 10.0 } else { 8.0 });
    col.para(cx.c, &n.line, ty::b_m().size_to(14.5).color(t::MUTED), 5);
}

/// A figure: its drawing, or an instrument with its slider.
fn figure(cx: &mut Ctx, col: &mut Col, r: &mut Reader, d: Data, key: &str, i: usize) {
    if let Some(s) = crate::figures::drawing(key) {
        let top = col.take(FIG_H);
        sketch::draw(cx.c, &format!("fig:{key}"), &s, col.x, top, col.w, FIG_H, sketch::FULL);
        return;
    }
    let plate_lb = d.coach.map_or(relay_gym::units::PLATE_LB, |c| c.gear.plate_lb);
    let max_plates = d.coach.and_then(|c| c.gear.stack_plates).unwrap_or(16).max(2) as i32;
    let (s, control, value, verdict, lo, hi, step, v): (Sketch, &str, String, Option<&str>, i32, i32, i32, &mut i32) = match key {
        crate::figures::RIR => {
            let v = r.rir;
            (crate::figures::rir(v), "Reps in reserve", format!("{v} left · RPE {}", 10 - v), Some(crate::figures::rir_verdict(v)), 0, 5, 1, &mut r.rir)
        }
        crate::figures::VOLUME => {
            let v = r.sets;
            (crate::figures::volume(v), "Hard sets a week, one muscle", format!("{v} sets"), Some(crate::figures::volume_verdict(v)), 0, 30, 1, &mut r.sets)
        }
        crate::figures::WARMUP => {
            let v = r.plates.clamp(2, max_plates);
            let lbs = (v as f64 * plate_lb).round() as i64;
            (crate::figures::warmup(v, plate_lb), "Your working weight on the stack", format!("{v} plates · {lbs} lb"), None, 2, max_plates, 1, &mut r.plates)
        }
        crate::figures::PROTEIN => {
            let v = r.body;
            (crate::figures::protein(v), "Your bodyweight", format!("{v} lb"), None, 100, 310, 5, &mut r.body)
        }
        _ => return,
    };
    let top = col.take(FIG_H);
    sketch::draw(cx.c, &format!("ix:{key}:{}", *v), &s, col.x, top, col.w, FIG_H, sketch::FIXED);
    col.gap(14.0);
    let ls = ty::lab_m().size_to(12.0);
    let vs = ty::t_s().size_to(15.0);
    let row = col.y;
    cx.c.text(&upper(control), col.x, row + (vs.lh() - ls.lh()) / 2.0, ls);
    cx.c.text(&value, col.x + col.w, row, vs.right());
    col.y = row + vs.lh();
    // The slider: a hairline track, the accent to the dot, stops when there are few.
    col.gap(10.0);
    let sy = col.take(28.0) + 14.0;
    let inset = 8.0;
    let (x0, x1) = (col.x + inset, col.x + col.w - inset);
    let steps = (hi - lo) / step;
    let f = (*v - lo) as f32 / (hi - lo).max(1) as f32;
    let dx = x0 + (x1 - x0) * f;
    cx.c.rect(x0, sy - 1.0, x1 - x0, 2.0, 1.0, t::track());
    cx.c.rect(x0, sy - 1.0, dx - x0, 2.0, 1.0, t::accent());
    if (1..=9).contains(&steps) {
        for k in 0..=steps {
            let sx = x0 + (x1 - x0) * k as f32 / steps as f32;
            cx.c.circle(sx, sy, 1.8, if sx <= dx { t::accent() } else { t::track() });
        }
    }
    cx.c.circle(dx, sy, 13.0, t::accent().a(0.15));
    cx.c.circle(dx, sy, 7.0, t::ground());
    cx.c.circle(dx, sy, 5.5, t::accent());
    let band = [col.x - 4.0, sy - 22.0, col.w + 8.0, 44.0];
    cx.mark(format!("figure-slider:{i}"), band[0], band[1], band[2], band[3]);
    let at = |px: f32| (lo + (((px - x0) / (x1 - x0)).clamp(0.0, 1.0) * steps as f32).round() as i32 * step).clamp(lo, hi);
    if cx.ui.swiping_in(band[0], band[1], band[2], band[3])
        && let Some((px, _)) = cx.ui.finger()
    {
        *v = at(px);
    }
    if let Some((px, _)) = cx.ui.tap_here()
        && cx.tap(band[0], band[1], band[2], band[3])
    {
        *v = at(px);
    }
    if let Some(w) = verdict {
        col.gap(6.0);
        col.para(cx.c, w, ty::b_m().size_to(15.0), 3);
    }
}

/// Units of ink a sketch would put down (tests).
pub fn ink(s: &Sketch) -> usize {
    sketch::ink_count(s, sketch::FULL)
}

/// A drawing on its own on the canvas (the figure shots and their tests).
pub fn draw_alone(c: &mut Canvas, key: &str, s: &Sketch, y: f32) -> f32 {
    sketch::draw(c, key, s, X, y, W, FIG_H, sketch::FULL);
    FIG_H
}

/// A label style the tests can measure with.
pub fn caption_style() -> Text {
    ty::aside()
}
