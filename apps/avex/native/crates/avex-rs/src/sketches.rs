//! Each lesson's drawing, the one at the top of the reader and in "For you" (Kotlin
//! `AcademySketches`): the 18 Kotlin drawings redrawn mark for mark, in pounds, and three new
//! ones for the gear lessons. Where Avex RS does a thing otherwise, the drawing says what it does:
//! "How you get stronger" climbs the stack a plate at a time, the warm-up ramp starts light rather
//! than on a bar, the coach's loop changes rather than proposes, and the block is RS_SPEC's five
//! weeks.

use crate::sketch::*;
use crate::sketch::Anchor::{Center, End, Start};
use crate::sketch::Ink::{Accent, Guide, Ink as Inked};
use relay_gym::academy as ac;
use relay_gym::coach::GearThresholds;

/// The drawing of a lesson (current or retired id); `None` for an unknown one.
pub fn for_lesson(id: &str) -> Option<Sketch> {
    let l = ac::lesson(id)?;
    Some(match l.id {
        "training.getting_stronger" => getting_stronger(),
        "training.effort" => effort(),
        "training.volume" => volume(),
        "training.form" => warmup_ramp(),
        "training.recovery" => recovery(),
        "training.soreness" => soreness(),
        "training.protein" => protein(),
        "coach.how_it_decides" => coach_loop(),
        "coach.readiness" => readiness(),
        "coach.blocks" => block(),
        "cardio.zone2" => zones(),
        "cardio.intervals" => intervals(),
        "cardio.your_week" => your_week(),
        "training.swaps" => swaps(),
        "training.plateaus" => plateaus(),
        "training.coming_back" => coming_back(),
        "training.losing_weight" => losing_weight(),
        "training.body_parts" => body_parts(),
        ac::GEAR_LIGHT => light_dumbbells(),
        ac::GEAR_FIXED => fixed_weight(&GearThresholds::default()),
        ac::GEAR_BUY => buy_heavier(&GearThresholds::default()),
        _ => return None,
    })
}

fn flat(pts: &[(f32, f32)]) -> Vec<f32> {
    pts.iter().flat_map(|(x, y)| [*x, *y]).collect()
}

fn getting_stronger() -> Sketch {
    let mut s = Sketch::new("Eight sessions of three sets. Reps climb from 8 toward 10, and each time every set reaches 10 the stack goes up one plate.");
    let xs: Vec<f32> = (0..8).map(|i| 28.0 + i as f32 * 16.4).collect();
    let reps = [[8, 8, 8], [9, 9, 8], [10, 10, 9], [10, 10, 10], [8, 8, 8], [9, 9, 8], [10, 9, 9], [10, 10, 10]];
    let ry = |r: i32| 90.0 - (r - 8) as f32 * 12.0;
    let jump1 = xs[3] + 7.6;
    let jump2 = xs[7] + 7.6;
    let weight = line(&[18.0, 40.0, jump1, 40.0, jump1, 29.0, jump2, 29.0, jump2, 18.0, 150.0, 18.0]);
    s.add(dotted(grid_h(&[ry(8), ry(9), ry(10)], 22.0, 150.0)));
    s.all([label("10", 18.0, ry(10), End), label("9", 18.0, ry(9), End), label("8", 18.0, ry(8), End)]);
    s.all([label("reps per set", 22.0, 58.0, Start), label("weight", 18.0, 10.0, Start)]);
    s.add(stroke_w(weight.clone(), Inked, 1.1));
    s.add(area(under(&weight, 18.0, 150.0, 48.0), Inked));
    for (i, x) in xs.iter().enumerate() {
        let topped = reps[i].iter().all(|r| *r == 10);
        for (k, r) in reps[i].iter().enumerate() {
            s.add(dot(x + (k as f32 - 1.0) * 3.4, ry(*r), 1.45, if topped { Accent } else { Inked }));
        }
    }
    s.all([label("session 1", 20.0, 101.0, Start), label("4", xs[3], 101.0, Center), label("8", xs[7], 101.0, Center)]);
    s.add(dotted(line(&[xs[3], ry(10) - 4.0, xs[3], 45.0, jump1 - 1.0, 42.0])));
    s.add(halo(xs[3], ry(10), 1.6));
    s.add(dotted(line(&[xs[7], ry(10) - 4.0, xs[7], 34.0, jump2 - 1.0, 31.0])));
    s.add(halo(xs[7], ry(10), 1.6));
    s.all([label("6 plates", 20.0, 34.0, Start), label("7 plates", jump1 + 2.0, 23.0, Start), label("8 plates", jump2 - 2.0, 12.0, End)]);
    s.add(strong("every set at 10", xs[3] + 3.0, 52.0, Start));
    s.add(strong("+1 plate", jump1 - 2.0, 35.0, End));
    s
}

fn effort() -> Sketch {
    let mut s = Sketch::new("Each rep moves slower than the last. Stop after rep 8 with two reps still in reserve, rather than grinding to failure at rep 11.");
    let base = 86.0;
    let x = |rep: i32| 20.0 + (rep - 1) as f32 * 11.6;
    let speed = |rep: f32| 58.0 * (1.0 - ((rep - 1.0) / 10.0).powf(1.55));
    let fail_x = x(11);
    let stop_x = (x(8) + x(9)) / 2.0;
    s.add(stroke(axis_x(base, 14.0, 150.0, &[]), Guide));
    s.add(dotted(grid_h(&[base - 20.0, base - 60.0], 14.0, 150.0)));
    s.add(label("bar speed", 16.0, 12.0, Start));
    for r in 1..=8 {
        s.add(column(x(r), base - speed(r as f32), base, 5.2, Inked));
    }
    s.add(dashed(curve(x(1), fail_x, |px| base - speed(1.0 + (px - x(1)) / 11.6)), Guide, 1.0));
    for r in 9..=10 {
        s.add(ghost(x(r), base - speed(r as f32), base, 5.2));
    }
    s.add(stroke_w(segments(&[fail_x - 2.4, base - 2.4, fail_x + 2.4, base + 2.4, fail_x - 2.4, base + 2.4, fail_x + 2.4, base - 2.4]), Guide, 1.6));
    s.add(label("failure", fail_x, 95.0, Center));
    s.add(stroke(line(&[stop_x, 16.0, stop_x, 92.0]), Accent));
    s.add(halo(stop_x, 16.0, 1.8));
    s.add(strong("stop here", stop_x - 5.0, 16.0, End));
    s.add(stroke(bracket(x(9) - 3.0, x(10) + 3.0, 56.0, 2.4), Guide));
    s.add(figure(2.0, 0, (x(9) + x(10)) / 2.0, 37.0, Center));
    s.add(label("in reserve", stop_x + 3.0, 48.0, Start));
    s.all([label("rep 1", x(1), 95.0, Center), label("rep 8", x(8), 95.0, Center)]);
    s
}

