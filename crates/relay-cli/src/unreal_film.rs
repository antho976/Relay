//! `ue_film`: film the game as it runs, with no window, and keep where every joint was in every
//! frame. The recorder is Python inside the game (`unreal_py/film_record.py`); this starts the
//! game, waits, and makes the film of what it left. What is wrong in it, `unreal_motion.rs` says.

use anyhow::{anyhow, bail, ensure, Context, Result};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

const RECORDER: &str = include_str!("unreal_py/film_record.py");
/// What a film was asked for, beside it: the map, the extra arguments and the seconds. A film
/// without it is not compared with.
const ASKED: &str = "asked.json";
/// Every frame is a picture on disk until the film is made: 3 minutes of 1080p are about 13 GB.
const LONGEST_S: f64 = 180.0;

pub struct Game<'a> {
    pub engine: &'a Path,
    pub uproject: &'a Path,
    pub root: &'a Path,
}

/// What is asked for, checked before anything starts.
struct Ask {
    from: f64,
    to: f64,
    fps: f64,
    size: [u64; 2],
}

impl Ask {
    fn read(args: &Value) -> Result<Ask> {
        let from = args["from_s"].as_f64().unwrap_or(0.0);
        let to = args["to_s"].as_f64().ok_or_else(|| anyhow!("to_s is required: the second of the game at which the film ends"))?;
        ensure!(from >= 0.0 && to > from, "to_s must be after from_s");
        ensure!(to - from <= LONGEST_S, "at most {LONGEST_S:.0} s at once; film a long scene in parts");
        let fps = args["fps"].as_f64().unwrap_or(30.0);
        ensure!((1.0..=120.0).contains(&fps), "fps is from 1 to 120");
        let side = |key: &str, default: u64| args[key].as_u64().unwrap_or(default).clamp(64, 3840) / 2 * 2;
        Ok(Ask { from, to, fps, size: [side("width", 1280), side("height", 720)] })
    }
}

pub fn film(game: &Game, args: &Value) -> Result<Value> {
    let ask = Ask::read(args)?;
    let own_commands = args["extra_args"].as_array().into_iter().flatten().filter_map(Value::as_str).any(|a| a.to_ascii_lowercase().contains("execcmds="));
    ensure!(!own_commands, "the game reads one -ExecCmds, and the recorder starts by it: use console, or -dpcvars=my.Scene=3 for what a scene reads when it begins");
    let binary = crate::unreal_process::editor_binary(game.engine);
    ensure!(binary.is_file(), "{} does not exist (build the editor first)", binary.display());
    if let Some(map) = args["map"].as_str().and_then(|m| m.split(['?', '.']).next()).and_then(|m| m.strip_prefix("/Game/")) {
        ensure!(game.root.join("Content").join(format!("{map}.umap")).is_file(), "there is no map /Game/{map}: ue_project_info lists the maps of this project");
    }
    let films = game.root.join("Saved/Relay/Film");
    let out = folder(&films, args["name"].as_str().unwrap_or("film"))?;
    let map = args["map"].as_str().filter(|m| !m.is_empty()).map(|m| m.split(['?', '.']).next().unwrap_or_default().to_string());
    let extra: Vec<&str> = args["extra_args"].as_array().into_iter().flatten().filter_map(Value::as_str).collect();
    let asked = json!({"map": map, "extra_args": extra, "from": ask.from, "to": ask.to});
    std::fs::write(out.join(ASKED), asked.to_string())?;
    let sound_name = format!("relay-{}", uuid::Uuid::new_v4().simple());
    let given = json!({
        "out": out, "from": ask.from, "to": ask.to, "fps": ask.fps, "width": ask.size[0], "height": ask.size[1],
        "people": args["people"], "console": args["console"], "contacts": args["contacts"].as_bool().unwrap_or(true),
        "sound": args["sound"].as_bool().unwrap_or(true), "sound_name": sound_name,
    });
    let script = out.join("record.py");
    std::fs::write(&script, format!("import json\nARGS = json.loads({})\n{RECORDER}", serde_json::to_string(&given.to_string())?))?;

    let size = crate::engine_turn::Size::unreal(args, game.root, "film");
    let wait = Duration::from_secs(args["wait_s"].as_u64().unwrap_or(900).min(7200));
    let turn = crate::engine_turn::take("filming the game (no window)", size, wait)?;
    let started = std::time::Instant::now();
    let mut command = command(&binary, game.uproject, &ask, args, &out);
    crate::unreal_process::find_libraries(&mut command, game.root);
    let limit = Duration::from_secs(args["timeout_s"].as_u64().unwrap_or(1800).clamp(30, 7200));
    let ended = relay_core::proc::output_of_tree(&mut command, limit).with_context(|| format!("starting {}", binary.display()))?;
    let note = turn.note.clone();
    drop(turn);
    let _ = std::fs::remove_file(&script);
    let wav = game.root.join("Saved/BouncedWavFiles").join(format!("{sound_name}.wav"));
    let result = finish(game.root, &out, &wav, &ask, ended.is_none());
    let _ = std::fs::remove_file(&wav);
    let mut result = result?;
    if let Some(gb) = result.as_object_mut().and_then(|answer| answer.remove("peak_gb")).and_then(|gb| gb.as_f64()) {
        crate::engine_turn::remember(game.root, "film", gb);
    }
    add_since_last(&mut result, &films, &out, &asked);
    result["seconds"] = json!(started.elapsed().as_secs());
    // Once a chat, which has one of these servers.
    static TOLD: std::sync::Once = std::sync::Once::new();
    if result["people"].as_object().is_some_and(|p| p.values().any(|p| p.as_str().is_some_and(|p| p.contains(" in its ")))) {
        TOLD.call_once(|| result["skill"] = json!("Hands hold things here: the unreal-animation skill says how, and its scripts/grasp.py closes the fingers on the real mesh."));
    }
    if let Some(note) = note {
        result["notes"].as_array_mut().expect("a list").push(json!(note));
    }
    Ok(result)
}

