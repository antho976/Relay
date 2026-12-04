//! Loads as Avex reads, prints and counts them, in pounds only (Avex RS has no kg or stones).
//!
//! Ported from `domain/parser/WeightParser.kt` (what a typed weight means), `domain/units/
//! WeightFormatter.kt` and `DecimalInput.kt` (the pound forms only), `ui/gym/train/components/
//! SetRow.kt` (`formatPlateCount` and the set row's texts), `ExerciseCardComponents.kt`
//! (`upNextDeltaLabel`), `domain/adapt/ProgressionAdvisor.kt` (`inputTextFor`) and
//! `domain/volume/VolumeCalculator.kt`.
//!
//! The units are [`ExerciseUnit`]'s four. A timed hold is not a unit in Kotlin: it is the
//! definition's `timed` flag, and a logged hold carries `durationSeconds`, which is what keeps it
//! out of volume, e1RM and records ([`set_volume_lb`], [`crate::e1rm`], [`crate::records`]).
//! Weights are stored as total pounds; on a plate machine, plates × the plate weight.

pub use crate::library::ExerciseUnit;

/// Pounds per plate when the owner has set nothing: Kotlin's `WeightParser.PLATE_LB`, which is
/// also the default of the `plateWeightLb` setting (`SettingsRepository`, `PLATE_WEIGHT_LB ?: 15.0`).
pub const PLATE_LB: f64 = 15.0;

/// Kotlin `normalizeDecimalInput`: trimmed; a lone comma is the decimal separator, and beside a
/// period a comma is grouping and dropped.
pub fn normalize_decimal_input(input: &str) -> String {
    let t = input.trim();
    if !t.contains(',') { return t.to_string(); }
    if t.contains('.') { t.replace(',', "") } else { t.replace(',', ".") }
}

/// `[0-9]*\.?[0-9]+` matched whole, as the Kotlin regexes take a number.
fn is_number(s: &str) -> bool {
    let (int, frac) = match s.split_once('.') { Some((a, b)) => (a, Some(b)), None => (s, None) };
    let digits = |x: &str| x.bytes().all(|b| b.is_ascii_digit());
    match frac {
        Some(f) => digits(int) && !f.is_empty() && digits(f),
        None => !int.is_empty() && digits(int),
    }
}

/// Java's `\s`: space, tab, newline, vertical tab, form feed, carriage return.
fn is_java_space(c: char) -> bool { matches!(c, ' ' | '\t' | '\n' | '\u{0B}' | '\u{0C}' | '\r') }

/// `^(number)\s*(suffix)$` for one of `suffixes`; the number's text.
fn number_then<'a>(text: &'a str, suffixes: &[&str]) -> Option<&'a str> {
    for suffix in suffixes {
        if let Some(head) = text.strip_suffix(suffix) {
            let num = head.trim_end_matches(is_java_space);
            if is_number(num) { return Some(num); }
        }
    }
    None
}

/// Kotlin `WeightParser.parse`: what a typed weight field means in pounds, or `None` for
/// bodyweight, blank and garbage. A bare number is a plate count on a plate machine and pounds
/// otherwise; "N plates" / "N plate" / "Np" is always a plate count; "N lb" / "Nlbs" always pounds.
/// Anything that would not be finite is `None`.
pub fn parse_weight(input: &str, unit: ExerciseUnit, plate_lb: f64) -> Option<f64> {
    let text = normalize_decimal_input(input).to_lowercase();
    if text.is_empty() || text == "bw" { return None; }
    // Longer suffixes first, so "2 plates" is not read as "2 plate" + "s".
    if let Some(n) = number_then(&text, &["plates", "plate", "p"]) {
        let plates: f64 = n.parse().ok()?;
        return Some(plates * plate_lb).filter(|v| v.is_finite());
    }
    if let Some(n) = number_then(&text, &["lbs", "lb"]) {
        return n.parse::<f64>().ok().filter(|v| v.is_finite());
    }
    let n = kotlin_to_double(&text).filter(|v| *v >= 0.0 && v.is_finite())?;
    Some(if unit == ExerciseUnit::Plates { n * plate_lb } else { n }).filter(|v| v.is_finite())
}

