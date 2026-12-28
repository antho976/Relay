//! The figures inside the lessons (Kotlin `AcademyFigures.kt`): nineteen drawings and four
//! instruments, each named by its key in the lesson's content. The drawings are Kotlin's, mark for
//! mark; the instruments draw from a value a slider sets (`academy.rs`), which stops on whole
//! values. Where Avex RS works otherwise the labels say what it does: the coach's changes apply
//! themselves (`fig.one_change`, `fig.trust`), the block is eight weeks (`fig.volume_vs_weight`), and
//! the warm-up calculator works in plates on the stack, the owner's heaviest lifts.

use crate::sketch::*;
use crate::sketch::Anchor::{Center, End, Start};
use crate::sketch::Ink::{Accent, Guide, Ink as Inked};

/// The four instruments' keys.
pub const RIR: &str = "ix.rir";
pub const VOLUME: &str = "ix.volume";
pub const WARMUP: &str = "ix.warmup";
pub const PROTEIN: &str = "ix.protein";

pub fn is_instrument(key: &str) -> bool {
    matches!(key, RIR | VOLUME | WARMUP | PROTEIN)
}

/// A drawn figure by its key; `None` for an instrument or an unknown key.
pub fn drawing(key: &str) -> Option<Sketch> {
    Some(match key {
        "fig.repeat_vs_random" => repeat_vs_random(),
        "fig.slowing_gains" => slowing_gains(),
        "fig.cost_vs_stimulus" => cost_vs_stimulus(),
        "fig.counting_sets" => counting_sets(),
        "fig.range" => range(),
        "fig.rest_between_sets" => rest_between_sets(),
        "fig.twice_a_week" => twice_a_week(),
        "fig.pain_check" => pain_check(),
        "fig.repeated_bout" => repeated_bout(),
        "fig.cut_hold" => cut_hold(),
        "fig.one_change" => one_change(),
        "fig.trust" => trust(),
        "fig.readiness_sum" => readiness_sum(),
        "fig.hrv_noise" => hrv_noise(),
        "fig.volume_vs_weight" => volume_vs_weight(),
        "fig.goals_in_turn" => goals_in_turn(),
        "fig.talk_test" => talk_test(),
        "fig.base_building" => base_building(),
        "fig.interference" => interference(),
        _ => return None,
    })
}

/// Every drawn figure's key (19).
pub const DRAWN: [&str; 19] = [
    "fig.repeat_vs_random",
    "fig.slowing_gains",
    "fig.cost_vs_stimulus",
    "fig.counting_sets",
    "fig.range",
    "fig.rest_between_sets",
    "fig.twice_a_week",
    "fig.pain_check",
    "fig.repeated_bout",
    "fig.cut_hold",
    "fig.one_change",
    "fig.trust",
    "fig.readiness_sum",
    "fig.hrv_noise",
    "fig.volume_vs_weight",
    "fig.goals_in_turn",
    "fig.talk_test",
    "fig.base_building",
    "fig.interference",
];

fn xy(xs: &[f32], ys: &[f32]) -> Vec<f32> {
    xs.iter().zip(ys).flat_map(|(x, y)| [*x, *y]).collect()
}

fn repeat_vs_random() -> Sketch {
    let mut s = Sketch::new("Repeating the same lifts shows a trend you can build on. Changing everything every session leaves nothing to compare.");
    let ys = [78.0, 74.0, 72.0, 66.0, 64.0, 58.0, 54.0, 48.0];
    let xs: Vec<f32> = (0..8).map(|i| 18.0 + i as f32 * 7.8).collect();
    let noise = [60.0, 36.0, 76.0, 50.0, 30.0, 68.0, 44.0, 58.0];
    let nx: Vec<f32> = (0..8).map(|i| 94.0 + i as f32 * 7.8).collect();
    s.all([stroke(line(&[14.0, 86.0, 74.0, 86.0]), Guide), stroke(line(&[90.0, 86.0, 150.0, 86.0]), Guide)]);
    s.all([strong("same lifts", 14.0, 10.0, Start), strong("random sessions", 90.0, 10.0, Start)]);
    s.add(stroke(smooth(&xy(&xs, &ys)), Inked));
    for i in 0..8 {
        s.add(dot(xs[i], ys[i], 1.7, Inked));
    }
    for i in 0..8 {
        s.add(dot(nx[i], noise[i], 1.7, Guide));
    }
    s.add(halo(xs[7], ys[7], 2.2));
    s.all([strong("a trend", 44.0, 96.0, Center), label("nothing to compare", 120.0, 96.0, Center)]);
    s
}

