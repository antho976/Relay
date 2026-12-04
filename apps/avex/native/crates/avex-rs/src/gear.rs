//! The Gear page (RS_SPEC 2; Relay design 48, "profile--gear"): the pairs owned, a pair added by
//! hand, the stack with its plate weight and how many plates it holds, and the coach's advice with
//! each lift's reading, "Bought them" and "Not now". Opened from the advice row on Train; it will
//! hang off Profile too. Every write goes through the store (`add_dumbbells`, `set_stack_plates`,
//! `gear_bought`, `quiet_gear_advice`).

use crate::draw::WIDTH;
use crate::kit::{self, Ctx};
use crate::open;
use crate::store::Cmd;
use crate::theme::{self as t, ty, upper};
use crate::today::{CoachData, MONTHS, date_of};
use relay_gym::units::trim_decimal;

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    /// Opened from the Coach page (Back returns there) rather than Train.
    pub from_coach: bool,
    /// A typed value the store would not take, in words.
    pub error: Option<String>,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub cmds: Vec<Cmd>,
    /// "When to buy heavier" was tapped: the lesson to open.
    pub lesson: Option<String>,
}

/// The advice's lesson, "When to buy heavier", as a link in the accent. Returns its height.
fn lesson_link(cx: &mut Ctx, y: f32, out: &mut Out) -> f32 {
    let Some(l) = relay_gym::academy::lesson(relay_gym::academy::GEAR_BUY) else { return 0.0 };
    let ls = ty::lab_m().size_to(12.0).color(t::accent());
    let w = crate::academy::link(cx.c, l.title, X, y, W, ls, false);
    cx.mark("lesson:buy-heavier", X, y - 12.0, w, ls.lh() + 24.0);
    if cx.tap(X, y - 12.0, w, ls.lh() + 24.0) {
        out.lesson = Some(l.id.to_string());
    }
    ls.lh()
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// "Pair" and "Plates" fields' ids.
pub const PAIR_FIELD: &str = "pair";
pub const PLATES_FIELD: &str = "plates";

/// Draw the page; returns its height.
pub fn page(cx: &mut Ctx, d: &CoachData, l: &mut Local, tz: &jiff::tz::TimeZone, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 30.0;
    let ts = open::ty::title();
    cx.c.text("Gear", X, y, ts);
    y += ts.lh() + 8.0;
    let lab = ty::lab_m();
    cx.c.text(&upper("The coach only asks for what is here"), X, y, lab);
    y += lab.lh() + 34.0;

    // The pairs, and one more by hand.
    let hl = ty::lab_l();
    cx.c.text(&upper("Dumbbells"), X, y, hl);
    cx.c.text(&upper("Pairs"), X + W, y + (hl.lh() - lab.lh()) / 2.0, lab.right());
    y += hl.lh() + 16.0;
    let (tw, th, gap) = ((W - 2.0 * 10.0) / 3.0, 66.0, 10.0);
    let pairs = d.gear.dumbbells();
    let fs = ty::h_s().size_to(24.0);
    let n = pairs.len() + 1;
    for i in 0..n {
        let (cxi, row) = (i % 3, i / 3);
        let tx = X + cxi as f32 * (tw + gap);
        let ty0 = y + row as f32 * (th + gap);
        if i < pairs.len() {
            cx.c.rect(tx, ty0, tw, th, 14.0, t::tile());
            let w = cx.c.text(&trim_decimal(pairs[i]), tx + 16.0, ty0 + 12.0, fs);
            let us = ty::b_m().size_to(14.0).color(t::MUTED);
            cx.c.text("lb", tx + 16.0 + w + 4.0, ty0 + 12.0 + cx.c.baseline(fs) - cx.c.baseline(us), us);
            cx.c.text(&upper("Pair"), tx + 16.0, ty0 + 12.0 + fs.lh() + 2.0, lab);
        } else {
            // The dashed tile, or its field while a weight is typed.
            let editing = cx.focus.is(PAIR_FIELD);
            let edge = if editing { t::accent() } else { t::outline().mix(t::CAP, 0.3) };
            dashed_box(cx, tx, ty0, tw, th, edge);
            if editing {
                let text = cx.focus.text.clone();
                let w = cx.c.text(&text, tx + 16.0, ty0 + 12.0, fs);
                kit::caret(cx, "", tx + 16.0 + w, ty0 + 12.0, fs.lh(), fs);
                cx.c.text(&upper("lb, then Enter"), tx + 16.0, ty0 + 12.0 + fs.lh() + 2.0, lab);
            } else {
                let (px, py) = (tx + 16.0 + 7.0, ty0 + 22.0);
                cx.c.rect(px - 7.0, py - 0.75, 14.0, 1.5, 0.5, t::INK);
                cx.c.rect(px - 0.75, py - 7.0, 1.5, 14.0, 0.5, t::INK);
                cx.c.text(&upper("Add a pair"), tx + 16.0, ty0 + 38.0, lab.color(t::MUTED));
            }
            cx.mark("add-pair", tx, ty0, tw, th);
            kit::field(cx, PAIR_FIELD, [tx, ty0, tw, th], "", kit::Kb::Text);
            if cx.focus.entered(PAIR_FIELD) {
                match cx.focus.text.trim().parse::<f64>() {
                    Ok(lb) if lb > 0.0 && lb <= 200.0 => {
                        out.cmds.push(Cmd::AddPair(lb));
                        l.error = None;
                    }
                    _ => l.error = Some("A pair's weight is a number of pounds, 1 to 200.".into()),
                }
                cx.focus.blur();
            }
        }
    }
    y += (n.div_ceil(3)) as f32 * (th + gap) - gap + 30.0;

    // The machine.
    cx.c.text(&upper("Machine · MWM-989"), X, y, hl);
    y += hl.lh() + 12.0;
    let rs = ty::t_m().size_to(17.0);
    let row_h = 36.0;
    let plate = trim_decimal(d.gear.plate_lb);
    let editing = cx.focus.is(PLATES_FIELD);
    let stack = match (editing, d.gear.stack_plates) {
        (true, _) => format!("{} plates of {plate} lb", if cx.focus.text.is_empty() { "_" } else { cx.focus.text.as_str() }),
        (false, Some(n)) => format!("{n} plates of {plate} lb"),
        (false, None) => format!("{plate} lb plates · how many?"),
    };
    let rows: [(&str, String); 3] = [("Stack", stack), ("Bench", "Flat".into()), ("Pulleys", "High and low".into())];
    for (i, (name, value)) in rows.iter().enumerate() {
        cx.c.text(name, X, y + (row_h - rs.lh()) / 2.0, rs);
        let vs = ty::lab_m().size_to(12.0).right().color(if i == 0 && editing { t::accent() } else { t::MUTED });
        cx.c.text(&upper(value), X + W, y + (row_h - vs.lh()) / 2.0, vs);
        if i == 0 {
            cx.mark("stack", X, y, W, row_h);
            let now = d.gear.stack_plates.map(|n| n.to_string()).unwrap_or_default();
            kit::field(cx, PLATES_FIELD, [X, y, W, row_h], &now, kit::Kb::Number);
            if cx.focus.entered(PLATES_FIELD) {
                let t = cx.focus.text.trim().to_string();
                match t.parse::<u32>() {
                    _ if t.is_empty() => out.cmds.push(Cmd::StackPlates(None)),
                    Ok(n) if (1..=40).contains(&n) => {
                        out.cmds.push(Cmd::StackPlates(Some(n)));
                        l.error = None;
                    }
                    _ => l.error = Some("The stack holds 1 to 40 plates.".into()),
                }
                cx.focus.blur();
            }
        }
        y += row_h;
    }
    if let Some(e) = &l.error {
        y += cx.c.para(e, X, y, W, ty::b_m().color(t::accent()), 2) + 8.0;
    }
    y += 30.0;

    // The advice.
    let from_pass = d.advice_change.is_some();
    cx.c.text(&upper("Advice"), X, y, hl);
    let right = if from_pass { "From Monday's pass" } else { "Read today" };
    if d.advice.is_some() {
        cx.c.text(&upper(right), X + W, y + (hl.lh() - lab.lh()) / 2.0, lab.right().color(if from_pass { t::accent() } else { t::CAP }));
    }
    y += hl.lh() + 16.0;
    let Some(a) = &d.advice else {
        let words = match d.quiet_until {
            Some(q) => {
                let at = date_of(q, tz);
                format!("You said not now. The coach looks again on {} {}.", at.day(), MONTHS[at.month() as usize - 1])
            }
            None => "None. Every lift still has room at the weights you own.".into(),
        };
        y += cx.c.para(&words, X, y, W, ty::b_m().size_to(15.0).color(t::MUTED), 3) + 16.0;
        y += lesson_link(cx, y, out);
        return y + 40.0;
    };
    let (head, line) = crate::coach::advice_words(a);
    y += cx.c.para(&head, X, y, W, ty::h_l().size_to(34.0), 2) + 10.0;
    if !line.is_empty() {
        y += cx.c.para(&line, X, y, W, ty::b_m().size_to(15.0).color(t::MUTED), 3) + 18.0;
    }
    let size = a.size_lb.map(trim_decimal);
    // At most four lifts as rows; the rest by name (no long run of alike rows).
    let shown = a.lifts.len().min(if a.lifts.len() > 4 { 3 } else { 4 });
    for (name, at, reps, pred) in a.lifts.iter().take(shown) {
        let y0 = y;
        let ns = ty::t_m().size_to(16.0);
        cx.c.text_fit(name, X, y0, W * 0.6, ns);
        let at_words = if a.size_lb.is_some() { format!("{} lb", trim_decimal(*at)) } else { format!("{} plates", trim_decimal(*at / d.gear.plate_lb)) };
        cx.c.text(&upper(&format!("{at_words} · could do {reps}")), X, y0 + ns.lh() + 2.0, lab);
        if let (Some(p), Some(sz)) = (pred, &size) {
            let ats = upper(&format!("at {sz}"));
            let aw = cx.c.measure(&ats, lab);
            cx.c.text(&ats, X + W, y0 + 12.0, lab.right());
            let ps = ty::h_s().size_to(22.0).right();
            cx.c.text(&format!("{p} reps"), X + W - aw - 14.0, y0 + 4.0, ps);
        }
        y += ns.lh() + 2.0 + lab.lh() + 16.0;
    }
    if a.lifts.len() > shown {
        let rest: Vec<&str> = a.lifts[shown..].iter().map(|l| l.0.as_str()).collect();
        y += cx.c.para(&format!("And {} more: {}.", rest.len(), rest.join(", ")), X, y, W, ty::b_m().size_to(14.0).color(t::MUTED), 3) + 12.0;
    }
    if !a.unchanged.is_empty() {
        let names = a.unchanged.join(", ");
        y += cx.c.para(&format!("{names} would not change."), X, y, W, ty::b_m().size_to(14.0).color(t::MUTED), 3) + 16.0;
    }
    y += lesson_link(cx, y, out) + 20.0;
    // Bought them (when there is a pair to buy) and Not now.
    let nw = 140.0;
    if let Some(lb) = a.size_lb {
        let (kh, tapped) = kit::light(cx, X, y, W - nw - 14.0, "Bought them");
        cx.mark("bought", X, y, W - nw - 14.0, kh);
        if tapped {
            out.cmds.push(Cmd::GearBought(d.advice_change, Some(lb)));
        }
    }
    let (kh, tapped) = kit::outlined(cx, X + W - nw, y, nw, "Not now");
    cx.mark("not-now", X + W - nw, y, nw, kh);
    if tapped {
        out.cmds.push(Cmd::GearNotNow);
    }
    y + kh + 40.0
}

/// A tile's dashed edge.
fn dashed_box(cx: &mut Ctx, x: f32, y: f32, w: f32, h: f32, c: crate::draw::Rgba) {
    let r = 14.0;
    cx.c.dashed(x + r, y, x + w - r, y, 5.0, 4.0, 1.0, c);
    cx.c.dashed(x + r, y + h, x + w - r, y + h, 5.0, 4.0, 1.0, c);
    cx.c.dashed(x, y + r, x, y + h - r, 5.0, 4.0, 1.0, c);
    cx.c.dashed(x + w, y + r, x + w, y + h - r, 5.0, 4.0, 1.0, c);
}
