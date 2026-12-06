//! The log sheet (RS_SPEC 4; Relay design 48, "cardio--cardio-log"; Kotlin `CardioLogSheet`): the
//! day and time, the type (the last three logged, then More), the duration (four quick picks or
//! typed), the distance in miles, the effort, and behind one row the zone, the type's own field
//! (incline, laps, elevation, intervals), the conditions and a note; a rest day takes its reason
//! instead. One commit, in the accent. A logged session opens here to be changed or deleted.

use jiff::civil::Date;
use jiff::tz::TimeZone;
use relay_gym::avex::{CardioInput, PlannedCardio};
use relay_gym::cardio::plan::Structure;
use relay_gym::cardio::{self as rc, CardioEntry, CardioField, CardioType, Condition, Effort, RestReason};

use crate::draw::{Text, WIDTH};
use crate::kit::{self, Ctx};
use crate::theme::{self as t, ty, upper};
use crate::today::{self, CardioData, SHORT};

/// Feet in a metre: elevation is typed in feet and stored in metres (Kotlin's canonical metric).
pub const FT_PER_M: f64 = 3.280_839_895;

/// The quick durations.
pub const DURATIONS: [i32; 4] = [20, 30, 45, 60];

/// The sheet while it is open.
#[derive(Clone, Debug, PartialEq)]
pub struct Sheet {
    /// The session being changed (`None`: a new one).
    pub edit: Option<i64>,
    /// The planned session it is logged against: its uid and its words ("30 min easy").
    pub planned: Option<(String, String)>,
    pub kind: CardioType,
    /// The first chips: the types logged lately (three).
    pub first: Vec<CardioType>,
    /// Every type shows.
    pub more: bool,
    /// Days back from today (0 today; below 0 a session dated ahead, kept on its own day).
    pub day: i64,
    /// Minutes after midnight.
    pub time: i32,
    pub duration: String,
    /// Miles, as typed.
    pub distance: String,
    pub effort: Option<Effort>,
    /// The zone, the type's field, the conditions and the note show.
    pub details: bool,
    pub zone: Option<u8>,
    pub incline: String,
    pub laps: String,
    pub elevation_ft: String,
    pub intervals: String,
    pub conditions: Vec<Condition>,
    pub note: String,
    pub rest_reason: Option<RestReason>,
    /// What is wrong with it, in words.
    pub error: Option<String>,
}

/// The types offered first when nothing was logged yet (the owner's gym has a treadmill).
const FIRST: [CardioType; 3] = [CardioType::Treadmill, CardioType::Walk, CardioType::Cycle];

fn first_types(d: Option<&CardioData>) -> Vec<CardioType> {
    let mut v: Vec<CardioType> = d.map(|d| d.recent_types.iter().filter_map(|k| CardioType::parse(k)).collect()).unwrap_or_default();
    for f in FIRST {
        if v.len() < 3 && !v.contains(&f) {
            v.push(f);
        }
    }
    v.truncate(3);
    v
}

fn local(ms: i64, tz: &TimeZone) -> (Date, i32) {
    let z = jiff::Timestamp::from_millisecond(ms).map(|t| t.to_zoned(tz.clone()));
    match z {
        Ok(z) => (z.date(), z.hour() as i32 * 60 + z.minute() as i32),
        Err(_) => (Date::default(), 0),
    }
}

impl Sheet {
    /// A new session at `now`, against `planned` when given (its minutes and effort filled in).
    pub fn new(d: Option<&CardioData>, planned: Option<&PlannedCardio>, now: i64, tz: &TimeZone) -> Sheet {
        let first = first_types(d);
        let (_, time) = local(now, tz);
        let mut s = Sheet {
            edit: None, planned: None, kind: first[0], first, more: false, day: 0, time: time - time % 5, duration: "30".into(), distance: String::new(),
            effort: Some(Effort::Easy), details: false, zone: None, incline: String::new(), laps: String::new(), elevation_ft: String::new(),
            intervals: String::new(), conditions: Vec::new(), note: String::new(), rest_reason: None, error: None,
        };
        if let Some(p) = planned {
            let r = &p.prescription;
            s.planned = Some((p.uid.clone(), crate::cardio::planned_title(p)));
            s.duration = r.total_minutes().to_string();
            s.effort = Effort::from_code(Some(&r.effort_word));
            if r.structure == Structure::Intervals {
                s.intervals = r.intervals.to_string();
            }
        }
        s
    }

