//! Sounds for any project (`sound.*`; docs/SOUND.md): effects, voice and music made with the
//! ElevenLabs key the person saved (`video::eleven` is the one client), checked by measuring them,
//! since no agent can hear.
//!
//! Takes cost money, so they are files outside every checkout, `sounds/p<project>/<name>/` beside
//! the store, that no clean-up touches: `<key>-<n>.wav`, how it was made and what the check found
//! beside it (`.json`), and its picture (`.png`). The key is a hash of what was asked for, so the
//! same words find their takes again. The files are the record; the store holds only the day's
//! spending (`spend`).

pub mod hear;
pub mod judge;
pub mod look;
pub mod make;
pub mod spend;

use crate::engine::{Engine, Unlocked};
use crate::handlers::file;
use crate::video::{audio, lock, media, sheet};
use judge::{Judged, Want};
use relay_bus::error::BusError;
use relay_bus::ops::sound::{CheckOut, Hit, PlacedAt, SoundSpec, Take, What};
use relay_bus::types::Id;
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::time::Duration;

/// Pictures of checks on files that are no takes, the newest of them kept.
const KEEP_LOOKS: usize = 60;
/// The longest sound checked: a minute of samples is 23 MB in memory.
const LONGEST_S: f64 = 15.0 * 60.0;
/// What a sound in a project may be written as.
const FORMATS: &[&str] = &["wav", "mp3", "ogg", "flac"];

/// What the engine keeps for sounds between requests. Its own locks; never the store's.
#[derive(Default)]
pub struct Desk {
    pub(crate) make: make::Jobs,
    /// One writer at a time for the lists of what was put where.
    placing: std::sync::Mutex<()>,
}

/// How a take was made and what was found in it, beside it.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Kept {
    pub name: String,
    pub what: What,
    pub prompt: String,
    #[serde(default)]
    pub seconds: Option<f64>,
    #[serde(default)]
    pub looped: bool,
    #[serde(default)]
    pub influence: Option<f64>,
    #[serde(default)]
    pub voice: Option<String>,
    pub model: String,
    /// Its file, beside this one.
    pub file: String,
    pub n: u32,
    pub credits: i64,
    pub estimated: bool,
    pub made_at: String,
    pub made_by: String,
    /// What it was last judged as, and the check's answer.
    #[serde(default)]
    pub check: Option<CheckOut>,
    #[serde(default)]
    pub weight: f64,
}

/// The folder project `id`'s takes are kept in.
pub fn folder(engine: &Engine, id: Id) -> PathBuf {
    engine.store.sounds_dir().join(format!("p{id}"))
}

/// A sound's name as asked for, made a folder's: letters, digits, dots, dashes, underscores.
pub fn safe_name(raw: &str) -> Result<String, BusError> {
    crate::video::jobs::safe_name(raw).map(|n| n.chars().take(60).collect())
        .ok_or_else(|| BusError::invalid("sound.name", format!("{raw:?} is no name: use letters, digits, dashes, dots or underscores")))
}

/// What a take is found again by: everything that shapes the sound, and nothing else (how many,
/// what it is judged as and where it goes can change without paying again).
pub fn key(spec: &SoundSpec) -> String {
    let mut words = spec.prompt.split_whitespace().collect::<Vec<_>>().join(" ");
    for part in [spec.what.unwrap_or(What::Effect).name().to_string(), spec.seconds.map(|s| s.to_string()).unwrap_or_default(), spec.looped.unwrap_or(false).to_string(),
        spec.influence.map(|i| i.to_string()).unwrap_or_default(), spec.voice.as_deref().unwrap_or_default().trim().to_lowercase(), spec.model.clone().unwrap_or_default()] {
        words.push('\n');
        words.push_str(&part);
    }
    crate::hex(&Sha256::digest(words.as_bytes())[..4])
}