fn slowing_gains() -> Sketch {
    let mut s = Sketch::new("Strength climbs fast in your first months, then slower each year. Weekly jumps become monthly, then yearly.");
    let x = |t: f32| 14.0 + t * 27.2;
    let y = |t: f32| 90.0 - 66.0 * (1.0 - (-t / 1.1).exp());
    let c = curve(14.0, 150.0, |px| y((px - 14.0) / 27.2));
    s.add(stroke(axis_x(90.0, 14.0, 150.0, &(0..=5).map(|i| x(i as f32)).collect::<Vec<_>>()), Guide));
    s.all([label("strength", 16.0, 10.0, Start), label("year 1", x(1.0), 98.0, Center), label("year 3", x(3.0), 98.0, Center), label("year 5", x(5.0), 98.0, End)]);
    s.add(stroke_w(c.clone(), Inked, 1.1));
    s.add(area(under(&c, 14.0, 150.0, 90.0), Inked));
    s.add(halo(x(0.4), y(0.4), 2.2));
    s.add(strong("weekly jumps", 30.0, 80.0, Start));
    s.add(dot(x(2.0), y(2.0), 1.9, Inked));
    s.add(label("monthly", 72.0, 46.0, Start));
    s.add(dot(x(4.5), y(4.5), 1.9, Inked));
    s.add(label("yearly", 148.0, 36.0, End));
    s
}

/// The reps-in-reserve explorer: ten possible reps with `left` of them in reserve (0 to 5).
pub fn rir(left: i32) -> Sketch {
    let left = left.clamp(0, 5);
    let mut s = Sketch::new(format!("A set of {} reps with {left} left in reserve, RPE {}.", 10 - left, 10 - left));
    let base = 90.0;
    let x = |i: f32| 18.0 + i * 12.4;
    let speed = |i: i32| 60.0 * (1.0 - (i as f32 / 10.0).powf(1.5));
    let done = 10.0 - left as f32;
    s.add(stroke(line(&[12.0, base, 150.0, base]), Guide));
    for i in 0..10 {
        if (i as f32) + 0.5 < done {
            s.add(column(x(i as f32), base - speed(i), base, 6.0, Inked));
        } else {
            s.add(ghost(x(i as f32), base - speed(i), base, 6.0));
        }
    }
    let stop_x = x(done - 0.5).min(x(9.0) + 6.2);
    s.add(stroke(line(&[stop_x, 22.0, stop_x, 96.0]), Accent));
    s.add(label("rep speed", 14.0, 10.0, Start));
    s.all([label("rep 1", x(0.0), 100.0, Center), label("rep 10", x(9.0), 100.0, Center)]);
    s
}

/// What each number of reps left is good for (Kotlin `RirExplorer`'s verdicts).
pub fn rir_verdict(left: i32) -> &'static str {
    match left {
        0 => "Failure. Fine on the last set of a curl, costly on a heavy squat.",
        1 => "Very hard. Good for the last set of an exercise.",
        2 => "The usual target for a working set.",
        3 => "Working, but comfortable. It counts fully.",
        4 => "On the easy side. It counts, but for less.",
        _ => "Warm-up territory. Not a working set.",
    }
}

fn cost_vs_stimulus() -> Sketch {
    let mut s = Sketch::new("Going from three reps in reserve to one adds a little growth. The last rep, to failure, adds almost nothing and costs far more recovery.");
    let cx = [34.0, 70.0, 106.0, 140.0];
    let stim = [52.0, 58.0, 61.0, 63.0];
    let cost = [20.0, 27.0, 38.0, 64.0];
    let names = ["3 left", "2 left", "1 left", "failure"];
    s.add(stroke(line(&[14.0, 90.0, 150.0, 90.0]), Guide));
    s.all([dot(16.0, 10.0, 1.8, Inked), label("growth", 21.0, 10.0, Start)]);
    s.all([dot(58.0, 10.0, 1.8, Guide), label("recovery cost", 63.0, 10.0, Start)]);
    for i in 0..4 {
        s.add(column(cx[i] - 5.0, 90.0 - stim[i], 90.0, 8.0, Inked));
    }
    for i in 0..4 {
        s.add(column(cx[i] + 5.0, 90.0 - cost[i], 90.0, 8.0, if i == 3 { Accent } else { Guide }));
    }
    for i in 0..4 {
        s.add(text(names[i], cx[i], 99.0, Center, if i == 3 { Inked } else { Guide }));
    }
    s.add(strong("cost jumps", 150.0, 20.0, End));
    s.add(label("reps left when you stop", 80.0, 107.0, Center));
    s
}

