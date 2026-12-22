//! `sound.*` (BUS.md §10.26, docs/SOUND.md): batches made by a stand-in for ElevenLabs that answers
//! with real sound, the check that picks among them, the day's credits, and where a take may go.

mod common;

use common::{call, call_as, code, committed_repo, engine_with_project, ok, ok_as};
use relay_bus::error::BusError;
use relay_bus::Actor;
use relay_core::engine::Engine;
use relay_core::video::eleven::{Answer, Body, Call};
use serde_json::{json, Value};
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};

const KEY: &str = "sk_never_seen_again";

/// A second of sound as a 48 kHz WAV: a moan at 300 Hz, or air, as `air` says.
fn wav(air: bool) -> Vec<u8> {
    let mut s = 0x9e37_79b9u32;
    let mut data = Vec::new();
    for i in 0..48_000 {
        let t = i as f64 / 48_000.0;
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        let noise = s as f64 / u32::MAX as f64 * 2.0 - 1.0;
        let hum: f64 = (1..8).map(|k| (2.0 * std::f64::consts::PI * 300.0 * k as f64 * t).sin() / k as f64).sum();
        let v = if air { noise * 0.4 } else { hum * 0.25 } * (std::f64::consts::PI * t).sin();
        data.extend_from_slice(&((v * 32_000.0) as i16).to_le_bytes());
    }
    let mut out = b"RIFF".to_vec();
    out.extend_from_slice(&(36 + data.len() as u32).to_le_bytes());
    out.extend_from_slice(b"WAVEfmt \x10\0\0\0\x01\0\x01\0");
    out.extend_from_slice(&48_000u32.to_le_bytes());
    out.extend_from_slice(&96_000u32.to_le_bytes());
    out.extend_from_slice(b"\x02\0\x10\0data");
    out.extend_from_slice(&(data.len() as u32).to_le_bytes());
    out.extend_from_slice(&data);
    out
}

struct Stage {
    e: Arc<Engine>,
    root: tempfile::TempDir,
    repo: PathBuf,
    /// Every paid request, in order.
    paid: Arc<Mutex<Vec<Call>>>,
}

fn no(status: u16, words: &str) -> Answer {
    Answer { status, body: json!({"detail": {"message": words}}).to_string().into_bytes(), credits: None }
}

/// An engine with a project and a saved key; `answer` gives the nth paid request its answer.
fn stage(answer: impl Fn(usize, &Call) -> Answer + Send + Sync + 'static) -> Stage {
    let root = tempfile::tempdir().unwrap();
    let ws = root.path().join("ws");
    let repo = ws.join("game");
    committed_repo(&repo, &[("README.md", "# game\n"), ("Content/Old.wav", "committed")]);
    let e = engine_with_project(root.path(), &ws, &repo);
    let paid = answering(&e, answer);
    ok(&e, "video.elevenlabs.key_set", json!({"key": KEY}));
    Stage { e, root, repo, paid }
}

fn answering(e: &Engine, answer: impl Fn(usize, &Call) -> Answer + Send + Sync + 'static) -> Arc<Mutex<Vec<Call>>> {
    let (paid, count): (Arc<Mutex<Vec<Call>>>, _) = (Arc::default(), AtomicUsize::new(0));
    let seen = paid.clone();
    e.video.use_elevenlabs(Arc::new(move |call: &Call| match (call.method, call.path.as_str()) {
        ("GET", "/v1/user/subscription") => Answer { status: 200, body: json!({"tier": "creator", "character_count": 1000, "character_limit": 11_000}).to_string().into_bytes(), credits: None },
        ("GET", _) => Answer { status: 200, body: json!({"voices": [{"voice_id": "v1", "name": "Chris"}]}).to_string().into_bytes(), credits: None },
        _ => {
            seen.lock().unwrap().push(call.clone());
            answer(count.fetch_add(1, Ordering::SeqCst), call)
        }
    }));
    paid
}

fn sound(air: bool) -> Answer {
    Answer { status: 200, body: wav(air), credits: Some(40) }
}

fn agent(e: &Engine) -> (Actor, PathBuf) {
    let made = ok(e, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}));
    (Actor::agent(made["name"].as_str().unwrap()), PathBuf::from(made["worktree"].as_str().unwrap()))
}

