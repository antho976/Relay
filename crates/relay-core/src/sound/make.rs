//! `sound.make`: a batch of sounds made on a thread of its own, a few requests at once. The
//! request that asked waits for them, up to a time; the takes go on after it, and `sound.wait`
//! waits again. A take is on disk as soon as it has come, before it is checked: a job lost with
//! the engine is asked for again with the same words and pays only for what is missing.

use super::judge::Want;
use super::spend::{self, grouped, By};
use super::{check, folder, kept, key, place, safe_name, take, write, Kept, Target};
use crate::engine::Engine;
use crate::video::{eleven, lock};
use relay_bus::error::BusError;
use relay_bus::ops::sound::{Budget, Made, MakeOut, PlanOut, Planned, SoundSpec, Verdict, What, MOST_SOUNDS, MOST_TAKES};
use relay_bus::types::Id;
use serde_json::json;
use std::collections::{HashSet, VecDeque};
use std::path::PathBuf;
use std::sync::{Arc, Condvar, Mutex};
use std::time::{Duration, Instant};

/// Requests to ElevenLabs at once, all jobs together: its smallest plans allow three or four.
const AT_ONCE: usize = 3;
const KEEP_JOBS: usize = 40;
/// Its limit on requests, and its own troubles, are waited out this often.
const TRIES: u32 = 4;

/// The models asked for: `eleven_text_to_sound_v2` and `music_v1`, which its docs still name as
/// defaults, are taken away in early 2027.
const EFFECT_MODEL: &str = "eleven_text_to_sound_v3";
const MUSIC_MODEL: &str = "music_v2_5";

#[derive(Default)]
pub struct Jobs {
    all: Mutex<(u64, VecDeque<Arc<Job>>)>,
    /// Requests on their way, and takes being made, each by one job.
    busy: Mutex<(usize, HashSet<PathBuf>)>,
    freed: Condvar,
}

/// One sound of a batch, read and ready.
#[derive(Clone)]
pub struct Item {
    pub spec: SoundSpec,
    pub name: String,
    key: String,
    dir: PathBuf,
    want: Want,
    pub to: Option<Target>,
    voice: Option<(String, String)>,
    /// The numbers of the takes to make.
    new: Vec<u32>,
    /// Takes there already.
    had: u32,
    each: i64,
}

#[derive(Default)]
struct Progress {
    done: bool,
    spent: i64,
    estimated: i64,
    failed: Vec<(usize, String)>,
    outcome: Vec<Made>,
}

pub struct Job {
    id: u64,
    project_id: Id,
    by: By,
    items: Vec<Item>,
    left_before: Option<i64>,
    progress: Mutex<Progress>,
    changed: Condvar,
}

fn model(spec: &SoundSpec) -> &str {
    spec.model.as_deref().unwrap_or(match spec.what.unwrap_or(What::Effect) {
        What::Effect => EFFECT_MODEL,
        What::Voice => eleven::TTS_MODEL,
        What::Music => MUSIC_MODEL,
    })
}

fn within(v: Option<f64>, lo: f64, hi: f64, what: &str, name: &str) -> Result<(), BusError> {
    match v {
        Some(v) if !(lo..=hi).contains(&v) => Err(BusError::invalid("sound.spec", format!("{name}: {what} is {lo} to {hi}"))),
        _ => Ok(()),
    }
}