fn volume() -> Sketch {
    let mut s = Sketch::new("Growth rises fast up to about 10 hard sets per muscle a week and slowly to 20, while fatigue keeps climbing. Between 10 and 20 is the sweet spot.");
    let base = 90.0;
    let x = |sets: f32| 18.0 + sets * 4.4;
    let growth = |px: f32| base - 66.0 * (1.0 - (-((px - 18.0) / 4.4) / 8.3).exp());
    let fatigue = |px: f32| base - 50.0 * ((px - 18.0) / 132.0).powf(2.2);
    let g = curve(18.0, 150.0, growth);
    let p10 = (x(10.0), growth(x(10.0)));
    s.add(stroke(axis_x(base, 18.0, 150.0, &[x(0.0), x(10.0), x(20.0), x(30.0)]), Guide));
    s.add(stroke(axis_y(18.0, 14.0, base, &[]), Guide));
    s.add(dotted(grid_h(&[base - 22.0, base - 44.0, base - 66.0], 18.0, 150.0)));
    s.all([label("0", x(0.0), 98.0, Center), label("10", x(10.0), 98.0, Center), label("20", x(20.0), 98.0, Center)]);
    s.all([label("hard sets a week", 150.0, 105.0, End), label("growth", 21.0, 10.0, Start)]);
    s.add(band(x(10.0), 14.0, x(20.0), base, Accent));
    s.add(stroke_w(g.clone(), Inked, 1.1));
    s.add(area(under(&g, 18.0, 150.0, base), Inked));
    s.add(dashed(curve(18.0, 150.0, fatigue), Guide, 1.6));
    s.add(label("fatigue", 150.0, 70.0, End));
    s.add(halo(p10.0, p10.1, 2.1));
    s.add(ring(x(20.0), growth(x(20.0)), 1.9, Inked));
    s.add(strong("sweet spot", (x(10.0) + x(20.0)) / 2.0, 19.0, Center));
    s.add(dotted(line(&[p10.0 - 3.0, p10.1 - 2.0, 53.0, 36.0])));
    s.add(strong("most gain", 22.0, 34.0, Start));
    s
}

fn warmup_ramp() -> Sketch {
    let mut s = Sketch::new("Warm up by ramping: something light for 10, about half for 5, about 70 percent for 3, about 85 percent for 1 or 2, then your working sets.");
    let base = 88.0;
    let xs = [30.0, 56.0, 82.0, 108.0, 136.0];
    let pct = [20.0, 50.0, 70.0, 85.0, 100.0];
    let top = |p: f32| base - p * 0.64;
    let reps = ["10 reps", "5 reps", "3 reps", "1 rep"];
    s.add(stroke(axis_x(base, 14.0, 150.0, &[]), Guide));
    s.add(dotted(grid_h(&[top(100.0)], 14.0, 150.0)));
    s.add(label("working weight", 16.0, top(100.0) - 6.0, Start));
    for i in 0..5 {
        s.add(column(xs[i], top(pct[i]), base, 11.0, if i == 4 { Accent } else { Inked }));
    }
    let ramp: Vec<f32> = (0..5).flat_map(|i| [xs[i], top(pct[i]) - 3.0]).collect();
    s.add(dotted(line(&ramp)));
    s.add(halo(xs[4], top(100.0), 1.8));
    for (i, w) in ["light", "50%", "70%", "85%", "work"].iter().enumerate() {
        s.add(text(w, xs[i], 96.0, Center, if i == 4 { Inked } else { Guide }));
    }
    s.add(label("% of your working weight", 82.0, 105.0, Center));
    for (i, r) in reps.iter().enumerate() {
        s.add(text(r, xs[i], top(pct[i]) - 7.0, Center, Inked));
    }
    s
}

fn recovery() -> Sketch {
    let mut s = Sketch::new("Each session leaves you below where you started, then you rebuild above it about 48 to 72 hours later. Train again near that peak and the gains stack. Wait too long and they fade.");
    let (s1, s2, s3, peak) = ((22.0, 72.0), (56.0, 58.0), (90.0, 45.0), (124.0, 33.0));
    let response = smooth(&[
        14.0, 72.0, s1.0, s1.1, 33.0, 86.0, 46.0, 66.0, s2.0, s2.1, 67.0, 73.0, 80.0, 53.0, s3.0, s3.1, 101.0, 60.0, 114.0, 39.0, peak.0, peak.1,
        137.0, 38.0, 150.0, 46.0,
    ]);
    s.add(stroke(axis_x(94.0, 14.0, 150.0, &[]), Guide));
    s.add(dotted(line(&[14.0, 72.0, 150.0, 72.0])));
    s.add(label("where you started", 150.0, 78.0, End));
    s.add(stroke_w(response.clone(), Inked, 1.1));
    s.add(area(under(&response, 14.0, 150.0, 94.0), Inked));
    for p in [s1, s2, s3] {
        s.add(dot(p.0, p.1, 1.9, Inked));
    }
    s.add(dashed(line(&[s1.0, s1.1 - 5.0, s2.0, s2.1 - 5.0, s3.0, s3.1 - 5.0, peak.0, peak.1 - 5.0]), Guide, 1.0));
    s.add(halo(peak.0, peak.1, 2.2));
    s.add(strong("train again", peak.0, peak.1 - 10.0, Center));
    s.add(dot(15.0, 10.0, 1.4, Inked));
    s.add(label("session", 19.0, 10.0, Start));
    s.add(stroke(bracket(s1.0, s2.0, 100.0, -2.4), Guide));
    s.add(strong("48 to 72 h", (s1.0 + s2.0) / 2.0, 106.0, Center));
    s.add(label("if you wait", 150.0, 56.0, End));
    s.add(label("gains stack", 64.0, 38.0, Center));
    s
}

fn soreness() -> Sketch {
    let mut s = Sketch::new("Soreness peaks a day or two after training and fades within the week. Injury pain is sharp from the start, stays, and flares every time the area is loaded.");
    let base = 86.0;
    let ax = |d: f32| 16.0 + d * 8.4;
    let bx = |d: f32| 92.0 + d * 8.4;
    let sore = smooth(&[ax(0.0), 86.0, ax(0.6), 70.0, ax(1.3), 42.0, ax(1.9), 36.0, ax(2.7), 50.0, ax(3.8), 70.0, ax(5.0), 80.0, ax(7.0), 84.0]);
    let injury = line(&[
        bx(0.0), 86.0, bx(0.18), 34.0, bx(1.6), 36.0, bx(2.9), 35.0, bx(3.2), 20.0, bx(3.6), 34.0, bx(5.2), 35.0, bx(5.5), 20.0, bx(5.9), 34.0, bx(7.0), 33.0,
    ]);
    s.add(stroke(axis_x(base, ax(0.0), ax(7.0), &[ax(0.0), ax(3.0), ax(6.0)]), Guide));
    s.add(stroke(axis_x(base, bx(0.0), bx(7.0), &[bx(0.0), bx(3.0), bx(6.0)]), Guide));
    s.all([strong("soreness", ax(0.0), 12.0, Start), strong("injury", bx(0.0), 12.0, Start)]);
    for f in [ax, bx] {
        s.all([label("0", f(0.0), 94.0, Center), label("3", f(3.0), 94.0, Center), label("6", f(6.0), 94.0, Center)]);
    }
    s.add(label("days", ax(7.0), 103.0, End));
    s.add(stroke_w(sore.clone(), Inked, 1.1));
    s.add(area(under(&sore, ax(0.0), ax(7.0), base), Inked));
    s.add(dot(ax(1.9), 36.0, 1.8, Inked));
    s.all([label("peaks", ax(1.9) + 4.0, 30.0, Start), label("fades", ax(4.2), 64.0, Start)]);
    s.add(stroke(injury.clone(), Accent));
    s.add(area(under(&injury, bx(0.0), bx(7.0), base), Accent));
    s.add(halo(bx(5.5), 20.0, 1.9));
    s.add(stroke_w(segments(&[bx(3.2), base, bx(3.2), base - 4.0, bx(5.5), base, bx(5.5), base - 4.0]), Guide, 1.4));
    s.all([strong("load", bx(3.2), 102.0, Center), strong("load", bx(5.5), 102.0, Center)]);
    s.add(label("sharp, stays", bx(0.6), 52.0, Start));
    s
}

