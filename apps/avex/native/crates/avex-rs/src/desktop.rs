//! The desktop build: a phone-shaped window for working on Avex RS with the mouse, and a
//! screenshot mode that needs no window (Relay Code's `desktop.rs`, trimmed).
//!
//! - `--shot out.png` draws one tab to a file, offscreen: `--tab train|cardio|academy|profile`
//!   (default train), `--scale N` pixels per unit (default 2), on a 390 × 868 unit phone. A shot
//!   reads an empty store in memory (the first-run page) unless `--demo` or `--data` says otherwise,
//!   and `--then` runs named steps before it is taken: `start` (Train's key), `back-app`, `wait:N`
//!   (the clock moves N seconds), `all` (log every set of every lift), and the workout page's own
//!   (`workout::script`): `lift`, `tick`, `fit`, `log`, `edit`, `rpe`, `upnext`, `restctl`, `skip`,
//!   `next`, `top`, `back`, `finish`, `nosnack`, `endrest`, `effort:N`, `note`, `sessnote`, `swap`,
//!   `swap-week`, `hold`, `ramp`, `add`, `chart` (the strip's sheet), `video` (the link is printed,
//!   never opened), `swap-week-first` (the lift swapped for every week, for "Back to"); `all-rated`
//!   (as `all`, the effort row answered on every lift but the first), `build` (the first run's key),
//!   `feed` (the notifications feed behind Train's bell), `pick:PATH` (the file picker answered
//!   with the backup ZIP at PATH: the first run's import, or Settings' after its confirm); typing: `field:ID` (`w`, `r`, `edit:w`, `edit:r`, `note`,
//!   `session-note`, `search`, `ramp`) gives a field the keyboard, empty, `keys:TEXT` types into it
//!   and `enter` presses Enter; `scroll:N` scrolls N units.
//! - `--data DIR`: the folder `avex.db` lives in (default `$XDG_DATA_HOME/avex-rs`, else
//!   `~/.local/share/avex-rs`).
//! - `--demo [SEED]`: a throwaway store in memory, seeded by `seed::demo` (default seed 48);
//!   `--demo coach` and `--demo gear` seed `seed::coach_demo` (the coach's weekly passes run, its
//!   changes on watch, held and put back; `gear` adds a standing gear advice). The coach's steps:
//!   `coach`, `record`, `readings` (its page and lenses), `gear`, `checkin`, `slider:I=V`,
//!   `tap:NAME` for any named control (`undo:ID`, `put-back`, `bought`, `not-now`, `unwell`, ...).
//!   `--demo coach` does cardio too (stage 5); `--demo cardio-zero` is the same with none. Cardio's
//!   steps: `tab:NAME` (a tab), `cardio-log` (the sheet, against today's plan when there is one),
//!   `cardio-open:N` (the Nth session logged this week, newest first, on its page), and `tap:` on
//!   its controls (`cardio-lens:progress`, `log-cardio`, `plan:WEEKDAY`, `c-type:more`,
//!   `c-type:swim`, `c-min:45`, `c-details`, `c-save`, `c-delete`, `cardio-kind`, `kind:CODE`).
//!   `--demo academy` is the coach's demo with the Academy part read (nine lessons, the course at
//!   three of seven) and `--demo academy-zero` a fresh one (a week of history, no lesson read, no
//!   coach change yet). The Academy's steps: `academy` (the tab), `lesson:ID` (a lesson open, a
//!   retired id too), `tap:NAME` on its controls (`featured`, a row's `lesson:ID`,
//!   `next`, `previous`, `figure-slider:N`, `lesson:ID` on the Coach page, `lesson:buy-heavier` on
//!   the Gear page), and `scroll:N`.
//! - `--demo watch` (stage 9): `--demo profile` with five weeks of Health Connect readings brought
//!   in through the same path the phone's are. `--sync STATE` (shots only) draws Settings' "Your server"
//!   section in that state with no network at all. `--health off|none|granted` (shots only) pretends
//!   the phone's Health Connect: not on this phone, not allowed, every read allowed; without it the
//!   shot is the desktop, which has none.
//! - `--today YYYY-MM-DD`: pin today (in UTC), so shots are the same every day.
//! - `--import PATH`: the Kotlin backup, its ZIP or the ZIP unzipped (`database.db`, and
//!   `settings.preferences_pb`, `progress_photos/` or a bare `index.json`, and `avatar.jpg` when
//!   there) brought into `--data`'s store by `backup::run` before the window or the shot, the photos
//!   and the avatar copied beside it. It replaces what the store held.
//!
//! Keys in the window: Escape goes back (and quits from Train); a field that has the keyboard takes
//! what is typed, Backspace, and Enter (Next, Done, or a new line in a note).