    /// A new session set to `kind` and `minutes` (Cardio's ways in before a first session).
    pub fn idea(d: Option<&CardioData>, kind: CardioType, minutes: i32, now: i64, tz: &TimeZone) -> Sheet {
        let mut s = Sheet::new(d, None, now, tz);
        if !s.first.contains(&kind) {
            s.first.insert(0, kind);
            s.first.truncate(3);
        }
        s.kind = kind;
        s.duration = minutes.to_string();
        s
    }

    /// A logged session, to change.
    pub fn from_entry(e: &CardioEntry, d: Option<&CardioData>, now: i64, tz: &TimeZone) -> Sheet {
        let mut s = Sheet::new(d, None, now, tz);
        let (date, time) = local(e.date, tz);
        let (today, _) = local(now, tz);
        s.edit = Some(e.id);
        s.kind = e.kind();
        // A session dated after today keeps its day: Today would move it on Save.
        s.day = (today - date).get_days() as i64;
        s.time = time;
        s.duration = e.duration_min.to_string();
        s.distance = e.distance_km.filter(|k| *k > 0.0).map(rc::distance_input).unwrap_or_default();
        s.effort = Effort::from_code(e.effort.as_deref());
        s.zone = e.hr_zone.as_deref().and_then(|z| z.parse().ok());
        s.incline = e.incline_pct.map(relay_gym::units::trim_decimal).unwrap_or_default();
        s.laps = e.laps.map(|n| n.to_string()).unwrap_or_default();
        s.elevation_ft = e.elevation_m.map(|m| format!("{}", (m * FT_PER_M).round() as i64)).unwrap_or_default();
        s.intervals = e.interval_count.map(|n| n.to_string()).unwrap_or_default();
        s.conditions = Condition::decode(e.conditions.as_deref());
        s.note = e.note.clone().unwrap_or_default();
        s.rest_reason = RestReason::from_code(e.rest_reason.as_deref());
        s.planned = e.planned_uid.clone().map(|u| (u, String::new()));
        s.details = s.zone.is_some() || !s.note.is_empty() || !s.conditions.is_empty()
            || !(s.incline.is_empty() && s.laps.is_empty() && s.elevation_ft.is_empty() && s.intervals.is_empty());
        s
    }

    /// What the store is sent, or what is wrong in words. Miles typed become kilometres here.
    pub fn input(&self, today: Date, tz: &TimeZone) -> Result<CardioInput, String> {
        let date = today.checked_sub(jiff::Span::new().days(self.day)).unwrap_or(today);
        let at = crate::seed::at(date, jiff::civil::Time::new((self.time / 60) as i8, (self.time % 60) as i8, 0, 0).unwrap_or_default(), tz);
        let num = |s: &str, what: &str| -> Result<Option<f64>, String> {
            let s = s.trim();
            if s.is_empty() { return Ok(None); }
            s.parse::<f64>().ok().filter(|v| v.is_finite() && *v >= 0.0).map(Some).ok_or_else(|| format!("{what} is a number."))
        };
        let rest = self.kind.is_rest();
        let duration = if rest { 0 } else {
            match self.duration.trim().parse::<i32>() {
                Ok(m) if (1..=1440).contains(&m) => m,
                _ => return Err("Type the minutes: 1 to 1,440.".into()),
            }
        };
        let distance_km = if rest || !self.kind.has_distance() || self.distance.trim().is_empty() { None } else {
            Some(rc::parse_miles(&self.distance).ok_or("The distance is miles, like 2.9.")?)
        };
        let fields = self.kind.fields();
        Ok(CardioInput {
            date: at,
            kind: self.kind.code().into(),
            duration_min: duration,
            distance_km,
            effort: (!rest).then(|| self.effort.map(|e| e.code().to_string())).flatten(),
            rest_reason: rest.then(|| self.rest_reason.map(|r| r.code().to_string())).flatten(),
            note: Some(self.note.trim().to_string()).filter(|n| !n.is_empty()),
            interval_count: if self.kind.is_hiit() { num(&self.intervals, "Intervals")?.map(|v| v.round() as i32) } else { None },
            hr_zone: (!rest).then(|| self.zone.map(|z| z.to_string())).flatten(),
            incline_pct: if fields.contains(&CardioField::Incline) { num(&self.incline, "The incline")? } else { None },
            laps: if fields.contains(&CardioField::Laps) { num(&self.laps, "Laps")?.map(|v| v.round() as i32) } else { None },
            elevation_m: if fields.contains(&CardioField::Elevation) { num(&self.elevation_ft, "Elevation")?.map(|f| f / FT_PER_M) } else { None },
            conditions: Condition::encode(&self.conditions),
            planned_uid: self.planned.as_ref().map(|p| p.0.clone()),
        })
    }