/// In pounds: the same curve, its axis in grams per pound (Kotlin's LB branch).
fn protein() -> Sketch {
    let mut s = Sketch::new("The benefit of protein rises until about 0.7 grams per lb of bodyweight a day, then flattens. Up to 1 is a sensible margin. At 175 lb, that is about 130 grams a day.");
    let base = 90.0;
    let x = |g: f32| 18.0 + g * 44.0;
    let per_kg = 1.0 / 0.453_592_37;
    let benefit = |px: f32| base - 50.0 * (1.0 - (-((px - 18.0) / 44.0) / 0.55).exp());
    let c = curve(18.0, 150.0, benefit);
    let p = (x(1.6), benefit(x(1.6)));
    let ticks: Vec<f32> = (0..=12).map(|i| i as f32 * 0.25 * per_kg).filter(|t| *t <= 3.0).map(x).collect();
    s.add(stroke(axis_x(base, 18.0, 150.0, &ticks), Guide));
    s.add(stroke(axis_y(18.0, 30.0, base, &[]), Guide));
    s.add(dotted(grid_h(&[base - 25.0, base - 50.0], 18.0, 150.0)));
    s.all([label("0", x(0.0), 98.0, Center), label("0.5", x(0.5 * per_kg), 98.0, Center), label("1", x(per_kg), 98.0, Center)]);
    s.add(label("g per lb of bodyweight a day", 150.0, 106.0, End));
    s.add(label("muscle gained", 21.0, 30.0, Start));
    s.add(band(x(1.6), 36.0, x(2.2), base, Accent));
    s.add(stroke_w(c.clone(), Inked, 1.1));
    s.add(area(under(&c, 18.0, 150.0, base), Inked));
    s.add(stroke(line(&[p.0, base, p.0, 36.0]), Accent));
    s.add(halo(p.0, p.1, 2.1));
    s.add(figure(0.7, 1, p.0, 17.0, Center));
    s.add(strong("g per lb", p.0, 29.0, Center));
    s.add(label("up to 1", x(2.2) + 2.0, 52.0, Start));
    s.all([label("at 175 lb", 148.0, 72.0, End), strong("130 g a day", 148.0, 80.0, End)]);
    s
}

/// The weekly loop, as Avex RS runs it: reads your log, changes, you train it, 14 days watched.
fn coach_loop() -> Sketch {
    let mut s = Sketch::new("Each Monday the coach reads your log and makes at most two changes. You train with them, and can undo any. It watches every change for 14 days before judging whether it worked.");
    let (cx, cy, r) = (80.0f32, 57.0f32, 33.0f32);
    let on = |deg: f32, rad: f32| (cx + rad * deg.to_radians().cos(), cy + rad * deg.to_radians().sin());
    let arc = |from: f32, to: f32| {
        let mut p = Path::default();
        let p0 = on(from, r);
        p.move_to(p0.0, p0.1);
        let mut a = from;
        while a < to {
            a = (a + 3.0).min(to);
            let q = on(a, r);
            p.line_to(q.0, q.1);
        }
        p
    };
    let head = |deg: f32| {
        let tip = on(deg, r);
        let back = on(deg - 6.0, r);
        arrow_head(tip.0, tip.1, tip.0 - back.0, tip.1 - back.1, 2.6)
    };
    let (top, right, bottom, left) = (on(-90.0, r), on(0.0, r), on(90.0, r), on(180.0, r));
    let gap = 13.0;
    s.add(ring(top.0, top.1, 3.2, Inked));
    s.add(label("reads your log", top.0, top.1 - 10.0, Center));
    s.all([stroke(arc(-90.0 + gap, -gap), Inked), stroke(head(-gap), Inked)]);
    s.add(ring(right.0, right.1, 3.2, Inked));
    s.add(label("changes", right.0 + 7.0, right.1, Start));
    s.all([stroke(arc(gap, 90.0 - gap), Inked), stroke(head(90.0 - gap), Inked)]);
    s.add(Mark::Dot { x: bottom.0, y: bottom.1, r: 3.6, ink: Accent, filled: true, halo: true });
    s.add(strong("you train it", bottom.0, bottom.1 + 11.0, Center));
    let mut watch = Path::default();
    let (a0, a1) = (90.0 + gap, 180.0 - gap);
    for d in 0..14 {
        let a = a0 + (a1 - a0) * d as f32 / 13.0;
        let (o, i) = (on(a, r - 2.2), on(a, r + 2.2));
        watch.move_to(o.0, o.1).line_to(i.0, i.1);
    }
    s.add(stroke(watch, Inked));
    s.add(ring(left.0, left.1, 3.2, Inked));
    s.add(figure(14.0, 0, left.0 - 7.0, left.1 - 4.0, End));
    s.add(label("days watched", left.0 - 7.0, left.1 + 8.0, End));
    s.all([stroke(arc(180.0 + gap, 270.0 - gap), Inked), stroke(head(270.0 - gap), Inked)]);
    s.add(label("each workout", cx, cy, Center));
    s
}

fn readiness() -> Sketch {
    let mut s = Sketch::new("Your readings over two weeks sit inside your own normal range. Today's is below it, so today's targets ease down by a few percent. It never cancels the session.");
    let ys = [46.0, 40.0, 49.0, 43.0, 38.0, 47.0, 51.0, 44.0, 40.0, 48.0, 45.0, 52.0, 55.0, 74.0];
    let xs: Vec<f32> = (0..ys.len()).map(|i| 18.0 + i as f32 * 7.2).collect();
    let trace = smooth(&flat(&xs.iter().copied().zip(ys).collect::<Vec<_>>()));
    let today = (xs[13], ys[13]);
    let gx = 131.0;
    s.add(stroke(axis_x(92.0, 14.0, 114.0, &[xs[0], xs[7], xs[13]]), Guide));
    s.add(band_r(14.0, 32.0, 114.0, 60.0, Guide, 2.0));
    s.add(label("your normal", 16.0, 24.0, Start));
    s.all([label("14 days", 16.0, 100.0, Start), strong("today", today.0, 100.0, Center)]);
    s.add(stroke(trace, Inked));
    for i in 0..13 {
        s.add(dot(xs[i], ys[i], 1.1, Inked));
    }
    s.add(halo(today.0, today.1, 2.2));
    s.add(stroke(axis_y(gx, 24.0, 88.0, &[24.0, 40.0, 56.0, 72.0, 88.0]), Guide));
    s.all([label("targets", gx, 14.0, Center), label("+", gx + 4.0, 25.0, Start), label("0", gx + 4.0, 56.0, Start), label("-", gx + 4.0, 87.0, Start)]);
    s.add(dotted(line(&[today.0 + 4.0, today.1 - 1.0, gx - 5.0, 64.0])));
    s.add(stroke_w(line(&[gx - 4.0, 64.0, gx + 1.0, 64.0]), Accent, 1.4));
    s.add(dot(gx, 64.0, 1.9, Accent));
    s.add(strong("lighter", gx + 4.0, 64.0, Start));
    s
}