use std::sync::Arc;

use winit::application::ApplicationHandler;
use winit::dpi::LogicalSize;
use winit::event::{ElementState, MouseButton, MouseScrollDelta, TouchPhase, WindowEvent};
use winit::event_loop::{ActiveEventLoop, ControlFlow, EventLoop, EventLoopProxy};
use winit::keyboard::{Key, NamedKey};
use winit::window::{Window, WindowId};

use std::path::{Path, PathBuf};

use relay_gym::avex::{Avex, ImportOptions};

use crate::app::{App, Clock, Host, Next, Tab};
use crate::clock::now_ns;
use crate::gfx::{Gfx, Screen};
use crate::store::{Link, Source};
use crate::ui::{Phase, Touch};

/// The phone a shot pretends to be, in units.
pub const SHOT_W: f32 = 390.0;
pub const SHOT_H: f32 = 868.0;

/// The desktop's host. `live` only in the real window: a shot hands no link to another program.
struct DesktopHost {
    live: bool,
    /// `--health`: the Health Connect a shot pretends (`None`: the desktop's, none).
    health: Option<String>,
}

impl Host for DesktopHost {
    fn log(&self, text: &str) {
        eprintln!("avex-rs: {text}");
    }

    fn health(&self) -> Option<String> {
        self.health.clone()
    }

    fn open_link(&self, url: &str) {
        if !self.live {
            eprintln!("avex-rs: a link, not opened in a shot: {url}");
            return;
        }
        // The desktop's own opener; nothing waits for it.
        let spawned = std::process::Command::new("xdg-open")
            .arg(url)
            .stdin(std::process::Stdio::null())
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::null())
            .spawn();
        if let Err(e) = spawned {
            eprintln!("avex-rs: {url} was not opened: {e}");
        }
    }
}

fn arg(args: &[String], name: &str) -> Option<String> {
    args.iter()
        .position(|a| a == name)
        .and_then(|i| args.get(i + 1))
        .cloned()
}

/// `--data`, or the platform's data folder for an app named avex-rs.
fn data_dir(args: &[String]) -> PathBuf {
    arg(args, "--data").map(PathBuf::from).unwrap_or_else(|| {
        let base = std::env::var_os("XDG_DATA_HOME")
            .map(PathBuf::from)
            .filter(|p| p.is_absolute())
            .or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".local/share")))
            .unwrap_or_else(|| PathBuf::from("."));
        base.join("avex-rs")
    })
}

fn clock(args: &[String]) -> Result<Clock, String> {
    match arg(args, "--today") {
        Some(s) => s
            .parse::<jiff::civil::Date>()
            .map(Clock::pinned)
            .map_err(|e| format!("--today {s}: {e}")),
        None => Ok(Clock::system()),
    }
}

/// Where the store comes from. A shot never opens the real store unless `--data` names one.
fn source(args: &[String], shot: bool) -> Result<Source, String> {
    if let Some(i) = args.iter().position(|a| a == "--demo") {
        // `--demo coach` and `--demo gear`: the coach lived in (`seed::coach_demo`), without and
        // with a standing gear advice.
        let seed = match args.get(i + 1).filter(|s| !s.starts_with("--")).map(String::as_str) {
            Some("coach") => return Ok(Source::CoachDemo(48, 0)),
            Some("gear") => return Ok(Source::CoachDemo(48, 1)),
            Some("deload") => return Ok(Source::CoachDemo(48, 2)),
            Some("new") => return Ok(Source::CoachDemo(48, 3)),
            Some("cardio-zero") => return Ok(Source::CoachDemo(48, 4)),
            Some("academy") => return Ok(Source::CoachDemo(48, 5)),
            Some("academy-zero") => return Ok(Source::CoachDemo(48, 6)),
            Some("profile") => return Ok(Source::CoachDemo(48, 7)),
            Some("profile-zero") => return Ok(Source::CoachDemo(48, 8)),
            Some("watch") => return Ok(Source::CoachDemo(48, 9)),
            Some(s) => s.parse().map_err(|_| format!("--demo {s}: not a number, coach or gear"))?,
            None => 48,
        };
        return Ok(Source::Demo(seed));
    }
    if shot && arg(args, "--data").is_none() {
        return Ok(Source::Memory);
    }
    Ok(Source::Dir(data_dir(args)))
}

