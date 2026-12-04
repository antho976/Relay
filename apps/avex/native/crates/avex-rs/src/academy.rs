//! The Academy (stage 6, RS_SPEC section 5, Relay design 48's `academy--academy` and
//! `academy--lesson`): the tab, with "For you" (the lessons the coach's recent changes point to),
//! the course and the tracks; and the reader, with the lesson's drawing, its blocks and figures,
//! "Your numbers" (the owner's own readings for what it teaches), its sources, and the next
//! lesson. A lesson is marked opened when the reader opens and finished when its end is on screen
//! (`lesson_event`, through the worker).

use crate::draw::{Canvas, Rgba, Text, WIDTH};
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

/// "Your gear · 5 min".
fn meta(l: &Lesson) -> String {
    upper(&format!("{} · {} min", l.track.name(), l.minutes()))
}

/// The tab. Returns its height and what was tapped.
pub fn tab(cx: &mut Ctx, d: Data) -> (f32, Option<Act>) {
    let mut act = None;
    let events = d.events();
    let rules = d.rules();
    let mut col = Col::page(crate::train::TOP);
    col.text(cx.c, "Academy", ty::display().size_to(44.0));
    col.gap(8.0);
    let read = ac::states(events).iter().filter(|s| s.finished).count();
    col.text(cx.c, &upper(&format!("{} lessons · {read} read", ac::LESSONS.len())), ty::lab_m().size_to(12.0));

    // For you: the lessons the coach's recent changes point to.
    let fy = d.for_you();
    if let Some(first) = fy.first() {
        col.gap(32.0);
        col.pair(cx.c, &upper("For you"), ty::lab_l(), &upper(first.reason), ty::lab_m().size_to(12.0));
        col.gap(18.0);
        if card(cx, &mut col, first.lesson, &rules) {
            act = Some(Act::Open(first.lesson.id));
        }
        for f in fy.iter().skip(1).take(2) {
            col.gap(14.0);
            if also(cx, &mut col, f) {
                act = Some(Act::Open(f.lesson.id));
            }
        }
    }

    // The course.
    col.gap(36.0);
    let course = ac::course();
    let states = ac::states(events);
    let done = course.iter().enumerate().filter(|(i, _)| states[*i].finished).count();
    col.pair(cx.c, &upper("The course"), ty::lab_l(), &upper(&format!("{done} of {}", course.len())), ty::lab_m().size_to(12.0));
    col.gap(16.0);
    let next = ac::next_course(events);
    let cells: Vec<Rgba> = (0..course.len())
        .map(|i| if states[i].finished { t::INK } else if next.is_some_and(|(n, _)| n == i) { t::ACCENT } else { t::TRACK })
        .collect();
    let my = col.take(4.0);
    crate::kit::meter(cx.c, col.x, my, col.w, 4.0, 5.0, &cells);
    col.gap(22.0);
    match next {
        Some((i, l)) => {
            let top = col.y;
            let ts = ty::t_l().size_to(16.5);
            let rw = 70.0;
            let h1 = cx.c.para(&format!("{} · {}", i + 1, l.title), col.x, top, col.w - rw - 10.0, ts, 2);
            let sub = if done == 0 && !states[i].opened { "start here" } else { "picks up where you stopped" };
            let ss = ty::b_m().size_to(14.0).color(t::MUTED);
            cx.c.text(&format!("{} min · {sub}", l.minutes()), col.x, top + h1 + 4.0, ss);
            let h = h1 + 4.0 + ss.lh();
            let rs = ty::lab_m().size_to(12.0).color(t::ACCENT);
            let rw = cx.c.measure("READ", rs) + 6.0 + rs.size * 1.25;
            link(cx.c, "Read", col.x + col.w - rw, top + (h - rs.lh()) / 2.0, rw + 1.0, rs, false);
            cx.mark("course-next", col.x, top - 8.0, col.w, h + 16.0);
            if cx.tap(col.x, top - 8.0, col.w, h + 16.0) {
                act = Some(Act::Open(l.id));
            }
            col.y = top + h;
        }
        None => {
            col.para(cx.c, "All seven read. Each one stays open from the tracks below.", ty::b_m().color(t::MUTED), 2);
        }
    }

    // The tracks: a tap opens the track's first lesson not finished (or its first).
    col.gap(40.0);
    col.text(cx.c, &upper("Tracks"), ty::lab_l());
    for tr in Track::ALL {
        col.gap(20.0);
        let (n, all) = ac::track_progress(tr, events);
        let top = col.y;
        let name = ty::t_l().size_to(16.5);
        cx.c.text(tr.name(), col.x, top, name);
        let rs = ty::lab_m().size_to(12.0);
        cx.c.text(&upper(&format!("{n} of {all} read")), col.x + col.w, top + (name.lh() - rs.lh()) / 2.0, rs.right());
        let by = top + name.lh() + 10.0;
        cx.c.rect(col.x, by, col.w, 4.0, 2.0, t::TRACK);
        let f = n as f32 / all.max(1) as f32;
        cx.c.rect(col.x, by, (col.w * f).max(4.0), 4.0, 2.0, if n == 0 { t::TRACK.mix(t::MUTED, 0.5) } else { t::MUTED });
        let h = by + 4.0 - top;
        let id = format!("track:{}", tr.name().to_lowercase().replace(' ', "-"));
        cx.mark(id, col.x, top - 8.0, col.w, h + 16.0);
        if cx.tap(col.x, top - 8.0, col.w, h + 16.0) {
            let pick = ac::by_track(tr).zip(ac::LESSONS.iter().enumerate().filter(|(_, l)| l.track == tr).map(|(i, _)| i)).find(|(_, i)| !states[*i].finished);
            let l = pick.map(|(l, _)| l).or_else(|| ac::by_track(tr).next());
            if let Some(l) = l {
                act = Some(Act::Open(l.id));
            }
        }
        col.y = top + h;
    }
    (col.y + 40.0, act)
}