/// The block: eight weeks, five that build, then heavier, test and deload, the last three drawn
/// wider than they are so their names fit (Kotlin drew four phases over six weeks). The curves are Kotlin's; the phases are spread over the same width.
fn block() -> Sketch {
    let mut s = Sketch::new("Across a block, fatigue climbs faster than fitness, so what you can show stays flat. The deload week clears the fatigue, and what you built shows.");
    let x = |w: f32| 16.0 + w * 22.3;
    let fitness = smooth(&[x(0.0), 70.0, x(2.0), 62.0, x(4.0), 54.0, x(5.0), 51.0, x(6.0), 49.0]);
    let fatigue = smooth(&[x(0.0), 74.0, x(2.0), 54.0, x(4.0), 40.0, x(5.0), 36.0, x(6.0), 72.0]);
    let shows = smooth(&[x(0.0), 88.0, x(2.0), 88.0, x(4.0), 89.0, x(5.0), 86.0, x(5.6), 70.0, x(6.0), 58.0]);
    for (a, b, t) in PHASES {
        s.add(band_r(x(a) + 0.8, 14.0, x(b) - 0.8, 18.0, if b == 6.0 { Accent } else { Guide }, 2.0));
        let _ = t;
    }
    for (a, b, t) in PHASES {
        s.add(text(t, (x(a) + x(b)) / 2.0, 25.0, Center, if b == 6.0 { Inked } else { Guide }));
    }
    s.add(stroke(axis_x(94.0, 16.0, 150.0, &(0..=5).map(|w| x(w as f32 * 1.2)).collect::<Vec<_>>()), Guide));
    s.add(band(x(4.8), 32.0, x(6.0), 94.0, Accent));
    s.all([label("week 1", x(0.6), 102.0, Center), label("week 8", x(5.4), 102.0, Center)]);
    s.add(dashed(fatigue, Guide, 1.6));
    s.add(stroke(fitness, Inked));
    s.add(label("fatigue", x(3.4), 36.0, Center));
    s.add(strong("fitness", x(2.6), 67.0, Center));
    s.add(stroke(shows.clone(), Accent));
    s.add(area(under(&shows, x(0.0), x(6.0), 94.0), Accent));
    s.add(halo(x(6.0), 58.0, 2.2));
    s.add(strong("what shows", x(4.8), 80.0, End));
    s
}

/// The block's phases on the drawings' six-unit axis.
pub const PHASES: [(f32, f32, &str); 4] = [(0.0, 2.4, "build"), (2.4, 3.6, "heavier"), (3.6, 4.8, "test"), (4.8, 6.0, "deload")];

fn zones() -> Sketch {
    let mut s = Sketch::new("An easy 45-minute session warms up, then holds steady in zone 2, the pace where you can still talk in full sentences. Late in the session heart rate drifts up slightly at the same pace.");
    let bands = [18.0, 30.0, 42.0, 54.0, 66.0, 78.0];
    let t = |m: f32| 40.0 + m / 45.0 * 110.0;
    let hr = smooth(&[
        t(0.0), 76.0, t(3.0), 72.0, t(7.0), 63.5, t(10.0), 60.5, t(16.0), 60.0, t(22.0), 61.0, t(28.0), 59.8, t(34.0), 59.6, t(39.0), 58.4, t(45.0), 56.2,
    ]);
    s.add(stroke(grid_h(&bands, 40.0, 150.0), Guide));
    s.add(band(40.0, 54.0, 150.0, 66.0, Accent));
    s.all([
        label("5", 34.0, 24.0, End),
        label("4", 34.0, 36.0, End),
        label("3", 34.0, 48.0, End),
        strong("zone 2", 34.0, 60.0, End),
        label("1", 34.0, 72.0, End),
    ]);
    s.add(stroke(axis_x(84.0, 40.0, 150.0, &[t(0.0), t(15.0), t(30.0), t(45.0)]), Guide));
    s.all([label("0", t(0.0), 92.0, Center), label("15", t(15.0), 92.0, Center), label("30", t(30.0), 92.0, Center), label("45 min", t(45.0), 92.0, End)]);
    s.add(stroke_w(hr.clone(), Inked, 1.1));
    s.add(area(under(&hr, t(0.0), t(45.0), 78.0), Inked));
    s.add(halo(t(22.0), 61.0, 2.0));
    s.add(dotted(line(&[t(22.0), 57.0, t(22.0), 38.0])));
    s.add(strong("you can still talk", t(22.0) + 3.0, 36.0, Start));
    s.add(label("drift", t(45.0), 48.0, End));
    s.add(label("heart rate", 16.0, 10.0, Start));
    s
}

fn week_cells(top: f32, bottom: f32) -> Path {
    let mut p = Path::default();
    for i in 0..7 {
        let c = 24.0 + i as f32 * 18.8;
        p.round_rect(c - 8.0, top, c + 8.0, bottom, 2.5);
    }
    p
}

fn intervals() -> Sketch {
    let mut s = Sketch::new("One interval session a week: a warm-up, five hard efforts with easy recoveries between, a cool-down. Put it on a day at least a full day away from your heavy leg sessions.");
    let (hi, lo, floor) = (15.0, 36.0, 46.0);
    let mut profile = Path::default();
    profile.move_to(16.0, floor).line_to(32.0, lo + 2.0);
    let mut x = 34.0;
    for _ in 0..5 {
        profile.line_to(x, lo).line_to(x, hi).line_to(x + 9.0, hi).line_to(x + 9.0, lo);
        x += 19.0;
        profile.line_to(x, lo);
    }
    profile.line_to(150.0, floor);
    let mut bouts = Path::default();
    let mut x = 34.0;
    for _ in 0..5 {
        bouts.move_to(x, hi).line_to(x + 9.0, hi).line_to(x + 9.0, floor).line_to(x, floor).close();
        x += 19.0;
    }
    s.add(stroke(line(&[16.0, floor, 150.0, floor]), Guide));
    s.add(label("one hard session", 150.0, 7.0, End));
    s.add(stroke(profile, Accent));
    s.add(area(bouts, Accent));
    s.add(strong("hard", 38.5, 8.0, Center));
    let day = |i: usize| 24.0 + i as f32 * 18.8;
    s.add(stroke(week_cells(66.0, 88.0), Guide));
    for (i, l) in ["M", "T", "W", "T", "F", "S", "S"].iter().enumerate() {
        s.add(text(l, day(i), 96.0, Center, if i == 2 { Inked } else { Guide }));
    }
    s.all([column(day(0), 70.0, 85.0, 5.0, Inked), column(day(4), 70.0, 85.0, 5.0, Inked)]);
    s.all([label("legs", day(0), 104.0, Center), label("legs", day(4), 104.0, Center)]);
    let c = day(2);
    s.add(stroke(line(&[c - 5.0, 84.0, c - 5.0, 72.0, c - 2.0, 72.0, c - 2.0, 84.0, c + 1.0, 84.0, c + 1.0, 72.0, c + 4.0, 72.0, c + 4.0, 84.0]), Accent));
    s.add(ring(day(5), 77.0, 3.0, Inked));
    let mut q = Path::default();
    q.move_to(day(0) + 3.0, 64.0).quad_to((day(0) + day(2)) / 2.0, 56.0, day(2) - 3.0, 64.0);
    s.add(Mark::Line { path: q, ink: Guide, weight: 1.0, style: Stroked::Dotted });
    s.add(strong("a day clear", (day(0) + day(2)) / 2.0, 54.0, Center));
    s.add(label("easy", day(5), 104.0, Center));
    s
}

/// The lens two circles share (Kotlin `lens`).
pub fn lens() -> Path {
    let mut p = Path::default();
    p.arc(28.0, 24.0, 96.0, 92.0, -58.03, 116.06, true);
    p.arc(64.0, 24.0, 132.0, 92.0, 121.97, 116.06, false);
    p.close();
    p
}