    /// The commit's words: "Save treadmill", "Save changes".
    pub fn commit_words(&self) -> String {
        if self.edit.is_some() { "Save changes".into() } else if self.kind.is_rest() { "Save rest day".into() } else { format!("Save {}", self.kind.name().to_lowercase()) }
    }

    /// The details row's words, for the type in hand: "Zone, incline, conditions, note".
    pub fn details_words(&self) -> String {
        let field = match self.kind.fields().first() {
            Some(CardioField::Incline) => Some("incline"),
            Some(CardioField::Laps) => Some("laps"),
            Some(CardioField::Elevation) => Some("elevation"),
            None if self.kind.is_hiit() => Some("intervals"),
            None => None,
        };
        // A rest day has no zone to set: its row names only what it shows.
        if self.kind.is_rest() {
            return "Conditions, note".into();
        }
        let mut v = vec!["Zone"];
        v.extend(field);
        v.extend(["conditions", "note"]);
        v.join(", ")
    }

    /// The field a focused id edits.
    fn slot(&mut self, id: &str) -> Option<&mut String> {
        match id {
            "c-duration" => Some(&mut self.duration),
            "c-distance" => Some(&mut self.distance),
            "c-field" => Some(match (self.kind.fields().first(), self.kind.is_hiit()) {
                (Some(CardioField::Incline), _) => &mut self.incline,
                (Some(CardioField::Laps), _) => &mut self.laps,
                (Some(CardioField::Elevation), _) => &mut self.elevation_ft,
                _ => &mut self.intervals,
            }),
            "c-note" => Some(&mut self.note),
            _ => None,
        }
    }
}

/// The day chip's words: "Today", "Yesterday", "Tomorrow", "Mon 30".
pub fn day_words(day: i64, today: Date) -> String {
    match day {
        0 => "Today".into(),
        1 => "Yesterday".into(),
        -1 => "Tomorrow".into(),
        n => {
            let d = today.checked_sub(jiff::Span::new().days(n)).unwrap_or(today);
            format!("{} {}", SHORT[today::weekday(d)], d.day())
        }
    }
}

/// "6:30 pm".
pub fn time_words(m: i32) -> String {
    let (h, mm) = (m / 60, m % 60);
    let h12 = if h % 12 == 0 { 12 } else { h % 12 };
    format!("{h12}:{mm:02} {}", if h < 12 { "am" } else { "pm" })
}

