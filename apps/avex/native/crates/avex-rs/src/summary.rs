//! The finish summary (Kotlin `SessionSummarySheet`, `SessionSummaryComponents`, `SessionSummary`
//! and `DaySessionHandlers.finishWorkout`): "WORKOUT COMPLETE", the day's name, the figures two by
//! two, WHAT YOU WORKED (the body map and a row per lift), COACH (the one-line read and the effort
//! question for each lift that has none), and Complete, the only way out. It cannot be swiped or
//! tapped away, and Back does nothing, as in Kotlin.
//!
//! The summary is a snapshot made by the worker at the finish ([`build`]); the sheet keeps its own
//! answers to the effort question, as Kotlin's does.
//!
//! Left out: the PR confetti and the PR haptic (Kotlin fires both once on a PR); the PR-milestone
//! notification (no notifications yet).

use std::collections::HashMap;

use relay_gym::avex::{DayView, FinishSummary, LoggedSet};
use relay_gym::library::MuscleGroup;
use relay_gym::opinion::{SessionFacts, honesty_pct, session_opinion};
use relay_gym::units::{format_volume, set_volume_lb};

use crate::draw::{Text, WIDTH, Weight};
use crate::kit::Ctx;
use crate::store::Cmd;
use crate::theme::{self as t, upper};

/// The lifts a record was set on, in the workout's order: "Goblet Squat, DB Stiff-Leg Deadlift".
pub fn pr_names(s: &Summary) -> String {
    s.highlights.iter().filter(|h| h.pr).map(|h| h.name.as_str()).collect::<Vec<_>>().join(", ")
}

/// One lift of the recap (Kotlin `ExerciseHighlight`).
#[derive(Clone, Debug, PartialEq)]
pub struct Highlight {
    pub name: String,
    pub sets: u32,
    /// Every rep of those sets: what a lift with no load is counted in.
    pub reps: u32,
    pub volume_lb: f64,
    pub pr: bool,
}

/// The snapshot taken at the finish.
#[derive(Clone, Debug, PartialEq)]
pub struct Summary {
    pub session: i64,
    pub name: String,
    pub minutes: i64,
    pub volume_lb: f64,
    pub prs: u32,
    pub sets: u32,
    pub exercises: u32,
    pub skipped: u32,
    pub highlights: Vec<Highlight>,
    /// Sets per muscle this session (the body map), lifts logged and not skipped.
    pub muscles: Vec<(MuscleGroup, u32)>,
    /// The lifts nothing says the effort of: (name, the set to carry it).
    pub unrated: Vec<(String, i64)>,
    /// The coach's one-line read (`relay_gym::opinion`).
    pub coach: Option<String>,
}

/// Kotlin `EffortModel.setSpeaks`: something about the set says how hard it was.
fn speaks(s: &LoggedSet) -> bool {
    s.rpe.is_some()
        || s.to_failure
        || matches!(s.set_type.as_deref(), Some("drop" | "myo" | "rest_pause" | "negative"))
}

/// Kotlin `EffortPrompt.unratedSet`: the last working set, when the lift has no rating and none of
/// its working sets speaks.
pub fn unrated_set(sets: &[LoggedSet], rated: bool) -> Option<&LoggedSet> {
    if rated {
        return None;
    }
    let working: Vec<&LoggedSet> = sets.iter().filter(|s| !s.is_warmup()).collect();
    if working.is_empty() || working.iter().any(|s| speaks(s)) {
        return None;
    }
    working.last().copied()
}

/// The day's earlier sessions as the coach's line reads them: the previous one's volume and the
/// best one's.
#[derive(Clone, Copy, Debug, Default)]
pub struct Before {
    pub previous_lb: Option<f64>,
    pub best_lb: Option<f64>,
}