/// Kotlin's `String.toDoubleOrNull` for the cases that can survive the bare-number branch: Rust's
/// parser, minus the spellings Java refuses ("inf", "infinity" and "nan" in lower case only reach
/// here lower-cased, and Java takes neither; both are dropped as non-finite anyway).
fn kotlin_to_double(s: &str) -> Option<f64> {
    if s.chars().any(is_java_space) { return None; }
    s.parse().ok()
}

fn finite_or_zero(x: f64) -> f64 { if x.is_finite() { x } else { 0.0 } }

/// Kotlin's `"%.1f"` (Locale.US, half up) of a value; `{:.1}` would round exact halves to even.
fn one_decimal(v: f64) -> String {
    let r = (v.abs() * 10.0).round() / 10.0;
    let r = if v < 0.0 && r != 0.0 { -r } else { r };
    format!("{r:.1}")
}

/// Kotlin `trimDecimal`: one decimal, half away from zero on the magnitude, a whole value bare,
/// and never "-0"; a non-finite value is 0.
pub fn trim_decimal(raw: f64) -> String {
    let x = finite_or_zero(raw);
    let r = (x.abs() * 10.0 + 0.5).floor() / 10.0; // Math.round(abs * 10) / 10.0
    let v = if x < 0.0 { -r } else { r };
    if v % 1.0 == 0.0 { format!("{}", v as i64) } else { one_decimal(v) }
}

/// Kotlin `formatWeight(lb, LB)`: "20 lb", "22.5 lb".
pub fn format_weight(lb: f64) -> String { format!("{} lb", trim_decimal(lb)) }

/// Kotlin `weightInputValue(lb, LB)`: the bare number that seeds a weight field.
pub fn weight_input_value(lb: f64) -> String { trim_decimal(lb) }

/// Kotlin `formatWeightDelta(diff, LB)`: no "+" on a gain ("5 lb", "-1.3 lb").
pub fn format_weight_delta(lb_diff: f64) -> String { format!("{} lb", trim_decimal(lb_diff)) }

/// Kotlin `formatVolume(volume, LB)`: "850 lb", past 1000 "1.2k lb".
pub fn format_volume(volume_lb: f64) -> String {
    let v = finite_or_zero(volume_lb);
    if v >= 1000.0 { format!("{}k lb", one_decimal(v / 1000.0)) } else { format!("{} lb", kotlin_round_to_int(v)) }
}

/// Kotlin `formatVolumeCompact(volume, LB, withUnit)`: "1.2k lb" / "1k lb" / "950 lb", or bare.
pub fn format_volume_compact(volume_lb: f64, with_unit: bool) -> String {
    let v = finite_or_zero(volume_lb);
    let suffix = if with_unit { " lb" } else { "" };
    if v >= 1000.0 {
        let s = one_decimal(v / 1000.0);
        let s = s.trim_end_matches('0').trim_end_matches('.');
        format!("{s}k{suffix}")
    } else {
        format!("{}{suffix}", kotlin_round_to_int(v))
    }
}

/// Kotlin `Double.roundToInt`: half up (`Math.round`).
fn kotlin_round_to_int(v: f64) -> i64 { (v + 0.5).floor() as i64 }

/// Kotlin `formatPlateCount`: a whole count bare ("3"), otherwise one decimal ("2.5").
pub fn format_plate_count(plates: f64) -> String {
    if plates % 1.0 == 0.0 { format!("{}", plates as i64) } else { one_decimal(plates) }
}

/// The plate count of a stored load.
pub fn plates_of(lb: f64, plate_lb: f64) -> f64 { lb / plate_lb }

/// A logged set's weight cell as the set row prints it: "5 plates (75 lb)" on a plate machine
/// (always "plates", even for one, as Kotlin prints it), "20 lb" otherwise, and the typed text
/// ("BW") when the set has no weight.
pub fn set_row_weight(weight_lb: Option<f64>, weight_text: &str, unit: ExerciseUnit, plate_lb: f64) -> String {
    match weight_lb {
        Some(lb) if unit == ExerciseUnit::Plates =>
            format!("{} plates ({})", format_plate_count(lb / plate_lb), format_weight(lb)),
        Some(lb) => format_weight(lb),
        None => weight_text.to_string(),
    }
}