/// Read a batch: each sound's fields, the takes it has and those it lacks. No request is sent.
pub fn read(engine: &Engine, project_id: Id, sounds: &[SoundSpec], again: bool) -> Result<Vec<Item>, BusError> {
    if sounds.is_empty() || sounds.len() > MOST_SOUNDS {
        return Err(BusError::invalid("sound.spec", format!("1 to {MOST_SOUNDS} sounds in one call")));
    }
    let mut seen = HashSet::new();
    sounds.iter().map(|spec| {
        let name = safe_name(&spec.name)?;
        if !seen.insert(name.clone()) {
            return Err(BusError::invalid("sound.spec", format!("{name} is there twice: give each sound its own name, and `takes` for more of one")));
        }
        let what = spec.what.unwrap_or(What::Effect);
        if spec.prompt.trim().is_empty() {
            return Err(BusError::invalid("sound.spec", format!("{name}: say what it sounds like")));
        }
        within(spec.influence, 0.0, 1.0, "influence", &name)?;
        match what {
            What::Effect => within(spec.seconds, 0.5, 30.0, "an effect's seconds", &name)?,
            What::Music if spec.seconds.is_none() => return Err(BusError::invalid("sound.spec", format!("{name}: music needs its seconds, 3 to 600"))),
            What::Music => within(spec.seconds, 3.0, 600.0, "music's seconds", &name)?,
            What::Voice if spec.voice.as_deref().is_none_or(|v| v.trim().is_empty()) =>
                return Err(BusError::invalid("sound.spec", format!("{name}: a voice needs `voice`, a name or id")).with_hint("sound.voices lists them")),
            What::Voice => {}
        }
        let takes = spec.takes.unwrap_or(1);
        if !(1..=MOST_TAKES).contains(&takes) {
            return Err(BusError::invalid("sound.spec", format!("{name}: 1 to {MOST_TAKES} takes")));
        }
        let (key, dir) = (key(spec), folder(engine, project_id).join(&name));
        let there: Vec<u32> = kept(&dir, Some(&key)).iter().map(|(_, k)| k.n).collect();
        let wanted = if again { takes } else { takes.saturating_sub(there.len() as u32) };
        let first = there.iter().max().map_or(1, |n| n + 1);
        let each = match what {
            What::Effect => spend::effect(spec.seconds),
            What::Voice => spend::voice(spec.prompt.trim(), model(spec)),
            What::Music => spend::music(spec.seconds.unwrap_or(0.0)),
        };
        Ok(Item { want: Want::of(spec), name, key, dir, to: None, voice: None, new: (first..first + wanted).collect(), had: there.len() as u32, each, spec: spec.clone() })
    }).collect()
}

fn cost(items: &[Item]) -> i64 {
    items.iter().map(|i| i.each * i.new.len() as i64).sum()
}

fn count(n: usize, one: &str) -> String {
    if n == 1 { format!("1 {one}") } else { format!("{n} {one}s") }
}

/// What the day and the plan have to say to `credits`, and the day as it stands. With nothing to
/// make nothing is asked of ElevenLabs beyond the plan it told last.
fn room(engine: &Engine, by: &By, credits: i64) -> Result<(Budget, Result<(), BusError>), BusError> {
    if credits == 0 {
        return Ok((spend::budget(engine, &eleven::plan(engine, false).unwrap_or_default()), Ok(())));
    }
    let day = spend::budget(engine, &eleven::plan(engine, true)?);
    let fits = if by.agent { spend::fits(&day, credits) } else { spend::left(&day, credits) };
    Ok((day, fits))
}

pub fn plan(engine: &Engine, by: &By, items: &[Item]) -> Result<PlanOut, BusError> {
    let estimate = cost(items);
    let (budget, fits) = room(engine, by, estimate)?;
    let making: usize = items.iter().map(|i| i.new.len()).sum();
    let mut said = if making == 0 { "every take asked for is there already: nothing to pay".to_string() } else { format!("{} to make, about {} credits", count(making, "take"), grouped(estimate)) };
    match (&fits, budget.left) {
        (Err(why), _) => said.push_str(&format!("; it does not fit: {}", why.message)),
        (Ok(()), Some(left)) if making > 0 => said.push_str(&format!(" of the {} left, then about {}", grouped(left), grouped(left - estimate))),
        _ => {}
    }
    Ok(PlanOut { said, fits: fits.is_ok(), estimate, budget, sounds: items.iter().map(|i| Planned { name: i.name.clone(), kept: i.had, to_make: i.new.len() as u32, credits: i.each * i.new.len() as i64 }).collect() })
}

