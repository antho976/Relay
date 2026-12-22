//! `ue_film`: film the game as it runs, with no window, and keep where every joint was in every
//! frame. The recorder is Python inside the game (`unreal_py/film_record.py`); this starts the
//! game, waits, and makes the film of what it left. What is wrong in it, `unreal_motion.rs` says.

use anyhow::{anyhow, bail, ensure, Context, Result};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

const RECORDER: &str = include_str!("unreal_py/film_record.py");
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
    let out = folder(&game.root.join("Saved/Relay/Film"), args["name"].as_str().unwrap_or("film"))?;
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
        if let Some(frame) = frames.get((a + b) / 2) { std::fs::copy(frame, out.join(format!("shot-{:02}.png", n + 1)))?; }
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
    let mut frames: Vec<PathBuf> = std::fs::read_dir(dir).map(|e| e.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|x| x == "png")).collect()).unwrap_or_default();
    frames.sort();
    Ok(frames)
}

fn encode(frames: &[PathBuf], sound: Option<&Path>, fps: f64, film: &Path) -> Result<()> {
    // Named one by one: what the first one is called and whether numbers are missing is the engine's.
    let list = film.with_extension("txt");
    let lines: String = frames.iter().map(|f| format!("file '{}'\nduration {}\n", f.display().to_string().replace('\'', "'\\''"), 1.0 / fps)).collect();
    std::fs::write(&list, lines)?;
    let mut command = Command::new("ffmpeg");
    command.args(["-y", "-v", "error", "-f", "concat", "-safe", "0", "-i"]).arg(&list);
    if let Some(sound) = sound {
        command.arg("-i").arg(sound).args(["-c:a", "aac", "-b:a", "192k"]);
    }
    command.args(["-r", &fps.to_string(), "-c:v", "libx264", "-crf", "16", "-pix_fmt", "yuv420p", "-frames:v", &frames.len().to_string(), "-movflags", "+faststart"]).arg(film);
    let ran = relay_core::proc::output_with_timeout(&mut command, Duration::from_secs(1800)).context("running ffmpeg")?;
    let _ = std::fs::remove_file(&list);
    let ran = ran.ok_or_else(|| anyhow!("ffmpeg did not finish"))?;
    ensure!(ran.status.success(), "ffmpeg: {}", String::from_utf8_lossy(&ran.stderr).trim());
    Ok(())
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
        for screen in ["DISPLAY", "WAYLAND_DISPLAY"] {
            assert!(command.get_envs().any(|(k, v)| k == screen && v.is_none()), "{screen} reaches the game");
        }
        assert!(command.get_envs().any(|(k, v)| k == relay_core::gaming::STARTED_BY && v.is_some()), "a film is the agent's, not the person's game");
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
        std::fs::create_dir(dir.join("frames")).unwrap();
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
        assert!(answer.to_string().len() < 2_800, "{} bytes: every film's answer is read whole", answer.to_string().len());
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
        assert!(!out.join("frames").exists(), "cut before the frames went");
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