/// The text that seeds a logged set's edit field: the plate count, or the bare pounds.
pub fn set_row_edit_seed(weight_lb: Option<f64>, weight_text: &str, unit: ExerciseUnit, plate_lb: f64) -> String {
    match weight_lb {
        Some(lb) if unit == ExerciseUnit::Plates => format_plate_count(lb / plate_lb),
        Some(lb) => weight_input_value(lb),
        None => weight_text.to_string(),
    }
}

/// The short load of the "last …" ghost and the input row's hint: "5 pl" on a plate machine,
/// "20 lb" otherwise, the typed text when weightless. The ghost is this, " × ", and the reps.
pub fn short_load(weight_lb: Option<f64>, weight_text: &str, unit: ExerciseUnit, plate_lb: f64) -> String {
    match weight_lb {
        Some(lb) if unit == ExerciseUnit::Plates => format!("{} pl", format_plate_count(lb / plate_lb)),
        Some(lb) => format_weight(lb),
        None => weight_text.to_string(),
    }
}

/// Kotlin `formatPlates` (the big-jump warning): "4 plates", "1 plate", "2.5 plates".
pub fn format_plates(lb: f64, plate_lb: f64) -> String {
    let plates = lb / plate_lb;
    format!("{} plate{}", format_plate_count(plates), if plates == 1.0 { "" } else { "s" })
}

/// Kotlin `ProgressionAdvisor.inputTextFor`: a target as weight-field text. On a plate machine a
/// whole count ("1 plate", "3 plates"), or explicit pounds when off the plate grid ("50 lb");
/// otherwise the bare pounds.
pub fn input_text_for(target_lb: f64, unit: ExerciseUnit, plate_lb: f64) -> String {
    if unit != ExerciseUnit::Plates { return trim_decimal(target_lb); }
    let plates = target_lb / plate_lb;
    let whole = plates.round();
    if (plates - whole).abs() < 0.01 {
        if whole == 1.0 { "1 plate".into() } else { format!("{} plates", whole as i64) }
    } else {
        format!("{} lb", trim_decimal(target_lb))
    }
}

/// Weight differences at or under this many pounds read as matched (SetRow `WEIGHT_DELTA_EPS_LB`).
pub const WEIGHT_DELTA_EPS_LB: f64 = 0.5;

/// A set row's LAST cell against the prior set (SetRow's `deltaLabel`): "+1 pl" / "-15 lb" when
/// the weight moved, else "+1 rep" / "-2 reps", else "+0 pl" / "+0 lb" / "+0 reps". `None` with
/// no prior set.
pub fn set_delta_label(cur: (Option<f64>, i32), prior: Option<(Option<f64>, i32)>, unit: ExerciseUnit, plate_lb: f64) -> Option<String> {
    let (base_lb, base_reps) = prior?;
    let plates = unit == ExerciseUnit::Plates;
    let w_diff = match (cur.0, base_lb) { (Some(c), Some(b)) => Some(c - b), _ => None };
    let r_diff = cur.1 - base_reps;
    Some(match w_diff {
        Some(w) if w.abs() > WEIGHT_DELTA_EPS_LB => if plates {
            let pd = w / plate_lb;
            format!("{}{} pl", if pd >= 0.0 { "+" } else { "" }, format_plate_count(pd))
        } else {
            format!("{}{}", if w >= 0.0 { "+" } else { "" }, format_weight_delta(w))
        },
        _ if r_diff != 0 => format!("{}{r_diff} rep{}", if r_diff > 0 { "+" } else { "" }, if r_diff.abs() == 1 { "" } else { "s" }),
        Some(_) => if plates { "+0 pl".into() } else { "+0 lb".into() },
        None => "+0 reps".into(),
    })
}