/// Start making `items`: refused as a whole when it does not fit, so an agent is not left with half
/// a batch it did not choose.
pub fn start(engine: &Arc<Engine>, by: By, mut items: Vec<Item>) -> Result<Arc<Job>, BusError> {
    let (budget, fits) = room(engine, &by, cost(&items))?;
    fits?;
    let mut voices: Vec<(String, (String, String))> = Vec::new();
    for item in items.iter_mut().filter(|i| !i.new.is_empty()) {
        let Some(voice) = item.spec.voice.as_deref().map(str::trim).filter(|_| item.spec.what == Some(What::Voice)) else { continue };
        item.voice = match voices.iter().find(|(asked, _)| asked == voice) {
            Some((_, found)) => Some(found.clone()),
            None => {
                let found = eleven::voice_id(engine, voice)?;
                voices.push((voice.to_string(), found.clone()));
                Some(found)
            }
        };
    }
    let job = {
        let mut all = lock(&engine.sound.make.all);
        all.0 += 1;
        let job = Arc::new(Job { id: all.0, project_id: by.project_id, by, items, left_before: budget.left, progress: Default::default(), changed: Condvar::new() });
        all.1.push_back(job.clone());
        // The oldest finished ones are forgotten; their takes are on disk.
        while all.1.len() > KEEP_JOBS {
            let Some(at) = all.1.iter().position(|j| lock(&j.progress).done) else { break };
            all.1.remove(at);
        }
        job
    };
    let (weak, work) = (Arc::downgrade(engine), job.clone());
    let started = std::thread::Builder::new().name("sound-make".into()).spawn(move || {
        let Some(engine) = weak.upgrade() else { return };
        // Whatever goes wrong in it, those who wait are told it is over.
        if std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| run(&engine, &work))).is_err() {
            lock(&work.progress).failed.push((0, "Relay stopped on an error of its own; the takes that came are kept".into()));
        }
        finish(&engine, &work);
    });
    if let Err(e) = started {
        let mut progress = lock(&job.progress);
        progress.failed.push((0, format!("could not be started: {e}")));
        progress.done = true;
    }
    Ok(job)
}

/// The job `id` of project `project_id`.
pub fn job(engine: &Engine, project_id: Id, id: u64) -> Result<Arc<Job>, BusError> {
    lock(&engine.sound.make.all).1.iter().find(|j| j.id == id && j.project_id == project_id).cloned()
        .ok_or_else(|| BusError::not_found("sound.job", format!("no sound job {id}")).with_hint("sound.list has every take that was made; asking sound.make again pays only for what is missing"))
}

/// Wait until `job` is over, up to `within`: how it stands.
pub fn wait(engine: &Engine, job: &Job, within: Duration) -> MakeOut {
    let until = Instant::now() + within;
    let mut progress = lock(&job.progress);
    while !progress.done && !engine.is_quitting() {
        let now = Instant::now();
        if now >= until {
            break;
        }
        progress = job.changed.wait_timeout(progress, (until - now).min(Duration::from_secs(2))).unwrap_or_else(|e| e.into_inner()).0;
    }
    let (done, spent, spent_estimated) = (progress.done, progress.spent, progress.estimated);
    let (outcome, failed) = (progress.outcome.clone(), progress.failed.clone());
    drop(progress);
    let sounds = if done { outcome } else {
        job.items.iter().enumerate().map(|(i, item)| Made {
            name: item.name.clone(), takes: takes(item).into_iter().map(|(file, k)| take(&file, &k)).collect(), picked: None, why: "not all of its takes are made yet".into(), placed: None,
            failed: failed.iter().filter(|(at, _)| *at == i).map(|(_, why)| why.clone()).collect(),
        }).collect()
    };
    let asked: usize = job.items.iter().map(|i| i.new.len()).sum();
    let missed: usize = sounds.iter().map(|s| s.failed.len()).sum();
    let chosen = sounds.iter().filter(|s| s.picked.is_some()).count();
    let mut said = match (done, asked) {
        (false, _) => format!("still making {}: sound.wait with job {}", count(asked, "take"), job.id),
        (true, 0) => "every take was there already: nothing was paid".to_string(),
        (true, _) => format!("{} credits spent", grouped(spent)),
    };
    if done {
        said.push_str(&format!("; a take is chosen for {chosen} of {}", count(sounds.len(), "sound")));
        if missed > 0 {
            said.push_str(&format!(", {} went wrong: see `failed`", count(missed, "thing")));
        }
    }
    // The plan is asked anew once after a job, by `finish`.
    let budget = spend::budget(engine, &eleven::plan(engine, false).unwrap_or_default());
    if let (true, Some(left)) = (done && asked > 0, budget.left) {
        said.push_str(&format!(". The plan has {} left", grouped(left)));
    }
    MakeOut { job: job.id, done, said, spent, spent_estimated, left_before: job.left_before, budget, sounds }
}

