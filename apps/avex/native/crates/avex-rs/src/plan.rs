//! The day page: a day of the plan before it is trained. Train's title opens it on the day it
//! names (the owner, 2026-12-04: "clicking on workout name ex: Upper B opens the workout of this
//! day with access to the next days workout with ways to edit the exercises"). The plan's days are
//! tabs in the order they come from today; each lift is a row with its sets, reps and the coach's
//! first target, and a tap opens its sheet: its sets, its place in the day, another lift every
//! week, back to the plan's own, back to the coach, out of the day.
//!
//! What it reads is [`PlanData`], made by the store's worker (`store::plan_data`) when the page
//! opens and again after every answer; the page only draws. A day whose workout is open is read
//! only: its lifts are changed in the workout.

use crate::draw::WIDTH;
use crate::kit::Ctx;
use crate::open;
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use relay_gym::avex::{Load, SetTarget, SkipFor, Skips, MAX_SLOT_SETS};
use relay_gym::units::{format_plate_count, trim_decimal};

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

#[derive(Clone, Debug, Default, PartialEq)]
pub struct PlanData {
    /// The plan's days in the order they come, from today.
    pub days: Vec<PlanDay>,
    /// The body parts left out of the plan, the day those out for some days are back, and the
    /// day this was read: the page's Leave out row and its sheet (Settings' own).
    pub skips: Skips,
    pub skip_back: Option<jiff::civil::Date>,
    pub today: jiff::civil::Date,
}

#[derive(Clone, Debug, PartialEq)]
pub struct PlanDay {
    pub key: String,
    pub name: String,
    /// "Today", "Tomorrow", "Mon 7 Dec"; empty when the week does not hold the day.
    pub when: String,
    /// "6 exercises · 13 sets · about 25 min".
    pub line: String,
    /// Its workout is open: read only here.
    pub open: bool,
    pub lifts: Vec<PlanLift>,
    /// The lifts taken out of the day, each slot with its lift's name: "Put back" returns one.
    pub removed: Vec<(String, String)>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct PlanLift {
    pub slot: String,
    pub id: String,
    pub name: String,
    pub muscle: String,
    pub sets: u32,
    pub reps: String,
    /// The coach's first set as it stands today: "20 lb × 10", "5 plates × 12"; empty with none.
    pub target: String,
    /// The plan's own lift, while another is swapped in for every week.
    pub original: Option<String>,
    /// The owner set this slot (its sets, or its lift): the coach leaves it alone.
    pub yours: bool,
    /// What it could be swapped for, best first.
    pub swaps: Vec<PlanSwap>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct PlanSwap {
    pub id: String,
    pub name: String,
    pub note: String,
}

/// A target in words: "20 lb × 10", "5 plates × 12", "Bodyweight × 8", "30 s".
pub fn target_words(t: &SetTarget, _plate_lb: f64) -> String {
    let load = match t.load {
        Some(Load::Lb(lb)) => format!("{} lb", trim_decimal(lb)),
        Some(Load::Plates(n)) => format!("{} plate{}", format_plate_count(n), if n == 1.0 { "" } else { "s" }),
        Some(Load::Bodyweight) => "Bodyweight".to_string(),
        None => String::new(),
    };
    let amount = match (t.duration_seconds, t.reps) {
        (Some(s), _) => format!("{s} s"),
        (None, Some(r)) => r.to_string(),
        (None, None) => String::new(),
    };
    match (load.is_empty(), amount.is_empty()) {
        (true, _) => amount,
        (false, true) => load,
        (false, false) => format!("{load} × {amount}"),
    }
}

/// "Today", "Tomorrow", "Mon 7 Dec"; empty with no date.
pub fn when_words(d: Option<jiff::civil::Date>, today: jiff::civil::Date) -> String {
    let Some(d) = d else { return String::new() };
    match (d - today).get_days() {
        0 => "Today".into(),
        1 => "Tomorrow".into(),
        _ => format!("{} {} {}", crate::today::SHORT[crate::today::weekday(d)], d.day(), crate::today::MONTHS[d.month() as usize - 1]),
    }
}

/// What is open over the page.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Sheet {
    /// One lift's edits, by its slot.
    Lift(String),
    /// What to swap it for.
    Swap(String),
    /// A body part out of the plan, as it is being set (Settings ▸ Training ▸ Leave out's sheet).
    LeaveOut([SkipFor; 3], u32),
}

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    /// The day shown, by its key (the first day when the plan no longer has it).
    pub day: String,
    pub sheet: Option<Sheet>,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// A lift taken out of its day: its slot and what to say (the app says it, with Undo).
    pub removed: Option<(String, String)>,
}