/// The film made before `now` that it is held against: of the same map and extra arguments, with
/// seconds in common, and the newest of those. Films with no record of what was asked are skipped.
fn earlier(films: &Path, now: &Path, asked: &Value) -> Option<PathBuf> {
    let (from, to) = (asked["from"].as_f64()?, asked["to"].as_f64()?);
    let made = std::fs::metadata(now.join(ASKED)).and_then(|m| m.modified()).ok()?;
    let found: Vec<(std::time::SystemTime, PathBuf)> = std::fs::read_dir(films).into_iter().flatten().flatten().map(|e| e.path())
        .filter(|path| path != now)
        .filter_map(|path| {
            // A film that failed before its joints were written is not one to hold against.
            if !path.join("joints.json").is_file() { return None }
            let record = path.join(ASKED);
            let theirs: Value = serde_json::from_slice(&std::fs::read(&record).ok()?).ok()?;
            let shares = theirs["from"].as_f64()? < to && theirs["to"].as_f64()? > from;
            if !(shares && theirs["map"] == asked["map"] && theirs["extra_args"] == asked["extra_args"]) { return None }
            let when = std::fs::metadata(&record).ok()?.modified().ok()?;
            (when <= made).then_some((when, path))
        })
        .collect();
    found.into_iter().max_by_key(|found| found.0).map(|(_, path)| path)
}

/// `since_last`: what changed since the film before, held against it. Reads two films and runs
/// nothing. None when there is no film to hold it against.
fn since_last(films: &Path, now: &Path, asked: &Value) -> Result<Option<Value>> {
    let Some(before) = earlier(films, now, asked) else { return Ok(None) };
    let name = |path: &Path| path.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
    let (old, new) = (crate::unreal_motion::Film::read(&before)?, crate::unreal_motion::Film::read(now)?);
    Ok(Some(crate::unreal_compare::since(&name(&before), &name(now), &old, &new)))
}

/// Puts `since_last` into the answer, or one note why it is not there. Whatever goes wrong in it is
/// that note: a film is never failed by its comparison.
fn add_since_last(answer: &mut Value, films: &Path, now: &Path, asked: &Value) {
    let compared = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| since_last(films, now, asked))).unwrap_or_else(|_| Err(anyhow!("it panicked")));
    match compared {
        Ok(Some(said)) => answer["since_last"] = said,
        Ok(None) => {}
        Err(error) => { if let Some(notes) = answer["notes"].as_array_mut() { notes.push(json!(format!("since_last was not made: {error:#}"))); } }
    }
}

/// A new folder under `parent` named after the film: `name`, then `name-2`.
fn folder(parent: &Path, name: &str) -> Result<PathBuf> {
    let name: String = name.chars().map(|c| if c.is_ascii_alphanumeric() || "-_".contains(c) { c } else { '-' }).take(60).collect();
    let name = if name.trim_matches('-').is_empty() { "film" } else { name.trim_matches('-') };
    std::fs::create_dir_all(parent).with_context(|| format!("creating {}", parent.display()))?;
    for n in 1.. {
        let path = parent.join(if n == 1 { name.to_string() } else { format!("{name}-{n}") });
        match std::fs::create_dir(&path) {
            Ok(()) => return Ok(path),
            Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => {}
            Err(error) => return Err(error).with_context(|| format!("creating {}", path.display())),
        }
    }
    unreachable!()
}