/// The takes of `item`, best first.
fn takes(item: &Item) -> Vec<(PathBuf, Kept)> {
    let mut all = kept(&item.dir, Some(&item.key));
    all.sort_by(|a, b| (a.1.check.is_none(), a.1.weight).partial_cmp(&(b.1.check.is_none(), b.1.weight)).unwrap_or(std::cmp::Ordering::Equal));
    all
}

fn run(engine: &Arc<Engine>, job: &Job) {
    // One take of every sound, then the second of every one: cut short, each has something.
    let most = job.items.iter().map(|i| i.new.len()).max().unwrap_or(0);
    let queue: Mutex<VecDeque<(usize, u32)>> = Mutex::new((0..most).flat_map(|round| job.items.iter().enumerate().filter_map(move |(i, item)| item.new.get(round).map(|n| (i, *n)))).collect());
    // What ends the whole batch: no key, no credits, the day's most.
    let stop: Mutex<Option<BusError>> = Mutex::new(None);
    std::thread::scope(|scope| {
        for _ in 0..AT_ONCE.min(lock(&queue).len()) {
            scope.spawn(|| loop {
                let Some((i, n)) = lock(&queue).pop_front() else { return };
                let (item, over) = (&job.items[i], lock(&stop).clone());
                let result = match over {
                    Some(why) => Err(why),
                    None if engine.is_quitting() => Err(BusError::unavailable("sound.stopped", "Relay is closing")),
                    None => one(engine, job, item, n),
                };
                if let Err(why) = result {
                    if ends(&why) {
                        lock(&stop).get_or_insert(why.clone());
                    }
                    lock(&job.progress).failed.push((i, format!("take {n}: {}", why.message)));
                }
            });
        }
    });
}

fn ends(why: &BusError) -> bool {
    ["sound.cap", "sound.no_cap", "sound.credits", "sound.stopped", "video.elevenlabs.no_key", "video.elevenlabs.key", "video.elevenlabs.quota", "video.elevenlabs.keyring", "video.elevenlabs.offline"].contains(&why.code.as_str())
}

/// Sends one request at a time for each of the [`AT_ONCE`] places, and no take twice.
struct Turn<'a> {
    jobs: &'a Jobs,
    path: PathBuf,
}

impl<'a> Turn<'a> {
    fn take(jobs: &'a Jobs, path: PathBuf) -> Turn<'a> {
        let mut busy = lock(&jobs.busy);
        while busy.0 >= AT_ONCE || busy.1.contains(&path) {
            busy = jobs.freed.wait(busy).unwrap_or_else(|e| e.into_inner());
        }
        busy.0 += 1;
        busy.1.insert(path.clone());
        Turn { jobs, path }
    }
}

impl Drop for Turn<'_> {
    fn drop(&mut self) {
        let mut busy = lock(&self.jobs.busy);
        busy.0 -= 1;
        busy.1.remove(&self.path);
        self.jobs.freed.notify_all();
    }
}