/// The day shown, and its place among the tabs.
fn shown<'a>(d: &'a PlanData, l: &Local) -> Option<(usize, &'a PlanDay)> {
    let i = d.days.iter().position(|x| x.key == l.day).unwrap_or(0);
    d.days.get(i).map(|x| (i, x))
}

const ROW_H: f32 = 62.0;

/// Draw the page; returns its height.
pub fn page(cx: &mut Ctx, d: Option<&PlanData>, l: &mut Local, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 30.0;
    // Not read yet: the bar alone for the frame or two the worker takes.
    let Some(d) = d else { return y };
    let ts = open::ty::title().size_to(42.0);
    let Some((i, day)) = shown(d, l) else {
        cx.c.text("No plan yet", X, y, ts);
        return y + ts.lh() + 24.0;
    };
    cx.c.text_fit(&day.name, X, y, W, ts);
    y += ts.lh() + 8.0;
    let line = if day.when.is_empty() { day.line.clone() } else { format!("{} · {}", day.when, day.line) };
    y += cx.c.para(&line, X, y, W, ty::b_m().color(t::MUTED), 2);
    y += 28.0;

    // The plan's days, in the order they come.
    let names: Vec<&str> = d.days.iter().map(|x| x.name.as_str()).collect();
    // A week of five or six days is wider than the page: the row then slides so the day shown
    // and the one after it are in view, and each tap brings the next within reach.
    let s = open::ty::mono_m();
    let widths: Vec<f32> = names.iter().map(|n| cx.c.measure(&n.to_uppercase(), s)).collect();
    let end = |k: usize| widths[..=k].iter().sum::<f32>() + 26.0 * k as f32;
    let over = (end(names.len() - 1) - W).max(0.0);
    let want = (end((i + 1).min(names.len() - 1)) - W).clamp(0.0, over);
    let slide = cx.m.follow(crate::motion::id("tabs-slide", "day"), want, 0.22);
    let (th, hit) = open::tabs(cx, X - slide, y, &names, i, "day");
    if let Some(k) = hit {
        l.day = d.days[k].key.clone();
        l.scroll.off = 0.0;
    }
    y += th + 22.0;

    let (ns, vs, fs) = (ty::t_m().size_to(17.0), ty::lab_s(), ty::h_s().size_to(19.0));
    for lift in &day.lifts {
        let editable = !day.open;
        if editable && cx.pressed(X - 12.0, y, W + 24.0, ROW_H) {
            cx.c.rect(X - 12.0, y, W + 24.0, ROW_H, t::KEY_R, t::WASH);
        }
        let right = format!("{} × {}", lift.sets, lift.reps);
        let chev = if editable { 22.0 } else { 0.0 };
        let rw = cx.c.measure(&right, fs);
        let ty0 = y + (ROW_H - ns.lh() - 4.0 - vs.lh()) / 2.0;
        cx.c.text_fit(&lift.name, X, ty0, W - rw - chev - 14.0, ns);
        let mut under = vec![lift.muscle.clone(), lift.target.clone()];
        if lift.yours {
            under.push("You set it".into());
        }
        under.retain(|s| !s.is_empty());
        cx.c.text_fit(&upper(&under.join(" · ")), X, ty0 + ns.lh() + 4.0, W - chev - 8.0, vs);
        cx.c.text(&right, X + W - chev, ty0 + (ns.lh() - fs.lh()) / 2.0, fs.right());
        if editable {
            cx.c.icon("chevron-right", X + W - 7.0, y + ROW_H / 2.0, 16.0, t::CAP);
            cx.mark(format!("lift:{}", lift.id), X - 12.0, y, W + 24.0, ROW_H);
            if cx.tap(X - 12.0, y, W + 24.0, ROW_H) {
                l.sheet = Some(Sheet::Lift(lift.slot.clone()));
            }
        }
        y += ROW_H;
    }
    // What was taken out stays one tap from back, for as long as this plan lasts.
    if !day.removed.is_empty() && !day.open {
        y += 22.0;
        cx.c.text(&upper("Taken out"), X, y, ty::lab_m());
        y += ty::lab_m().lh() + 6.0;
        let key = ty::t_s().size_to(14.0);
        let kh = key.lh() + 14.0;
        for (slot, name) in &day.removed {
            let kw = cx.c.measure("Put back", key) + 26.0;
            cx.c.text_fit(name, X, y + (48.0 - ns.lh()) / 2.0, W - kw - 14.0, ns.color(t::MUTED));
            let (_, tapped) = crate::kit::pill(cx, X + W, y + (48.0 - kh) / 2.0, "Put back", key);
            cx.mark(format!("put-back:{slot}"), X + W - kw, y, kw, 48.0);
            if tapped {
                out.cmds.push(Cmd::PlanPutBack(slot.clone()));
            }
            y += 48.0;
        }
    }
    if day.open {
        y += 14.0;
        y += cx.c.para("This workout is open. Its lifts are changed in the workout.", X, y, W, ty::b_m().color(t::MUTED), 2);
    }
    // Leave out, under the day's lifts: no legs or no arms for some days or for good is asked for
    // while looking at the plan (the owner, 2026-12-05, did not find it in Settings ▸ Training).
    // The row is Settings' own shape, and so is its sheet.
    y += 22.0;
    let (ts, ls) = (ns, vs);
    let rh = 12.0 + ts.lh() + 4.0 + ls.lh() + 12.0;
    if cx.pressed(X - 12.0, y, W + 24.0, rh) {
        cx.c.rect(X - 12.0, y, W + 24.0, rh, t::KEY_R, t::WASH);
    }
    cx.c.icon("minus-circle", X + 11.0, y + rh / 2.0, 20.0, t::MUTED);
    cx.c.text("Leave out", X + 40.0, y + 12.0, ts);
    cx.c.text_fit(&upper(&crate::settings::leave_out_words(&d.skips, d.skip_back)), X + 40.0, y + 12.0 + ts.lh() + 4.0, W - 40.0 - 26.0, ls);
    cx.c.icon("chevron-right", X + W - 7.0, y + rh / 2.0, 16.0, t::CAP);
    cx.mark("leave-out", X - 12.0, y, W + 24.0, rh);
    if cx.tap(X - 12.0, y, W + 24.0, rh) {
        let (picked, days) = crate::settings::leave_out_start(&d.skips, d.skip_back, d.today);
        l.sheet = Some(Sheet::LeaveOut(picked, days));
    }
    y += rh;
    y + 40.0
}