fn swaps() -> Sketch {
    let mut s = Sketch::new("Two lifts are interchangeable when they train the same muscle through the same kind of movement. A fly trains the chest but is not a press, an overhead press is a press but not for the chest. A bench press and a dumbbell press are both, so swap them freely.");
    let mut muscle = Path::default();
    muscle.oval(28.0, 24.0, 96.0, 92.0);
    let mut movement = Path::default();
    movement.oval(64.0, 24.0, 132.0, 92.0);
    s.add(stroke(muscle, Inked));
    s.add(stroke(movement, Inked));
    s.all([label("same muscle", 46.0, 16.0, Center), label("same movement", 114.0, 16.0, Center)]);
    s.all([label("fly", 46.0, 60.0, Center), label("overhead", 114.0, 60.0, Center)]);
    s.add(area(lens(), Accent));
    s.add(halo(80.0, 58.0, 2.4));
    s.add(dotted(line(&[80.0, 63.0, 80.0, 96.0])));
    s.add(strong("swap freely", 80.0, 104.0, Center));
    s
}

fn plateaus() -> Sketch {
    let mut s = Sketch::new("A lift climbs, then sits flat for three sessions. That is a stall. Stepping back about ten percent and building up again usually carries it past where it was stuck.");
    let climb = smooth(&[20.0, 84.0, 36.0, 74.0, 52.0, 62.0, 68.0, 53.0]);
    let flat_l = line(&[68.0, 53.0, 108.0, 53.0]);
    let restart = smooth(&[108.0, 53.0, 116.0, 62.0, 128.0, 53.0, 150.0, 34.0]);
    s.add(stroke(axis_x(94.0, 16.0, 152.0, &[20.0, 44.0, 68.0, 88.0, 108.0, 129.0, 150.0]), Guide));
    s.add(label("sessions", 152.0, 103.0, End));
    s.add(stroke(climb, Inked));
    s.add(stroke(flat_l, Inked));
    s.all([dot(68.0, 53.0, 1.6, Inked), dot(88.0, 53.0, 1.6, Inked), dot(108.0, 53.0, 1.6, Inked)]);
    s.add(stroke(bracket(68.0, 108.0, 44.0, 2.4), Guide));
    s.add(strong("three flat", 88.0, 38.0, Center));
    s.add(dotted(line(&[108.0, 53.0, 152.0, 53.0])));
    s.add(stroke(restart.clone(), Accent));
    s.add(area(under(&restart, 108.0, 150.0, 94.0), Accent));
    s.add(halo(116.0, 62.0, 2.2));
    s.add(strong("step back", 116.0, 74.0, Center));
    s.add(label("past it", 150.0, 26.0, End));
    s
}

fn coming_back() -> Sketch {
    let mut s = Sketch::new("Strength is built slowly, slips a little during time off, and comes back much faster than it was built the first time.");
    let built = smooth(&[18.0, 84.0, 32.0, 73.0, 46.0, 62.0, 62.0, 52.0]);
    let lost = line(&[62.0, 52.0, 86.0, 64.0]);
    let rebuilt = smooth(&[86.0, 64.0, 93.0, 56.0, 100.0, 51.0, 114.0, 45.0, 150.0, 38.0]);
    s.add(stroke(axis_x(94.0, 16.0, 152.0, &[]), Guide));
    s.add(band(62.0, 22.0, 86.0, 94.0, Guide));
    s.add(label("time off", 74.0, 16.0, Center));
    s.add(stroke(built, Inked));
    s.add(dashed(lost, Guide, 1.6));
    s.add(dotted(line(&[62.0, 52.0, 152.0, 52.0])));
    s.add(stroke(rebuilt.clone(), Accent));
    s.add(area(under(&rebuilt, 86.0, 150.0, 94.0), Accent));
    s.add(halo(98.5, 52.0, 2.2));
    s.all([stroke(bracket(18.0, 62.0, 99.0, -2.4), Guide), stroke(bracket(86.0, 98.5, 99.0, -2.4), Guide)]);
    s.all([label("built", 40.0, 106.0, Center), strong("rebuilt", 92.0, 106.0, Center)]);
    s
}

fn losing_weight() -> Sketch {
    let mut s = Sketch::new("Bodyweight comes down slowly, about 0.7 percent a week, while the weight on the bar holds. A lift that stays put while you get lighter has done its job.");
    let weight = line(&[24.0, 34.0, 150.0, 58.0]);
    let lift = smooth(&[24.0, 76.0, 56.0, 75.0, 88.0, 76.0, 120.0, 75.0, 150.0, 75.0]);
    s.add(stroke(axis_x(94.0, 16.0, 152.0, &[24.0, 66.0, 108.0, 150.0]), Guide));
    s.add(label("weeks", 152.0, 103.0, End));
    s.add(dashed(weight, Guide, 1.6));
    s.add(label("bodyweight", 24.0, 26.0, Start));
    s.add(stroke(lift.clone(), Inked));
    s.add(area(under(&lift, 24.0, 150.0, 94.0), Inked));
    s.add(strong("your lift", 24.0, 68.0, Start));
    s.add(halo(150.0, 75.0, 2.2));
    s.add(strong("held", 146.0, 68.0, End));
    s.add(figure(0.7, 1, 98.0, 22.0, Start));
    s.add(label("percent a week", 122.0, 24.0, Start));
    s
}

fn body_parts() -> Sketch {
    let mut s = Sketch::new("Four levels for a muscle. Skip leaves it out. Light holds it with two sets a week. Normal is the plan as written. Focus trains it more often and first, with a little taken from everything else.");
    let x = |i: i32| 36.0 + i as f32 * 32.0;
    let base = 86.0;
    s.add(stroke(line(&[16.0, base, 152.0, base]), Guide));
    s.add(ghost(x(0), 60.0, base, 16.0));
    s.add(column(x(1), 74.0, base, 16.0, Inked));
    s.add(column(x(2), 56.0, base, 16.0, Inked));
    s.add(column(x(3), 26.0, base, 16.0, Accent));
    s.add(stroke(line(&[x(1) - 8.0, 74.0, x(1) + 8.0, 74.0]), Inked));
    for (i, t) in ["skip", "light", "normal"].iter().enumerate() {
        s.add(label(t, x(i as i32), 96.0, Center));
    }
    s.add(strong("focus", x(3), 96.0, Center));
    s.add(halo(x(3), 26.0, 2.4));
    s.add(strong("more often, first", x(3) + 8.0, 16.0, End));
    s.add(figure(2.0, 0, x(1) - 5.0, 60.0, Start));
    s.add(label("sets", x(1) + 4.0, 66.0, Start));
    s
}

