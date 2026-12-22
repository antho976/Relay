//! Whether a sound is what it was meant to be, in words (`sound.check`; docs/SOUND.md): what
//! [`super::hear`] measured, held against what was asked for. Each fault weighs something, so the
//! takes of one sound can be put in order; one of [`BAD`] or more makes a take no choice at all.

use super::hear::{Heard, Hum};
use crate::video::audio::Loudness;
use relay_bus::ops::sound::{Expect, SoundSpec, Verdict, What};

/// What a sound should be.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Want {
    pub expect: Option<Expect>,
    pub count: Option<u32>,
    pub looped: bool,
    pub mono: bool,
}

impl Want {
    pub fn of(spec: &SoundSpec) -> Want {
        let own = match spec.what.unwrap_or(What::Effect) {
            What::Effect => None,
            What::Voice => Some(Expect::Voice),
            What::Music => Some(Expect::Music),
        };
        Want { expect: spec.expect.or(own), count: spec.count, looped: spec.looped.unwrap_or(false), mono: spec.mono.unwrap_or(false) }
    }
}

const BAD: f64 = 50.0;
const DOUBT: f64 = 12.0;

#[derive(Debug, Clone, PartialEq)]
pub struct Judged {
    pub verdict: Verdict,
    pub wrong: Vec<String>,
    pub notes: Vec<String>,
    /// What its faults weigh together, and a little for what is only less good: lower is better.
    pub weight: f64,
}

fn pct(v: f64) -> String {
    format!("{:.0}%", v * 100.0)
}

/// A pitch as a person would say it: to 10 Hz, to 5 under 100.
fn about(hz: f64) -> String {
    let to = if hz < 100.0 { 5.0 } else { 10.0 };
    format!("{:.0} Hz", (hz / to).round() * to)
}

fn times(at: &[f64]) -> String {
    let all: Vec<String> = at.iter().take(6).map(|s| format!("{s:.2}")).collect();
    match all.split_last() {
        None => String::new(),
        Some((last, [])) => format!("{last} s"),
        Some((_, rest)) if at.len() > 6 => format!("{} … s", rest.join(", ")),
        Some((last, rest)) => format!("{} and {last} s", rest.join(", ")),
    }
}

fn hum(h: &Hum) -> String {
    format!("this hums at about {} for {} of it", about(h.hz), pct(h.share))
}