/// `--import PATH`: the Kotlin backup (its ZIP, or the ZIP unzipped into a folder) into the store,
/// before anything is drawn, by the phone's own path (`backup::run`): unpacked into
/// `<data>/avex-import` (deleted after), the photos and the avatar copied into the data folder. The
/// ZIP itself is left where it is.
fn import(args: &[String], dir: &Path, clock: &Clock) -> Result<(), String> {
    let Some(from) = arg(args, "--import").map(PathBuf::from) else {
        return Ok(());
    };
    let picked = if from.is_dir() {
        crate::backup::Picked::Folder(from.clone())
    } else {
        crate::backup::Picked::Zip {
            path: from.clone(),
            delete: false,
        }
    };
    std::fs::create_dir_all(dir).map_err(|e| format!("{}: {e}", dir.display()))?;
    let path = dir.join("avex.db");
    let mut a = Avex::open(&path).map_err(|e| format!("{}: {e}", path.display()))?;
    let done = crate::backup::run(
        &mut a,
        &picked,
        &dir.join("avex-import"),
        Some(dir),
        &ImportOptions {
            now: clock.when(0).now,
            ..Default::default()
        },
        &mut |s| println!("{}", s.words()),
    )
    .map_err(|e| format!("import from {}: {e}", from.display()))?;
    print!("{}", done.report);
    // As the app's own import does: a backup with no weekdays takes its week from the history.
    let when = clock.when(0);
    if let Some(w) = crate::backup::week_from_history(&mut a, &when.tz, when.now)? {
        println!("{}", crate::backup::week_line(&w));
    }
    println!(
        "{} photos copied{} into {}",
        done.photos,
        if done.avatar { ", and the avatar" } else { "" },
        dir.display()
    );
    Ok(())
}

const USAGE: &str = "avex-rs [--data <dir>] [--demo [seed]] [--today YYYY-MM-DD] [--import <backup.zip or its folder>]
        [--shot <out.png> [--tab train|cardio|academy|profile] [--scale n] [--then start,lift,log,wait:36,...]]

With no --shot it opens the window. --help prints this.";

/// Every flag this entry knows, and whether a value follows it. Anything else is refused: a
/// mistyped flag used to fall through to the window, which opened on the desktop of whoever ran it
/// and created the real store in the data folder (2026-12-01).
const FLAGS: &[(&str, bool)] = &[
    ("--data", true),
    ("--demo", false),
    ("--today", true),
    ("--import", true),
    ("--shot", true),
    ("--tab", true),
    ("--scale", true),
    ("--then", true),
    ("--health", true),
    ("--sync", true),
    ("--insets", true),
    ("--motion", true),
];

/// `Ok(true)` when help was asked for. `--demo` may be followed by its seed, a bare number.
fn check_args(args: &[String]) -> Result<bool, String> {
    let mut i = 0;
    while i < args.len() {
        let a = args[i].as_str();
        if a == "--help" || a == "-h" {
            return Ok(true);
        }
        let Some((_, takes)) = FLAGS.iter().find(|(name, _)| *name == a) else {
            return Err(format!("unknown argument: {a}\n\n{USAGE}"));
        };
        if *takes {
            if args.get(i + 1).is_none_or(|v| v.starts_with("--")) {
                return Err(format!("{a} needs a value\n\n{USAGE}"));
            }
            i += 1;
        } else if a == "--demo" && args.get(i + 1).is_some_and(|v| v.parse::<i64>().is_ok() || matches!(v.as_str(), "coach" | "gear" | "deload" | "new" | "cardio-zero" | "academy" | "academy-zero" | "profile" | "profile-zero" | "watch")) {
            i += 1;
        }
        i += 1;
    }
    Ok(false)
}