/// The volume explorer's drawing, with a marker at `sets` (0 to 30).
pub fn volume(sets: i32) -> Sketch {
    let sets = sets.clamp(0, 30) as f32;
    let mut s = Sketch::new(format!("At {} hard sets a week, growth and fatigue on the illustrative curves.", sets as i32));
    let base = 90.0;
    let x = |v: f32| 18.0 + v * 4.4;
    let growth = |v: f32| base - 66.0 * (1.0 - (-v / 8.3).exp());
    let fatigue = |v: f32| base - 50.0 * (v / 30.0).powf(2.2);
    let sx = x(sets);
    s.add(stroke(axis_x(base, 18.0, 150.0, &[x(0.0), x(10.0), x(20.0), x(30.0)]), Guide));
    s.add(band(x(10.0), 14.0, x(20.0), base, Accent));
    s.add(stroke_w(curve(18.0, 150.0, |px| growth((px - 18.0) / 4.4)), Inked, 1.1));
    s.add(dashed(curve(18.0, 150.0, |px| fatigue((px - 18.0) / 4.4)), Guide, 1.6));
    s.add(stroke_w(line(&[sx, base, sx, 14.0]), Accent, 0.8));
    s.add(halo(sx, growth(sets), 2.4));
    s.add(ring(sx, fatigue(sets), 2.0, Guide));
    s.all([label("0", x(0.0), 98.0, Center), label("10", x(10.0), 98.0, Center), label("20", x(20.0), 98.0, Center), label("30", x(30.0), 98.0, Center)]);
    s.all([strong("growth", 22.0, 16.0, Start), label("fatigue, dashed", 22.0, 25.0, Start)]);
    s
}

pub fn volume_verdict(sets: i32) -> &'static str {
    match sets {
        0..=4 => "Enough to hold on to what you have.",
        5..=9 => "Growing, with room to add.",
        10..=20 => "The sweet spot: most of the growth, at a cost you recover from.",
        21..=25 => "Extra growth is small now, and fatigue is climbing.",
        _ => "Mostly fatigue. Few people recover from this for long.",
    }
}

fn counting_sets() -> Sketch {
    let mut s = Sketch::new("A set of rows counts fully for your back and half for your biceps. A set of bench press counts fully for your chest and half for your triceps.");
    let muscles = [("back", 18.0), ("biceps", 42.0), ("chest", 70.0), ("triceps", 94.0)];
    s.all([strong("rows", 36.0, 34.0, End), strong("bench", 36.0, 80.0, End)]);
    s.all([dot(44.0, 34.0, 2.6, Inked), dot(44.0, 80.0, 2.6, Inked)]);
    for (_, y) in muscles {
        s.add(ring(116.0, y, 2.4, Inked));
    }
    for (n, y) in muscles {
        s.add(label(n, 122.0, y, Start));
    }
    s.add(stroke(line(&[47.0, 33.0, 113.0, 19.0]), Inked));
    s.add(dashed(line(&[47.0, 35.5, 113.0, 41.0]), Accent, 1.0));
    s.add(stroke(line(&[47.0, 79.0, 113.0, 71.0]), Inked));
    s.add(dashed(line(&[47.0, 81.5, 113.0, 93.0]), Accent, 1.0));
    s.all([strong("1 set", 80.0, 20.0, Center), strong("1 set", 80.0, 69.0, Center)]);
    s.all([strong("half a set", 80.0, 46.0, Center), strong("half a set", 80.0, 97.0, Center)]);
    s
}

fn range() -> Sketch {
    let mut s = Sketch::new("A full rep travels the whole range, including the deep, stretched end. A half rep skips the stretch, which is the part that matters most for growth.");
    s.add(stroke_w(line(&[34.0, 60.0, 126.0, 60.0]), Guide, 2.0));
    s.all([label("top", 28.0, 60.0, End), label("deep", 132.0, 60.0, Start)]);
    s.all([stroke(line(&[34.0, 34.0, 126.0, 34.0]), Inked), stroke(arrow_head(126.0, 34.0, 1.0, 0.0, 3.4), Inked), stroke(arrow_head(34.0, 34.0, -1.0, 0.0, 3.4), Inked)]);
    s.add(strong("full rep", 34.0, 24.0, Start));
    s.all([stroke(line(&[34.0, 84.0, 80.0, 84.0]), Inked), stroke(arrow_head(80.0, 84.0, 1.0, 0.0, 3.4), Inked)]);
    s.add(label("half rep", 34.0, 94.0, Start));
    s.add(dotted(line(&[84.0, 84.0, 126.0, 84.0])));
    s.add(label("skipped", 105.0, 94.0, Center));
    s.add(stroke_w(line(&[100.0, 60.0, 126.0, 60.0]), Accent, 2.6));
    s.add(strong("the stretch", 113.0, 49.0, Center));
    s
}