/// `op` refused with `code`: the refusal.
fn refused(e: &Engine, who: Actor, op: &str, payload: Value, code: &str) -> BusError {
    let why = common::refused(call_as(e, who, op, payload));
    assert_eq!(why.code, code, "{why:?}");
    why
}

fn has_ffmpeg() -> bool {
    let has = which::which("ffmpeg").is_ok();
    if !has {
        eprintln!("no ffmpeg: skipped");
    }
    has
}

fn breath(takes: u32) -> Value {
    json!({"name": "in", "prompt": "One short shaky inhale. No voice.", "seconds": 1.0, "takes": takes, "expect": "breath", "count": 1, "to": "Content/Audio/In.wav"})
}

#[test]
fn a_batch_is_made_checked_and_the_breath_among_the_moans_is_chosen() {
    if !has_ffmpeg() { return }
    // The third request is the only breath; the fourth is refused.
    let s = stage(|n, _| match n {
        2 => sound(true),
        3 => no(422, "the prompt is not allowed"),
        _ => sound(false),
    });
    let (who, worktree) = agent(&s.e);
    let plan = ok_as(&s.e, who.clone(), "sound.plan", json!({"project_id": 1, "sounds": [breath(4)]}));
    assert_eq!((plan["estimate"].as_i64(), plan["fits"].as_bool(), plan["budget"]["left"].as_i64(), plan["budget"]["a_day"].as_i64()), (Some(160), Some(true), Some(10_000), Some(1_100)), "{plan}");
    assert!(s.paid.lock().unwrap().is_empty(), "a plan pays for nothing");

    let made = ok_as(&s.e, who.clone(), "sound.make", json!({"project_id": 1, "sounds": [breath(4)]}));
    let one = &made["sounds"][0];
    assert_eq!((made["done"].as_bool(), made["spent"].as_i64(), made["spent_estimated"].as_i64()), (Some(true), Some(120), Some(0)), "{made}");
    assert_eq!(one["takes"].as_array().unwrap().len(), 3, "one failed, the rest went on");
    assert!(one["failed"][0].as_str().unwrap().contains("the prompt is not allowed"), "{one}");
    let best = &one["takes"][0];
    assert_eq!((best["id"].as_str(), best["check"]["verdict"].as_str()), (one["picked"].as_str(), Some("good")));
    assert_eq!(one["takes"][1]["check"]["verdict"], "bad");
    assert!(one["takes"][1]["check"]["wrong"][0].as_str().unwrap().contains("a moan or a voice, not a breath"));
    assert!(one["why"].as_str().unwrap().contains("The others: take "), "{one}");
    for file in [&best["path"], &best["check"]["picture"]] {
        assert!(Path::new(file.as_str().unwrap()).starts_with(s.root.path().join("store/sounds/p1/in")) && Path::new(file.as_str().unwrap()).is_file(), "{file}");
    }
    let placed = worktree.join("Content/Audio/In.wav");
    assert_eq!(one["placed"].as_str().map(Path::new), Some(placed.as_path()));
    assert_eq!(fs::read(&placed).unwrap(), fs::read(best["path"].as_str().unwrap()).unwrap());
    assert_eq!(made["budget"]["spent_today"], 120);
    // What was sent: its best format, and a model that stays.
    let sent = s.paid.lock().unwrap()[0].clone();
    let Body::Json(body) = &sent.body else { panic!() };
    assert_eq!((sent.query[0].1.as_str(), body["model_id"].as_str()), ("wav_48000", Some("eleven_text_to_sound_v3")));

    // The same words again: the three there count, one is paid for; then none is.
    assert_eq!(ok_as(&s.e, who.clone(), "sound.make", json!({"project_id": 1, "sounds": [breath(4)]}))["spent"], 40);
    let none = ok_as(&s.e, who.clone(), "sound.make", json!({"project_id": 1, "sounds": [breath(4)]}));
    assert_eq!((none["spent"].as_i64(), s.paid.lock().unwrap().len()), (Some(0), 5), "{none}");
    // Unless it is told to.
    ok_as(&s.e, who.clone(), "sound.make", json!({"project_id": 1, "again": true, "sounds": [breath(1)]}));
    assert_eq!(s.paid.lock().unwrap().len(), 6);

    let list = ok_as(&s.e, who.clone(), "sound.list", json!({"project_id": 1}));
    assert_eq!((list["sounds"][0]["takes"].as_array().unwrap().len(), list["sounds"][0]["placed"][0]["path"].as_str().map(Path::new)), (5, Some(placed.as_path())));
    // The person wants another: any take goes over what Relay put there, mixed or converted.
    let other = one["takes"][1]["id"].as_str().unwrap();
    let swapped = ok_as(&s.e, who.clone(), "sound.place", json!({"project_id": 1, "take": other, "to": "Content/Audio/In.wav"}));
    assert_eq!((swapped["replaced"].as_bool(), fs::read(&placed).unwrap() == fs::read(one["takes"][1]["path"].as_str().unwrap()).unwrap()), (Some(true), true));
    ok_as(&s.e, who, "sound.place", json!({"project_id": 1, "take": other, "to": "Content/Audio/In.ogg", "mono": true}));
    assert!(fs::read(worktree.join("Content/Audio/In.ogg")).unwrap().starts_with(b"OggS"));

    // The key is nowhere: no answer above, no audit row, no file of the takes.
    let rows = ok(&s.e, "audit.list", json!({"limit": 200})).to_string();
    assert!(rows.contains("sound.make") && !rows.contains(KEY));
    assert!(![plan, made, none, list].iter().any(|v| v.to_string().contains(KEY)));
    for entry in fs::read_dir(s.root.path().join("store/sounds/p1/in")).unwrap().flatten() {
        assert!(!String::from_utf8_lossy(&fs::read(entry.path()).unwrap()).contains(KEY));
    }
}