pub fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match check_args(&args) {
        Ok(true) => {
            println!("{USAGE}");
            return;
        }
        Ok(false) => {}
        Err(e) => {
            eprintln!("{e}");
            std::process::exit(2);
        }
    }
    let setup = || -> Result<(Clock, Source), String> {
        let clock = clock(&args)?;
        let shot = arg(&args, "--shot").is_some();
        let source = source(&args, shot)?;
        if args.iter().any(|a| a == "--import") {
            let Source::Dir(dir) = &source else {
                return Err(
                    "--import needs the real store: leave out --demo, or give --data".into(),
                );
            };
            if shot && arg(&args, "--data").is_none() {
                return Err("--import with --shot needs --data".into());
            }
            import(&args, dir, &clock)?;
        }
        Ok((clock, source))
    };
    let (clock, source) = match setup() {
        Ok(x) => x,
        Err(e) => {
            eprintln!("{e}");
            std::process::exit(1);
        }
    };
    if let Some(out) = arg(&args, "--shot") {
        if let Err(e) = shot(&args, &out, clock, source) {
            eprintln!("{e}");
            std::process::exit(1);
        }
        return;
    }
    let event_loop = EventLoop::<()>::with_user_event()
        .build()
        .expect("an event loop");
    let proxy: EventLoopProxy<()> = event_loop.create_proxy();
    crate::wake::set(Box::new(move || {
        let _ = proxy.send_event(());
    }));
    let mut window = Windowed {
        clock,
        source,
        app: None,
        gfx: None,
        window: None,
        next: Next::Now,
        cursor: (0.0, 0.0),
        mouse_down: false,
    };
    event_loop.run_app(&mut window).expect("the event loop ran");
}

/// Draw a few frames and let the GPU finish each, as Leaf and Relay Code do: without the waits,
/// queued work piles up (Leaf ran out of memory taking shots so, 2026-11-22).
fn settle(app: &mut App, gfx: &Gfx, clock: &mut u64, tick: u64) {
    for _ in 0..3 {
        *clock += tick;
        app.frame(*clock);
        gfx.upload_glyphs(&mut app.canvas.uploads);
        app.canvas.set_images_size(gfx.images_size());
        gfx.upload_images(&mut app.canvas.image_uploads);
        gfx.flush();
    }
}

/// The "Your server" section in a state, for `--shot --sync STATE`.
fn pretend_sync(app: &mut App, state: &str) -> Result<(), String> {
    use relay_gym::sync_wire::Holds;
    let now = app.now_ms();
    let creds = || Some(crate::sync_net::Creds { host: "Cloud".into(), routes: vec![], device: "demo".into(), token: String::new(), paired_at: now });
    let day = 86_400_000;
    match state {
        "off" => {}
        "waiting" => app.sync.pretend_waiting("7F3A", now + 600_000),
        "connected" => app.sync.pretend(creds(), None, Some(now - 180_000), None, false),
        "question" => {
            let q = crate::sync_store::Question {
                kind: crate::sync_store::Asked::BothHold,
                phone: Holds { sessions: 412, cardio: 30, last_at: Some(now - day) },
                server: Holds { sessions: 380, cardio: 25, last_at: Some(now - 60 * day) },
            };
            app.sync.pretend(creds(), Some(q), None, None, false);
        }
        "unreachable" => app.sync.pretend(creds(), None, Some(now - 2 * 3_600_000), Some((crate::sync_net::code::UNREACHABLE, "Your server could not be reached")), false),
        "after-workout" => app.sync.pretend(creds(), None, Some(now - 600_000), None, true),
        s => return Err(format!("--sync {s}: off, waiting, connected, question, unreachable or after-workout")),
    }
    Ok(())
}