/// Kotlin `upNextDeltaLabel`: a suggested change, signed with the arrow outside ("+1 pl ↑",
/// "−5 lb ↓", a true minus sign); `None` under half a pound or not finite.
pub fn up_next_delta_label(delta_lb: Option<f64>, unit: ExerciseUnit, plate_lb: f64) -> Option<String> {
    let d = delta_lb.filter(|d| d.is_finite() && d.abs() >= 0.5)?;
    let m = d.abs();
    let amount = if unit == ExerciseUnit::Plates && plate_lb > 0.0 {
        format!("{} pl", format_plate_count(m / plate_lb))
    } else {
        format_weight_delta(m)
    };
    Some(if d > 0.0 { format!("+{amount} ↑") } else { format!("−{amount} ↓") })
}

/// Kotlin `VolumeCalculator.setVolumeLb`: weight × reps, zero for a weightless set and for a timed
/// hold (`duration_seconds` set), whose reps are a duration. The same rule for every unit: a plate
/// set counts its stored pounds, a dumbbell set the total pounds typed, bodyweight nothing.
pub fn set_volume_lb(weight_lb: Option<f64>, reps: i32, duration_seconds: Option<i32>) -> f64 {
    if duration_seconds.is_some() { 0.0 } else { weight_lb.unwrap_or(0.0) * reps as f64 }
}

/// Kotlin `VolumeCalculator.sessionVolumeLb` over (weight, reps, duration) triples.
pub fn session_volume_lb<I: IntoIterator<Item = (Option<f64>, i32, Option<i32>)>>(sets: I) -> f64 {
    sets.into_iter().map(|(w, r, d)| set_volume_lb(w, r, d)).sum()
}

// Ported from domain/parser/WeightParserTest.kt, WeightParserCommaLocaleTest.kt,
// domain/volume/VolumeCalculatorTest.kt, domain/units/DecimalInputTest.kt (normalizeDecimalInput
// only) and domain/units/WeightFormatterTest.kt (the pound assertions only), then the set row's
// texts, which Kotlin tests only through screenshots.
#[cfg(test)]
mod tests {
    use super::*;
    use crate::library::ExerciseUnit::*;

    fn p(s: &str, u: ExerciseUnit) -> Option<f64> { parse_weight(s, u, PLATE_LB) }

    // ── WeightParserTest ──

    #[test]
    fn plain_number_parses_to_pounds() {
        assert_eq!(p("45", Dumbbell), Some(45.0));
        assert_eq!(p("45.5", Dumbbell), Some(45.5));
    }

    #[test]
    fn bodyweight_and_blank_parse_to_null() {
        assert_eq!(p("BW", Bodyweight), None);
        assert_eq!(p("bw", Bodyweight), None);
        assert_eq!(p("", Dumbbell), None);
        assert_eq!(p("   ", Dumbbell), None);
    }

    #[test]
    fn plate_notation_multiplies_by_plate_weight() {
        assert_eq!(p("2 plates", Plates), Some(30.0));
        assert_eq!(p("1 plate", Plates), Some(15.0));
        assert_eq!(p("3p", Plates), Some(45.0));
    }

    #[test]
    fn lb_suffix_is_tolerated() {
        assert_eq!(p("30 lb", Dumbbell), Some(30.0));
        assert_eq!(p("30lb", Dumbbell), Some(30.0));
    }

    #[test]
    fn bare_number_is_a_plate_count_when_unit_is_plates() {
        assert_eq!(p("2", Plates), Some(30.0));
        assert_eq!(parse_weight("2", Plates, 10.0), Some(20.0));
        assert_eq!(p("35 lb", Plates), Some(35.0));
    }

    #[test]
    fn overflow_parses_to_null_on_every_branch() {
        let huge = "9".repeat(400);
        assert_eq!(p(&huge, Dumbbell), None);
        assert_eq!(p(&format!("{huge} lb"), Dumbbell), None);
        assert_eq!(p(&format!("{huge} plates"), Plates), None);
        assert_eq!(p(&format!("1{}", "0".repeat(308)), Plates), None);
    }

    #[test]
    fn garbage_parses_to_null() {
        assert_eq!(p("heavy", Dumbbell), None);
        assert_eq!(p("-5", Dumbbell), None);
        assert_eq!(p("nan", Weight), None);
        assert_eq!(p("inf", Weight), None);
    }

    // ── WeightParserCommaLocaleTest ──