/// Make take `n` of `item`: paid for, kept, then checked.
fn one(engine: &Arc<Engine>, job: &Job, item: &Item, n: u32) -> Result<(), BusError> {
    let stem = item.dir.join(format!("{}-{n}", item.key));
    let (file, mut kept) = {
        let _turn = Turn::take(&engine.sound.make, stem.clone());
        // Another chat asked for the same sound meanwhile, and paid for it.
        if stem.with_extension("json").is_file() {
            return Ok(());
        }
        std::fs::create_dir_all(&item.dir).map_err(|e| BusError::unavailable("sound.folder", format!("{}: {e}", item.dir.display())))?;
        let made = request(engine, job, item)?;
        let file = stem.with_extension(made.ext);
        let credits = made.credits.unwrap_or(item.each);
        {
            let mut progress = lock(&job.progress);
            progress.spent += credits;
            progress.estimated += if made.credits.is_none() { credits } else { 0 };
        }
        write(&file, &made.bytes)?;
        let spec = &item.spec;
        let kept = Kept {
            name: item.name.clone(), what: spec.what.unwrap_or(What::Effect), prompt: spec.prompt.trim().to_string(), seconds: spec.seconds, looped: spec.looped.unwrap_or(false),
            influence: spec.influence, voice: item.voice.as_ref().map(|(_, name)| name.clone()), model: model(spec).to_string(), file: file.file_name().unwrap_or_default().to_string_lossy().into_owned(), n,
            credits, estimated: made.credits.is_none(), made_at: crate::time::now(), made_by: job.by.actor.clone(), check: None, weight: 0.0,
        };
        write(&stem.with_extension("json"), &serde_json::to_vec_pretty(&kept).unwrap_or_default())?;
        (file, kept)
    };
    hear(engine, item, &file, &mut kept).map_err(|e| BusError::unavailable("sound.unchecked", format!("made and kept, but not checked: {}", e.message)))
}

/// Check the take at `file` as `item` wants it, and keep the answer beside it.
fn hear(engine: &Engine, item: &Item, file: &std::path::Path, kept: &mut Kept) -> Result<(), BusError> {
    let title = format!("{} {}", item.name, kept.n);
    let (found, weight) = check(engine, file, &item.want, &file.with_extension("png"), &title)?;
    (kept.check, kept.weight) = (Some(found), weight);
    write(&file.with_extension("json"), &serde_json::to_vec_pretty(kept).unwrap_or_default())
}

fn request(engine: &Arc<Engine>, job: &Job, item: &Item) -> Result<eleven::Made, BusError> {
    let (spec, what) = (&item.spec, item.spec.what.unwrap_or(What::Effect));
    let mut tried = 0;
    loop {
        tried += 1;
        let hold = spend::reserve(engine, &job.by, &format!("sound.make {}", what.name()), item.each)?;
        let prompt = spec.prompt.trim();
        let result = match what {
            What::Effect => eleven::sound_effect(engine, &eleven::Effect { prompt, seconds: spec.seconds, influence: spec.influence, looped: spec.looped.unwrap_or(false), model: Some(model(spec)) }, eleven::WAV),
            What::Voice => {
                let id = item.voice.as_ref().map(|(id, _)| id.as_str()).unwrap_or_default();
                let settings = json!({"stability": 0.5, "similarity_boost": 0.75, "style": 0.0, "speed": 1.0, "use_speaker_boost": true});
                eleven::speak(engine, id, prompt, model(spec), settings, eleven::WAV).map(|(made, _)| made)
            }
            What::Music => eleven::compose(engine, prompt, spec.seconds.unwrap_or(30.0), true, model(spec), eleven::MUSIC),
        };
        match hold.after(engine, result, |made| made.credits) {
            Err(why) if tried < TRIES && matches!(why.code.as_str(), "video.elevenlabs.busy" | "video.elevenlabs.server") && !engine.is_quitting() => {
                std::thread::sleep(pause(engine, tried));
            }
            // Its answer never came: it may have been made and paid for, and is not asked for twice.
            Err(why) if matches!(why.code.as_str(), "video.elevenlabs.timeout" | "video.elevenlabs.lost") => {
                let mut progress = lock(&job.progress);
                progress.spent += item.each;
                progress.estimated += item.each;
                return Err(BusError::unavailable("sound.lost", format!("{}; it may have been paid for, and counts as if it was", why.message)));
            }
            other => return other,
        }
    }
}