fn command(binary: &Path, uproject: &Path, ask: &Ask, args: &Value, out: &Path) -> Command {
    let (script, log) = (out.join("record.py"), out.join("film.log"));
    let mut command = Command::new(binary);
    command.arg(uproject);
    if let Some(map) = args["map"].as_str().filter(|m| !m.is_empty()) {
        command.arg(map);
    }
    command
        .arg("-game")
        .args(["-Unattended", "-nosplash", "-NoLoadingScreen"])
        .args(crate::unreal_process::NO_REPORTS)
        .args([format!("-ResX={}", ask.size[0]), format!("-ResY={}", ask.size[1]), "-ForceRes".into()])
        // Every frame is one step of the game, however long it takes to draw, and the sound keeps to it.
        .args(["-UseFixedTimeStep".to_string(), format!("-FPS={}", ask.fps), "-DeterministicAudio".into()])
        // Blinks and glances fall the same way every time, so that two films differ by what was changed.
        .arg("-FIXEDSEED")
        // Beside the film, not among the project's own screenshots.
        .arg(format!("-ini:Engine:[/Script/Engine.Engine]:GameScreenshotSaveDirectory=(Path=\"{}\")", out.join("frames").display()))
        .arg("-EnablePython")
        .args(args["extra_args"].as_array().into_iter().flatten().filter_map(Value::as_str))
        // The path by the environment: ExecCmds splits at commas, and `py` at spaces.
        .arg("-ExecCmds=py exec(open(__import__('os').environ['UE_FILM_SCRIPT']).read())")
        .arg(format!("-abslog={}", log.display()))
        .env("UE_FILM_SCRIPT", script);
    crate::unreal_process::no_window(&mut command);
    crate::unreal_process::started_by_agent(&mut command);
    command
}

fn finish(root: &Path, out: &Path, wav: &Path, ask: &Ask, timed_out: bool) -> Result<Value> {
    let log = out.join("film.log");
    let done: Option<Value> = std::fs::read_to_string(out.join("done.json")).ok().and_then(|raw| serde_json::from_str(&raw).ok());
    let Some(mut done) = done else {
        let why = if timed_out { "the game did not finish within timeout_s and was stopped" } else { "the game ended without filming" };
        bail!("{why}. From {}:\n{}", log.display(), errors_and_end(&log));
    };
    if let Some(error) = done["error"].as_str() {
        bail!("the recorder failed: {error}\nThe log is {}", log.display());
    }
    let _ = std::fs::remove_file(out.join("done.json"));
    let frames = pictures(&out.join("frames"))?;
    let recorded = done["frames"].as_u64().unwrap_or(0) as usize;
    ensure!(!frames.is_empty(), "joints were recorded for {recorded} frames, but the game wrote no pictures; see {}", log.display());
    let mut notes: Vec<Value> = done["notes"].as_array().cloned().unwrap_or_default();
    if frames.len() != recorded {
        notes.push(json!(format!("{} pictures for {recorded} recorded frames: near the end, picture and joints may not be of the same moment", frames.len())));
    }

    let joints = crate::unreal_motion::Film::read(out)?;
    for (n, [a, b]) in joints.shots.iter().enumerate() {
        if let Some(frame) = frames.get((a + b) / 2) { as_png(frame, &out.join(format!("shot-{:02}.png", n + 1)))?; }
    }
    let judged = crate::unreal_motion::judge(&joints);
    let accepted = crate::unreal_accepted::read(root, &joints);
    // From the frames themselves, while they are there: no second run of the game.
    let closeups = match crate::unreal_closeups::make(&joints, &judged, &accepted, &frames, out) {
        Ok(made) => { notes.extend(made.notes.iter().map(|n| json!(n))); made.said(out) }
        Err(error) => { notes.push(json!(format!("no close-ups were cut: {error:#}"))); None }
    };
    let film = out.join("film.mp4");
    let sound = wav.is_file();
    match encode(&frames, sound.then_some(wav), ask.fps, &film) {
        Ok(()) => {
            let _ = std::fs::remove_dir_all(out.join("frames"));
            done["film"] = json!(film);
        }
        Err(error) => notes.push(json!(format!("no film was made ({error:#}); its pictures are in {}", out.join("frames").display()))),
    }
    done["sound"] = json!(sound);
    // Where each shot begins, in seconds of the game; its middle frame is the picture of that number.
    done["shots_from_s"] = json!(joints.shots.iter().map(|s| (joints.second(s[0]) as f64 * 100.0).round() / 100.0).collect::<Vec<_>>());
    done["also"] = json!(format!("in {}: shot-01.png … one a shot, joints.json, findings.json, film.log", out.display()));
    done["notes"] = json!(notes);
    let answer = done.as_object_mut().expect("an object");
    answer.remove("error");
    answer.append(&mut crate::unreal_accepted::said(&accepted, &joints));
    answer.append(&mut crate::unreal_motion::report(&joints, &judged, out)?);
    if let Some(closeups) = closeups { answer.insert("closeups".into(), closeups); }
    Ok(done)
}