    #[test]
    fn comma_decimal_parses_like_a_period() {
        assert_eq!(p("82,5", Weight), p("82.5", Weight));
        assert_eq!(p("82,5", Weight), Some(82.5));
    }

    #[test]
    fn comma_decimal_works_for_plate_counts() {
        assert_eq!(parse_weight("2,5", Plates, 15.0), Some(37.5));
        assert_eq!(parse_weight("2,5 plates", Plates, 15.0), Some(37.5));
    }

    #[test]
    fn comma_decimal_works_with_an_lb_suffix() {
        assert_eq!(p("45,5 lb", Weight), Some(45.5));
    }

    #[test]
    fn bodyweight_and_garbage_still_parse_to_null() {
        assert_eq!(p("bw", Bodyweight), None);
        assert_eq!(p(",", Weight), None);
        assert_eq!(p("abc", Weight), None);
    }

    // ── DecimalInputTest ──

    #[test]
    fn a_lone_comma_is_the_decimal_separator() {
        assert_eq!(normalize_decimal_input("82,5"), "82.5");
        assert_eq!(normalize_decimal_input("0,5"), "0.5");
        assert_eq!(normalize_decimal_input(" 2,5 "), "2.5");
    }

    #[test]
    fn a_period_is_left_alone() {
        assert_eq!(normalize_decimal_input("82.5"), "82.5");
        assert_eq!(normalize_decimal_input("100"), "100");
    }

    #[test]
    fn with_both_separators_the_comma_is_grouping() {
        assert_eq!(normalize_decimal_input("1,250.5"), "1250.5");
        assert_eq!(normalize_decimal_input("1,250.75"), "1250.75");
    }

    // ── VolumeCalculatorTest ──

    #[test]
    fn empty_session_has_zero_volume() {
        assert_eq!(session_volume_lb([]), 0.0);
    }

    #[test]
    fn volume_is_sum_of_weight_times_reps() {
        assert_eq!(session_volume_lb([(Some(100.0), 5, None), (Some(50.0), 10, None)]), 1000.0);
    }

    #[test]
    fn bodyweight_sets_contribute_zero() {
        assert_eq!(session_volume_lb([(None, 12, None), (Some(40.0), 10, None)]), 400.0);
    }

    #[test]
    fn timed_holds_contribute_nothing() {
        assert_eq!(session_volume_lb([(Some(40.0), 10, None), (Some(45.0), 90, Some(90))]), 400.0);
    }

    // ── WeightFormatterTest (pounds) ──

    #[test]
    fn format_lb_whole_number_has_no_decimal() {
        assert_eq!(format_weight(100.0), "100 lb");
    }

    #[test]
    fn input_value_round_trips_in_lb() {
        assert_eq!(p(&weight_input_value(135.0), Weight), Some(135.0));
    }

    #[test]
    fn format_weight_delta_labels_in_display_unit() {
        assert_eq!(format_weight_delta(5.0), "5 lb");
    }

    #[test]
    fn format_volume_lb_whole_number() {
        assert_eq!(format_volume(850.0), "850 lb");
    }

    #[test]
    fn format_volume_lb_abbreviates_past_thousand() {
        assert_eq!(format_volume(1234.0), "1.2k lb");
    }

    #[test]
    fn nan_weight_renders_as_zero() {
        assert_eq!(format_weight(f64::NAN), "0 lb");
    }

    #[test]
    fn nan_volume_renders_as_zero_rather_than_crashing() {
        assert_eq!(format_volume(f64::NAN), "0 lb");
        assert_eq!(format_volume_compact(f64::NAN, true), "0 lb");
        assert_eq!(format_volume_compact(f64::NAN, false), "0");
    }

    #[test]
    fn infinite_weight_is_treated_the_same_as_nan() {
        assert_eq!(format_weight(f64::INFINITY), "0 lb");
        assert_eq!(format_volume(f64::NEG_INFINITY), "0 lb");
        assert_eq!(format_weight_delta(f64::NAN), "0 lb");
    }

    #[test]
    fn nan_seeds_an_editable_field_with_zero_not_the_text_nan() {
        assert_eq!(weight_input_value(f64::NAN), "0");
    }