/// The warm-up calculator on the stack: a working load of `work` plates (of `plate_lb`), and the
/// ramp to it in whole plates, never under one (Kotlin's ramp was on a bar: 50, 70 and 85 percent,
/// rounded to plates, from the empty bar).
pub fn warmup_loads(work: i32) -> [i32; 5] {
    let w = work.max(1);
    let at = |p: f32| ((w as f32 * p).round() as i32).max(1);
    [1, at(0.5), at(0.7), at(0.85), w]
}

pub fn warmup(work: i32, plate_lb: f64) -> Sketch {
    let loads = warmup_loads(work);
    let lb = |p: i32| format!("{} lb", (p as f64 * plate_lb).round() as i64);
    let words: Vec<String> = loads.iter().map(|p| lb(*p)).collect();
    let mut s = Sketch::new(format!("Warm-up: {}, then {} for your working sets.", words[..4].join(", "), words[4]));
    let xs = [26.0, 55.0, 84.0, 113.0, 140.0];
    let reps = ["10 reps", "5 reps", "3 reps", "1 rep", "work"];
    let top = |share: f32| 92.0 - share.clamp(0.08, 1.0) * 70.0;
    s.add(stroke(line(&[12.0, 92.0, 150.0, 92.0]), Guide));
    for i in 0..5 {
        let share = loads[i] as f32 / loads[4] as f32;
        s.add(column(xs[i], top(share), 92.0, 14.0, if i == 4 { Accent } else { Inked }));
        s.add(text(&words[i], xs[i], top(share) - 6.0, Center, Inked));
        s.add(text(reps[i], xs[i], 100.0, Center, if i == 4 { Inked } else { Guide }));
    }
    s
}

fn rest_between_sets() -> Sketch {
    let mut s = Sketch::new("With one minute of rest, reps fall off fast across three sets. With three minutes they hold, and the total work is higher.");
    let short = [10, 7, 5];
    let long = [10, 9, 8];
    let ax = [24.0, 40.0, 56.0];
    let bx = [100.0, 116.0, 132.0];
    let top = |r: i32| 88.0 - r as f32 * 5.6;
    s.all([stroke(line(&[12.0, 88.0, 68.0, 88.0]), Guide), stroke(line(&[88.0, 88.0, 144.0, 88.0]), Guide)]);
    s.all([label("1 min rest", 40.0, 98.0, Center), strong("3 min rest", 116.0, 98.0, Center)]);
    for i in 0..3 {
        s.add(column(ax[i], top(short[i]), 88.0, 11.0, Guide));
    }
    for i in 0..3 {
        s.add(label(&short[i].to_string(), ax[i], top(short[i]) - 6.0, Center));
    }
    for i in 0..3 {
        s.add(column(bx[i], top(long[i]), 88.0, 11.0, Inked));
    }
    for i in 0..3 {
        s.add(text(&long[i].to_string(), bx[i], top(long[i]) - 6.0, Center, Inked));
    }
    s.add(label("22 reps total", 40.0, 14.0, Center));
    s.add(halo(96.0, 14.0, 1.8));
    s.add(strong("27 reps total", 102.0, 14.0, Start));
    s
}

fn twice_a_week() -> Sketch {
    let mut s = Sketch::new("Training a muscle on Monday and Thursday fits two full recoveries of 48 to 72 hours into one week.");
    let c = |i: usize| 24.0 + i as f32 * 19.0;
    let mut cells = Path::default();
    for i in 0..7 {
        cells.round_rect(c(i) - 8.0, 34.0, c(i) + 8.0, 56.0, 2.5);
    }
    s.add(stroke(cells, Guide));
    for (i, l) in ["M", "T", "W", "T", "F", "S", "S"].iter().enumerate() {
        s.add(label(l, c(i), 26.0, Center));
    }
    s.add(label("one muscle, one week", 14.0, 10.0, Start));
    s.add(dot(c(0), 45.0, 3.4, Inked));
    s.add(stroke_w(line(&[c(0) + 9.0, 68.0, c(2) + 8.0, 68.0]), Inked, 2.0));
    s.add(label("recovering", (c(0) + c(2) + 17.0) / 2.0, 78.0, Center));
    s.add(halo(c(3), 45.0, 3.4));
    s.add(stroke_w(line(&[c(3) + 9.0, 68.0, c(5) + 8.0, 68.0]), Inked, 2.0));
    s.add(label("recovering", (c(3) + c(5) + 17.0) / 2.0, 78.0, Center));
    s.add(strong("48 to 72 h each", 80.0, 94.0, Center));
    s
}