/// The takes in `dir`, only those of `key` when given: their number, sidecar and file, oldest first.
pub fn kept(dir: &Path, key: Option<&str>) -> Vec<(PathBuf, Kept)> {
    let mut found: Vec<(PathBuf, Kept)> = std::fs::read_dir(dir).into_iter().flatten().flatten().filter_map(|entry| {
        let path = entry.path();
        let name = entry.file_name().to_string_lossy().into_owned();
        let stem = name.strip_suffix(".json")?;
        if key.is_some_and(|key| stem.rsplit_once('-').is_none_or(|(k, _)| k != key)) {
            return None;
        }
        let kept: Kept = serde_json::from_slice(&std::fs::read(&path).ok()?).ok()?;
        let file = dir.join(Path::new(&kept.file).file_name()?);
        file.is_file().then_some((file, kept))
    }).collect();
    found.sort_by(|a, b| (&a.1.made_at, a.1.n).cmp(&(&b.1.made_at, b.1.n)));
    found
}

/// A take as the bus says it.
pub fn take(file: &Path, kept: &Kept) -> Take {
    let stem = file.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
    Take { id: format!("{}/{stem}", kept.name), path: file.display().to_string(), prompt: kept.prompt.clone(), credits: kept.credits, estimated: kept.estimated, made_at: kept.made_at.clone(), check: kept.check.clone() }
}

/// The take `id` (`step-stone/3f9a21bc-2`) of project `project_id`.
pub fn find(engine: &Engine, project_id: Id, id: &str) -> Result<(PathBuf, Kept), BusError> {
    let none = || BusError::not_found("sound.not_found", format!("no take {id:?} in this project")).with_hint("sound.list names them");
    let (name, stem) = id.split_once('/').ok_or_else(none)?;
    kept(&folder(engine, project_id).join(safe_name(name)?), None).into_iter()
        .find(|(file, _)| file.file_stem().is_some_and(|s| s == stem)).ok_or_else(none)
}

fn write(path: &Path, bytes: &[u8]) -> Result<(), BusError> {
    let tmp = path.with_file_name(format!(".{}", uuid::Uuid::new_v4().simple()));
    std::fs::write(&tmp, bytes).and_then(|_| std::fs::rename(&tmp, path)).map_err(|e| {
        let _ = std::fs::remove_file(&tmp);
        BusError::unavailable("sound.folder", format!("{}: {e}", path.display()))
    })
}

// ---------------------------------------------------------------- the check

/// Hear `file` as `want`, and draw it to `picture`. Everything runs with nothing locked.
pub fn check(engine: &Engine, file: &Path, want: &Want, picture: &Path, title: &str) -> Result<(CheckOut, f64), BusError> {
    let unheard = |e: BusError| if e.code == "video.ffmpeg" { e.with_hint("install ffmpeg: Relay reads sounds with it") } else { e };
    let info = media::probe(engine, file).map_err(unheard)?;
    let stream = media::audio_stream(&info).ok_or_else(|| BusError::invalid("sound.media", format!("{} has no sound", file.display())))?;
    let channels = stream["channels"].as_u64().unwrap_or(2).clamp(1, 2) as usize;
    if info["format"]["duration"].as_str().and_then(|d| d.parse::<f64>().ok()).is_some_and(|d| d > LONGEST_S) {
        return Err(BusError::invalid("sound.media", format!("{} is over {} minutes long", file.display(), LONGEST_S / 60.0)));
    }
    let pcm = media::decode(engine, file, hear::RATE, channels).map_err(unheard)?
        .ok_or_else(|| BusError::invalid("sound.media", format!("{} has no sound", file.display())))?;
    let heard = hear::hear(&pcm);
    let loud = audio::measure(&pcm);
    let Judged { verdict, wrong, notes, weight } = judge::judge(&heard, &loud, want);
    let drawn = picture.parent().is_none_or(|dir| std::fs::create_dir_all(dir).is_ok()) && sheet::encode(picture, &look::draw(&pcm, &heard, title)).is_ok();
    let r = |v: f64, to: f64| (v * to).round() / to;
    Ok((CheckOut {
        verdict, wrong, notes, picture: drawn.then(|| picture.display().to_string()),
        seconds: r(heard.seconds, 1000.0), channels: heard.channels as u32, hums: r(heard.hum.share, 100.0), hums_at_hz: (heard.hum.share > 0.0).then(|| r(heard.hum.hz, 1.0)),
        hits: heard.hits.iter().take(60).map(|(at, db)| Hit { at: *at, db: r(*db, 1.0) }).collect(),
        lufs: loud.integrated.map(|l| r(l, 10.0)), peak_db: r(loud.true_peak_db.max(-120.0), 10.0), floor_db: r(heard.floor_db.max(-120.0), 1.0), lead_s: heard.lead_s, tail_s: heard.tail_s,
    }, weight))
}