#[test]
fn when_none_is_a_breath_none_is_chosen() {
    if !has_ffmpeg() { return }
    let s = stage(|_, _| sound(false));
    let (who, worktree) = agent(&s.e);
    let made = ok_as(&s.e, who, "sound.make", json!({"project_id": 1, "sounds": [breath(2)]}));
    let one = &made["sounds"][0];
    assert_eq!((one.get("picked"), one.get("placed")), (None, None), "{one}");
    assert!(one["why"].as_str().unwrap().starts_with("none is what was asked for"), "{one}");
    assert!(!worktree.join("Content/Audio/In.wav").exists());
}

fn effect(name: &str, seconds: f64) -> Value {
    json!({"name": name, "prompt": format!("a {name}"), "seconds": seconds})
}

#[test]
fn agents_keep_to_the_days_credits_across_chats_and_restarts() {
    // Each says it took 40, whatever was estimated.
    let s = stage(|_, _| sound(true));
    let (one, _) = agent(&s.e);
    let (two, _) = agent(&s.e);
    // A tenth of 11,000 a month: 27 seconds of effects.
    let past = refused(&s.e, one.clone(), "sound.make", json!({"project_id": 1, "sounds": [effect("a", 28.0)]}), "sound.cap");
    assert!(past.message.contains("1,120") && past.message.contains("1,100 a day") && past.hint.as_deref().unwrap().contains("Settings"), "{past:?}");
    assert!(s.paid.lock().unwrap().is_empty(), "refused before it is sent");
    assert_eq!(code(call_as(&s.e, one.clone(), "settings.set", json!({"path": "sound.credits_a_day", "value": 1_000_000}))), "actor.allowlist", "only the person raises it");
    // The person sets it: 200 a day, five requests of a second.
    ok(&s.e, "settings.set", json!({"path": "sound.credits_a_day", "value": 200}));
    // Two chats at once, each with what would fit alone.
    let asked = |who: Actor, tag: &str| json!({"project_id": 1, "sounds": (0..4).map(|i| effect(&format!("{tag}{i}"), 1.0)).collect::<Vec<_>>()}).as_object().cloned().map(|p| (who, Value::Object(p))).unwrap();
    std::thread::scope(|scope| {
        for (who, payload) in [asked(one.clone(), "x"), asked(two.clone(), "y")] {
            let e = &s.e;
            scope.spawn(move || call_as(e, who, "sound.make", payload));
        }
    });
    assert!(s.paid.lock().unwrap().len() <= 5, "{} requests of 40 in a day of 200", s.paid.lock().unwrap().len());
    let day = ok(&s.e, "video.elevenlabs.status", json!({}));
    assert_eq!((day["a_day"].as_i64(), day["a_day_set"].as_bool()), (Some(200), Some(true)), "{day}");
    let spent = day["spent_today"].as_i64().unwrap();
    assert_eq!(spent, s.paid.lock().unwrap().len() as i64 * 40);
    // The video ops spend from the same day.
    ok(&s.e, "settings.set", json!({"path": "sound.credits_a_day", "value": spent}));
    ok(&s.e, "plugin.enable", json!({"plugin_id": "video", "project_id": 1, "enabled": true}));
    let video = ok(&s.e, "video.create", json!({"project_id": 1, "title": "T"}))["video"]["id"].clone();
    refused(&s.e, two, "video.sfx", json!({"video_id": video, "prompt": "tap", "seconds": 1.0}), "sound.cap");
    // The person is written down and not held back, and does not use up the agents' day.
    ok(&s.e, "video.sfx", json!({"video_id": video, "prompt": "tap", "seconds": 1.0}));
    assert_eq!(ok(&s.e, "video.elevenlabs.status", json!({}))["spent_today"], spent);

    // Another engine on the same store: the day goes on.
    let store = s.e.store.path().to_path_buf();
    let Stage { e, root, .. } = s;
    drop(e);
    let again = Engine::new(relay_core::Instance::Test, relay_core::Store::open(&store, false).unwrap());
    answering(&again, |_, _| sound(true));
    assert_eq!(ok(&again, "video.elevenlabs.status", json!({}))["spent_today"], spent);
    drop(root);
}