fn pain_check() -> Sketch {
    let mut s = Sketch::new("Ask how the pain feels. Dull and spread out is soreness: train lighter. Sharp and in one spot may be injury: stop loading it and flag it.");
    let rr = |l, t, r, b| {
        let mut p = Path::default();
        p.round_rect(l, t, r, b, 4.0);
        p
    };
    s.add(stroke(rr(40.0, 4.0, 120.0, 22.0), Guide));
    s.add(strong("how does it feel", 80.0, 13.0, Center));
    s.all([stroke(line(&[62.0, 22.0, 40.0, 56.0]), Inked), stroke(arrow_head(40.0, 56.0, -22.0, 34.0, 3.0), Inked)]);
    s.add(label("dull", 46.0, 36.0, End));
    s.all([stroke(line(&[98.0, 22.0, 120.0, 56.0]), Inked), stroke(arrow_head(120.0, 56.0, 22.0, 34.0, 3.0), Inked)]);
    s.add(label("sharp", 114.0, 36.0, Start));
    s.add(stroke(rr(8.0, 58.0, 68.0, 100.0), Guide));
    s.all([strong("soreness", 38.0, 70.0, Center), label("train lighter", 38.0, 88.0, Center)]);
    s.add(stroke(rr(92.0, 58.0, 152.0, 100.0), Accent));
    s.all([strong("maybe injury", 122.0, 70.0, Center), label("stop, flag it", 122.0, 88.0, Center)]);
    s
}

fn repeated_bout() -> Sketch {
    let mut s = Sketch::new("The first time you do a movement you get very sore. The second time, less. By the third, only a little, even as you keep progressing.");
    let p = smooth(&[14.0, 88.0, 24.0, 44.0, 32.0, 28.0, 42.0, 50.0, 58.0, 88.0, 70.0, 58.0, 78.0, 48.0, 88.0, 64.0, 104.0, 88.0, 116.0, 72.0, 124.0, 66.0, 134.0, 76.0, 150.0, 88.0]);
    s.add(stroke(line(&[12.0, 88.0, 150.0, 88.0]), Guide));
    s.add(label("soreness", 16.0, 10.0, Start));
    s.add(stroke_w(p.clone(), Inked, 1.1));
    s.add(area(under(&p, 14.0, 150.0, 88.0), Inked));
    s.add(label("1st time", 32.0, 98.0, Center));
    s.add(label("2nd", 78.0, 98.0, Center));
    s.add(strong("3rd", 124.0, 98.0, Center));
    s.add(halo(124.0, 66.0, 2.2));
    s.add(strong("less sore", 124.0, 55.0, Center));
    s
}

/// The protein calculator for a bodyweight in pounds: the day's grams (1.6 g per kg), the ceiling
/// while dieting (2.2), and four meals (Kotlin `ProteinCalculator`, rounded as it rounds).
pub fn protein_numbers(body_lb: i32) -> (i32, i32, i32) {
    let kg = body_lb as f64 * 0.453_592_37;
    let daily = ((kg * 1.6 / 5.0).round() * 5.0) as i32;
    let dieting = ((kg * 2.2 / 5.0).round() * 5.0) as i32;
    let meal = (daily as f64 / 4.0).round() as i32;
    (daily, dieting, meal)
}

pub fn protein(body_lb: i32) -> Sketch {
    let (daily, dieting, meal) = protein_numbers(body_lb);
    let height = (body_lb as f64 * 0.453_592_37 * 1.6 / 4.0) as f32;
    let mut s = Sketch::new(format!("About {daily} grams of protein a day, up to {dieting} while dieting, or about {meal} grams at each of four meals."));
    let xs = [38.0, 66.0, 94.0, 122.0];
    let top = 98.0 - height.min(70.0) * 0.72;
    s.add(Mark::Label { text: daily.to_string(), x: 80.0, y: 16.0, anchor: Center, ink: Inked, figure: true });
    s.add(strong("grams a day", 80.0, 30.0, Center));
    s.add(label(&format!("up to {dieting} g while dieting"), 80.0, 40.0, Center));
    s.add(stroke(line(&[22.0, 98.0, 138.0, 98.0]), Guide));
    for (i, x) in xs.iter().enumerate() {
        s.add(column(*x, top, 98.0, 16.0, Accent));
        s.add(text(&format!("{meal} g"), *x, top - 6.0, Center, Inked));
        s.add(label(&format!("meal {}", i + 1), *x, 105.0, Center));
    }
    s
}