fn your_week() -> Sketch {
    let mut s = Sketch::new("One week of seven days. Four lifting days stay where they are. Easy cardio goes on a free day, the one hard session sits a full day clear of the leg days, and one day stays fully off.");
    let day = |i: usize| 24.0 + i as f32 * 18.8;
    s.add(label("one week", 16.0, 12.0, Start));
    s.add(stroke(week_cells(28.0, 70.0), Guide));
    for (i, l) in ["M", "T", "W", "T", "F", "S", "S"].iter().enumerate() {
        s.add(label(l, day(i), 80.0, Center));
    }
    for i in [0, 1, 3, 4] {
        s.add(column(day(i), if i == 1 || i == 4 { 34.0 } else { 42.0 }, 66.0, 6.0, Inked));
    }
    s.all([label("legs", day(1), 22.0, Center), label("legs", day(4), 22.0, Center)]);
    s.add(stroke(smooth(&[day(2) - 6.0, 54.0, day(2) - 2.0, 50.0, day(2) + 2.0, 54.0, day(2) + 6.0, 50.0]), Accent));
    let c = day(6);
    s.add(stroke(
        line(&[
            c - 6.0, 62.0, c - 6.0, 40.0, c - 3.0, 40.0, c - 3.0, 62.0, c - 1.5, 62.0, c - 1.5, 40.0, c + 1.5, 40.0, c + 1.5, 62.0, c + 3.0, 62.0, c + 3.0, 40.0,
            c + 6.0, 40.0, c + 6.0, 62.0,
        ]),
        Accent,
    ));
    s.add(ring(day(5), 49.0, 3.0, Inked));
    s.all([label("lift", (day(0) + day(1)) / 2.0, 92.0, Center), label("easy", day(2), 92.0, Center), label("off", day(5), 92.0, Center)]);
    s.add(strong("hard", day(6), 92.0, Center));
    let mut q = Path::default();
    q.move_to(day(4) + 3.0, 74.0).quad_to((day(4) + day(6)) / 2.0, 108.0, day(6) - 3.0, 96.0);
    s.add(Mark::Line { path: q, ink: Guide, weight: 1.0, style: Stroked::Dotted });
    s.add(halo(day(6), 36.0, 2.0));
    s.add(strong("a day clear of legs", (day(4) + day(6)) / 2.0 - 16.0, 104.0, Center));
    s
}

// ── The gear lessons (new) ───────────────────────────────────────────────────

/// The repetition continuum: the load you can lift falls as the reps rise, and from about 5 to
/// about 30 reps the growth is the same when the set ends near failure (the drawing in design 48).
fn light_dumbbells() -> Sketch {
    let mut s = Sketch::new("The weight you can lift falls as the reps rise. Anywhere from about 5 to 30 reps builds about the same muscle, when the set ends close to failure.");
    let load = |px: f32| 90.0 - 72.0 * (-((px - 18.0) / 40.0)).exp();
    let c = curve(20.0, 150.0, load);
    s.add(stroke(axis_y(18.0, 12.0, 92.0, &[]), Guide));
    s.add(stroke(axis_x(92.0, 18.0, 150.0, &[]), Guide));
    s.add(band(46.0, 12.0, 112.0, 92.0, Accent));
    s.add(label("5 to 30 reps build the same", 50.0, 18.0, Start));
    s.add(stroke(c, Accent));
    s.all([label("heavy", 18.0, 100.0, Start), label("light", 150.0, 100.0, End)]);
    s
}

/// The ladder at a fixed weight: the pair stays, the range climbs its bands, then one side at a
/// time, then slower reps. The bands are the coach's own.
pub fn fixed_weight(g: &GearThresholds) -> Sketch {
    let mut s = Sketch::new("The pair stays the same while the lift gets harder: the range widens band by band, then one side at a time, then slower reps.");
    let steps: Vec<String> = g.bands.iter().map(|b| format!("{} to {}", b.min, b.max)).chain(["one side".to_string(), "slower".to_string()]).collect();
    let n = steps.len() as f32;
    let w = 128.0 / n;
    let rise = 58.0 / n;
    let mut pts = vec![18.0, 80.0];
    for i in 0..steps.len() {
        let (x0, y) = (18.0 + i as f32 * w, 80.0 - i as f32 * rise);
        if i > 0 {
            pts.extend([x0, y]);
        }
        pts.extend([x0 + w, y]);
        if i + 1 < steps.len() {
            pts.extend([x0 + w, y - rise]);
        }
    }
    let stair = line(&pts);
    s.add(dashed(line(&[18.0, 92.0, 150.0, 92.0]), Guide, 1.6));
    s.add(label("the same pair", 18.0, 100.0, Start));
    s.add(stroke_w(stair.clone(), Accent, 1.2));
    s.add(area(under(&stair, 18.0, 146.0, 92.0), Accent));
    for (i, t) in steps.iter().enumerate() {
        // Each step's words end short of the next riser: centred, a range ran into it.
        let (x, y) = (18.0 + (i + 1) as f32 * w - 3.0, 80.0 - i as f32 * rise);
        s.add(text(t, x, y - 6.0, End, if i + 1 == steps.len() { Inked } else { Guide }));
    }
    s.add(halo(18.0 + n * w, 80.0 - (n - 1.0) * rise, 2.0));
    s.add(label("harder", 18.0, 12.0, Start));
    s
}

/// What the advice reads: each lift's reps-it-could-have-done at the heaviest pair against the
/// line, and the lifts past it in the accent. The line is the coach's.
pub fn buy_heavier(g: &GearThresholds) -> Sketch {
    let line_reps = g.outgrown_reps as f32;
    let mut s = Sketch::new(format!(
        "Each lift's reps at the heaviest pair, taken with the reps left. Three are past {} and one is not: the advice names a pair only when enough lifts are past it.",
        g.outgrown_reps
    ));
    let lifts = [("bench", 24.0), ("row", 22.0), ("squat", 27.0), ("raise", 14.0)];
    let y = |r: f32| 90.0 - r * 2.4;
    let xs = [44.0, 74.0, 104.0, 134.0];
    s.add(stroke(line(&[22.0, 90.0, 150.0, 90.0]), Guide));
    s.add(dashed(line(&[22.0, y(line_reps), 150.0, y(line_reps)]), Guide, 1.4));
    s.add(label(&format!("{} reps", g.outgrown_reps), 22.0, y(line_reps) - 6.0, Start));
    for (i, (name, reps)) in lifts.iter().enumerate() {
        let past = *reps >= line_reps;
        s.add(column(xs[i], y(*reps), 90.0, 12.0, if past { Accent } else { Inked }));
        s.add(text(name, xs[i], 98.0, Center, if past { Inked } else { Guide }));
    }
    s.add(halo(xs[2], y(lifts[2].1), 2.0));
    s.add(figure(g.advice_min_lifts as f32, 0, 22.0, 14.0, Start));
    s.add(label("lifts past it", 32.0, 16.0, Start));
    s
}

// ── The contents list's miniatures (Kotlin `AcademyThumbs`) ──────────────────
//
// Each lesson's own composition for the row's 84-unit tile, made for its size the way an app icon
// is: one idea, heavy strokes, the accent in one place, nothing that needs a word. Kotlin's first
// cut drew the hero with its words stripped, and the owner found that "off": a drawing that only
// makes sense finished reads as half-loaded without its labels. Ported mark for mark; the three
// gear lessons are new, in the same grammar.

const INK_W: f32 = 1.9;
const ACCENT_W: f32 = 1.6;
const GUIDE_W: f32 = 2.2;

fn t_ink(p: Path) -> Mark {
    stroke_w(p, Inked, INK_W)
}
fn t_accent(p: Path) -> Mark {
    stroke_w(p, Accent, ACCENT_W)
}
fn t_guide(p: Path) -> Mark {
    stroke_w(p, Guide, GUIDE_W)
}

fn still(description: &str, marks: impl IntoIterator<Item = Mark>) -> Sketch {
    let mut s = Sketch::new(description);
    s.all(marks);
    s
}