/// What the sheet asked for.
#[derive(Clone, Debug, PartialEq)]
pub enum Act {
    Save,
    Delete(i64),
    Close,
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;
const CHIP_H: f32 = 36.0;
const FIELD_H: f32 = 40.0;

fn chip_style() -> Text { ty::t_m().size_to(15.0).color(t::MUTED) }

fn chip_w(cx: &mut Ctx, words: &str) -> f32 { cx.c.measure(words, chip_style()) + 26.0 }

/// A chip: outlined, the one chosen lifted with an ink edge (the sheet's red is its Save key).
/// Returns its width and tap.
fn chip(cx: &mut Ctx, x: f32, y: f32, words: &str, on: bool, mark: &str) -> (f32, bool) {
    let w = chip_w(cx, words);
    if on {
        cx.c.rect(x, y, w, CHIP_H, t::KEY_R, t::tile2());
        cx.c.outline(x, y, w, CHIP_H, t::KEY_R, 1.5, t::INK);
    } else {
        cx.c.outline(x, y, w, CHIP_H, t::KEY_R, t::HAIR, t::outline().mix(t::CAP, 0.35));
    }
    if cx.pressed(x, y, w, CHIP_H) {
        cx.c.rect(x, y, w, CHIP_H, t::KEY_R, t::WASH);
    }
    let s = chip_style().color(if on { t::INK } else { t::MUTED });
    cx.c.text(words, x + 13.0, y + (CHIP_H - s.lh()) / 2.0, s);
    cx.mark(mark, x, y, w, CHIP_H);
    (w, cx.tap(x, y - 4.0, w, CHIP_H + 8.0))
}

/// Chips in rows, wrapping at the sheet's width: how many rows these words take.
fn rows(cx: &mut Ctx, words: &[String]) -> usize {
    let mut x = 0.0;
    let mut n = 1;
    for w in words {
        let cw = chip_w(cx, w);
        if x > 0.0 && x + cw > W {
            n += 1;
            x = 0.0;
        }
        x += cw + 10.0;
    }
    n
}

/// Draw chips from `y`, wrapping; returns the bottom and the index tapped.
fn chips(cx: &mut Ctx, y: f32, words: &[String], on: &[bool], mark: &str) -> (f32, Option<usize>) {
    let (mut x, mut yy) = (X, y);
    let mut hit = None;
    for (i, w) in words.iter().enumerate() {
        let cw = chip_w(cx, w);
        if x > X && x + cw > X + W {
            x = X;
            yy += CHIP_H + 10.0;
        }
        let (_, tap) = chip(cx, x, yy, w, on[i], &format!("{mark}:{}", w.to_lowercase()));
        if tap {
            hit = Some(i);
        }
        x += cw + 10.0;
    }
    (yy + CHIP_H, hit)
}

fn label() -> Text { ty::lab_m().size_to(12.0) }

/// A text field with its unit at the right edge. Edited in place while it has the keyboard.
fn field(cx: &mut Ctx, s: &mut Sheet, id: &str, r: [f32; 4], unit: &str, hint: &str, kb: kit::Kb) {
    let editing = cx.focus.is(id);
    if editing && let Some(v) = s.slot(id) {
        *v = cx.focus.text.clone();
    }
    let value = s.slot(id).cloned().unwrap_or_default();
    cx.c.outline(r[0], r[1], r[2], r[3], t::KEY_R, t::HAIR, if editing { t::accent() } else { t::outline().mix(t::CAP, 0.35) });
    let vs = ty::b_l().size_to(17.0);
    let ty0 = r[1] + (r[3] - vs.lh()) / 2.0;
    let uw = if unit.is_empty() { 0.0 } else { cx.c.measure(&upper(unit), ty::lab_m()) + 12.0 };
    if value.is_empty() && !editing {
        cx.c.text_fit(hint, r[0] + 14.0, ty0, r[2] - 28.0 - uw, vs.color(t::DIM));
    } else {
        cx.c.text_fit(&value, r[0] + 14.0, ty0, r[2] - 28.0 - uw, vs);
    }
    if editing {
        kit::caret(cx, &value, r[0] + 14.0, ty0, vs.lh(), vs);
    }
    if !unit.is_empty() {
        let us = ty::lab_m();
        cx.c.text(&upper(unit), r[0] + r[2] - 14.0, r[1] + (r[3] - us.lh()) / 2.0, us.right());
    }
    cx.mark(id, r[0], r[1], r[2], r[3]);
    kit::field(cx, id, r, &value, kb);
    if cx.focus.entered(id) {
        cx.focus.blur();
    }
}

/// The sheet's height for what it shows.
fn height(cx: &mut Ctx, s: &Sheet) -> f32 {
    let title = ty::h_l().size_to(34.0);
    let mut h = 28.0 + title.lh() + 4.0 + label().lh() + 12.0 + CHIP_H + 20.0;
    h += label().lh() + 9.0 + rows(cx, &type_words(s)) as f32 * (CHIP_H + 10.0) - 10.0 + 18.0;
    if s.kind.is_rest() {
        h += label().lh() + 9.0 + CHIP_H + 18.0;
    } else {
        h += 30.0 + 12.0 + CHIP_H + 18.0; // duration
        if s.kind.has_distance() {
            h += FIELD_H + 14.0;
        }
        h += label().lh() + 10.0 + CHIP_H + 18.0; // effort
    }
    h += 24.0 + 14.0; // the details row
    if s.details {
        if !s.kind.is_rest() {
            h += CHIP_H + 12.0;
        }
        if detail_field(s).is_some() {
            h += FIELD_H + 12.0;
        }
        h += CHIP_H + 12.0 + FIELD_H + 16.0;
    }
    h += 52.0 + 42.0;
    if s.error.is_some() {
        h += 26.0;
    }
    if s.edit.is_some() {
        h += 44.0;
    }
    h
}

fn type_words(s: &Sheet) -> Vec<String> {
    if s.more {
        CardioType::ALL.iter().map(|t| t.name().to_string()).collect()
    } else {
        // A type from More takes the third place, so the row stays one row.
        let mut first = s.first.clone();
        if !first.contains(&s.kind) {
            first.truncate(2);
            first.push(s.kind);
        }
        let mut v: Vec<String> = first.iter().map(|t| t.name().to_string()).collect();
        v.push("More".into());
        v
    }
}

/// The type's own field: (label, unit, hint).
fn detail_field(s: &Sheet) -> Option<(&'static str, &'static str, &'static str)> {
    match s.kind.fields().first() {
        Some(CardioField::Incline) => Some(("Incline", "%", "Incline")),
        Some(CardioField::Laps) => Some(("Laps", "", "Lengths of the pool")),
        Some(CardioField::Elevation) => Some(("Elevation", "ft", "Elevation gain")),
        None if s.kind.is_hiit() => Some(("Intervals", "", "How many intervals")),
        None => None,
    }
}

/// The sheet, from `foot` up. Returns what was asked.
pub fn sheet(cx: &mut Ctx, s: &mut Sheet, today: Date, foot: f32) -> Option<Act> {
    let mut act = None;
    let h = height(cx, s);
    let top = crate::workout::sheet_frame(cx, h, foot, 1.0);
    cx.c.rect(WIDTH / 2.0 - 18.0, top + 10.0, 36.0, 4.0, 2.0, t::outline());
    let mut y = top + 28.0;
    let title = ty::h_l().size_to(34.0);
    let words = if s.edit.is_some() { format!("Edit {}", s.kind.name().to_lowercase()) } else { "Log cardio".into() };
    cx.c.text(&words, X, y, title);
    y += title.lh() + 4.0;
    let sub = match &s.planned {
        Some((_, w)) if !w.is_empty() => format!("Planned · {w}"),
        Some(_) => "Logged against the plan".into(),
        None if s.edit.is_some() => "Change it, or delete it".into(),
        None => String::new(),
    };
    if sub.is_empty() {
        y += 8.0;
    } else {
        cx.c.text(&upper(&sub), X, y, label());
        y += label().lh() + 12.0;
    }
    // The day and the time: a tap steps the day back a day (a week at most), the time back half an hour.
    let (dw, dt) = chip(cx, X, y, &day_words(s.day, today), false, "c-day");
    if dt {
        s.day = (s.day + 1) % 7;
    }
    let (_, tt) = chip(cx, X + dw + 10.0, y, &time_words(s.time), false, "c-time");
    if tt {
        s.time = (s.time - 30).rem_euclid(24 * 60);
    }
    y += CHIP_H + 20.0;
    // The type.
    cx.c.text(&upper("Activity"), X, y, label());
    y += label().lh() + 9.0;
    let words = type_words(s);
    let on: Vec<bool> = words.iter().map(|w| w == s.kind.name()).collect();
    let (b, hit) = chips(cx, y, &words, &on, "c-type");
    if let Some(i) = hit {
        if words[i] == "More" {
            s.more = true;
            s.details = false;
        } else if let Some(k) = CardioType::ALL.into_iter().find(|t| t.name() == words[i]) {
            s.kind = k;
            s.more = false;
        }
        s.error = None;
    }
    y = b + 18.0;
    if s.kind.is_rest() {
        cx.c.text(&upper("Why"), X, y, label());
        y += label().lh() + 9.0;
        let words: Vec<String> = RestReason::ALL.iter().map(|r| r.name().to_string()).collect();
        let on: Vec<bool> = RestReason::ALL.iter().map(|r| s.rest_reason == Some(*r)).collect();
        let (b, hit) = chips(cx, y, &words, &on, "c-reason");
        if let Some(i) = hit {
            s.rest_reason = (s.rest_reason != Some(RestReason::ALL[i])).then_some(RestReason::ALL[i]);
        }
        y = b + 18.0;
    } else {
        // The duration: its figure at the right is the field.
        let fig = ty::display().size_to(40.0);
        let ls = label();
        cx.c.text(&upper("Duration"), X, y + 30.0 - ls.lh(), ls);
        let editing = cx.focus.is("c-duration");
        if editing {
            s.duration = cx.focus.text.clone();
        }
        let unit = ty::b_l().size_to(17.0).color(t::MUTED);
        let uw = cx.c.measure(" min", unit);
        let shown = if s.duration.is_empty() && !editing { "—".to_string() } else { s.duration.clone() };
        let fw = cx.c.measure(&shown, fig);
        let fx = X + W - uw - fw;
        let fy = y + 30.0 - cx.c.baseline(fig) - 2.0;
        cx.c.text(&shown, fx, fy, fig.color(if editing { t::accent() } else { t::INK }));
        cx.c.text(" min", X + W - uw, fy + cx.c.baseline(fig) - cx.c.baseline(unit), unit);
        if editing {
            kit::caret(cx, &s.duration.clone(), fx, fy, fig.lh(), fig);
        }
        let fr = [fx - 12.0, fy, fw + uw + 12.0, fig.lh()];
        cx.mark("c-duration", fr[0], fr[1], fr[2], fr[3]);
        kit::field(cx, "c-duration", fr, &s.duration.clone(), kit::Kb::Number);
        if cx.focus.entered("c-duration") {
            cx.focus.blur();
        }
        y += 30.0 + 12.0;
        let words: Vec<String> = DURATIONS.iter().map(|m| m.to_string()).collect();
        let cur = s.duration.trim().parse::<i32>().ok();
        let on: Vec<bool> = DURATIONS.iter().map(|m| Some(*m) == cur).collect();
        let (b, hit) = chips(cx, y, &words, &on, "c-min");
        if let Some(i) = hit {
            s.duration = DURATIONS[i].to_string();
            cx.focus.blur();
        }
        y = b + 18.0;
        if s.kind.has_distance() {
            let fw = 132.0;
            cx.c.text(&upper("Distance"), X, y + (FIELD_H - ls.lh()) / 2.0, ls);
            field(cx, s, "c-distance", [X + W - fw, y, fw, FIELD_H], "mi", "Miles", kit::Kb::Text);
            y += FIELD_H + 14.0;
        }
        cx.c.text(&upper("Effort"), X, y, ls);
        y += ls.lh() + 10.0;
        let words: Vec<String> = Effort::ALL.iter().map(|e| e.name().to_string()).collect();
        let on: Vec<bool> = Effort::ALL.iter().map(|e| s.effort == Some(*e)).collect();
        let (b, hit) = chips(cx, y, &words, &on, "c-effort");
        if let Some(i) = hit {
            s.effort = Some(Effort::ALL[i]);
        }
        y = b + 18.0;
    }
    // Zone, the type's field, the conditions and the note, behind one row.
    let ds = ty::b_l().size_to(16.0).color(t::MUTED);
    cx.c.text_fit(&s.details_words(), X, y, W - 30.0, ds);
    cx.c.icon(if s.details { "chevron-up" } else { "chevron-down" }, X + W - 10.0, y + ds.lh() / 2.0, 18.0, t::MUTED);
    cx.mark("c-details", X, y - 10.0, W, ds.lh() + 20.0);
    if cx.tap(X - t::PAD, y - 10.0, W + 2.0 * t::PAD, ds.lh() + 20.0) {
        s.details = !s.details;
        if s.details {
            s.more = false;
        }
    }
    y += 24.0 + 14.0;
    if let Some(rv) = kit::reveal(cx, "c-details", s.details, y) {
        let ls = label();
        if !s.kind.is_rest() {
            cx.c.text(&upper("Zone"), X, y + (CHIP_H - ls.lh()) / 2.0, ls);
            let mut x = X + 64.0;
            for z in 1..=5u8 {
                let (w, tap) = chip(cx, x, y, &z.to_string(), s.zone == Some(z), &format!("c-zone:{z}"));
                if tap {
                    s.zone = (s.zone != Some(z)).then_some(z);
                }
                x += w + 8.0;
            }
            y += CHIP_H + 12.0;
        }
        if let Some((name, unit, hint)) = detail_field(s) {
            cx.c.text(&upper(name), X, y + (FIELD_H - ls.lh()) / 2.0, ls);
            let kb = if name == "Laps" || name == "Intervals" { kit::Kb::Number } else { kit::Kb::Text };
            field(cx, s, "c-field", [X + W - 160.0, y, 160.0, FIELD_H], unit, hint, kb);
            y += FIELD_H + 12.0;
        }
        let mut x = X;
        for c in Condition::ALL {
            let on = s.conditions.contains(&c);
            let (w, tap) = chip(cx, x, y, c.name(), on, &format!("c-cond:{}", c.code()));
            if tap {
                if on { s.conditions.retain(|x| *x != c) } else { s.conditions.push(c) }
            }
            x += w + 8.0;
        }
        y += CHIP_H + 12.0;
        field(cx, s, "c-note", [X, y, W, FIELD_H], "", "A note", kit::Kb::Prose);
        y += FIELD_H + 16.0;
        y = kit::reveal_end(cx, rv, y);
    }
    if let Some(e) = &s.error {
        cx.c.text_fit(e, X, y, W, ty::b_m().size_to(14.0).color(t::accent()));
        y += 26.0;
    }
    // The one commit, in the accent.
    let bh = 52.0;
    let ks = ty::t_m().size_to(17.0).semi().center();
    cx.c.rect(X, y, W, bh, t::KEY_R, if cx.pressed(X, y, W, bh) { t::accent().mix(t::ground(), 0.15) } else { t::accent() });
    cx.c.text(&s.commit_words(), X + W / 2.0, y + (bh - ks.lh()) / 2.0, ks.color(t::on_accent()));
    cx.mark("c-save", X, y, W, bh);
    if cx.tap(X, y, W, bh) {
        act = Some(Act::Save);
    }
    y += bh;
    if let Some(id) = s.edit {
        y += 6.0;
        let (_, del) = kit::quiet(cx, X, y + 8.0, W, "Delete", ty::t_m().color(t::MUTED));
        cx.mark("c-delete", X, y, W, 36.0);
        if del {
            act = Some(Act::Delete(id));
        }
    }
    if act.is_none() && crate::workout::sheet_out(cx, top) {
        act = Some(Act::Close);
    }
    cx.ui.layer = crate::ui::layer::CONTENT;
    act
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_sheet_words() {
        assert_eq!([time_words(18 * 60 + 30), time_words(0), time_words(12 * 60 + 5)], ["6:30 pm", "12:00 am", "12:05 pm"]);
        let today = Date::new(2026, 12, 2).unwrap();
        assert_eq!([day_words(0, today), day_words(1, today), day_words(2, today)], ["Today", "Yesterday", "Mon 30"]);
        assert_eq!([day_words(-1, today), day_words(-3, today)], ["Tomorrow", "Sat 5"], "a session dated ahead keeps its day");
    }

    #[test]
    fn a_session_dated_ahead_keeps_its_day_through_a_save() {
        let tz = TimeZone::UTC;
        let today = Date::new(2026, 12, 2).unwrap();
        let now = crate::seed::at(today, jiff::civil::Time::new(12, 0, 0, 0).unwrap(), &tz);
        let ahead = Date::new(2026, 12, 5).unwrap();
        let e = CardioEntry { id: 1, date: crate::seed::at(ahead, jiff::civil::Time::new(9, 0, 0, 0).unwrap(), &tz), kind: "walk".into(), duration_min: 30, ..Default::default() };
        let s = Sheet::from_entry(&e, None, now, &tz);
        assert_eq!(s.day, -3);
        assert_eq!(s.input(today, &tz).unwrap().date, e.date);
    }

    #[test]
    fn a_rest_days_details_row_names_no_zone() {
        let mut s = Sheet::from_entry(&CardioEntry { kind: "walk".into(), duration_min: 30, ..Default::default() }, None, 0, &TimeZone::UTC);
        assert!(s.details_words().starts_with("Zone"));
        s.kind = CardioType::ALL.into_iter().find(|k| k.is_rest()).unwrap();
        assert_eq!(s.details_words(), "Conditions, note");
    }
}