fn cut_hold() -> Sketch {
    let mut s = Sketch::new("On a diet, bodyweight trends down. A lift that stays flat, instead of slipping the way it usually does, is a win.");
    let weight = smooth(&[14.0, 20.0, 40.0, 24.0, 64.0, 26.0, 88.0, 32.0, 112.0, 36.0, 150.0, 44.0]);
    let lift = smooth(&[14.0, 76.0, 50.0, 75.0, 90.0, 76.0, 120.0, 75.0, 150.0, 75.0]);
    s.add(label("bodyweight", 14.0, 10.0, Start));
    s.add(stroke(weight, Inked));
    s.add(label("squat", 14.0, 62.0, Start));
    s.add(dashed(line(&[14.0, 76.0, 150.0, 92.0]), Guide, 1.4));
    s.add(label("usual slip", 150.0, 100.0, End));
    s.add(stroke(lift, Accent));
    s.add(halo(150.0, 75.0, 2.2));
    s.add(strong("held", 144.0, 66.0, End));
    s
}

/// The life of one change in Avex RS: Monday's pass makes it, it applies itself, it is watched
/// 14 days, then judged; undo any time (Kotlin's read "proposed", "you apply").
fn one_change() -> Sketch {
    let mut s = Sketch::new("Monday's pass makes a change and applies it. The coach watches it for 14 days, then judges whether it worked. You can undo it at any point.");
    let mut ticks = Path::default();
    for i in 0..14 {
        let x = 54.0 + i as f32 * 5.8;
        ticks.move_to(x, 46.0).line_to(x, 54.0);
    }
    s.add(stroke(line(&[14.0, 50.0, 150.0, 50.0]), Guide));
    s.add(ring(20.0, 50.0, 3.0, Inked));
    s.add(label("monday", 20.0, 38.0, Center));
    s.add(dot(42.0, 50.0, 3.0, Inked));
    s.add(strong("applied", 42.0, 62.0, Center));
    s.add(stroke(ticks, Inked));
    s.add(label("watched 14 days", 92.0, 38.0, Center));
    s.add(Mark::Dot { x: 142.0, y: 50.0, r: 3.2, ink: Accent, filled: true, halo: true });
    s.add(strong("verdict", 142.0, 62.0, Center));
    let mut q = Path::default();
    q.move_to(42.0, 55.0).quad_to(44.0, 82.0, 62.0, 84.0);
    s.add(Mark::Line { path: q, ink: Guide, weight: 1.0, style: Stroked::Dotted });
    s.add(label("undo any time", 66.0, 84.0, Start));
    s
}

/// Each kind of change's record (Kotlin's drawing of the trust ladder, which Avex RS does not
/// have): the dots are the same; the right-hand words say how many held instead of "on auto".
fn trust() -> Sketch {
    let mut s = Sketch::new("Each kind of change keeps its own record. Adding weight has held every time. Adding a set held four times in six. A swap held once in three.");
    let rows: [(&str, f32, &[i32]); 3] = [("add weight", 26.0, &[1, 1, 1, 1, 1, 1]), ("add a set", 56.0, &[1, 0, 1, 1, 0, 1]), ("swap exercise", 86.0, &[1, 0, 0])];
    for (r, (name, y, record)) in rows.iter().enumerate() {
        s.add(if r == 0 { strong(name, 14.0, *y, Start) } else { label(name, 14.0, *y, Start) });
        for (j, ok) in record.iter().enumerate() {
            s.add(Mark::Dot { x: 64.0 + j as f32 * 8.0, y: *y, r: 2.3, ink: Inked, filled: *ok == 1, halo: false });
        }
    }
    s.add(halo(118.0, 26.0, 2.4));
    s.add(strong("6 of 6", 150.0, 26.0, End));
    s.all([label("4 of 6", 150.0, 56.0, End), label("1 of 3", 150.0, 86.0, End)]);
    s.all([dot(64.0, 104.0, 1.8, Inked), label("held", 69.0, 104.0, Start), ring(100.0, 104.0, 1.8, Inked), label("put back", 105.0, 104.0, Start)]);
    s
}