/// Judge what was `heard`, with its `loud`ness, as `want`.
pub fn judge(heard: &Heard, loud: &Loudness, want: &Want) -> Judged {
    let mut faults: Vec<(f64, String)> = Vec::new();
    let mut notes: Vec<String> = Vec::new();
    let mut lean = 0.0;
    if heard.silent {
        let wrong = vec![format!("there is nothing to hear: its loudest moment is {:.0} dB", heard.loudest_db.max(-120.0))];
        return Judged { verdict: Verdict::Bad, wrong, notes, weight: 1000.0 };
    }
    match want.expect {
        Some(Expect::Breath) => {
            let share = heard.hum.share;
            lean += share * 10.0;
            if share >= 0.55 {
                faults.push((60.0 + 40.0 * share, format!("{}: a moan or a voice, not a breath", hum(&heard.hum))));
            } else if share >= 0.25 {
                faults.push((20.0 + 20.0 * share, format!("{}: some of it is a voice; look at the picture", hum(&heard.hum))));
            } else if share >= 0.1 {
                notes.push(format!("{} of it hums at about {}: a trace of a voice, or a whistle in the breath", pct(share), about(heard.hum.hz)));
            }
            let parts = heard.parts.len();
            if want.count.is_some_and(|n| n as usize != parts) {
                let from: Vec<f64> = heard.parts.iter().map(|(a, _)| *a).collect();
                faults.push((55.0, format!("{parts} breaths with quiet between them, from {}, not {}", times(&from), want.count.unwrap_or(1))));
            }
        }
        Some(Expect::Hit) => {
            let at: Vec<f64> = heard.hits.iter().map(|(t, _)| *t).collect();
            let strong = heard.hits.iter().filter(|(_, l)| *l >= -14.0).count();
            match want.count.map(|n| n as usize) {
                _ if at.is_empty() => faults.push((60.0, "no hit in it: nothing in it starts at once".into())),
                Some(n) if at.len() != n && strong == n => {
                    let faint: Vec<f64> = heard.hits.iter().filter(|(_, l)| *l < -14.0).map(|(t, _)| *t).collect();
                    faults.push((15.0, format!("{n} as asked, and fainter ones at {}", times(&faint))));
                }
                Some(n) if at.len() != n => faults.push((55.0 + (at.len().abs_diff(n) as f64).min(20.0), format!("{} {}, at {}, not {n}", at.len(), if at.len() == 1 { "hit" } else { "hits" }, times(&at)))),
                _ => {}
            }
            if heard.lead_s > 0.08 {
                faults.push((10.0 + heard.lead_s.min(1.0) * 20.0, format!("it starts after {:.2} s of silence, so it comes late", heard.lead_s)));
            }
        }
        Some(Expect::Voice) => {
            if heard.hum.share < 0.12 {
                faults.push((60.0, "no voice in it: nothing hums as a voice does (a whisper, or noise)".into()));
            } else if heard.tone.share > 0.8 && heard.tone.spread < 0.01 && heard.hum.share > 0.9 {
                faults.push((25.0, format!("one steady pitch at {}, not speech", about(heard.tone.hz))));
            }
        }
        Some(Expect::Tone) => {
            let (share, hz, spread) = if heard.tone.share >= heard.hum.share { (heard.tone.share, heard.tone.hz, heard.tone.spread) } else { (heard.hum.share, heard.hum.hz, heard.hum.spread) };
            if share < 0.6 {
                faults.push((60.0, format!("no clear pitch: {} of it has one", pct(share))));
            } else if spread > 0.04 {
                faults.push((25.0, format!("its pitch wanders around {} by {}", about(hz), pct(spread))));
            } else {
                notes.push(format!("a pitch at {}", about(hz)));
            }
        }
        Some(Expect::Music | Expect::Ambience) => {}
        None => {
            if heard.hum.share >= 0.5 {
                notes.push(format!("{}: right for a voice, a bell, an engine or wind; wrong for a breath, cloth or a step", hum(&heard.hum)));
            }
            if !heard.hits.is_empty() {
                let at: Vec<f64> = heard.hits.iter().map(|(t, _)| *t).collect();
                notes.push(format!("{} {}, at {}", at.len(), if at.len() == 1 { "hit" } else { "hits" }, times(&at)));
            }
        }
    }
    if want.looped {
        let s = &heard.seam;
        if heard.lead_s + heard.tail_s > 0.05 {
            faults.push((60.0, format!("it does not go round: {:.2} s of silence where the end meets the start", heard.lead_s + heard.tail_s)));
        } else if heard.seconds < 1.1 {
            notes.push("too short to judge whether the end meets the start".into());
        } else if s.step_db > (3.0 * s.usual_db).max(4.0) {
            faults.push((55.0, format!("the end does not meet the start: the level jumps by {:.0} dB there", s.step_db)));
        } else if s.colour_db > (2.5 * s.usual_colour_db).max(5.0) {
            faults.push((40.0, "the end does not meet the start: it sounds of something else there".into()));
        }
        if s.jump > (2.0 * s.usual_jump).max(0.02) {
            faults.push((20.0, "it clicks where the end meets the start".into()));
        }
    } else {
        if heard.end_db > -30.0 {
            faults.push((if heard.end_db > -12.0 { 30.0 } else { 15.0 }, format!("it is cut off: at its end it is still only {:.0} dB under its loudest", -heard.end_db.min(0.0))));
        }
        if heard.tail_s > 0.5 {
            notes.push(format!("{:.1} s of silence at its end", heard.tail_s));
        }
        if heard.lead_s > 0.05 && want.expect != Some(Expect::Hit) {
            notes.push(format!("it starts after {:.2} s of silence", heard.lead_s));
        }
    }
    match heard.clipped {
        0 => {}
        n @ 1..=20 => {
            lean += n as f64 * 0.2;
            notes.push(format!("it touches the top of the scale {}, too short to be heard as harsh", if n == 1 { "once".to_string() } else { format!("{n} times") }));
        }
        n => faults.push(((12.0 + n as f64 / 12.0).min(45.0), format!("clipped in {n} places: it will sound harsh"))),
    }
    match loud.integrated {
        // Its 400 ms windows find nothing in a short sound: its loudest moment stands for it.
        Some(l) if l < -40.0 && heard.loudest_db < -30.0 => faults.push((8.0, format!("very quiet: {l:.0} LUFS"))),
        _ => {}
    }
    if matches!(want.expect, Some(Expect::Hit | Expect::Breath)) && heard.floor_db > (heard.loudest_db - 25.0).max(-50.0) {
        faults.push((10.0, format!("it is never quiet: noise at {:.0} dB runs through all of it", heard.floor_db)));
    }
    if heard.channels == 2 {
        if heard.twin {
            notes.push("two channels that are the same".into());
        } else if want.mono {
            match heard.mono_loss_db {
                Some(loss) if loss > 3.5 => faults.push((12.0, format!("stereo whose channels work against each other: mixed to one it loses {loss:.1} dB"))),
                _ => notes.push("stereo, where one channel is wanted: placed with `mono` it is mixed to one".into()),
            }
        }
    }
    faults.sort_by(|a, b| b.0.total_cmp(&a.0));
    let weight: f64 = faults.iter().map(|(w, _)| w).sum::<f64>() + lean;
    // What weighs little is something to know, not a reason to doubt the take.
    let (faults, small): (Vec<_>, Vec<_>) = faults.into_iter().partition(|(w, _)| *w >= DOUBT);
    notes.extend(small.into_iter().map(|(_, w)| w));
    let most = faults.first().map_or(0.0, |(w, _)| *w);
    let verdict = if most >= BAD { Verdict::Bad } else if most >= DOUBT { Verdict::Doubtful } else { Verdict::Good };
    Judged { verdict, wrong: faults.into_iter().map(|(_, w)| w).collect(), notes, weight }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::sound::hear::{hear, RATE};
    use crate::video::{audio, media::Pcm};
    use std::f64::consts::PI;

    const R: f64 = RATE as f64;

    /// `seconds` of `f(t)` in one channel.
    fn sound(seconds: f64, f: impl FnMut(f64) -> f64) -> Pcm {
        let mut f = f;
        Pcm { rate: RATE, channels: 1, samples: (0..(seconds * R) as usize).map(|i| f(i as f64 / R).clamp(-1.0, 1.0) as f32).collect() }
    }

    /// White noise, the same every time.
    fn noise() -> impl FnMut() -> f64 {
        let mut s = 0x2545_f491_4f6c_dd1du64;
        move || {
            s ^= s << 13;
            s ^= s >> 7;
            s ^= s << 17;
            (s >> 11) as f64 / (1u64 << 52) as f64 - 1.0
        }
    }

    /// A swell from `a` to `b`: how a breath comes and goes.
    fn swell(t: f64, a: f64, b: f64) -> f64 {
        if t < a || t > b { 0.0 } else { (PI * (t - a) / (b - a)).sin() }
    }

    /// A voice's harmonics, its pitch going up and down as one does.
    fn voice(t: f64, hz: f64) -> f64 {
        let t = t + 0.006 * (2.0 * PI * 2.0 * t).sin();
        (1..12).map(|k| (2.0 * PI * hz * k as f64 * t).sin() / k as f64).sum::<f64>() * 0.3
    }

    fn judged(pcm: &Pcm, want: Want) -> Judged {
        judge(&hear(pcm), &audio::measure(pcm), &want)
    }

    fn want(expect: Expect, count: Option<u32>) -> Want {
        Want { expect: Some(expect), count, ..Default::default() }
    }

    #[test]
    fn a_moan_is_not_a_breath() {
        let mut n = noise();
        let air = sound(1.0, |t| n() * 0.4 * swell(t, 0.05, 0.8));
        let good = judged(&air, want(Expect::Breath, Some(1)));
        assert_eq!((good.verdict, good.wrong.len()), (Verdict::Good, 0), "{good:?}");
        let moan = sound(1.0, |t| (voice(t, 300.0) + n() * 0.05) * swell(t, 0.05, 0.8));
        let bad = judged(&moan, want(Expect::Breath, Some(1)));
        assert_eq!(bad.verdict, Verdict::Bad);
        assert!(bad.wrong[0].starts_with("this hums at about 300 Hz for ") && bad.wrong[0].ends_with("a moan or a voice, not a breath"), "{:?}", bad.wrong);
        // The same moan is what a voice should be, and the air is none.
        assert_eq!(judged(&moan, want(Expect::Voice, None)).verdict, Verdict::Good);
        assert!(judged(&air, want(Expect::Voice, None)).wrong[0].starts_with("no voice in it"));
        // Two breaths where one was asked for.
        let two = sound(2.0, |t| n() * 0.4 * (swell(t, 0.1, 0.7) + swell(t, 1.1, 1.8)));
        assert!(judged(&two, want(Expect::Breath, Some(1))).wrong[0].starts_with("2 breaths"), "{:?}", judged(&two, want(Expect::Breath, Some(1))));
        assert!(bad.weight > good.weight);
    }

    #[test]
    fn rumble_is_no_pitch() {
        // A low, round noise repeats itself over short times without humming: a dull footstep.
        let mut n = noise();
        let mut held = 0.0;
        let step = sound(0.8, |t| {
            held += (n() - held) * 0.02;
            held * 6.0 * (-t * 9.0).exp()
        });
        let heard = hear(&step);
        assert!(heard.hum.share < 0.4, "{heard:?}");
        assert_eq!(judged(&step, want(Expect::Hit, Some(1))).verdict, Verdict::Good, "{:?}", judged(&step, want(Expect::Hit, Some(1))));
    }

    #[test]
    fn hits_are_counted_where_they_fall() {
        let mut n = noise();
        let strikes = |at: &'static [f64], n: &mut dyn FnMut() -> f64| sound(1.5, |t| at.iter().filter(|a| t >= **a).map(|a| n() * 0.7 * (-(t - a) * 25.0).exp()).sum());
        let two = strikes(&[0.05, 0.62], &mut n);
        let told = judged(&two, want(Expect::Hit, Some(1)));
        assert_eq!((told.verdict, told.wrong[0].as_str()), (Verdict::Bad, "2 hits, at 0.05 and 0.62 s, not 1"));
        assert_eq!(judged(&two, want(Expect::Hit, Some(2))).verdict, Verdict::Good);
        assert_eq!(hear(&strikes(&[0.0], &mut n)).hits.len(), 1, "one that starts at once");
        // A rustle goes up and down and a swell rises: neither is a hit.
        let mut wobble = 0.0;
        let rustle = sound(1.0, |t| {
            wobble += (n() - wobble) * 0.002;
            n() * (0.25 + 2.0 * wobble).clamp(0.05, 0.6) * swell(t, 0.0, 1.0)
        });
        assert_eq!(hear(&rustle).hits, [], "a rustle");
        let rising = judged(&sound(2.0, |t| n() * 0.4 * t / 2.0 * if t > 1.8 { (2.0 - t) / 0.2 } else { 1.0 }), want(Expect::Hit, Some(1)));
        assert!(rising.wrong[0].starts_with("no hit in it"), "{rising:?}");
        // A second strike while the first still rings.
        let bell = sound(3.0, |t| [0.1, 1.2].iter().filter(|a| t >= **a).map(|a| ((2.0 * PI * 440.0 * (t - a)).sin() * 0.3 + n() * 0.3 * (-(t - a) * 60.0).exp()) * (-(t - a) * 1.2).exp()).sum());
        assert_eq!(hear(&bell).hits.len(), 2, "{:?}", hear(&bell).hits);
    }

    #[test]
    fn clipping_silence_and_a_tail_cut_off_are_said() {
        let harsh = sound(1.0, |t| (2.0 * PI * 200.0 * t).sin() * 3.0 * swell(t, 0.0, 1.0));
        let told = judged(&harsh, Want::default());
        assert!(told.wrong.iter().any(|w| w.starts_with("clipped in ")), "{told:?}");
        let mut n = noise();
        let late = judged(&sound(1.0, |t| if t < 0.3 { 0.0 } else { n() * 0.5 * (-(t - 0.3) * 20.0).exp() }), want(Expect::Hit, Some(1)));
        assert_eq!(late.wrong, ["it starts after 0.30 s of silence, so it comes late"]);
        let cut = judged(&sound(1.0, |t| n() * 0.4 * (0.4 + 0.6 * (1.0 - t))), Want::default());
        assert!(cut.wrong[0].starts_with("it is cut off"), "{cut:?}");
        let nothing = judged(&sound(1.0, |_| 0.0), Want::default());
        assert_eq!((nothing.verdict, nothing.wrong[0].starts_with("there is nothing to hear")), (Verdict::Bad, true));
    }

    #[test]
    fn a_loop_must_meet_itself() {
        let round = Want { looped: true, expect: Some(Expect::Ambience), ..Default::default() };
        let mut n = noise();
        let even = sound(6.0, |t| n() * 0.2 * (1.0 + 0.2 * (2.0 * PI * t / 6.0).sin()));
        assert_eq!(judged(&even, round).verdict, Verdict::Good, "{:?}", judged(&even, round));
        let fades = judged(&sound(6.0, |t| n() * 0.3 * (1.0 - t / 7.0)), round);
        assert!(fades.wrong[0].starts_with("the end does not meet the start: the level jumps"), "{fades:?}");
        let gap = judged(&sound(6.0, |t| if t > 5.5 { 0.0 } else { n() * 0.2 }), round);
        assert!(gap.wrong[0].starts_with("it does not go round: 0."), "{gap:?}");
        // The same length, but another sound at its end.
        let mut low = 0.0;
        let turns = judged(&sound(6.0, |t| {
            let w = n();
            low += (w - low) * 0.03;
            let k = (t / 6.0).clamp(0.0, 1.0);
            w * 0.1 * (1.0 - k) + low * 0.8 * k
        }), round);
        assert_eq!(turns.verdict, Verdict::Doubtful, "{turns:?}");
    }

    #[test]
    fn a_tone_and_two_channels() {
        let beep = sound(1.0, |t| (2.0 * PI * 1500.0 * t).sin() * 0.3 * swell(t, 0.0, 1.0));
        let told = judged(&beep, want(Expect::Tone, None));
        assert_eq!((told.verdict, told.notes[0].as_str()), (Verdict::Good, "a pitch at 1500 Hz"));
        let mut n = noise();
        assert_eq!(judged(&sound(1.0, |t| n() * 0.3 * swell(t, 0.0, 1.0)), want(Expect::Tone, None)).verdict, Verdict::Bad);
        // Left and right against each other: one channel hears nothing of it.
        let against = Pcm { rate: RATE, channels: 2, samples: beep.samples.iter().flat_map(|s| [*s, -*s * 0.9]).collect() };
        let told = judged(&against, Want { mono: true, ..Default::default() });
        assert!(told.wrong.iter().any(|w| w.starts_with("stereo whose channels work against each other")), "{told:?}");
    }

    #[test]
    fn the_picture_is_drawn_whatever_it_is_given() {
        let mut n = noise();
        for pcm in [Pcm { rate: RATE, channels: 1, samples: Vec::new() }, sound(0.01, |_| 0.1), sound(2.0, |t| n() * swell(t, 0.0, 2.0))] {
            let heard = hear(&pcm);
            let picture = crate::sound::look::draw(&pcm, &heard, "step-stone.wav");
            assert!(picture.w >= 700 && picture.h > 400, "{} x {}", picture.w, picture.h);
        }
    }
}