/// Settings' Leave out sheet over the day page: the same parts, lengths and Save.
fn leave_out(cx: &mut Ctx, d: &PlanData, l: &mut Local, mut picked: [SkipFor; 3], mut days: u32, bottom: f32, out: &mut Out) {
    let (x, w) = (X - 8.0, W + 16.0);
    let hs = ty::lab_l();
    let h = 22.0 + hs.lh() + 16.0 + crate::settings::leave_out_h() + 10.0 + 70.0 + 24.0;
    let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
    let mut y = top + 22.0;
    cx.c.text(&upper("Leave out"), x + 8.0, y, hs);
    y += hs.lh() + 16.0;
    crate::settings::leave_out_body(cx, x, y, w, &mut picked, &mut days, d.today);
    y += crate::settings::leave_out_h() + 10.0;
    let (kh, save) = crate::kit::light(cx, x, y, w, "Save");
    cx.mark("sheet-save", x, y, w, kh);
    let gone = crate::workout::sheet_out(cx, top);
    if save {
        out.cmds.extend(crate::settings::leave_out_cmds(&d.skips, d.skip_back, d.today, picked, days));
        l.sheet = None;
    } else if gone {
        l.sheet = None;
    } else {
        l.sheet = Some(Sheet::LeaveOut(picked, days));
    }
}