/// A lesson's miniature (current or retired id); `None` for an unknown one.
pub fn thumb(id: &str) -> Option<Sketch> {
    let l = ac::lesson(id)?;
    Some(match l.id {
        "training.getting_stronger" => t_stairs(),
        "training.effort" => t_reserve(),
        "training.volume" => t_dose_curve(),
        "training.form" => t_ramp(),
        "training.recovery" => t_waves(),
        "training.soreness" => t_two_pains(),
        "training.protein" => t_plateau(),
        "coach.how_it_decides" => t_loop(),
        "coach.readiness" => t_band(),
        "coach.blocks" => t_phases(),
        "cardio.zone2" => t_zone(),
        "cardio.intervals" => t_pulses(),
        "cardio.your_week" => t_week(),
        "training.swaps" => t_overlap(),
        "training.plateaus" => t_stall(),
        "training.coming_back" => t_rebound(),
        "training.losing_weight" => t_holding(),
        "training.body_parts" => t_levels(),
        ac::GEAR_LIGHT => t_continuum(),
        ac::GEAR_FIXED => t_ladder(),
        ac::GEAR_BUY => t_past_line(),
        _ => return None,
    })
}

fn t_stairs() -> Sketch {
    let steps = line(&[16.0, 88.0, 48.0, 88.0, 48.0, 68.0, 80.0, 68.0, 80.0, 48.0, 112.0, 48.0, 112.0, 26.0, 146.0, 26.0]);
    still("A staircase climbing to a dot.", [
        t_guide(line(&[12.0, 96.0, 150.0, 96.0])),
        area(under(&steps, 16.0, 146.0, 96.0), Inked),
        t_ink(steps),
        halo(146.0, 26.0, 6.0),
    ])
}

fn t_reserve() -> Sketch {
    let mut m: Vec<Mark> = (0..7).map(|i| column(22.0 + i as f32 * 14.0, 22.0 + i as f32 * 8.0, 92.0, 9.0, Inked)).collect();
    m.extend((0..2).map(|i| column(124.0 + i as f32 * 14.0, 78.0 + i as f32 * 6.0, 92.0, 9.0, Guide)));
    m.push(t_accent(line(&[114.0, 12.0, 114.0, 98.0])));
    still("Falling columns, a line, two short columns left.", m)
}

fn t_dose_curve() -> Sketch {
    let g = |x: f32| 92.0 - 70.0 * (1.0 - (-(x - 16.0) / 36.0).exp());
    let c = curve(16.0, 148.0, g);
    still("A curve that rises and flattens, a band where it bends.", [
        t_guide(line(&[16.0, 12.0, 16.0, 92.0, 148.0, 92.0])),
        band(56.0, 14.0, 100.0, 92.0, Accent),
        area(under(&c, 16.0, 148.0, 92.0), Inked),
        t_ink(c),
        halo(56.0, g(56.0), 6.0),
    ])
}

fn t_ramp() -> Sketch {
    let xs = [26.0, 54.0, 82.0, 110.0, 138.0];
    let tops = [76.0, 62.0, 48.0, 35.0, 18.0];
    let mut m = vec![t_guide(line(&[12.0, 92.0, 150.0, 92.0]))];
    m.extend((0..5).map(|i| column(xs[i], tops[i], 92.0, 17.0, if i == 4 { Accent } else { Inked })));
    still("Five columns, each taller.", m)
}

fn t_waves() -> Sketch {
    let w = smooth(&[12.0, 74.0, 22.0, 74.0, 38.0, 94.0, 54.0, 58.0, 70.0, 80.0, 90.0, 42.0, 106.0, 64.0, 126.0, 24.0, 148.0, 36.0]);
    still("A line that dips and climbs higher each time.", [
        dotted(line(&[12.0, 74.0, 150.0, 74.0])),
        area(under(&w, 12.0, 148.0, 100.0), Inked),
        t_ink(w),
        halo(126.0, 24.0, 6.0),
    ])
}

fn t_two_pains() -> Sketch {
    let hump = smooth(&[14.0, 90.0, 24.0, 70.0, 34.0, 30.0, 44.0, 38.0, 58.0, 76.0, 72.0, 88.0]);
    let sharp = line(&[88.0, 90.0, 91.0, 34.0, 108.0, 36.0, 114.0, 16.0, 120.0, 34.0, 136.0, 34.0, 142.0, 16.0, 148.0, 32.0]);
    still("A soft hump beside a sharp spiky line.", [
        t_guide(line(&[12.0, 92.0, 74.0, 92.0])),
        t_guide(line(&[86.0, 92.0, 150.0, 92.0])),
        area(under(&hump, 14.0, 72.0, 92.0), Inked),
        t_ink(hump),
        area(under(&sharp, 88.0, 148.0, 92.0), Accent),
        t_accent(sharp),
    ])
}

fn t_plateau() -> Sketch {
    let b = |x: f32| 92.0 - 68.0 * (1.0 - (-(x - 16.0) / 24.0).exp());
    let c = curve(16.0, 148.0, b);
    still("A curve that climbs and goes flat, marked where it flattens.", [
        t_guide(line(&[16.0, 12.0, 16.0, 92.0, 148.0, 92.0])),
        area(under(&c, 16.0, 148.0, 92.0), Inked),
        t_accent(line(&[86.0, 92.0, 86.0, 16.0])),
        t_ink(c),
        halo(86.0, b(86.0), 6.0),
    ])
}

fn t_loop() -> Sketch {
    let (cx, cy, r) = (80.0f32, 55.0f32, 38.0f32);
    let on = |deg: f32| (cx + r * deg.to_radians().cos(), cy + r * deg.to_radians().sin());
    let mut arcs = Path::default();
    for from in [-90.0f32, 0.0, 90.0, 180.0] {
        let (a0, a1) = (from + 16.0, from + 74.0);
        arcs.arc(cx - r, cy - r, cx + r, cy + r, a0, a1 - a0, true);
        let (tip, back) = (on(a1), on(a1 - 6.0));
        arcs.add(&arrow_head(tip.0, tip.1, tip.0 - back.0, tip.1 - back.1, 5.0));
    }
    let (top, right, bottom, left) = (on(-90.0), on(0.0), on(90.0), on(180.0));
    still("Four arrows round a circle, one stop lit.", [
        t_ink(arcs),
        ring(top.0, top.1, 5.5, Inked),
        ring(right.0, right.1, 5.5, Inked),
        ring(left.0, left.1, 5.5, Inked),
        halo(bottom.0, bottom.1, 7.0),
    ])
}

fn t_band() -> Sketch {
    let ys = [44.0, 36.0, 48.0, 38.0, 34.0, 46.0, 40.0, 50.0, 78.0];
    let pts: Vec<f32> = ys.iter().enumerate().flat_map(|(i, y)| [18.0 + i as f32 * 15.5, *y]).collect();
    let (lx, ly) = (pts[pts.len() - 2], pts[pts.len() - 1]);
    still("A line inside a band until its last point drops out of it.", [
        band_r(12.0, 26.0, 150.0, 58.0, Guide, 4.0),
        t_ink(smooth(&pts)),
        halo(lx, ly, 6.0),
    ])
}