#[test]
fn a_busy_answer_is_waited_out_and_a_format_the_plan_lacks_is_left() {
    // Busy twice, then without the format asked for, then made.
    let s = stage(|n, call| match n {
        0 | 1 => no(429, "too many requests"),
        2 if call.query[0].1 == "wav_48000" => no(403, "output_format wav_48000 needs the Pro tier"),
        _ => sound(true),
    });
    let (who, _) = agent(&s.e);
    let made = ok_as(&s.e, who.clone(), "sound.make", json!({"project_id": 1, "sounds": [effect("a", 1.0)]}));
    assert_eq!((made["spent"].as_i64(), made["budget"]["spent_today"].as_i64()), (Some(40), Some(40)), "{made}");
    assert_eq!(s.paid.lock().unwrap().iter().map(|c| c.query[0].1.clone()).collect::<Vec<_>>(), ["wav_48000", "wav_48000", "wav_48000", "mp3_44100_192"]);
    // The format it does not have is not asked for again.
    ok_as(&s.e, who, "sound.make", json!({"project_id": 1, "sounds": [effect("b", 1.0)]}));
    assert_eq!(s.paid.lock().unwrap().last().unwrap().query[0].1, "mp3_44100_192");
}

#[test]
fn no_credits_stops_the_batch_and_says_so_for_each() {
    let s = stage(|_, _| no(401, "This request exceeds your quota"));
    let (who, _) = agent(&s.e);
    let made = ok_as(&s.e, who, "sound.make", json!({"project_id": 1, "sounds": (0..8).map(|i| effect(&format!("s{i}"), 1.0)).collect::<Vec<_>>()}));
    assert!(s.paid.lock().unwrap().len() <= 3, "only those on their way: {}", s.paid.lock().unwrap().len());
    assert!(made["sounds"].as_array().unwrap().iter().all(|one| one["failed"][0].as_str().unwrap().contains("quota")), "{made}");
    assert_eq!(made["budget"]["spent_today"], 0);
}