/// The summary from the day as it stood at the finish (its slots holding today's sets) and the
/// store's totals.
pub fn build(name: &str, day: &DayView, fin: &FinishSummary, before: Before) -> Summary {
    let mut highlights = Vec::new();
    let mut muscles: Vec<(MuscleGroup, u32)> = Vec::new();
    let mut unrated = Vec::new();
    let mut worked = 0;
    let mut planned = 0u32;
    let mut logged_not_skipped = 0u32;
    let mut pairs = Vec::new();
    for slot in &day.slots {
        let sets: &[LoggedSet] = slot.logged.as_ref().map_or(&[], |l| &l.sets);
        if !slot.skipped {
            planned += slot.sets;
            logged_not_skipped += sets.len() as u32;
        }
        pairs.push((crate::day::sets(slot), crate::day::prior(slot)));
        if sets.is_empty() || slot.skipped {
            continue;
        }
        worked += 1;
        let le = slot.logged.as_ref().expect("a lift with sets has its row");
        highlights.push(Highlight {
            name: slot.name.clone(),
            sets: sets.len() as u32,
            reps: sets.iter().map(|s| s.reps.max(0) as u32).sum(),
            volume_lb: sets.iter().map(|s| set_volume_lb(s.weight_lb, s.reps, s.duration_seconds)).sum(),
            pr: le.was_pr,
        });
        if let Some(m) = slot.muscle {
            match muscles.iter_mut().find(|x| x.0 == m) {
                Some(x) => x.1 += sets.len() as u32,
                None => muscles.push((m, sets.len() as u32)),
            }
        }
        if let Some(s) = unrated_set(sets, le.difficulty.is_some()) {
            unrated.push((slot.name.clone(), s.id));
        }
    }
    let (beats, comparable) = crate::day::ghost(&pairs);
    let delta = before.previous_lb.map(|p| fin.total_volume_lb - p);
    let facts = SessionFacts {
        set_count: fin.set_count as u32,
        pr_count: fin.pr_count as u32,
        ghost_beats: beats as u32,
        ghost_comparable: comparable as u32,
        vs_last_volume_delta: delta,
        is_best_session: before.previous_lb.is_some()
            && fin.total_volume_lb > before.best_lb.unwrap_or(0.0),
        honesty_pct: honesty_pct(logged_not_skipped, planned),
        // Easing back after a break is the coach's (stage 3).
        easing_back: false,
    };
    Summary {
        session: fin.session,
        name: name.to_string(),
        minutes: (fin.active_seconds / 60).max(0),
        volume_lb: fin.total_volume_lb,
        prs: fin.pr_count as u32,
        sets: fin.set_count as u32,
        exercises: worked,
        skipped: day.slots.iter().filter(|s| s.skipped).count() as u32,
        highlights,
        muscles,
        unrated,
        coach: session_opinion(&facts),
    }
}

/// The sheet's own state.
#[derive(Clone, Debug, PartialEq)]
pub struct Open {
    pub s: Summary,
    /// The effort answers given on the sheet: set → reps left.
    pub picks: HashMap<i64, u32>,
    /// The effort question is open: it starts as one row (a key per lift under the summary
    /// pushed Complete far down the sheet), and a tap on the row opens or closes it.
    pub asking: bool,
    /// When it opened (ms), for the volume counting up; `None` shows it at rest (a pinned clock).
    pub at: Option<i64>,
}

/// The question over the effort keys, once the row is open.
pub const EFFORT_ASK: &str = "How many more could you have done on the last set?";

/// The effort row's words and its tail: what is missing, then how many are answered.
pub fn effort_row(lifts: usize, answered: usize) -> (String, String) {
    let words = if lifts == 1 { "1 lift has no effort yet".to_string() } else { format!("{lifts} lifts have no effort yet") };
    let tail = if answered == 0 { "RATE".to_string() } else { format!("{answered} OF {lifts}") };
    (words, tail)
}

/// How long the volume takes to count up (Kotlin's `CountUpText`).
pub const COUNT_MS: i64 = 900;

/// What the sheet asked for this frame.
#[derive(Default, Debug)]
pub struct Out {
    pub cmds: Vec<Cmd>,
    /// Complete: to Train.
    pub done: bool,
}

fn mono(size: f32, lh: f32, track: f32, c: crate::draw::Rgba) -> Text {
    Text::new(size, c).face(Weight::Mono).line(lh / size).track(track)
}