/// How long a refusal for being busy is waited out: 3, 6, 9 seconds.
fn pause(engine: &Engine, tried: u32) -> Duration {
    if engine.instance == crate::Instance::Test { Duration::from_millis(10) } else { Duration::from_secs(3 * tried as u64) }
}

/// Choose a take for every sound, put it in the project, and tell whoever waits.
fn finish(engine: &Arc<Engine>, job: &Job) {
    let failed = lock(&job.progress).failed.clone();
    let outcome = job.items.iter().enumerate().map(|(i, item)| {
        let mut failed: Vec<String> = failed.iter().filter(|(at, _)| *at == i).map(|(_, why)| why.clone()).collect();
        // A take made before was judged as what it was wanted for then.
        for (file, mut old) in kept(&item.dir, Some(&item.key)).into_iter().filter(|(_, k)| !item.new.contains(&k.n)) {
            if let Err(e) = hear(engine, item, &file, &mut old) {
                failed.push(format!("take {}: not checked: {}", old.n, e.message));
            }
        }
        let all = takes(item);
        let (picked, why) = choose(&all);
        let mut placed = None;
        if let (Some((file, best)), Some(to)) = (picked.and_then(|n| all.iter().find(|(_, k)| k.n == n)), &item.to) {
            match place(engine, job.project_id, file, &take(file, best).id, to, item.want.mono) {
                Ok(_) => placed = Some(to.path().display().to_string()),
                Err(e) => failed.push(format!("not put into the project: {}", e.message)),
            }
        }
        let picked = picked.and_then(|n| all.iter().find(|(_, k)| k.n == n)).map(|(file, k)| take(file, k).id);
        Made { name: item.name.clone(), takes: all.iter().map(|(file, k)| take(file, k)).collect(), picked, why, placed, failed }
    }).collect();
    if job.items.iter().any(|i| !i.new.is_empty()) {
        let _ = eleven::plan(engine, true);
    }
    let mut progress = lock(&job.progress);
    progress.outcome = outcome;
    progress.done = true;
    drop(progress);
    job.changed.notify_all();
    engine.emit_system("sound.made", json!({"project_id": job.project_id, "job": job.id, "session": job.by.actor}));
}

/// Which of `all`, best first, is chosen, by its number, and why.
fn choose(all: &[(PathBuf, Kept)]) -> (Option<u32>, String) {
    let words = |k: &Kept| k.check.as_ref().and_then(|c| c.wrong.first().cloned());
    let Some((_, best)) = all.first() else { return (None, "there is no take".into()) };
    let Some(check) = &best.check else { return (Some(best.n), format!("take {} is unchecked: look at it before you use it", best.n)) };
    let rest = all.iter().skip(1).filter_map(|(_, k)| words(k).map(|w| format!("take {}: {w}", k.n))).collect::<Vec<_>>().join("; ");
    let than = if rest.is_empty() { String::new() } else { format!(". The others: {rest}") };
    match check.verdict {
        Verdict::Bad => (None, format!("none is what was asked for. Take {}, the nearest: {}{than}. Say it another way in the prompt, or ask for more takes", best.n, words(best).unwrap_or_default())),
        Verdict::Doubtful => (Some(best.n), format!("take {} is the best of {}, though {}{than}", best.n, all.len(), words(best).unwrap_or_default())),
        Verdict::Good if all.len() == 1 => (Some(best.n), format!("take {}: nothing wrong was measured", best.n)),
        Verdict::Good => (Some(best.n), format!("take {}: nothing wrong was measured, and the least to note of {}{than}", best.n, all.len())),
    }
}