/// Where the picture of a check on no take goes; the oldest of them are cleared away.
pub fn look_path(engine: &Engine, project_id: Id) -> PathBuf {
    let dir = folder(engine, project_id).join(".looks");
    let mut all: Vec<(std::time::SystemTime, PathBuf)> = std::fs::read_dir(&dir).into_iter().flatten().flatten()
        .filter_map(|e| Some((e.metadata().ok()?.modified().ok()?, e.path()))).collect();
    all.sort();
    for (_, old) in all.iter().take(all.len().saturating_sub(KEEP_LOOKS - 1)) {
        let _ = std::fs::remove_file(old);
    }
    dir.join(format!("{}.png", uuid::Uuid::new_v4()))
}

// ---------------------------------------------------------------- into the project

/// A place in a checkout a take may be put.
#[derive(Debug, Clone, PartialEq)]
pub struct Target {
    root: PathBuf,
    rel: PathBuf,
    ext: String,
}

impl Target {
    pub fn path(&self) -> PathBuf {
        self.root.join(&self.rel)
    }
}

/// `raw` as a place in the caller's own checkout, with nothing against writing there: a sound's
/// extension, inside the checkout whatever links are on the way, no protected path, and nothing
/// overwritten that git could not give back and Relay did not write.
pub fn target(ctx: &Unlocked, project_id: Id, raw: &str) -> Result<Target, BusError> {
    let (_, root) = file::root_mut_unlocked(ctx, project_id, None)?;
    let raw = Path::new(raw.trim());
    let inside = raw.strip_prefix(&root).unwrap_or(raw);
    let rel = file::rel(&inside.to_string_lossy(), false)
        .map_err(|_| BusError::refused("sound.to", format!("{} is not in your checkout ({})", raw.display(), root.display())).with_hint("give a path from the checkout's root: Content/Audio/Step.wav"))?;
    let ext = rel.extension().map(|e| e.to_string_lossy().to_lowercase()).unwrap_or_default();
    if !FORMATS.contains(&ext.as_str()) {
        return Err(BusError::invalid("sound.to", format!("{} is no sound's name: end it in .wav, .mp3, .ogg or .flac", rel.display())));
    }
    let target = Target { root, rel, ext };
    guard(ctx, project_id, &target)?;
    free(ctx.engine(), project_id, &target)?;
    Ok(target)
}

/// The project's guardrails on the path, as for any file an agent writes.
fn guard(ctx: &Unlocked, project_id: Id, target: &Target) -> Result<(), BusError> {
    use crate::guardrail::{evaluate_granted, Decision, GateRequest};
    use relay_bus::types::GateKind;
    let (decision, ..) = ctx.read(|conn| evaluate_granted(conn, &GateRequest {
        actor: &ctx.actor, project_id, worktree: &target.root, kind: GateKind::Write, path: Some(&target.rel.to_string_lossy()), new_text: None, diff: None,
        command: None, skip_policy: None, grants: None, path_only: true, probes: None, cwd: None, risky: false, kept: false,
    }, ctx.actor_session_id()))?;
    match decision {
        Decision::Allow => Ok(()),
        Decision::Refuse(why) => Err(why),
        Decision::Hold { error, .. } => Err(BusError::refused("sound.to", format!("{}: {}", target.rel.display(), error.message)).with_hint("choose another path, or ask the person for an exception with guardrail.request")),
    }
}

/// Whether `target` may be written over: not there yet, put there by Relay and not changed since,
/// or tracked by git and as committed.
fn free(engine: &Engine, project_id: Id, target: &Target) -> Result<(), BusError> {
    let path = file::safe_join(&target.root, &target.rel, true)?;
    let Ok(meta) = std::fs::symlink_metadata(&path) else { return Ok(()) };
    if !meta.is_file() {
        return Err(BusError::refused("sound.to", format!("{} is there and is not a plain file", target.rel.display())));
    }
    if placed(engine, project_id).get(&path.display().to_string()).is_some_and(|p| sha(&path).is_some_and(|now| now == p.sha)) || in_git(&target.root, &target.rel) {
        return Ok(());
    }
    Err(BusError::refused("sound.to", format!("{} is there, git does not have it as it is, and Relay did not put it there", target.rel.display()))
        .with_hint("choose another name, or commit that file first"))
}