/// When the sheet next changes on its own.
pub fn next_change(o: &Open, now: i64) -> Option<i64> {
    o.at.filter(|at| now < at + COUNT_MS).map(|_| now + 16)
}

/// The sheet over the whole screen, its content scrolled by the canvas's `dy`. Returns the
/// content's height (from the screen's top).
pub fn page(cx: &mut Ctx, o: &mut Open, now: i64, bottom: f32, out: &mut Out) -> f32 {
    let dy = cx.c.dy;
    cx.c.dy = 0.0;
    let top = cx.c.inset_top + 24.0;
    cx.c.rect(-1000.0, -1000.0, 3000.0, 3000.0, 0.0, t::ground());
    cx.c.rect(-1000.0, -1000.0, 3000.0, 3000.0, 0.0, t::SCRIM);
    cx.c.rect(0.0, top, WIDTH, bottom - top + 28.0 + cx.c.inset_bottom, 28.0, t::surface());
    // The drag handle (Material's), drawn though the sheet does not move.
    cx.c.rect(WIDTH / 2.0 - 16.0, top + 11.0, 32.0, 4.0, 2.0, t::MUTED.a(0.4));
    cx.c.dy = dy;
    cx.c.push_clip(0.0, top + 22.0, WIDTH, bottom - top - 22.0);
    let x = 24.0;
    let w = WIDTH - 48.0;
    let s = &o.s;
    let mut y = top + 22.0 + 8.0;
    let label = mono(11.0, 15.0, 1.6, t::MUTED);
    let xs = mono(10.0, 13.0, 1.0, t::MUTED);
    cx.c.text("WORKOUT COMPLETE", x, y, label);
    y += label.lh() + 6.0;
    let fm = Text::new(36.0, t::INK).face(Weight::Serif).line(38.0 / 36.0);
    y += cx.c.para(&s.name, x, y, w, fm, 2);
    y += 16.0;

    // The figures, two by two: new PRs only when there is one, then volume (both counting up).
    let k = match o.at {
        Some(at) => crate::draw::ease_out(((now - at) as f32 / COUNT_MS as f32).clamp(0.0, 1.0)) as f64,
        None => 1.0,
    };
    let mut figs: Vec<(String, String)> = Vec::new();
    if s.prs > 0 {
        let n = (s.prs as f64 * k).round() as u32;
        figs.push((n.to_string(), if s.prs == 1 { "New PR" } else { "New PRs" }.into()));
    }
    figs.push((format_volume(s.volume_lb * k), "Volume".into()));
    figs.push((format!("{} min", s.minutes), "Time".into()));
    figs.push((s.sets.to_string(), if s.sets == 1 { "Set" } else { "Sets" }.into()));
    figs.push((
        s.exercises.to_string(),
        format!(
            "{}{}",
            if s.exercises == 1 { "Exercise" } else { "Exercises" },
            if s.skipped > 0 { format!(" · {} skipped", s.skipped) } else { String::new() }
        ),
    ));
    let fs = Text::new(32.0, t::INK).face(Weight::Serif).line(35.0 / 32.0);
    let half = (w - 24.0) / 2.0;
    // The lifts the records were set on, under their count.
    let pr_lifts = pr_names(s);
    let names_s = Text::new(12.0, t::MUTED).line(1.4);
    for (r, pair) in figs.chunks(2).enumerate() {
        if r > 0 {
            y += 18.0;
        }
        let mut extra = 0.0f32;
        for (c, (v, l)) in pair.iter().enumerate() {
            let fx = x + c as f32 * (half + 24.0);
            let mark = cx.c.mark();
            cx.c.text(v, fx, y, fs);
            cx.c.text_fit(&upper(l), fx, y + fs.lh() + 4.0, half, xs);
            if l.starts_with("New PR") && !pr_lifts.is_empty() {
                extra = extra.max(3.0 + cx.c.para(&pr_lifts, fx, y + fs.lh() + 4.0 + xs.lh() + 3.0, half, names_s, 3));
            }
            cx.mark(format!("fig:{l}"), fx, y, half, fs.lh() + 4.0 + xs.lh());
            // The figures come in one after the other, 45 ms apart, each rising 12 units as it
            // fades in (Kotlin's `statsEntrance`).
            let n = (r * 2 + c) as u32;
            let e = cx.m.appear_after(crate::motion::id("sum-fig", n), 120 + n * 45, crate::motion::STANDARD);
            cx.c.move_since(mark, 0.0, (1.0 - e) * 12.0, 1.0, (0.0, 0.0), e);
        }
        y += fs.lh() + 4.0 + xs.lh() + extra;
    }
    y += 16.0;

    // What you worked.
    if !s.muscles.is_empty() || !s.highlights.is_empty() {
        y += 12.0;
        cx.c.text("WHAT YOU WORKED", x, y, label);
        y += label.lh() + 16.0;
        if !s.muscles.is_empty() {
            y += crate::body::map(cx, x, y, w, &s.muscles) + 16.0;
        }
        let rt = Text::new(15.0, t::INK).semi().line(20.0 / 15.0);
        for (i, h) in s.highlights.iter().enumerate() {
            if i > 0 {
                y += 16.0;
            }
            let ry = y + 6.0;
            let tag_w = if h.pr { 30.0 } else { 0.0 };
            cx.c.text_fit(&h.name, x, ry, w - tag_w - 12.0, rt);
            // A lift with no load (bodyweight) moved no pounds: its reps are its reading.
            let moved = if h.volume_lb > 0.0 || h.reps == 0 {
                format_volume(h.volume_lb)
            } else {
                format!("{} rep{}", h.reps, if h.reps == 1 { "" } else { "s" })
            };
            let line = format!("{} {} · {moved}", h.sets, if h.sets == 1 { "set" } else { "sets" });
            cx.c.text(&upper(&line), x, ry + rt.lh() + 3.0, xs);
            let rh = rt.lh() + 3.0 + xs.lh();
            if h.pr {
                let (tw, th) = crate::kit::tag_size(cx.c, "PR");
                crate::kit::tag(cx.c, x + w - tw, ry + (rh - th) / 2.0, "PR");
            }
            cx.mark(format!("lift:{}", h.name), x, ry, w, rh);
            y = ry + rh + 6.0;
        }
        y += 16.0;
    }

    // Coach.
    if s.coach.is_some() || !s.unrated.is_empty() {
        y += 4.0;
        cx.c.text("COACH", x, y, label);
        y += label.lh() + 6.0;
        if let Some(c) = &s.coach {
            let body = Text::new(14.0, t::INK).line(20.0 / 14.0);
            y += cx.c.para(c, x, y, w, body, 4);
            cx.mark("coach", x, y - 20.0, w, 20.0);
        }
        if !s.unrated.is_empty() {
            y += 6.0;
            // The row that opens the question: what is missing, how many are answered, a chevron.
            let rh = 48.0;
            let (words, tail) = effort_row(s.unrated.len(), s.unrated.iter().filter(|u| o.picks.contains_key(&u.1)).count());
            let hs = Text::new(14.0, t::INK).line(20.0 / 14.0);
            cx.c.text(&words, x, y + (rh - hs.lh()) / 2.0, hs);
            let ts = mono(11.0, 15.0, 1.2, t::MUTED);
            let tw = cx.c.measure(&tail, ts);
            cx.c.text(&tail, x + w - 24.0 - tw, y + (rh - ts.lh()) / 2.0, ts);
            cx.c.icon(if o.asking { "chevron-up" } else { "chevron-down" }, x + w - 8.0, y + rh / 2.0, 16.0, t::MUTED);
            cx.mark("sum-effort", x, y, w, rh);
            if cx.tap(x, y, w, rh) {
                o.asking = !o.asking;
            }
            y += rh;
        }
        if !s.unrated.is_empty() && o.asking {
            let bs = Text::new(13.0, t::MUTED).line(19.0 / 13.0);
            // The keys open under their row: they ease down into place as they fade in.
            let (mark, e) = (cx.c.mark(), cx.m.appear(crate::motion::id("sum-effort-open", 0), crate::motion::STANDARD));
            y += cx.c.para(EFFORT_ASK, x, y, w, bs, 2);
            for (name, set) in s.unrated.clone() {
                y += 14.0;
                y += cx.c.para(&name, x, y, w, bs, 2) + 8.0;
                let n = 5.0;
                let cw = (w - 2.0 * (n - 1.0)) / n;
                for k in 0..5u32 {
                    let bx = x + k as f32 * (cw + 2.0);
                    let on = o.picks.get(&set) == Some(&k);
                    let r = if k == 0 || k == 4 { t::TILE_R } else { 0.0 };
                    if on {
                        cx.c.rect(bx, y, cw, 48.0, t::TILE_R, t::accent().mix(t::tile(), 0.82));
                        cx.c.outline(bx, y, cw, 48.0, t::TILE_R, 1.0, t::accent());
                    } else {
                        cx.c.rect(bx, y, cw, 48.0, r, t::tile());
                    }
                    let words = if k == 4 { "4+".to_string() } else { k.to_string() };
                    let ts = Text::new(16.0, if on { t::INK } else { t::MUTED })
                        .medium()
                        .line(22.0 / 16.0)
                        .center();
                    cx.c.text(&words, bx + cw / 2.0, y + (48.0 - ts.lh()) / 2.0, ts);
                    cx.mark(format!("sum-effort:{k}"), bx, y, cw, 48.0);
                    if cx.tap(bx, y, cw, 48.0) {
                        o.picks.insert(set, k);
                        out.cmds.push(Cmd::Rpe(set, Some(10.0 - k as f64)));
                    }
                }
                y += 48.0;
            }
            cx.c.move_since(mark, 0.0, (1.0 - e) * -10.0, 1.0, (0.0, 0.0), e);
        }
        y += 16.0;
    }

    // Complete (`OpenPrimaryButton`, emphasised): 56 tall, the words left, a tick at the right.
    y += 12.0;
    let kh = 56.0;
    let pressed = cx.pressed(x, y, w, kh);
    cx.c.rect(x, y, w, kh, 4.0, if pressed { t::accent().mix(t::ground(), 0.12) } else { t::accent() });
    let bt = Text::new(19.0, t::ON_ACCENT_LARGE).face(Weight::Bold).line(24.0 / 19.0);
    cx.c.text("Complete", x + 20.0, y + (kh - bt.lh()) / 2.0, bt);
    cx.c.icon("check", x + w - 8.0 - 20.0, y + kh / 2.0, 22.0, t::ON_ACCENT_LARGE);
    cx.mark("complete", x, y, w, kh);
    if cx.tap(x, y, w, kh) {
        out.done = true;
    }
    y += kh + 16.0;
    cx.c.pop_clip();
    y + 24.0
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(id: i64, rpe: Option<f64>, warm: bool) -> LoggedSet {
        LoggedSet {
            id,
            uid: String::new(),
            set_index: id,
            weight_text: "20".into(),
            weight_lb: Some(20.0),
            plates: None,
            reps: 10,
            rpe,
            to_failure: false,
            duration_seconds: None,
            assisted: false,
            set_type: warm.then(|| "warmup".to_string()),
            completed_at: id,
            is_pr: false,
            rested_seconds: None,
        }
    }

    #[test]
    fn the_effort_question_is_for_a_lift_nothing_rates() {
        let plain = [set(1, None, true), set(2, None, false), set(3, None, false)];
        assert_eq!(unrated_set(&plain, false).map(|s| s.id), Some(3));
        assert_eq!(unrated_set(&plain, true), None, "a rated lift is not asked");
        let spoke = [set(2, Some(8.0), false), set(3, None, false)];
        assert_eq!(unrated_set(&spoke, false), None, "one set with an RPE speaks for it");
        assert_eq!(unrated_set(&[set(1, None, true)], false), None, "warm-ups only");
    }
}