fn t_phases() -> Sketch {
    let fitness = smooth(&[14.0, 84.0, 60.0, 74.0, 104.0, 64.0, 148.0, 56.0]);
    let shows = smooth(&[14.0, 94.0, 90.0, 94.0, 118.0, 90.0, 134.0, 70.0, 148.0, 44.0]);
    still("Four phases over a line that rises at the end.", [
        band_r(14.0, 14.0, 58.0, 22.0, Guide, 3.0),
        band_r(62.0, 14.0, 104.0, 22.0, Guide, 3.0),
        band_r(108.0, 14.0, 124.0, 22.0, Guide, 3.0),
        band_r(128.0, 14.0, 148.0, 22.0, Accent, 3.0),
        t_ink(fitness),
        area(under(&shows, 14.0, 148.0, 98.0), Accent),
        t_accent(shows),
        halo(148.0, 44.0, 6.0),
    ])
}

fn t_zone() -> Sketch {
    let hr = smooth(&[14.0, 90.0, 30.0, 80.0, 44.0, 60.0, 64.0, 56.0, 90.0, 58.0, 116.0, 55.0, 148.0, 56.0]);
    still("A heart-rate line that rises into a band and stays there.", [
        t_guide(grid_h(&[24.0, 48.0, 64.0, 88.0], 12.0, 150.0)),
        band(12.0, 48.0, 150.0, 64.0, Accent),
        area(under(&hr, 14.0, 148.0, 96.0), Inked),
        t_ink(hr),
    ])
}

fn t_pulses() -> Sketch {
    let mut wave = Path::default();
    wave.move_to(12.0, 88.0).line_to(26.0, 70.0);
    let mut fills = Path::default();
    let mut x = 30.0;
    for _ in 0..4 {
        wave.line_to(x, 70.0).line_to(x, 22.0).line_to(x + 14.0, 22.0).line_to(x + 14.0, 70.0);
        fills.move_to(x, 22.0).line_to(x + 14.0, 22.0).line_to(x + 14.0, 92.0).line_to(x, 92.0).close();
        x += 28.0;
        wave.line_to(x, 70.0);
    }
    wave.line_to(150.0, 88.0);
    still("Four hard efforts with easy gaps between.", [
        t_guide(line(&[12.0, 92.0, 150.0, 92.0])),
        area(fills, Accent),
        t_accent(wave),
    ])
}

fn t_week() -> Sketch {
    let day = |i: usize| 22.0 + i as f32 * 19.4;
    let mut m = vec![t_guide(line(&[12.0, 92.0, 150.0, 92.0]))];
    for i in [0, 1, 3, 4] {
        m.push(column(day(i), if i == 1 || i == 4 { 30.0 } else { 44.0 }, 92.0, 9.0, Inked));
    }
    let d2 = day(2);
    m.push(t_accent(smooth(&[d2 - 7.0, 70.0, d2 - 2.5, 60.0, d2 + 2.5, 70.0, d2 + 7.0, 60.0])));
    let d6 = day(6);
    m.push(t_accent(line(&[d6 - 6.0, 88.0, d6 - 6.0, 40.0, d6, 40.0, d6, 88.0, d6 + 6.0, 88.0, d6 + 6.0, 40.0])));
    m.push(ring(day(5), 66.0, 5.0, Inked));
    still("Seven days: lifting columns, two cardio marks, one day open.", m)
}

fn t_overlap() -> Sketch {
    let mut a = Path::default();
    a.oval(28.0, 24.0, 96.0, 92.0);
    let mut b = Path::default();
    b.oval(64.0, 24.0, 132.0, 92.0);
    still("Two circles and the lens they share.", [t_ink(a), t_ink(b), area(lens(), Accent), halo(80.0, 58.0, 6.0)])
}

fn t_stall() -> Sketch {
    let restart = smooth(&[98.0, 52.0, 108.0, 64.0, 122.0, 52.0, 146.0, 26.0]);
    still("A climb that goes flat, then the step back that gets past it.", [
        t_guide(line(&[12.0, 96.0, 150.0, 96.0])),
        t_ink(line(&[16.0, 86.0, 52.0, 52.0, 98.0, 52.0])),
        area(under(&restart, 98.0, 146.0, 96.0), Accent),
        t_accent(restart),
        halo(108.0, 64.0, 6.0),
    ])
}

fn t_rebound() -> Sketch {
    let rebuilt = smooth(&[88.0, 68.0, 98.0, 52.0, 112.0, 40.0, 146.0, 30.0]);
    still("Built slowly, a dip, rebuilt steeply.", [
        t_guide(line(&[12.0, 96.0, 150.0, 96.0])),
        t_ink(smooth(&[16.0, 88.0, 36.0, 72.0, 60.0, 50.0])),
        dashed(line(&[60.0, 50.0, 88.0, 68.0]), Guide, GUIDE_W),
        area(under(&rebuilt, 88.0, 146.0, 96.0), Accent),
        t_accent(rebuilt),
        halo(101.0, 50.0, 6.0),
    ])
}

fn t_holding() -> Sketch {
    let lift = line(&[16.0, 70.0, 146.0, 70.0]);
    still("One line coming down, one holding level.", [
        dashed(line(&[16.0, 24.0, 146.0, 52.0]), Guide, GUIDE_W),
        area(under(&lift, 16.0, 146.0, 96.0), Inked),
        t_ink(lift),
        halo(146.0, 70.0, 6.0),
    ])
}

fn t_levels() -> Sketch {
    still("Four columns: none, a little, the usual, and more.", [
        t_guide(line(&[12.0, 92.0, 150.0, 92.0])),
        ghost(30.0, 62.0, 92.0, 20.0),
        column(64.0, 76.0, 92.0, 20.0, Inked),
        column(98.0, 54.0, 92.0, 20.0, Inked),
        column(132.0, 22.0, 92.0, 20.0, Accent),
        halo(132.0, 22.0, 6.0),
    ])
}

/// New: the load falls as the reps rise, and a wide band in the middle builds the same.
fn t_continuum() -> Sketch {
    let load = |x: f32| 90.0 - 72.0 * (-((x - 18.0) / 40.0)).exp();
    let c = curve(18.0, 148.0, load);
    still("A falling curve with a wide band across its middle.", [
        t_guide(line(&[12.0, 92.0, 150.0, 92.0])),
        band(46.0, 14.0, 112.0, 92.0, Accent),
        area(under(&c, 18.0, 148.0, 92.0), Inked),
        t_ink(c),
        halo(80.0, load(80.0), 6.0),
    ])
}

/// New: the pair stays level while the lift climbs a ladder of harder steps.
fn t_ladder() -> Sketch {
    let stair = line(&[16.0, 84.0, 42.0, 84.0, 42.0, 70.0, 68.0, 70.0, 68.0, 56.0, 94.0, 56.0, 94.0, 42.0, 120.0, 42.0, 120.0, 28.0, 146.0, 28.0]);
    still("A level line and a ladder climbing above it.", [
        dashed(line(&[12.0, 92.0, 150.0, 92.0]), Guide, GUIDE_W),
        area(under(&stair, 16.0, 146.0, 92.0), Accent),
        t_accent(stair),
        halo(146.0, 28.0, 6.0),
    ])
}

/// New: four lifts against the line; three are past it.
fn t_past_line() -> Sketch {
    let xs = [34.0, 66.0, 98.0, 130.0];
    let tops = [34.0, 40.0, 24.0, 64.0];
    let mut m = vec![t_guide(line(&[12.0, 92.0, 150.0, 92.0]))];
    m.extend((0..4).map(|i| column(xs[i], tops[i], 92.0, 18.0, if tops[i] < 48.0 { Accent } else { Inked })));
    m.push(dashed(line(&[12.0, 48.0, 150.0, 48.0]), Guide, GUIDE_W));
    m.push(halo(98.0, 24.0, 6.0));
    still("Four columns against a line; three reach past it.", m)
}