/// One frame of a tab, drawn with no window.
fn shot(args: &[String], out: &str, clock: Clock, source: Source) -> Result<(), String> {
    let scale: f32 = arg(args, "--scale")
        .map(|s| s.parse().map_err(|_| format!("--scale {s}: not a number")))
        .transpose()?
        .unwrap_or(2.0);
    if !(0.5..=6.0).contains(&scale) {
        return Err(format!("--scale {scale}: between 0.5 and 6"));
    }
    let name = arg(args, "--tab").unwrap_or_else(|| "train".into());
    let tab = Tab::parse(&name)
        .ok_or_else(|| format!("unknown tab: {name} (train, cardio, academy, profile)"))?;
    let (w, h) = (
        (SHOT_W * scale).round() as u32,
        (SHOT_H * scale).round() as u32,
    );
    let mut gfx = Gfx::headless()?;
    let when = clock;
    let mut clock = 1_000_000_000u64;
    // `--sync off|waiting|connected|question|unreachable|after-workout`: the Settings section in
    // that state, pretended with no network at all (sync started on a network that refuses all).
    let sync_shot = arg(args, "--sync");
    let mut app = App::with_sync(
        Arc::new(DesktopHost {
            live: false,
            health: match arg(args, "--health").as_deref() {
                Some("off") => Some(String::new()),
                Some("none") => Some("ok".into()),
                Some("granted") => Some("ok,sleep,resting_hr,hrv,steps,weight,exercise".into()),
                Some(h) => return Err(format!("--health {h}: off, none or granted")),
                None => None,
            },
        }),
        clock,
        Link::spawn(source),
        when,
        sync_shot.as_ref().map(|_| crate::app::SyncStart {
            dir: None,
            net: crate::sync_net::Net { dial: Arc::new(crate::sync_net::Offline), http: Arc::new(crate::sync_net::Offline) },
        }),
    );
    // `--insets TOP,BOTTOM` (units): a phone's status bar and gesture bar, so a shot shows what
    // scrolls under them.
    let (it, ib) = arg(args, "--insets")
        .and_then(|v| v.split_once(',').map(|(a, b)| (a.trim().parse::<f32>().ok(), b.trim().parse::<f32>().ok())))
        .map_or((0.0, 0.0), |(a, b)| (a.unwrap_or(0.0), b.unwrap_or(0.0)));
    app.resize(w as f32, h as f32, it * scale, ib * scale);
    app.tab = tab;
    if let Some(state) = sync_shot.as_deref() {
        pretend_sync(&mut app, state)?;
    }
    let wait = std::time::Duration::from_secs(30);
    if !app.settle_store(wait) {
        return Err("the store did not answer in 30 s".into());
    }
    // A first frame, so a tab that reads on demand (Profile) asks and is answered before the steps.
    crate::clock::pin(clock);
    app.frame(clock);
    if !app.settle_store(wait) {
        return Err("the store did not answer in 30 s".into());
    }
    clock += 16_666_666;
    crate::clock::pin(clock);
    app.frame(clock);
    // `--motion MS`: the shot is taken MS after the last step's frame with motion running (it is
    // off under a shot's pinned clock otherwise), to look at something on its way in. What came
    // in before the steps is given a second to land first.
    let motion: Option<u64> = match arg(args, "--motion") {
        Some(v) => Some(v.parse().map_err(|_| format!("--motion {v}: milliseconds"))?),
        None => None,
    };
    if motion.is_some() {
        app.motion_shot = true;
        for _ in 0..2 {
            clock += 1_000_000_000;
            crate::clock::pin(clock);
            app.frame(clock);
        }
    }
    // Each step, then a frame, so the page has laid out (and picked its lift) before the next.
    for step in arg(args, "--then").iter().flat_map(|s| s.split(',')) {
        crate::clock::pin(clock);
        match step {
            "start" | "key" => {
                let k = app
                    .train_key()
                    .ok_or("--then start: Train is not showing")?;
                app.key(k);
            }
            "back-app" => {
                app.back();
            }
            // The first run's key with the weekdays it offers.
            "build" => app.send(crate::store::Cmd::Build {
                days: app.setup.days,
                seed: 1,
            }),
            // Train's bell: the notifications feed.
            "feed" => app.open_feed(),
            // `tab:NAME`: that tab's page, from any page (the tab bar has no named controls).
            s if s.starts_with("tab:") => {
                while app.back() {}
                app.tab = Tab::parse(&s[4..]).ok_or_else(|| format!("--then {s}: unknown tab"))?;
            }
            // `pick:PATH`: the file picker's answer, as the shell hands it over: a copy of the
            // ZIP at PATH (the app deletes what it is given), then the import, read to its end.
            s if s.starts_with("pick:") => {
                let from = PathBuf::from(&s[5..]);
                let copy = std::env::temp_dir().join(format!("avex-rs-picked-{}.zip", std::process::id()));
                std::fs::copy(&from, &copy).map_err(|e| format!("--then {s}: {e}"))?;
                app.picked(Some(copy), None);
                if !app.settle_store(wait) {
                    return Err("the store did not answer in 30 s".into());
                }
            }
            // Settings' Appearance page.
            "appearance" => {
                app.open_settings();
                app.open_appearance();
            }
            "all" | "all-rated" => {
                // Log every set of every lift, two and a half minutes apart; with `all-rated`, the
                // effort row answered "2" on every lift but the first.
                let mut lift = 0;
                for _ in 0..200 {
                    match app.progress() {
                        None => break,
                        Some((done, all)) => {
                            if done && step == "all-rated" && lift > 0 {
                                app.script("effort:2")?;
                                if !app.settle_store(wait) {
                                    return Err("the store did not answer in 30 s".into());
                                }
                            }
                            if all {
                                break;
                            }
                            if done {
                                lift += 1;
                                app.script("next")?
                            } else {
                                app.script("log")?
                            }
                        }
                    }
                    if !app.settle_store(wait) {
                        return Err("the store did not answer in 30 s".into());
                    }
                    clock += 150_000_000_000;
                    app.advance(150_000_000_000);
                    app.frame(clock);
                }
                app.script("nosnack")?;
            }
            // `scroll-to:NAME`: the page scrolled so the named control's top sits 24 units down.
            s if s.starts_with("scroll-to:") => {
                let name = &s[10..];
                if app.reveal(name) {
                    let _ = app.frame(crate::clock::now_ns());
                }
                let r = app.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1).ok_or(format!("--then {s}: not on screen"))?;
                app.wheel((r[1] - 24.0) * scale);
            }
            s if s.starts_with("scroll:") => {
                let units: f32 = s[7..].parse().map_err(|_| format!("--then {s}: units"))?;
                app.wheel(units * scale);
            }
            s if s.starts_with("keys:") => {
                // One frame a character, as a person types ("20x" moves to the reps on its own).
                for ch in s[5..].chars() {
                    app.type_text(&ch.to_string());
                    clock += 16_666_666;
                    crate::clock::pin(clock);
                    app.frame(clock);
                }
            }
            s if s.starts_with("wait:") => {
                let secs: u64 = s[5..].parse().map_err(|_| format!("--then {s}: seconds"))?;
                clock += secs * 1_000_000_000;
                app.advance(secs * 1_000_000_000);
            }
            other => app.script(other)?,
        }
        if !app.settle_store(wait) {
            return Err("the store did not answer in 30 s".into());
        }
        clock += 16_666_666;
        crate::clock::pin(clock);
        app.frame(clock);
    }
    // With `--motion`, every frame from here is the one moment asked for.
    let tick = if let Some(ms) = motion {
        // The frame after the step is the first to draw what it changed: MS counts from there.
        if !app.settle_store(wait) {
            return Err("the store did not answer in 30 s".into());
        }
        clock += 16_666_666;
        crate::clock::pin(clock);
        app.frame(clock);
        clock += ms * 1_000_000;
        0
    } else {
        16_666_666
    };
    // Profile's reads asked by the last frame, and the photos it asked to decode.
    for _ in 0..200 {
        if !app.settle_store(wait) {
            return Err("the store did not answer in 30 s".into());
        }
        clock += tick;
        crate::clock::pin(clock);
        app.frame(clock);
        if !app.photos.busy() && app.store.pending() == 0 {
            break;
        }
        std::thread::sleep(std::time::Duration::from_millis(20));
    }
    settle(&mut app, &gfx, &mut clock, tick);
    clock += tick;
    app.frame(clock);
    gfx.upload_glyphs(&mut app.canvas.uploads);
    app.canvas.set_images_size(gfx.images_size());
    gfx.upload_images(&mut app.canvas.image_uploads);
    let pixels = gfx.render_to_pixels(
        w,
        h,
        &app.canvas.globals,
        app.clear_colour(),
        &app.canvas.insts,
        &app.canvas.batches,
    );
    gfx.flush();
    let file = std::fs::File::create(out).map_err(|e| format!("{out}: {e}"))?;
    let mut encoder = png::Encoder::new(std::io::BufWriter::new(file), w, h);
    encoder.set_color(png::ColorType::Rgba);
    encoder.set_depth(png::BitDepth::Eight);
    let mut writer = encoder.write_header().map_err(|e| e.to_string())?;
    writer
        .write_image_data(&pixels)
        .map_err(|e| e.to_string())?;
    println!(
        "{out}: {name}, {w}x{h}, {} shapes in {} batches, adapter {}",
        app.canvas.insts.len(),
        app.canvas.batches.len(),
        gfx.adapter_name()
    );
    Ok(())
}