fn readiness_sum() -> Sketch {
    let mut s = Sketch::new("Each reading moves today's readiness a point up or down against your normal. A short night, a higher resting heart rate and a hard week add up to two points down. The total is capped.");
    let xs = [24.0, 46.0, 68.0, 90.0, 112.0, 136.0];
    let y = |p: i32| 36.0 - p as f32 * 14.0;
    let moves = [-1, 1, -1, 0, -1];
    let mut level = 0;
    s.add(dotted(line(&[14.0, y(0), 150.0, y(0)])));
    s.all([label("your normal", 150.0, y(0) - 7.0, End), label("readiness points", 14.0, 8.0, Start)]);
    s.add(dashed(line(&[14.0, y(-3), 150.0, y(-3)]), Guide, 1.0));
    s.add(label("cap", 14.0, y(-3) - 5.0, Start));
    let names = ["sleep", "movement", "rest HR", "HRV", "training", "today"];
    for (i, n) in names.iter().enumerate() {
        s.add(text(n, xs[i], if i % 2 == 0 { 96.0 } else { 104.0 }, Center, if i == 5 { Inked } else { Guide }));
    }
    for (i, m) in moves.iter().enumerate() {
        let from = level;
        level += m;
        if *m == 0 {
            s.add(stroke_w(line(&[xs[i] - 7.0, y(from), xs[i] + 7.0, y(from)]), Inked, 1.6));
        } else {
            s.add(column(xs[i], y(from).min(y(level)), y(from).max(y(level)), 13.0, Inked));
        }
        let ly = if *m > 0 { y(from).min(y(level)) - 5.0 } else { y(from).max(y(level)) + 5.0 };
        let word = if *m > 0 { format!("+{m}") } else { m.to_string() };
        s.add(text(&word, xs[i], if *m == 0 { y(from) + 5.0 } else { ly }, Center, Inked));
        s.add(dotted(line(&[xs[i] + 8.0, y(level), xs[i + 1] - 8.0, y(level)])));
    }
    s.add(column(xs[5], y(0), y(level), 13.0, Accent));
    s.add(strong(&level.to_string(), xs[5], y(level) + 5.0, Center));
    s
}

fn hrv_noise() -> Sketch {
    let mut s = Sketch::new("Heart-rate variability jumps around from night to night. One low night barely moves the trend. Several low nights in a row do, and only that counts.");
    let ys = [48.0, 44.0, 52.0, 46.0, 50.0, 42.0, 72.0, 47.0, 45.0, 51.0, 43.0, 49.0, 46.0, 50.0, 48.0, 55.0, 58.0, 62.0, 60.0, 64.0, 63.0];
    let xs: Vec<f32> = (0..ys.len()).map(|i| 16.0 + i as f32 * 6.5).collect();
    let trend: Vec<f32> = (0..ys.len())
        .map(|i| {
            let w = &ys[i.saturating_sub(6)..=i];
            w.iter().sum::<f32>() / w.len() as f32
        })
        .collect();
    s.add(stroke(axis_x(96.0, 14.0, 150.0, &[xs[0], xs[7], xs[14], xs[20]]), Guide));
    s.all([label("HRV, each night", 16.0, 12.0, Start), label("3 weeks", 16.0, 104.0, Start)]);
    for i in 0..ys.len() {
        s.add(dot(xs[i], ys[i], 1.4, Inked));
    }
    s.add(stroke(smooth(&xy(&xs, &trend)), Accent));
    s.add(label("one low night", xs[6], 82.0, Center));
    s.add(strong("your trend", 16.0, 32.0, Start));
    s.add(halo(xs[20], trend[20], 2.2));
    s.add(strong("a real drop", 150.0, 78.0, End));
    s
}

/// Sets and weight through RS_SPEC's five-week block (Kotlin's phases were accumulate, intensify,
/// peak, deload over six weeks; the curves are Kotlin's).
fn volume_vs_weight() -> Sketch {
    let mut s = Sketch::new("Through a block, sets come down as the weights go up. In the deload week at the end, both drop.");
    let x = |w: f32| 16.0 + w * 22.3;
    let sets = smooth(&[x(0.0), 52.0, x(2.0), 40.0, x(4.0), 60.0, x(5.0), 72.0, x(6.0), 84.0]);
    let weight = smooth(&[x(0.0), 78.0, x(2.0), 66.0, x(4.0), 48.0, x(5.0), 36.0, x(6.0), 74.0]);
    for (a, b, _) in crate::sketches::PHASES {
        s.add(band_r(x(a) + 0.8, 12.0, x(b) - 0.8, 16.0, if b == 6.0 { Accent } else { Guide }, 2.0));
    }
    for (a, b, t) in crate::sketches::PHASES {
        s.add(label(t, (x(a) + x(b)) / 2.0, 23.0, Center));
    }
    s.add(stroke(axis_x(94.0, 16.0, 150.0, &(0..=5).map(|w| x(w as f32 * 1.2)).collect::<Vec<_>>()), Guide));
    s.add(band(x(4.8), 30.0, x(6.0), 94.0, Accent));
    s.add(stroke_w(sets, Inked, 1.1));
    s.add(dashed(weight, Guide, 1.6));
    s.all([strong("sets", x(1.6), 34.0, Center), label("weight", x(4.2), 40.0, End)]);
    s.all([strong("both drop", x(5.4), 102.0, Center), label("week 1", x(0.6), 102.0, Center)]);
    s
}