/// Whether git tracks `rel` and holds it just as it is.
fn in_git(root: &Path, rel: &Path) -> bool {
    let status = crate::proc::output_with_timeout(std::process::Command::new("git").arg("-C").arg(root)
        .args(["status", "--porcelain", "--ignored=matching", "--untracked-files=all", "--"]).arg(rel), Duration::from_secs(10));
    matches!(status, Ok(Some(out)) if out.status.success() && out.stdout.is_empty())
}

fn sha(path: &Path) -> Option<String> {
    Some(crate::hex(&Sha256::digest(std::fs::read(path).ok()?)))
}

#[derive(Debug, Clone, Serialize, Deserialize)]
struct Placed {
    take: String,
    sha: String,
}

/// What Relay put where for a project, by absolute path.
fn placed(engine: &Engine, project_id: Id) -> BTreeMap<String, Placed> {
    std::fs::read(folder(engine, project_id).join("placed.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default()
}

/// Where takes of sound `name` were put.
pub fn placed_of(engine: &Engine, project_id: Id, name: &str) -> Vec<PlacedAt> {
    placed(engine, project_id).into_iter().filter(|(path, p)| p.take.split('/').next() == Some(name) && Path::new(path).is_file())
        .map(|(path, p)| PlacedAt { take: p.take, path }).collect()
}

/// Put `take` at `target`, in the format its name says, in one channel when `mono`; whether
/// something was there. Looked at again first: it may have changed while the takes were made.
pub fn place(engine: &Engine, project_id: Id, take: &Path, id: &str, target: &Target, mono: bool) -> Result<bool, BusError> {
    free(engine, project_id, target)?;
    let to = target.path();
    let dir = to.parent().unwrap_or(&target.root);
    std::fs::create_dir_all(dir).map_err(|e| BusError::unavailable("sound.to", format!("{}: {e}", dir.display())))?;
    let tmp = dir.join(format!(".relay-{}.{}", uuid::Uuid::new_v4().simple(), target.ext));
    let written = if !mono && take.extension().is_some_and(|e| e.to_string_lossy() == target.ext) {
        std::fs::copy(take, &tmp).map(|_| ()).map_err(|e| BusError::unavailable("sound.to", format!("{}: {e}", to.display())))
    } else {
        let codec: &[&str] = match target.ext.as_str() {
            "wav" => &["-c:a", "pcm_s16le"],
            "mp3" => &["-c:a", "libmp3lame", "-q:a", "2"],
            "ogg" => &["-c:a", "libvorbis", "-q:a", "6"],
            _ => &["-c:a", "flac"],
        };
        let mut args: Vec<&std::ffi::OsStr> = vec!["-i".as_ref(), take.as_os_str(), "-vn".as_ref(), "-ar".as_ref(), "48000".as_ref()];
        if mono {
            args.extend(["-ac", "1"].map(std::ffi::OsStr::new));
        }
        args.extend(codec.iter().map(std::ffi::OsStr::new));
        args.push(tmp.as_os_str());
        media::ffmpeg(engine, &args, "writing the sound into the project")
    };
    let had = to.is_file();
    let done = written.and_then(|_| std::fs::rename(&tmp, &to).map_err(|e| BusError::unavailable("sound.to", format!("{}: {e}", to.display()))));
    if done.is_err() {
        let _ = std::fs::remove_file(&tmp);
    }
    done?;
    let _one = lock(&engine.sound.placing);
    let mut all = placed(engine, project_id);
    if let Some(sha) = sha(&to) {
        all.insert(to.display().to_string(), Placed { take: id.to_string(), sha });
        write(&folder(engine, project_id).join("placed.json"), &serde_json::to_vec_pretty(&all).unwrap_or_default())?;
    }
    Ok(had)
}