/// "For you"'s card: the lesson's drawing, its title, its one line, its track and time.
fn card(cx: &mut Ctx, col: &mut Col, l: &'static Lesson, rules: &Rules) -> bool {
    let pad = 14.0;
    let thumb = 64.0;
    let tx = col.x + pad + thumb + 16.0;
    let tw = col.x + col.w - pad - tx;
    let title = ty::t_l().size_to(16.0);
    let sum = ty::b_m().size_to(13.5).color(t::MUTED);
    let meta_s = ty::lab_m();
    let summary = rules.text(l.summary);
    let th = cx.c.para_h(l.title, tw, title, 2);
    let sh = cx.c.para_h(&summary, tw, sum, 3);
    let inner = th + 4.0 + sh + 6.0 + meta_s.lh();
    let h = (inner + 2.0 * pad + 8.0).max(thumb + 2.0 * pad);
    let top = col.y;
    let pressed = cx.pressed(col.x, top, col.w, h);
    cx.c.rect(col.x, top, col.w, h, 12.0, if pressed { t::TILE2 } else { t::TILE });
    let ty0 = top + (h - thumb) / 2.0;
    cx.c.rect(col.x + pad, ty0, thumb, thumb, 8.0, t::GROUND);
    if let Some(s) = crate::sketches::for_lesson(l.id) {
        sketch::draw(cx.c, &format!("thumb:{}", l.id), &s, col.x + pad + 6.0, ty0 + 6.0, thumb - 12.0, thumb - 12.0, sketch::THUMB);
    }
    let y0 = top + (h - inner) / 2.0;
    cx.c.para(l.title, tx, y0, tw, title, 2);
    cx.c.para(&summary, tx, y0 + th + 4.0, tw, sum, 3);
    cx.c.text(&meta(l), tx, y0 + th + 4.0 + sh + 6.0, meta_s);
    cx.mark("for-you", col.x, top, col.w, h);
    let tapped = cx.tap(col.x, top, col.w, h);
    col.y = top + h;
    tapped
}

/// A second or third "For you" lesson: its title and why, one line each.
fn also(cx: &mut Ctx, col: &mut Col, f: &ac::ForYou) -> bool {
    let top = col.y;
    let ts = ty::t_m();
    let rs = ty::lab_m();
    cx.c.text_fit(f.lesson.title, col.x, top, col.w - 30.0, ts);
    cx.c.text(&upper(f.reason), col.x, top + ts.lh() + 2.0, rs);
    let h = ts.lh() + 2.0 + rs.lh();
    cx.c.icon("chevron-right", col.x + col.w - 8.0, top + h / 2.0, 18.0, t::CAP);
    cx.mark(format!("for-you:{}", f.lesson.id), col.x, top - 6.0, col.w, h + 12.0);
    let tapped = cx.tap(col.x, top - 6.0, col.w, h + 12.0);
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
                cx.c.rect(col.x, top, col.w, h + 2.0 * pad, 12.0, t::TILE);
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
        cx.c.rect(col.x, top, col.w, h, 12.0, if cx.pressed(col.x, top, col.w, h) { t::TILE2 } else { t::TILE });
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
    let fig = ty::figure().size_to(24.0);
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
    cx.c.rect(x0, sy - 1.0, x1 - x0, 2.0, 1.0, t::TRACK);
    cx.c.rect(x0, sy - 1.0, dx - x0, 2.0, 1.0, t::ACCENT);
    if (1..=9).contains(&steps) {
        for k in 0..=steps {
            let sx = x0 + (x1 - x0) * k as f32 / steps as f32;
            cx.c.circle(sx, sy, 1.8, if sx <= dx { t::ACCENT } else { t::TRACK });
        }
    }
    cx.c.circle(dx, sy, 13.0, t::ACCENT.a(0.15));
    cx.c.circle(dx, sy, 7.0, t::GROUND);
    cx.c.circle(dx, sy, 5.5, t::ACCENT);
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