fn goals_in_turn() -> Sketch {
    let mut s = Sketch::new("Chasing fat loss and strength at the same time gets both half done. Taking them in turn, with the other held steady, gets each one done well.");
    s.add(label("at once", 14.0, 10.0, Start));
    s.all([band_r(14.0, 18.0, 150.0, 26.0, Guide, 3.0), band_r(14.0, 30.0, 150.0, 38.0, Guide, 3.0)]);
    s.all([label("fat loss", 17.0, 22.0, Start), label("strength", 17.0, 34.0, Start)]);
    s.add(label("both half done", 150.0, 47.0, End));
    s.add(strong("in turn", 14.0, 62.0, Start));
    s.add(band_r(14.0, 70.0, 80.0, 80.0, Accent, 3.0));
    s.add(strong("fat loss", 17.0, 75.0, Start));
    s.add(band_r(14.0, 83.0, 80.0, 86.0, Guide, 1.5));
    s.add(band_r(84.0, 70.0, 150.0, 80.0, Accent, 3.0));
    s.add(strong("strength", 87.0, 75.0, Start));
    s.add(label("strength held", 16.0, 94.0, Start));
    s.add(strong("each done well", 150.0, 104.0, End));
    s
}

fn talk_test() -> Sketch {
    let mut s = Sketch::new("How much you can say tells you your zone. Singing is zone 1, full sentences zone 2, short phrases zone 3, a few words zone 4, and nothing at all zone 5.");
    for (i, t) in ["can sing", "full sentences", "short phrases", "a few words", "no words"].iter().enumerate() {
        let y = 16.0 + i as f32 * 19.0;
        let end = 76.0 + (i + 1) as f32 * 11.0;
        let on = i == 1;
        s.add(text(t, 14.0, y, Start, if on { Inked } else { Guide }));
        s.add(stroke_w(line(&[66.0, y, end, y]), if on { Accent } else { Guide }, if on { 2.2 } else { 4.4 }));
        s.add(text(&format!("zone {}", i + 1), end + 4.0, y, Start, if on { Inked } else { Guide }));
    }
    s
}

fn base_building() -> Sketch {
    let mut s = Sketch::new("Kept at the same easy heart rate, the distance you cover in 30 minutes creeps up week by week. That is your aerobic base improving.");
    let tops = [70.0, 67.0, 64.0, 60.0, 57.0, 53.0, 49.0, 45.0];
    let xs: Vec<f32> = (0..8).map(|i| 24.0 + i as f32 * 17.0).collect();
    s.add(stroke(line(&[14.0, 88.0, 150.0, 88.0]), Guide));
    s.all([label("distance in 30 min", 14.0, 10.0, Start), strong("same heart rate", 14.0, 20.0, Start)]);
    for i in 0..8 {
        s.add(column(xs[i], tops[i], 88.0, 9.0, if i == 7 { Accent } else { Inked }));
    }
    let pts: Vec<f32> = (0..8).flat_map(|i| [xs[i], tops[i] - 4.0]).collect();
    s.add(dotted(line(&pts)));
    s.all([label("week 1", xs[0], 96.0, Center), strong("week 8", xs[7], 96.0, Center)]);
    s
}

fn interference() -> Sketch {
    let mut s = Sketch::new("Easy cardio costs your lifting almost nothing. Hard sessions a day apart cost a little, cycling less than running. Hard intervals right before leg day cost the most.");
    let rows = [
        ("easy cardio, any day", 16.0, Inked),
        ("hard cycling, a day apart", 40.0, Inked),
        ("hard running, a day apart", 62.0, Inked),
        ("hard intervals, right before legs", 128.0, Accent),
    ];
    s.add(label("cost to your lifting", 150.0, 6.0, End));
    for (i, (name, len, ink)) in rows.iter().enumerate() {
        let y = 26.0 + i as f32 * 24.0;
        s.add(text(name, 14.0, y - 9.0, Start, if *ink == Accent { Inked } else { Guide }));
        s.add(stroke_w(line(&[14.0, y, 14.0 + len, y]), *ink, if *ink == Accent { 3.0 } else { 4.0 }));
    }
    s
}