const SHEET_ROW: f32 = 56.0;
/// The most swaps a sheet lists: what fits a phone above the grab bar.
const SWAPS_SHOWN: usize = 9;

/// A square key holding a drawn glyph; dim and deaf when `on` is false. True when tapped.
fn glyph_key(cx: &mut Ctx, x: f32, y: f32, glyph: &'static str, on: bool, mark: &str) -> bool {
    let s = 40.0;
    if on && cx.pressed(x, y, s, s) {
        cx.c.rect(x, y, s, s, t::KEY_R, t::WASH);
    }
    cx.c.outline(x, y, s, s, t::KEY_R, t::HAIR, if on { t::outline().mix(t::CAP, 0.35) } else { t::track() });
    let c = if on { t::INK } else { t::DIM };
    match glyph {
        "minus" => cx.c.rect(x + s / 2.0 - 6.0, y + s / 2.0 - 0.9, 12.0, 1.8, 0.9, c),
        "plus" => {
            cx.c.rect(x + s / 2.0 - 6.0, y + s / 2.0 - 0.9, 12.0, 1.8, 0.9, c);
            cx.c.rect(x + s / 2.0 - 0.9, y + s / 2.0 - 6.0, 1.8, 12.0, 0.9, c);
        }
        g => cx.c.icon(g, x + s / 2.0, y + s / 2.0, 18.0, c),
    }
    cx.mark(mark, x - 4.0, y - 4.0, s + 8.0, s + 8.0);
    on && cx.tap(x - 4.0, y - 4.0, s + 8.0, s + 8.0)
}

/// A sheet row that is one tap: its words over a mono line, a chevron when it leads on.
#[allow(clippy::too_many_arguments)]
fn tap_row(cx: &mut Ctx, x: f32, y: f32, w: f32, words: &str, line: &str, accent: bool, chevron: bool, mark: &str) -> bool {
    let ns = ty::t_m().size_to(16.0).color(if accent { t::accent() } else { t::INK });
    let vs = ty::lab_s();
    if cx.pressed(x, y, w, SHEET_ROW) {
        cx.c.rect(x, y, w, SHEET_ROW, t::KEY_R, t::WASH);
    }
    let ty0 = y + (SHEET_ROW - ns.lh() - 3.0 - vs.lh()) / 2.0;
    cx.c.text_fit(words, x + 8.0, ty0, w - 44.0, ns);
    cx.c.text_fit(&upper(line), x + 8.0, ty0 + ns.lh() + 3.0, w - 44.0, vs);
    if chevron {
        cx.c.icon("chevron-right", x + w - 16.0, y + SHEET_ROW / 2.0, 16.0, t::CAP);
    }
    cx.mark(mark, x, y, w, SHEET_ROW);
    cx.tap(x, y, w, SHEET_ROW)
}