#[test]
fn a_take_goes_only_where_nothing_is_lost() {
    let s = stage(|_, _| sound(true));
    let (who, worktree) = agent(&s.e);
    fs::create_dir_all(worktree.join("Content")).unwrap();
    fs::write(worktree.join("Content/Mine.wav"), "the person's own").unwrap();
    let outside = s.root.path().join("outside");
    fs::create_dir_all(&outside).unwrap();
    std::os::unix::fs::symlink(&outside, worktree.join("Content/Link")).unwrap();
    let to = |path: &str| json!({"project_id": 1, "sounds": [{"name": "a", "prompt": "a", "seconds": 1.0, "to": path}]});
    for path in ["Content/Mine.wav", "../a.wav", "/etc/a.wav", "Content/a.txt", "Content"] {
        let refusal = common::refused(call_as(&s.e, who.clone(), "sound.make", to(path)));
        assert_eq!(refusal.code, "sound.to", "{path}: {refusal:?}");
    }
    assert_eq!(code(call_as(&s.e, who.clone(), "sound.make", to("Content/Link/a.wav"))), "file.path");
    assert!(s.paid.lock().unwrap().is_empty(), "every place is looked at before anything is paid");
    assert_eq!(fs::read_to_string(worktree.join("Content/Mine.wav")).unwrap(), "the person's own");
    // What git holds as it is can be written over; changed since, it cannot.
    let made = ok_as(&s.e, who.clone(), "sound.make", to("Content/Old.wav"));
    let id = made["sounds"][0]["takes"][0]["id"].clone();
    assert!(made["sounds"][0]["placed"].is_string(), "{made}");
    fs::write(worktree.join("Content/Old.wav"), "changed by hand").unwrap();
    refused(&s.e, who.clone(), "sound.place", json!({"project_id": 1, "take": id, "to": "Content/Old.wav"}), "sound.to");
    // An absolute path inside the checkout is that place.
    let inside = worktree.join("Content/New.wav");
    ok_as(&s.e, who.clone(), "sound.place", json!({"project_id": 1, "take": id, "to": inside}));
    assert!(inside.is_file() && !s.repo.join("Content/New.wav").exists());
    refused(&s.e, who, "sound.place", json!({"project_id": 1, "take": "a/../../x", "to": "Content/B.wav"}), "sound.not_found");
}

#[test]
fn a_check_hears_a_file_of_the_checkout_and_no_other() {
    if !has_ffmpeg() { return }
    let s = stage(|_, _| sound(true));
    let (who, worktree) = agent(&s.e);
    fs::write(worktree.join("In.wav"), wav(false)).unwrap();
    let told = ok_as(&s.e, who.clone(), "sound.check", json!({"project_id": 1, "path": "In.wav", "expect": "breath"}));
    assert_eq!((told["verdict"].as_str(), told["hums_at_hz"].as_f64().map(|h| (h - 300.0).abs() < 5.0)), (Some("bad"), Some(true)), "{told}");
    assert!(told["wrong"][0].as_str().unwrap().starts_with("this hums at about 300 Hz"));
    assert!(Path::new(told["picture"].as_str().unwrap()).is_file());
    fs::write(s.root.path().join("secret.wav"), wav(true)).unwrap();
    refused(&s.e, who.clone(), "sound.check", json!({"project_id": 1, "path": s.root.path().join("secret.wav")}), "sound.path");
    fs::write(worktree.join("notes.wav"), "no sound").unwrap();
    assert_eq!(code(call_as(&s.e, who, "sound.check", json!({"project_id": 1, "path": "notes.wav"}))), "video.media");
}

#[test]
fn without_a_key_it_asks_for_the_person_and_never_for_the_key() {
    let s = stage(|_, _| sound(true));
    ok(&s.e, "video.elevenlabs.key_remove", json!({}));
    let (who, _) = agent(&s.e);
    let none = refused(&s.e, who, "sound.make", json!({"project_id": 1, "sounds": [effect("a", 1.0)]}), "video.elevenlabs.no_key");
    assert!(none.hint.as_deref().unwrap().contains("never ask for the key itself"));
    for bad in [json!([]), json!([effect("a", 40.0)]), json!([{"name": "m", "what": "music", "prompt": "x"}]), json!([{"name": "v", "what": "voice", "prompt": "x"}]), json!([effect("a", 1.0), effect("a", 2.0)])] {
        assert_eq!(code(call(&s.e, "sound.plan", json!({"project_id": 1, "sounds": bad}))), "sound.spec", "{bad}");
    }
}