struct Windowed {
    clock: Clock,
    source: Source,
    app: Option<App>,
    gfx: Option<(Gfx, Screen<'static>)>,
    window: Option<Arc<Window>>,
    next: Next,
    cursor: (f32, f32),
    mouse_down: bool,
}

impl Windowed {
    fn redraw(&self) {
        if let Some(w) = &self.window {
            w.request_redraw();
        }
    }
}

impl ApplicationHandler<()> for Windowed {
    fn resumed(&mut self, event_loop: &ActiveEventLoop) {
        if self.window.is_some() {
            return;
        }
        let attributes = Window::default_attributes()
            .with_title("Avex RS")
            .with_inner_size(LogicalSize::new(SHOT_W as f64, SHOT_H as f64));
        let window = Arc::new(event_loop.create_window(attributes).expect("a window"));
        let size = window.inner_size();
        let (gfx, screen) =
            Gfx::with_surface(window.clone(), size.width, size.height).expect("graphics");
        // The real window syncs with the owner's server once connected from Settings (never by
        // itself); its key is kept beside the store. Never with a demo store.
        let sync = match &self.source {
            Source::Dir(dir) => Some(crate::app::SyncStart { dir: Some(dir.clone()), net: crate::sync_net::Net::real() }),
            _ => None,
        };
        let mut app = App::with_sync(
            Arc::new(DesktopHost { live: true, health: None }),
            now_ns(),
            Link::spawn(self.source.clone()),
            self.clock.clone(),
            sync,
        );
        app.resize(size.width as f32, size.height as f32, 0.0, 0.0);
        self.app = Some(app);
        self.gfx = Some((gfx, screen));
        self.window = Some(window);
    }