    #[test]
    fn a_loss_rounds_like_the_equal_gain() {
        assert_eq!(format_weight_delta(1.25), "1.3 lb");
        assert_eq!(format_weight_delta(-1.25), "-1.3 lb");
        assert_eq!(format_weight_delta(-0.04), "0 lb");
    }

    // ── The workout screen's texts (SetRow, ExerciseCardComponents, ProgressionAdvisor) ──

    #[test]
    fn set_row_prints_plates_with_pounds() {
        assert_eq!(set_row_weight(Some(75.0), "5", Plates, PLATE_LB), "5 plates (75 lb)");
        assert_eq!(set_row_weight(Some(15.0), "1", Plates, PLATE_LB), "1 plates (15 lb)"); // as Kotlin prints it
        assert_eq!(set_row_weight(Some(37.5), "2.5", Plates, PLATE_LB), "2.5 plates (37.5 lb)");
        assert_eq!(set_row_weight(Some(20.0), "20", Dumbbell, PLATE_LB), "20 lb");
        assert_eq!(set_row_weight(None, "BW", Bodyweight, PLATE_LB), "BW");
        assert_eq!(set_row_edit_seed(Some(75.0), "5", Plates, PLATE_LB), "5");
        assert_eq!(short_load(Some(75.0), "5", Plates, PLATE_LB), "5 pl");
        assert_eq!(short_load(Some(20.0), "20", Dumbbell, PLATE_LB), "20 lb");
    }

    #[test]
    fn plate_count_keeps_one_decimal_half_up() {
        assert_eq!(format_plate_count(3.0), "3");
        assert_eq!(format_plate_count(2.5), "2.5");
        assert_eq!(format_plate_count(2.25), "2.3");
        assert_eq!(format_plates(60.0, 15.0), "4 plates");
        assert_eq!(format_plates(15.0, 15.0), "1 plate");
    }

    #[test]
    fn delta_label_reads_in_the_lifts_own_unit() {
        assert_eq!(set_delta_label((Some(90.0), 10), Some((Some(75.0), 10)), Plates, 15.0).as_deref(), Some("+1 pl"));
        assert_eq!(set_delta_label((Some(10.0), 12), Some((Some(20.0), 8)), Dumbbell, 15.0).as_deref(), Some("-10 lb"));
        assert_eq!(set_delta_label((Some(20.0), 11), Some((Some(20.0), 10)), Dumbbell, 15.0).as_deref(), Some("+1 rep"));
        assert_eq!(set_delta_label((Some(20.0), 8), Some((Some(20.0), 10)), Dumbbell, 15.0).as_deref(), Some("-2 reps"));
        assert_eq!(set_delta_label((Some(75.0), 10), Some((Some(75.0), 10)), Plates, 15.0).as_deref(), Some("+0 pl"));
        assert_eq!(set_delta_label((Some(20.0), 10), Some((Some(20.0), 10)), Dumbbell, 15.0).as_deref(), Some("+0 lb"));
        assert_eq!(set_delta_label((None, 10), Some((None, 10)), Bodyweight, 15.0).as_deref(), Some("+0 reps"));
        assert_eq!(set_delta_label((Some(20.0), 10), None, Dumbbell, 15.0), None);
    }

    #[test]
    fn up_next_and_input_text() {
        assert_eq!(up_next_delta_label(Some(15.0), Plates, 15.0).as_deref(), Some("+1 pl ↑"));
        assert_eq!(up_next_delta_label(Some(-5.0), Dumbbell, 15.0).as_deref(), Some("−5 lb ↓"));
        assert_eq!(up_next_delta_label(Some(0.2), Dumbbell, 15.0), None);
        assert_eq!(input_text_for(45.0, Plates, 15.0), "3 plates");
        assert_eq!(input_text_for(15.0, Plates, 15.0), "1 plate");
        assert_eq!(input_text_for(50.0, Plates, 15.0), "50 lb");
        assert_eq!(input_text_for(22.5, Dumbbell, 15.0), "22.5");
        assert_eq!(p(&input_text_for(45.0, Plates, 15.0), Plates), Some(45.0));
    }
}