/// The sheet over the page, to the screen's foot at `bottom`.
pub fn sheet(cx: &mut Ctx, d: &PlanData, l: &mut Local, bottom: f32, out: &mut Out) {
    let Some(sh) = l.sheet.clone() else { return };
    let slot = match &sh {
        Sheet::Lift(s) | Sheet::Swap(s) => s.clone(),
        Sheet::LeaveOut(picked, days) => {
            leave_out(cx, d, l, *picked, *days, bottom, out);
            return;
        }
    };
    // The lift left the day (taken out, or the plan was rebuilt): nothing to edit.
    let Some((_, day)) = shown(d, l) else {
        l.sheet = None;
        return;
    };
    let Some(at) = day.lifts.iter().position(|x| x.slot == slot) else {
        l.sheet = None;
        return;
    };
    let lift = &day.lifts[at];
    let (x, w) = (X - 8.0, W + 16.0);
    let hs = ty::lab_l();
    let vs = ty::lab_s();
    match sh {
        Sheet::Lift(_) => {
            let many = day.lifts.len() > 1;
            let back = lift.original.is_some();
            let release = lift.yours && !back;
            let rows = 1 + many as usize + (!lift.swaps.is_empty()) as usize + back as usize + release as usize + many as usize;
            let h = 22.0 + hs.lh() + 4.0 + vs.lh() + 14.0 + SHEET_ROW * rows as f32 + 20.0;
            let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
            let mut y = top + 22.0;
            cx.c.text_fit(&upper(&lift.name), x + 8.0, y, w - 16.0, hs);
            y += hs.lh() + 4.0;
            let under = [format!("{} × {}", lift.sets, lift.reps), lift.target.clone()].into_iter().filter(|s| !s.is_empty()).collect::<Vec<_>>().join(" · ");
            cx.c.text_fit(&upper(&under), x + 8.0, y, w - 16.0, vs);
            y += vs.lh() + 14.0;
            let ns = ty::t_m().size_to(16.0);
            let mid = |y: f32| y + (SHEET_ROW - ns.lh()) / 2.0;
            let key_y = |y: f32| y + (SHEET_ROW - 40.0) / 2.0;

            // Sets: one fewer, the count, one more.
            cx.c.text("Sets", x + 8.0, mid(y), ns);
            let fig = ty::h_s().size_to(22.0).center();
            let kx = x + w - 8.0 - 40.0;
            if glyph_key(cx, kx, key_y(y), "plus", lift.sets < MAX_SLOT_SETS, "sets-more") {
                out.cmds.push(Cmd::PlanSets(slot.clone(), lift.sets + 1));
            }
            cx.c.text(&lift.sets.to_string(), kx - 24.0, y + (SHEET_ROW - fig.lh()) / 2.0, fig);
            if glyph_key(cx, kx - 48.0 - 40.0, key_y(y), "minus", lift.sets > 1, "sets-fewer") {
                out.cmds.push(Cmd::PlanSets(slot.clone(), lift.sets - 1));
            }
            y += SHEET_ROW;

            // Its place in the day.
            if many {
                cx.c.text("Order", x + 8.0, mid(y), ns);
                let place = ty::lab_m().right();
                cx.c.text(&upper(&format!("{} of {}", at + 1, day.lifts.len())), kx - 48.0 - 40.0 - 14.0, y + (SHEET_ROW - place.lh()) / 2.0, place);
                if glyph_key(cx, kx, key_y(y), "arrow-down", at + 1 < day.lifts.len(), "move-down") {
                    out.cmds.push(Cmd::PlanMove(slot.clone(), false));
                }
                if glyph_key(cx, kx - 48.0, key_y(y), "arrow-up", at > 0, "move-up") {
                    out.cmds.push(Cmd::PlanMove(slot.clone(), true));
                }
                y += SHEET_ROW;
            }

            if !lift.swaps.is_empty() {
                let n = lift.swaps.len().min(SWAPS_SHOWN);
                if tap_row(cx, x, y, w, "Swap for another lift", &format!("Every week · {n} to pick from"), false, true, "plan-swap") {
                    l.sheet = Some(Sheet::Swap(slot.clone()));
                }
                y += SHEET_ROW;
            }
            if let Some(o) = &lift.original {
                if tap_row(cx, x, y, w, &format!("Back to {o}"), "The plan's own lift", false, false, "plan-back") {
                    out.cmds.push(Cmd::PlanRestore(slot.clone()));
                    l.sheet = None;
                }
                y += SHEET_ROW;
            }
            if release {
                if tap_row(cx, x, y, w, "Give it back to the coach", "You set it, so the coach leaves it alone", false, false, "plan-release") {
                    out.cmds.push(Cmd::PlanRelease(slot.clone()));
                }
                y += SHEET_ROW;
            }
            if many && tap_row(cx, x, y, w, &format!("Take out of {}", day.name), "Every week. It stays under the day to put back", true, false, "plan-remove") {
                out.removed = Some((slot.clone(), format!("Took {} out of {}", lift.name, day.name)));
                l.sheet = None;
            }
            if crate::workout::sheet_out(cx, top) {
                l.sheet = None;
            }
        }
        Sheet::Swap(_) => {
            let n = lift.swaps.len().min(SWAPS_SHOWN);
            let h = 22.0 + hs.lh() + 4.0 + vs.lh() + 14.0 + SHEET_ROW * n as f32 + 20.0;
            let top = crate::workout::sheet_frame(cx, h, bottom, 1.0);
            let mut y = top + 22.0;
            cx.c.text_fit(&upper(&format!("Swap {}", lift.name)), x + 8.0, y, w - 16.0, hs);
            y += hs.lh() + 4.0;
            cx.c.text_fit(&upper("Every week, from the next workout"), x + 8.0, y, w - 16.0, vs);
            y += vs.lh() + 14.0;
            for s in lift.swaps.iter().take(n) {
                if tap_row(cx, x, y, w, &s.name, &s.note, false, false, &format!("swap-to:{}", s.id)) {
                    out.cmds.push(Cmd::PlanSwap(slot.clone(), s.id.clone()));
                    l.sheet = None;
                }
                y += SHEET_ROW;
            }
            if crate::workout::sheet_out(cx, top) {
                // Back to the lift's own sheet, not off the page's edits.
                l.sheet = Some(Sheet::Lift(slot));
            }
        }
        // Drawn above, before the lift was looked for.
        Sheet::LeaveOut(..) => {}
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_target_reads_as_its_load_and_its_reps() {
        let t = |load, reps, duration_seconds| SetTarget { load, reps, duration_seconds };
        assert_eq!(target_words(&t(Some(Load::Lb(20.0)), Some(10), None), 15.0), "20 lb × 10");
        assert_eq!(target_words(&t(Some(Load::Plates(5.0)), Some(12), None), 15.0), "5 plates × 12");
        assert_eq!(target_words(&t(Some(Load::Plates(1.0)), Some(12), None), 15.0), "1 plate × 12");
        assert_eq!(target_words(&t(Some(Load::Bodyweight), Some(8), None), 15.0), "Bodyweight × 8");
        assert_eq!(target_words(&t(Some(Load::Bodyweight), None, Some(30)), 15.0), "Bodyweight × 30 s");
        assert_eq!(target_words(&t(None, Some(10), None), 15.0), "10");
        assert_eq!(target_words(&t(None, None, None), 15.0), "");
    }

    #[test]
    fn a_day_is_named_by_how_far_off_it_is() {
        let today = jiff::civil::date(2026, 12, 4);
        assert_eq!(when_words(Some(today), today), "Today");
        assert_eq!(when_words(Some(jiff::civil::date(2026, 12, 5)), today), "Tomorrow");
        assert_eq!(when_words(Some(jiff::civil::date(2026, 12, 7)), today), "Mon 7 Dec");
        assert_eq!(when_words(None, today), "");
    }
}