/// The frames in order; their names are numbered.
fn pictures(dir: &Path) -> Result<Vec<PathBuf>> {
    let mut frames: Vec<PathBuf> = std::fs::read_dir(dir).map(|e| e.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|x| x == "png" || x == "bmp")).collect()).unwrap_or_default();
    frames.sort();
    // The engine numbers its own PNGs by itself: among bitmaps (`film_record.py`, picture), when they were written says the order.
    if frames.windows(2).any(|two| two[0].extension() != two[1].extension()) {
        frames.sort_by_cached_key(|path| (std::fs::metadata(path).and_then(|m| m.modified()).ok(), path.clone()));
    }
    Ok(frames)
}

/// A frame as a PNG at `to`: the bitmaps go with the folder.
fn as_png(frame: &Path, to: &Path) -> Result<()> {
    if frame.extension().is_some_and(|x| x == "png") {
        std::fs::copy(frame, to)?;
    } else {
        image::open(frame).with_context(|| format!("reading {}", frame.display()))?.into_rgb8().save(to)?;
    }
    Ok(())
}

fn encode(frames: &[PathBuf], sound: Option<&Path>, fps: f64, film: &Path) -> Result<()> {
    // Named one by one: what the first one is called and whether numbers are missing is the engine's.
    let list = film.with_extension("txt");
    let lines: String = frames.iter().map(|f| format!("file '{}'\nduration {}\n", f.display().to_string().replace('\'', "'\\''"), 1.0 / fps)).collect();
    std::fs::write(&list, lines)?;
    let with = |encoder: &[&str]| -> Result<()> {
        let mut command = Command::new("ffmpeg");
        command.args(["-y", "-v", "error", "-f", "concat", "-safe", "0", "-i"]).arg(&list);
        if let Some(sound) = sound {
            command.arg("-i").arg(sound).args(["-c:a", "aac", "-b:a", "192k"]);
        }
        command.args(["-r", &fps.to_string()]).args(encoder).args(["-pix_fmt", "yuv420p", "-frames:v", &frames.len().to_string(), "-movflags", "+faststart"]).arg(film);
        let ran = relay_core::proc::output_with_timeout(&mut command, Duration::from_secs(1800)).context("running ffmpeg")?.ok_or_else(|| anyhow!("ffmpeg did not finish"))?;
        ensure!(ran.status.success(), "ffmpeg: {}", String::from_utf8_lossy(&ran.stderr).trim());
        Ok(())
    };
    // On the graphics card where there is one that does it; else, and where that fails, on the processor.
    let made = with(&["-c:v", "h264_nvenc", "-preset", "p6", "-tune", "hq", "-rc", "vbr", "-cq", "19", "-b:v", "0"]).or_else(|_| with(&["-c:v", "libx264", "-crf", "16"]));
    let _ = std::fs::remove_file(&list);
    made
}