    /// A worker finished something: draw it.
    fn user_event(&mut self, _event_loop: &ActiveEventLoop, _event: ()) {
        self.next = Next::Now;
        self.redraw();
    }

    fn window_event(&mut self, event_loop: &ActiveEventLoop, _id: WindowId, event: WindowEvent) {
        let Some(app) = &mut self.app else { return };
        match event {
            WindowEvent::CloseRequested => event_loop.exit(),
            WindowEvent::Resized(size) => {
                if let Some((gfx, screen)) = &mut self.gfx {
                    screen.resize(gfx, size.width, size.height);
                }
                app.resize(size.width as f32, size.height as f32, 0.0, 0.0);
            }
            WindowEvent::CursorMoved { position, .. } => {
                self.cursor = (position.x as f32, position.y as f32);
                if !self.mouse_down {
                    // Hovering draws nothing.
                    return;
                }
                app.touch(Touch {
                    id: 1,
                    phase: Phase::Move,
                    x: self.cursor.0,
                    y: self.cursor.1,
                    t_ns: now_ns(),
                });
            }
            WindowEvent::MouseInput {
                state,
                button: MouseButton::Left,
                ..
            } => {
                self.mouse_down = state == ElementState::Pressed;
                let phase = if self.mouse_down {
                    Phase::Down
                } else {
                    Phase::Up
                };
                app.touch(Touch {
                    id: 1,
                    phase,
                    x: self.cursor.0,
                    y: self.cursor.1,
                    t_ns: now_ns(),
                });
            }
            WindowEvent::MouseWheel { delta, .. } => {
                let dy = match delta {
                    MouseScrollDelta::LineDelta(_, y) => y * 60.0,
                    MouseScrollDelta::PixelDelta(p) => p.y as f32,
                };
                app.wheel(-dy);
            }
            WindowEvent::Touch(t) => {
                let phase = match t.phase {
                    TouchPhase::Started => Phase::Down,
                    TouchPhase::Moved => Phase::Move,
                    TouchPhase::Ended => Phase::Up,
                    TouchPhase::Cancelled => Phase::Cancel,
                };
                app.touch(Touch {
                    id: 10 + t.id,
                    phase,
                    x: t.location.x as f32,
                    y: t.location.y as f32,
                    t_ns: now_ns(),
                });
            }
            // The physical keyboard types into the field that has the keyboard: Enter is its Next or
            // Done (a new line in a note), Backspace deletes, Escape goes back (typing ends first).
            WindowEvent::KeyboardInput { event, .. } if event.state == ElementState::Pressed => {
                match &event.logical_key {
                    Key::Named(NamedKey::Escape) => {
                        if !app.back() {
                            event_loop.exit();
                        }
                    }
                    Key::Named(NamedKey::Enter) => app.enter(),
                    Key::Named(NamedKey::Backspace) => app.backspace(),
                    Key::Named(NamedKey::Space) => app.type_text(" "),
                    Key::Named(NamedKey::ArrowLeft) => app.arrow(-1, 0),
                    Key::Named(NamedKey::ArrowRight) => app.arrow(1, 0),
                    Key::Named(NamedKey::ArrowUp) => app.arrow(0, -1),
                    Key::Named(NamedKey::ArrowDown) => app.arrow(0, 1),
                    _ => {
                        if let Some(text) = &event.text {
                            app.type_text(text);
                        }
                    }
                }
            }
            WindowEvent::RedrawRequested => {
                let Some((gfx, screen)) = &mut self.gfx else {
                    return;
                };
                self.next = app.frame(now_ns());
                gfx.upload_glyphs(&mut app.canvas.uploads);
                app.canvas.set_images_size(gfx.images_size());
                gfx.upload_images(&mut app.canvas.image_uploads);
                let (globals, clear) = (app.canvas.globals, app.clear_colour());
                if !screen.frame(gfx, &globals, clear, &app.canvas.insts, &app.canvas.batches) {
                    self.next = Next::At(now_ns() + 16_000_000);
                }
                return;
            }
            _ => return,
        }
        self.next = Next::Now;
        self.redraw();
    }

    fn about_to_wait(&mut self, event_loop: &ActiveEventLoop) {
        match self.next {
            Next::Now => {
                event_loop.set_control_flow(ControlFlow::Poll);
                self.redraw();
            }
            Next::OnInput => event_loop.set_control_flow(ControlFlow::Wait),
            Next::At(at) => {
                let now = now_ns();
                if at <= now {
                    self.redraw();
                    event_loop.set_control_flow(ControlFlow::Poll);
                } else {
                    let wait = std::time::Duration::from_nanos(at - now);
                    event_loop
                        .set_control_flow(ControlFlow::WaitUntil(std::time::Instant::now() + wait));
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn args(s: &str) -> Vec<String> {
        s.split_whitespace().map(String::from).collect()
    }

    #[test]
    fn an_unknown_argument_never_reaches_the_window() {
        assert!(
            check_args(&args("--hlep"))
                .unwrap_err()
                .starts_with("unknown argument: --hlep")
        );
        assert!(check_args(&args("--shot out.png --tabb train")).is_err());
        assert!(check_args(&args("stray")).is_err());
    }

    #[test]
    fn help_is_asked_for_not_guessed() {
        assert_eq!(check_args(&args("--help")), Ok(true));
        assert_eq!(check_args(&args("--shot out.png -h")), Ok(true));
        assert_eq!(check_args(&args("")), Ok(false));
    }

    #[test]
    fn known_flags_take_their_values() {
        assert_eq!(
            check_args(&args(
                "--shot out.png --demo --today 2026-12-01 --then start,back"
            )),
            Ok(false)
        );
        assert_eq!(
            check_args(&args("--demo 7 --shot out.png --scale 3 --tab train")),
            Ok(false)
        );
        assert!(
            check_args(&args("--shot"))
                .unwrap_err()
                .starts_with("--shot needs a value")
        );
        assert!(
            check_args(&args("--data --demo"))
                .unwrap_err()
                .starts_with("--data needs a value")
        );
    }
}