/// What went wrong by the log: its errors, or its last lines when it has none. Not the ones every
/// film has beside an open editor (the ports that one holds), nor the engine's tests of its own errors.
fn errors_and_end(log: &Path) -> String {
    let text = std::fs::read(log).map(|raw| String::from_utf8_lossy(&raw).into_owned()).unwrap_or_default();
    let stamp = regex::Regex::new(r"^\[[\d.:-]+\]\[\s*\d+\]").unwrap();
    let lines: Vec<_> = text.lines().map(|l| stamp.replace(l, "")).filter(|l| !l.trim().is_empty() && !l.contains(": Display:")).collect();
    let mut errors: Vec<String> = Vec::new();
    for line in &lines {
        let beside = ["LogHttpListener", "LogModelContextProtocol"].iter().any(|c| line.starts_with(c));
        if (line.contains("Error:") || line.contains("Fatal")) && !beside && !errors.iter().any(|e| e == line) && errors.len() < 15 {
            errors.push(line.to_string());
        }
    }
    if errors.is_empty() {
        errors = lines.iter().skip(lines.len().saturating_sub(15)).map(|l| l.to_string()).collect();
    }
    errors.join("\n")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_filmed_is_checked_before_the_game_starts() {
        let read = |args: Value| Ask::read(&args).map(|a| (a.from, a.to, a.fps, a.size)).map_err(|e| e.to_string());
        assert_eq!(read(json!({"to_s": 4})), Ok((0.0, 4.0, 30.0, [1280, 720])));
        assert_eq!(read(json!({"from_s": 2, "to_s": 4, "fps": 24, "width": 1921})).unwrap().3, [1920, 720], "h264 wants even sides");
        assert!(read(json!({})).unwrap_err().contains("to_s is required"));
        assert!(read(json!({"from_s": 4, "to_s": 4})).is_err());
        assert!(read(json!({"to_s": 900})).unwrap_err().contains("in parts"));
    }

    #[test]
    fn no_window_can_open() {
        let ask = Ask::read(&json!({"to_s": 1})).unwrap();
        let args = json!({"map": "/Game/M", "extra_args": ["-scene=2"]});
        let command = command(Path::new("UnrealEditor"), Path::new("/g/A B.uproject"), &ask, &args, Path::new("/o"));
        let words: Vec<String> = command.get_args().map(|a| a.to_string_lossy().into_owned()).collect();
        assert_eq!(words[..3], ["/g/A B.uproject", "/Game/M", "-game"]);
        assert!(words.contains(&"-RenderOffscreen".to_string()) && words.contains(&"-scene=2".to_string()));
        assert!(words.contains(&"-FIXEDSEED".to_string()), "two films of one scene must be the same");
        assert!(crate::unreal_process::NO_REPORTS.iter().all(|no| words.iter().any(|w| w == no)), "a crash would be sent to Epic");
        for screen in ["DISPLAY", "WAYLAND_DISPLAY"] {
            assert!(command.get_envs().any(|(k, v)| k == screen && v.is_none()), "{screen} reaches the game");
        }
        assert!(command.get_envs().any(|(k, v)| k == relay_core::gaming::STARTED_BY && v.is_some()), "a film is the agent's, not the person's game");
    }

    /// Every frame is asked for by its own name where the disk has room, and the engine's dump is on where
    /// it has not, or where the engine does not hear names.
    #[test]
    fn frames_are_asked_for_one_by_one_or_dumped() {
        let world = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/film_world.py");
        let film = |disk: &str| -> Option<Value> {
            let dir = tempfile::tempdir().unwrap();
            let ran = Command::new("python3").arg("-B").arg(&world).arg(dir.path()).args(["--seconds", "1", "--disk", disk]).output().ok()?;
            assert!(ran.status.success(), "{}", String::from_utf8_lossy(&ran.stderr));
            Some(serde_json::from_slice(&ran.stdout).unwrap())
        };
        let Some(quick) = film("plenty") else { return };
        let names: Vec<Value> = (0..quick["frames"].as_u64().unwrap()).map(|k| json!(format!("MovieFrame{k:05}.bmp"))).collect();
        assert!(names.len() > 20 && quick["shots"] == json!(names), "one picture for each recorded frame: {quick}");
        assert!(quick["notes"] == json!([]) && !quick["dumps"].to_string().contains("-1"), "{quick}");
        let tight = film("tight").unwrap();
        assert_eq!((&tight["shots"], &tight["dumps"], &tight["notes"]), (&json!([]), &json!(["r.DumpingMovie -1", "r.DumpingMovie 0"]), &json!([])));
        let deaf = film("deaf").unwrap();
        assert!(deaf["shots"].as_array().unwrap().len() == 3 && deaf["dumps"][0] == "r.DumpingMovie -1" && deaf["notes"][0].as_str().unwrap().contains("did not write its frames as bitmaps"), "{deaf}");
    }

    /// Hair by the strand is loaded by the clock, not by the film's: the world is held for it before the first frame,
    /// and the film is of the same moments as without.
    #[test]
    fn the_world_is_held_for_hair_by_the_strand() {
        let world = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/film_world.py");
        let film = |more: &[&str]| -> Option<(Value, Value)> {
            let dir = tempfile::tempdir().unwrap();
            let ran = Command::new("python3").arg("-B").arg(&world).arg(dir.path()).args(["--seconds", "1"]).args(more).output().ok()?;
            assert!(ran.status.success(), "{}", String::from_utf8_lossy(&ran.stderr));
            let mut joints: Value = serde_json::from_slice(&std::fs::read(dir.path().join("joints.json")).unwrap()).unwrap();
            joints["looked_s"] = Value::Null;
            Some((serde_json::from_slice(&ran.stdout).unwrap(), joints))
        };
        let Some((bald, was)) = film(&[]) else { return };
        let (furred, is) = film(&["--fur"]).unwrap();
        assert_eq!((&bald["paused"], &furred["paused"]), (&json!([]), &json!([true, false])), "{furred}");
        assert!((10..100).contains(&furred["held"].as_u64().unwrap()) && furred["notes"] == json!([]) && furred["frames"] == bald["frames"], "{furred}");
        assert!(is == was, "another film for being held");
    }

    #[test]
    fn a_film_never_takes_anothers_folder() {
        let dir = tempfile::tempdir().unwrap();
        let name = |n: &str| folder(&dir.path().join("Film"), n).unwrap().file_name().unwrap().to_string_lossy().into_owned();
        assert_eq!([name("the fall"), name("the fall"), name("../../x"), name("")], ["the-fall", "the-fall-2", "x", "film"]);
    }

    /// Frames as the game would leave them: grey, with a white dot on every joint of every body.
    fn draw(dir: &Path, frames: usize, size: [u32; 2]) {
        let film = crate::unreal_motion::Film::read(dir).unwrap();
        std::fs::create_dir_all(dir.join("frames")).unwrap();
        for k in 0..frames {
            let mut picture = image::RgbImage::from_pixel(size[0], size[1], image::Rgb([90, 90, 96]));
            for p in film.people.values().filter(|p| k >= p.from) {
                for at in p.screen[k - p.from].iter().flatten().filter(|s| s.iter().all(|x| (0.0..0.99).contains(x))) {
                    let (x, y) = ((at[0] * size[0] as f32) as u32, (at[1] * size[1] as f32) as u32);
                    for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] { picture.put_pixel((x + dx).min(size[0] - 1), (y + dy).min(size[1] - 1), image::Rgb([255; 3])); }
                }
            }
            picture.save(dir.join(format!("frames/MovieFrame{k:05}.png"))).unwrap();
        }
    }

    /// What the recorder leaves becomes the film, its pictures, its findings and a short answer.
    #[test]
    fn what_the_game_left_becomes_a_film_with_its_findings() {
        let dir = tempfile::tempdir().unwrap();
        if crate::unreal_motion::tests::filmed(dir.path(), &["--seconds", "4"]).is_none() { return }
        draw(dir.path(), 119, [640, 360]);
        let ask = Ask::read(&json!({"to_s": 4, "width": 640, "height": 360})).unwrap();
        let answer = finish(dir.path(), dir.path(), &dir.path().join("none.wav"), &ask, false).unwrap();
        assert_eq!(answer["shots_from_s"], json!([0.0, 2.6]), "{answer}");
        assert!(dir.path().join("shot-02.png").is_file() && dir.path().join("findings.json").is_file());
        assert!(answer["findings"].as_array().unwrap().iter().any(|l| l.as_str().unwrap().contains("into SM_Glass")), "{answer}");
        // The folder's own path is as long as the machine has it.
        let said = answer.to_string().replace(&*dir.path().to_string_lossy(), "/tmp/film");
        assert!(said.len() < 2_800, "{} bytes: every film's answer is read whole", said.len());
    }

    /// Two bodies of one actor, a sword its code carries, and a robe an export let through.
    #[test]
    fn hands_and_what_was_let_through_are_cut_from_the_films_own_frames() {
        let dir = tempfile::tempdir().unwrap();
        let out = dir.path().join("Saved/Relay/Film/duel");
        std::fs::create_dir_all(&out).unwrap();
        if crate::unreal_motion::tests::filmed(&out, &["--pair", "--seconds", "4"]).is_none() { return }
        draw(&out, 119, [1280, 720]);
        crate::unreal_accepted::tests::record(dir.path());
        let ask = Ask::read(&json!({"to_s": 4})).unwrap();
        let answer = finish(dir.path(), &out, &dir.path().join("none.wav"), &ask, false).unwrap();
        // They go once the film is made of them, which takes ffmpeg.
        if Command::new("ffmpeg").arg("-version").output().is_ok() { assert!(!out.join("frames").exists(), "cut before the frames went"); }
        let lines: Vec<&str> = answer["closeups"]["open_each"].as_array().unwrap().iter().map(|l| l.as_str().unwrap()).collect();
        for line in &lines {
            let picture = image::open(out.join("closeups").join(line.split(": ").next().unwrap())).unwrap().into_rgb8();
            assert!(picture.width().max(picture.height()) >= 280, "{line}: {}", picture.width());
            // The marks are on it, and so is the body.
            assert!(picture.pixels().any(|p| p.0 == [255, 40, 160]) && (line.contains("Bottle") || picture.pixels().any(|p| p.0[1] > 200)), "{line}");
        }
        assert!(lines.iter().any(|l| l.contains("Scene-Body-right-hand") && l.contains("SM_Sword")), "the hand with the sword: {lines:?}");
        assert!(lines.iter().any(|l| l.contains("Scene-Giant") && l.contains("Robe at calf_l, let through at export")), "{lines:?}");
        assert!(answer["accepted_problems"][0].as_str().unwrap().contains("because: his legs stand in the dark"), "{answer}");
    }

    /// A film of the stand-in game in `films`, with the record `film()` keeps beside it; None without python3.
    fn made(films: &Path, name: &str, args: &[&str], to: f64, extra: Value) -> Option<(PathBuf, Value)> {
        let out = films.join(name);
        std::fs::create_dir_all(&out).unwrap();
        crate::unreal_motion::tests::filmed(&out, args)?;
        let asked = json!({"map": null, "extra_args": extra, "from": 0.0, "to": to});
        std::fs::write(out.join(ASKED), asked.to_string()).unwrap();
        Some((out, asked))
    }

    /// Takes a body out of a film's joints, as if it had vanished from the game.
    fn without(film: &Path, body: &str) {
        let mut joints: Value = serde_json::from_slice(&std::fs::read(film.join("joints.json")).unwrap()).unwrap();
        joints["people"].as_object_mut().unwrap().remove(body).expect("a body of the film");
        std::fs::write(film.join("joints.json"), joints.to_string()).unwrap();
    }

    /// `since_last` of a film made after the others in `films`.
    fn since(films: &Path, now: &(PathBuf, Value)) -> Option<Value> {
        since_last(films, &now.0, &now.1).unwrap()
    }

    /// Bitmaps are frames as PNGs are, in the order they were written where the engine mixed the two,
    /// and what is kept of them is a PNG.
    #[test]
    fn a_film_is_made_of_bitmaps_as_of_pngs() {
        let dir = tempfile::tempdir().unwrap();
        let grey = |k: u8| image::RgbImage::from_pixel(64, 64, image::Rgb([k * 60, k * 60, k * 60]));
        let at = std::time::SystemTime::UNIX_EPOCH;
        for (n, name) in ["MovieFrame00000.bmp", "MovieFrame00001.bmp", "MovieFrame00000.png", "MovieFrame00001.png"].iter().enumerate() {
            let path = dir.path().join(name);
            grey(n as u8).save(&path).unwrap();
            std::fs::File::options().write(true).open(&path).unwrap().set_modified(at + Duration::from_secs(n as u64 + 1)).unwrap();
        }
        let frames = pictures(dir.path()).unwrap();
        let shown: Vec<u8> = frames.iter().map(|f| image::open(f).unwrap().into_rgb8().get_pixel(0, 0)[0]).collect();
        assert_eq!(shown, [0, 60, 120, 180]);
        for (n, frame) in frames.iter().enumerate() {
            let kept = dir.path().join(format!("kept-{n}.png"));
            as_png(frame, &kept).unwrap();
            assert!(std::fs::read(&kept).unwrap().starts_with(b"\x89PNG"));
        }
        if Command::new("ffmpeg").arg("-version").output().is_err() { return }
        let film = dir.path().join("film.mp4");
        encode(&frames, None, 10.0, &film).unwrap();
        assert!(std::fs::metadata(&film).unwrap().len() > 0 && !film.with_extension("txt").exists());
    }

    #[test]
    fn since_last_says_what_moved_and_is_not_made_without_an_earlier_film() {
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        let Some((first, first_asked)) = made(&films, "first", &["--seconds", "4"], 4.0, json!([])) else { return };
        let (later, asked) = made(&films, "second", &["--seconds", "4", "--shift", "8"], 4.0, json!([])).unwrap();
        let said = since(&films, &(later.clone(), asked.clone())).unwrap();
        assert_eq!(said["against"], "first", "{said}");
        assert_eq!(said["bodies"], "none missing or new", "{said}");
        assert!(said["moved"][0].as_str().unwrap().starts_with("Mara right hand: up to 8.0 cm ("), "{said}");
        assert!(said["pictures"].as_str().unwrap().contains("\"first\", \"second\""), "{said}");
        assert!(said.to_string().len() < 700, "{} bytes: the answer of a film is capped whole", said.to_string().len());
        // The film before the first has nothing to be held against: only the films made before are.
        assert!(since_last(&films, &first, &first_asked).unwrap().is_none());
        // Another map, other arguments or seconds none in common: not that film.
        assert!(since_last(&films, &later, &json!({"map": null, "extra_args": ["-scene=2"], "from": 0.0, "to": 4.0})).unwrap().is_none());
        assert!(since_last(&films, &later, &json!({"map": "/Game/Other", "extra_args": [], "from": 0.0, "to": 4.0})).unwrap().is_none());
        assert!(since_last(&films, &later, &json!({"map": null, "extra_args": [], "from": 9.0, "to": 12.0})).unwrap().is_none());
        // A film that failed before its joints were written is not compared with either.
        let failed = films.join("failed");
        std::fs::create_dir_all(&failed).unwrap();
        std::fs::write(failed.join(ASKED), asked.to_string()).unwrap();
        let (third, third_asked) = made(&films, "third", &["--seconds", "4"], 4.0, json!([])).unwrap();
        assert_eq!(since(&films, &(third.clone(), third_asked.clone())).unwrap()["against"], "second");
        // A film with no record of what it was asked is not compared with.
        std::fs::remove_file(films.join("first").join(ASKED)).unwrap();
        std::fs::remove_file(films.join("second").join(ASKED)).unwrap();
        assert!(since(&films, &(third, third_asked)).is_none());
    }

    #[test]
    fn a_body_that_is_gone_is_missing_and_one_that_appears_is_new() {
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        let Some(_) = made(&films, "first", &["--seconds", "4"], 4.0, json!([])) else { return };
        let (second, asked) = made(&films, "second", &["--seconds", "4"], 4.0, json!([])).unwrap();
        without(&second, "Lily");
        assert_eq!(since(&films, &(second, asked)).unwrap()["bodies"], json!(["Lily is missing: in first, not in second"]));
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        made(&films, "first", &["--seconds", "4"], 4.0, json!([])).unwrap();
        let (second, asked) = made(&films, "second", &["--seconds", "4"], 4.0, json!([])).unwrap();
        without(&films.join("first"), "Lily");
        assert_eq!(since(&films, &(second, asked)).unwrap()["bodies"], json!(["Lily is new: in second, not in first"]));
    }

    /// `people` leaves bodies out of a film on purpose: they are not missing from it, nor new in the other.
    #[test]
    fn a_film_with_people_asked_for_does_not_say_the_others_are_missing() {
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        let Some(_) = made(&films, "full", &["--seconds", "4"], 4.0, json!([])) else { return };
        let (mara, asked) = made(&films, "mara", &["--seconds", "4", "--people", "mara"], 4.0, json!([])).unwrap();
        assert!(crate::unreal_motion::Film::read(&mara).unwrap().passed_over.contains(&"Lily".to_string()));
        assert_eq!(since(&films, &(mara, asked)).unwrap()["bodies"], "none missing or new");
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        made(&films, "mara", &["--seconds", "4", "--people", "mara"], 4.0, json!([])).unwrap();
        let (full, asked) = made(&films, "full", &["--seconds", "4"], 4.0, json!([])).unwrap();
        assert_eq!(since(&films, &(full, asked)).unwrap()["bodies"], "none missing or new");
    }

    /// Only the faults of the seconds both films cover are new; an earlier film that cannot be read is one error.
    #[test]
    fn faults_are_held_over_the_seconds_both_films_cover_and_a_broken_film_is_said_so() {
        let root = tempfile::tempdir().unwrap();
        let films = root.path().join("Saved/Relay/Film");
        let Some(_) = made(&films, "clean", &["--good", "--seconds", "4"], 4.0, json!([])) else { return };
        let (faulty, asked) = made(&films, "faulty", &[], 8.0, json!([])).unwrap();
        let said = since(&films, &(faulty.clone(), asked.clone())).unwrap();
        let fresh: Vec<&str> = said["faults_new"].as_array().unwrap().iter().map(|l| l.as_str().unwrap()).collect();
        assert!(fresh.iter().any(|l| l.contains("into SM_Glass")), "{said}");
        assert!(fresh.iter().all(|l| !l.contains("7.00 s")), "the jump at 7 s is past the seconds both cover: {said}");
        assert!(said.to_string().len() < 1_000, "{} bytes: the answer of a film is capped whole", said.to_string().len());
        std::fs::write(films.join("clean").join("joints.json"), "{").unwrap();
        assert!(since_last(&films, &faulty, &asked).unwrap_err().to_string().contains("is not what ue_film writes"));
        let mut answer = json!({"notes": []});
        add_since_last(&mut answer, &films, &faulty, &asked);
        assert!(answer.get("since_last").is_none(), "{answer}");
        assert!(answer["notes"][0].as_str().unwrap().starts_with("since_last was not made: ") && answer["notes"].as_array().unwrap().len() == 1, "{answer}");
    }

    #[test]
    fn a_game_that_filmed_nothing_says_what_its_log_says() {
        let dir = tempfile::tempdir().unwrap();
        std::fs::write(dir.path().join("film.log"), "[2026.12.17-13.07.02:358][  0]LogInit: ok\n[2026.12.17-13.07.02:358][  0]LogHttpListener: Error: HttpListener unable to bind to 127.0.0.1:8000\n[2026.12.17-13.07.02:358][  0]LogLoad: Error: no such map\nLogExit: Exiting.\n").unwrap();
        let ask = Ask::read(&json!({"to_s": 1})).unwrap();
        let error = finish(dir.path(), dir.path(), &dir.path().join("none.wav"), &ask, false).unwrap_err().to_string();
        assert!(error.contains("ended without filming") && error.ends_with(":\nLogLoad: Error: no such map"), "{error}");
        std::fs::write(dir.path().join("done.json"), r#"{"error":"Traceback: x","frames":0}"#).unwrap();
        assert!(finish(dir.path(), dir.path(), &dir.path().join("none.wav"), &ask, false).unwrap_err().to_string().contains("Traceback: x"));
    }
}
