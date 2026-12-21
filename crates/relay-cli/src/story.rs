//! `relay story`: one script that everything reads. A `.story` file holds who says what to whom, how,
//! what the hands do and what the camera sees, in plain text that a person reads too. `check` times it
//! and says what is wrong, `write` makes the files a game and its tools read, `at` says which line is
//! heard at a second of a film, and `cut` (`story_cut.rs`) makes a rough film of it before anything is
//! acted: grey figures, quick voices, the planned cuts, the right length.
//!
//! Nothing here needs an engine, a graphics card or a network.

use anyhow::{anyhow, bail, ensure, Context, Result};
use clap::Subcommand;
use md5::{Digest, Md5};
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, HashSet};
use std::path::{Path, PathBuf};

/// Without a voice a line lasts this long: 15 characters a second, and never under a second.
const CHARACTERS: f32 = 15.0;
/// The pause before a line that says none, and how long before its line a cut sits.
const GAP: f32 = 0.3;
const CUT_BEFORE: f32 = 0.2;

#[derive(Subcommand)]
pub enum StoryCommand {
    /// Time the scene and say what is wrong with it: lines, cuts, voices that no longer say the words
    Check { file: PathBuf },
    /// Make a rough film: grey figures, quick voices, the planned cuts, the right length
    Cut { file: PathBuf, #[arg(long)] out: Option<PathBuf> },
    /// Write what a game and its tools read beside the script, or into a folder: .json with everything, .csv for a Data Table
    Write { file: PathBuf, #[arg(long)] to: Option<PathBuf> },
    /// Which line and shot are at this second of the film. With --note the words stay with that line in the script
    At { file: PathBuf, seconds: f32, #[arg(long)] note: Option<String> },
}

pub fn run(command: StoryCommand) -> Result<u8> {
    match command {
        StoryCommand::Check { file } => {
            let story = Story::open(&file)?;
            print!("{}", story.table());
            let wrong = story.wrong();
            for line in &wrong { println!("! {line}"); }
            Ok(u8::from(wrong.iter().any(|w| w.starts_with("line "))))
        }
        StoryCommand::Cut { file, out } => {
            let story = Story::open(&file)?;
            let out = out.unwrap_or_else(|| file.with_extension("rough.mp4"));
            let made = crate::story_cut::film(&story, &out)?;
            println!("{} ({:.1} s, {} shots, {})", out.display(), story.seconds(), story.shots.len(), made);
            for line in story.wrong() { println!("! {line}"); }
            Ok(0)
        }
        StoryCommand::Write { file, to } => {
            let story = Story::open(&file)?;
            let stem = file.file_stem().unwrap_or_default().to_string_lossy().into_owned();
            let dir = to.unwrap_or_else(|| file.parent().unwrap_or(Path::new("")).to_path_buf());
            for (ext, text) in [("json", serde_json::to_string_pretty(&story.json())? + "\n"), ("csv", story.csv())] {
                let path = dir.join(format!("{stem}.{ext}"));
                // The same words keep the file's time, so nothing is imported or built for it.
                let same = std::fs::read_to_string(&path).is_ok_and(|old| old == text);
                if !same { std::fs::write(&path, text).with_context(|| format!("writing {}", path.display()))?; }
                println!("{}{}", path.display(), if same { " (unchanged)" } else { "" });
            }
            Ok(0)
        }
        StoryCommand::At { file, seconds, note } => {
            let story = Story::open(&file)?;
            let i = story.at(seconds);
            let shot = story.shots.iter().rev().find(|s| s.from <= seconds).or(story.shots.first());
            println!("{}{}", story.row(i), shot.map_or(String::new(), |s| format!("\nshot {}: {}", s.n, s.see)));
            if let Some(note) = note {
                let line = &story.lines[i];
                let mut text: Vec<String> = std::fs::read_to_string(&file)?.lines().map(str::to_string).collect();
                text.insert(line.ends_at, format!("  note {:.1} s in: {}", (seconds - line.start).max(0.0), note.replace(['\n', '\r'], " ").trim()));
                std::fs::write(&file, text.join("\n") + "\n")?;
                println!("noted under {}", line.id);
            }
            Ok(0)
        }
    }
}

pub type V3 = [f32; 3];

#[derive(Clone, Debug, Default)]
pub struct Person {
    pub name: String,
    pub at: V3,
    /// Degrees, as the game counts them: 0 looks along x.
    pub yaw: f32,
    pub sits: bool,
    pub tall: f32,
    pub voice: String,
}

#[derive(Clone, Debug)]
pub struct Thing { pub name: String, pub at: V3, pub size: V3 }

#[derive(Clone, Debug)]
pub struct Camera { pub at: V3, pub looks: V3, pub fov: f32 }

#[derive(Clone, Debug, Default)]
pub struct Line {
    pub id: String,
    /// Empty for a beat, in which nobody speaks.
    pub who: String,
    pub to: String,
    /// As it is heard and written on the screen; for a beat, what happens.
    pub text: String,
    /// With its [directions], for whoever records it.
    pub say: String,
    pub stress: Vec<String>,
    gap: f32,
    pub start: f32,
    pub end: f32,
    pub take: Option<PathBuf>,
    /// see, mood, hands, does, looks, sound, note, when, next: in their order.
    pub more: Vec<(String, String)>,
    row: usize,
    ends_at: usize,
}

impl Line {
    pub fn get(&self, key: &str) -> Option<&str> { self.more.iter().find(|m| m.0 == key).map(|m| m.1.as_str()) }
    pub fn is_beat(&self) -> bool { self.who.is_empty() }

    /// The second at which a word begins, by its share of the letters.
    fn word_at(&self, word: &str) -> Option<f32> {
        let lower = self.text.to_lowercase();
        let at = lower.find(&word.to_lowercase())?;
        Some(self.start + (self.end - self.start) * at as f32 / lower.len().max(1) as f32)
    }
}

#[derive(Clone, Debug)]
pub struct Shot { pub n: usize, pub from: f32, pub to: f32, pub see: String, pub line: usize }

#[derive(Default)]
pub struct Story {
    pub scene: String,
    pub why: String,
    takes: Option<PathBuf>,
    pub people: Vec<Person>,
    pub things: Vec<Thing>,
    pub cameras: BTreeMap<String, Camera>,
    pub lines: Vec<Line>,
    pub shots: Vec<Shot>,
    /// What is off with the voices, found while they were measured.
    voices: Vec<String>,
}

const KEYS: [&str; 9] = ["see", "mood", "hands", "does", "looks", "sound", "note", "when", "next"];

fn numbers(words: &str) -> Vec<f32> {
    words.split([' ', ',']).filter_map(|w| w.parse().ok()).collect()
}

impl Story {
    pub fn open(file: &Path) -> Result<Story> {
        let text = std::fs::read_to_string(file).with_context(|| format!("reading {}", file.display()))?;
        let mut story = Story::read(&text).with_context(|| file.display().to_string())?;
        story.measure(file)?;
        story.time()?;
        Ok(story)
    }

    fn read(text: &str) -> Result<Story> {
        let mut story = Story::default();
        for (n, raw) in text.lines().enumerate() {
            let row = n + 1;
            let line = raw.trim_end();
            if line.trim().is_empty() || line.trim_start().starts_with('#') { continue }
            story.row_of(line, row).with_context(|| format!("line {row}: {}", line.trim()))?;
        }
        ensure!(!story.lines.is_empty(), "no line is said and nothing happens yet: `D01 Anna > Ben: Text`, or `beat B1 2.5: what happens`");
        Ok(story)
    }

    fn row_of(&mut self, line: &str, row: usize) -> Result<()> {
        if line.starts_with([' ', '\t']) {
            let (key, value) = line.trim().split_once(' ').ok_or_else(|| anyhow!("a word and what it is: `mood Tired 0.5`"))?;
            ensure!(KEYS.contains(&key), "no word {key:?} here; there are {}", KEYS.join(", "));
            let last = self.lines.last_mut().ok_or_else(|| anyhow!("it stands under no line"))?;
            last.more.push((key.into(), value.trim().into()));
            last.ends_at = row;
            return Ok(());
        }
        if let Some(name) = line.strip_prefix("scene ") { self.scene = name.trim().into(); return Ok(()) }
        let (head, rest) = line.split_once(':').ok_or_else(|| anyhow!("a colon is missing"))?;
        let (rest, words) = (rest.trim(), head.split_whitespace().collect::<Vec<_>>());
        match words.as_slice() {
            ["why"] => self.why = rest.into(),
            ["takes"] => self.takes = Some(rest.into()),
            ["person", name] => {
                let mut p = Person { name: name.to_string(), tall: 172.0, ..Person::default() };
                for one in rest.split(',').map(str::trim).filter(|o| !o.is_empty()) {
                    let (key, value) = one.split_once(' ').unwrap_or((one, ""));
                    match (key, numbers(value).as_slice()) {
                        ("at", [x, y]) => p.at = [*x, *y, 0.0],
                        ("at", [x, y, z]) => p.at = [*x, *y, *z],
                        ("faces", [yaw]) => p.yaw = *yaw,
                        ("tall", [cm]) => p.tall = *cm,
                        ("sits", _) => p.sits = true,
                        ("stands", _) => p.sits = false,
                        ("voice", _) => p.voice = value.trim().into(),
                        _ => bail!("a person has at X Y, faces DEGREES, sits, tall CM, voice NAME; not {one:?}"),
                    }
                }
                self.people.push(p);
            }
            ["thing", name] => {
                let mut t = Thing { name: name.to_string(), at: [0.0; 3], size: [20.0; 3] };
                for one in rest.split(',').map(str::trim) {
                    let (key, value) = one.split_once(' ').unwrap_or((one, ""));
                    match (key, numbers(value).as_slice()) {
                        ("at", [x, y]) => t.at = [*x, *y, 0.0],
                        ("at", [x, y, z]) => t.at = [*x, *y, *z],
                        ("size", [x, y, z]) => t.size = [*x, *y, *z],
                        _ => bail!("a thing has at X Y [Z], size X Y Z in cm; not {one:?}"),
                    }
                }
                self.things.push(t);
            }
            ["camera", name] => {
                let (mut at, mut looks, mut fov) = (None, None, 40.0);
                for one in rest.split(',').map(str::trim) {
                    let (key, value) = one.split_once(' ').unwrap_or((one, ""));
                    match (key, numbers(value).as_slice()) {
                        ("at", [x, y, z]) => at = Some([*x, *y, *z]),
                        ("looks", [x, y, z]) => looks = Some([*x, *y, *z]),
                        ("fov", [d]) => fov = *d,
                        _ => bail!("a camera has at X Y Z, looks X Y Z, fov DEGREES; not {one:?}"),
                    }
                }
                self.cameras.insert(name.to_string(), Camera { at: at.context("at is missing")?, looks: looks.context("looks is missing")?, fov });
            }
            ["beat", id, seconds, gap @ ..] => {
                let long: f32 = seconds.parse().map_err(|_| anyhow!("a beat says how many seconds: `beat B1 2.5: what happens`"))?;
                self.lines.push(Line { id: id.to_string(), text: rest.into(), gap: read_gap(gap)?.unwrap_or(0.0), end: long, row, ends_at: row, ..Line::default() });
            }
            [id, who, tail @ ..] => {
                let (to, gap) = match tail { [">", to, gap @ ..] => (to.to_string(), gap), gap => (String::new(), gap) };
                let (text, stress) = heard(rest);
                ensure!(!text.is_empty(), "nothing is said");
                self.lines.push(Line { id: id.to_string(), who: who.to_string(), to, say: rest.replace('*', ""), text, stress, gap: read_gap(gap)?.unwrap_or(GAP), row, ends_at: row, ..Line::default() });
            }
            _ => bail!("a line is `D01 Anna > Ben: Text`; above the lines stand scene, why, takes, person, thing and camera"),
        }
        Ok(())
    }

    /// How long each voice is, and whether it still says the words. What was recorded when is kept in
    /// `<script>.takes.json`: a take that is new or was made again is taken to say what the script says now.
    fn measure(&mut self, file: &Path) -> Result<()> {
        let Some(takes) = &self.takes else { return Ok(()) };
        let near = file.parent().unwrap_or(Path::new(""));
        // Beside the script, or from a folder over it: scripts name it as seen from the project.
        let dir = file.canonicalize()?.ancestors().skip(1).map(|a| a.join(takes)).find(|d| d.is_dir()).unwrap_or_else(|| near.join(takes));
        let kept_at = file.with_extension("takes.json");
        let mut kept: BTreeMap<String, [String; 2]> = std::fs::read(&kept_at).ok().and_then(|raw| serde_json::from_slice(&raw).ok()).unwrap_or_default();
        let before = kept.clone();
        for line in self.lines.iter_mut().filter(|l| !l.is_beat()) {
            let path = dir.join(format!("{}.wav", line.id));
            let Ok(raw) = std::fs::read(&path) else { continue };
            let Some(long) = wav_seconds(&raw) else { self.voices.push(format!("{} is no wav that can be read{}", path.display(), if raw.starts_with(b"version https://git-lfs") { ": git lfs pull fetches it" } else { "" })); continue };
            let hash: String = Md5::digest(&raw).iter().map(|b| format!("{b:02x}")).collect();
            match kept.get(&line.id) {
                Some([was, said]) if *was == hash && *said != line.say => self.voices.push(format!("{} says other words than its take: record it again. The take says {said:?}", line.id)),
                Some([was, _]) if *was == hash => {}
                _ => { kept.insert(line.id.clone(), [hash, line.say.clone()]); }
            }
            line.end = long;
            line.take = Some(path);
        }
        if kept != before { std::fs::write(&kept_at, serde_json::to_string_pretty(&kept)? + "\n")?; }
        Ok(())
    }

    /// When each line is heard and each shot begins.
    fn time(&mut self) -> Result<()> {
        let mut now = 0.0f32;
        for (i, line) in self.lines.iter_mut().enumerate() {
            let long = if line.end > 0.0 { line.end } else { (line.text.chars().count() as f32 / CHARACTERS).max(1.0) };
            line.start = if i == 0 { line.gap.max(0.0).min(if line.gap == GAP { 0.0 } else { f32::MAX }) } else { (now + line.gap).max(0.0) };
            line.end = line.start + long;
            now = now.max(line.end);
        }
        let mut shots: Vec<Shot> = Vec::new();
        for (i, line) in self.lines.iter().enumerate() {
            for (key, value) in &line.more {
                if key != "see" { continue }
                let (see, at) = match value.rsplit_once(" at ").and_then(|(s, t)| Some((s, t.parse::<f32>().ok()?))) {
                    Some((see, t)) => (see, line.start + t),
                    None => match value.rsplit_once(" on ") {
                        Some((see, word)) => (see, line.word_at(word.trim_matches('*')).with_context(|| format!("line {}: {} does not say {word:?}", line.row, line.id))?),
                        None => (value.as_str(), line.start - if line.is_beat() { 0.0 } else { CUT_BEFORE }),
                    },
                };
                self.sight(see).with_context(|| format!("line {}: see {value}", line.row))?;
                shots.push(Shot { n: 0, from: at.max(0.0), to: 0.0, see: see.trim().into(), line: i });
            }
        }
        shots.sort_by(|a, b| a.from.total_cmp(&b.from));
        if shots.is_empty() { shots.push(Shot { n: 0, from: 0.0, to: 0.0, see: "wide".into(), line: 0 }); }
        shots[0].from = 0.0;
        let end = self.seconds();
        for i in 0..shots.len() {
            shots[i].n = i + 1;
            shots[i].to = shots.get(i + 1).map_or(end, |s| s.from);
        }
        self.shots = shots;
        Ok(())
    }

    /// With half a second after the last word.
    pub fn seconds(&self) -> f32 { self.lines.iter().map(|l| l.end).fold(0.0, f32::max) + 0.5 }

    pub fn person(&self, name: &str) -> Option<&Person> { self.people.iter().find(|p| p.name.eq_ignore_ascii_case(name)) }

    /// The line that is heard then, or the last that began.
    fn at(&self, t: f32) -> usize {
        self.lines.iter().position(|l| (l.start..l.end).contains(&t)).or_else(|| self.lines.iter().rposition(|l| l.start <= t)).unwrap_or(0)
    }

    fn row(&self, i: usize) -> String {
        let l = &self.lines[i];
        let who = if l.is_beat() { "·".to_string() } else if l.to.is_empty() { l.who.clone() } else { format!("{} > {}", l.who, l.to) };
        format!("{:6.2} {:6.2}  {:5} {who}: {}{}", l.start, l.end, l.id, l.text, if l.is_beat() || l.take.is_some() { "" } else { " (no take)" })
    }

    fn table(&self) -> String {
        let mut out = format!("{}: {:.1} s, {} lines, {} shots. {}\n", self.scene, self.seconds(), self.lines.iter().filter(|l| !l.is_beat()).count(), self.shots.len(), self.why);
        let mut shots = self.shots.iter().peekable();
        for i in 0..self.lines.len() {
            let next = self.lines.get(i + 1).map_or(f32::MAX, |l| l.start - CUT_BEFORE);
            out += &self.row(i);
            out.push('\n');
            while let Some(s) = shots.next_if(|s| s.from < next - 1e-3) { out += &format!("{:6.2}         shot {} ({:.1} s): {}\n", s.from, s.n, s.to - s.from, s.see); }
        }
        out
    }

    /// What is wrong, most of it before anybody has acted or recorded anything. What makes the script
    /// unusable begins with `line`.
    fn wrong(&self) -> Vec<String> {
        let mut out = Vec::new();
        if self.why.is_empty() { out.push("no `why:`: who wants what from whom, in one sentence, before anything else".into()); }
        let mut seen = HashSet::new();
        let someone = |name: &str| self.person(name).is_some() || self.things.iter().any(|t| t.name.eq_ignore_ascii_case(name));
        for l in &self.lines {
            let at = format!("line {}, {}", l.row, l.id);
            if !seen.insert(l.id.to_lowercase()) { out.push(format!("{at}: this id was used before; voices and translations go by it")); }
            if l.is_beat() { continue }
            if self.person(&l.who).is_none() { out.push(format!("{at}: nobody is called {}; add `person {}: …`", l.who, l.who)); }
            if !l.to.is_empty() && !someone(&l.to) { out.push(format!("{at}: said to {}, who is not in the scene", l.to)); }
            let rows = wrapped(&l.text, 42);
            if rows > 4 { out.push(format!("{}: {rows} subtitle rows; two at a time make {} subtitles, cut the line", l.id, rows.div_ceil(2))); }
            if l.end - l.start > 8.0 { out.push(format!("{}: {:.1} s without a breath; over 8 s belongs in two lines", l.id, l.end - l.start)); }
            let pace = l.text.chars().count() as f32 / (l.end - l.start);
            if l.take.is_some() && pace > 21.0 { out.push(format!("{}: {pace:.0} characters a second, too fast to read", l.id)); }
        }
        out.extend(self.voices.iter().cloned());
        let spoken: Vec<&Line> = self.lines.iter().filter(|l| !l.is_beat()).collect();
        // Nobody doing anything for long is what a scene is acted badly from.
        let mut idle: Vec<&Line> = Vec::new();
        for l in self.lines.iter().chain([&Line { more: vec![("does".into(), String::new())], ..Line::default() }]) {
            if l.is_beat() || l.get("hands").or(l.get("does")).is_some() {
                if let ([first, .., last], true) = (idle.as_slice(), idle.last().zip(idle.first()).is_some_and(|(b, a)| b.end - a.start > 12.0)) {
                    out.push(format!("{} to {}: {:.0} s in which nobody does anything (hands, does or a beat)", first.id, last.id, last.end - first.start));
                }
                idle.clear();
            } else { idle.push(l); }
        }
        let missing: Vec<&str> = spoken.iter().filter(|l| l.take.is_none()).map(|l| l.id.as_str()).collect();
        if self.takes.is_some() && !missing.is_empty() { out.push(format!("no take of {}: timed by their length", missing.join(", "))); }
        out.extend(self.hidden());
        for (a, b) in self.shots.iter().zip(self.shots.iter().skip(1)) {
            if a.see.eq_ignore_ascii_case(&b.see) { out.push(format!("shots {} and {} are the same picture ({}): no cut is seen", a.n, b.n, a.see)); }
        }
        for s in &self.shots {
            if s.to - s.from < 0.7 { out.push(format!("shot {} ({}) lasts {:.1} s: too short to read", s.n, s.see, s.to - s.from)); }
            if s.to - s.from > 15.0 { out.push(format!("shot {} ({}) lasts {:.0} s", s.n, s.see, s.to - s.from)); }
        }
        out
    }

    fn json(&self) -> Value {
        let two = |v: f32| (v as f64 * 100.0).round() / 100.0;
        let lines: Vec<Value> = self.lines.iter().map(|l| {
            let mut one = Map::new();
            one.insert("id".into(), json!(l.id));
            if !l.is_beat() {
                one.insert("who".into(), json!(l.who));
                if !l.to.is_empty() { one.insert("to".into(), json!(l.to)); }
                one.insert("say".into(), json!(l.say));
                one.insert("voice".into(), json!(if l.take.is_some() { "take" } else { "none yet" }));
            }
            one.insert("text".into(), json!(l.text));
            one.insert("start".into(), json!(two(l.start)));
            one.insert("end".into(), json!(two(l.end)));
            if !l.stress.is_empty() { one.insert("stress".into(), json!(l.stress.iter().map(|w| json!({"word": w, "about": two(l.word_at(w).unwrap_or(l.start))})).collect::<Vec<_>>())); }
            for (key, value) in &l.more {
                // see and note may come more than once.
                match one.get_mut(key) { Some(Value::Array(all)) => all.push(json!(value)), _ => { one.insert(key.clone(), if ["see", "note"].contains(&key.as_str()) { json!([value]) } else { json!(value) }); } }
            }
            Value::Object(one)
        }).collect();
        json!({"scene": self.scene, "why": self.why, "seconds": two(self.seconds()),
            "people": self.people.iter().map(|p| json!({"name": p.name, "at": p.at, "yaw": p.yaw, "sits": p.sits, "voice": p.voice})).collect::<Vec<_>>(),
            "lines": lines,
            "shots": self.shots.iter().map(|s| json!({"n": s.n, "from": two(s.from), "to": two(s.to), "see": s.see, "line": self.lines[s.line].id})).collect::<Vec<_>>()})
    }

    /// A row a line, for an Unreal Data Table (`FStoryLine` in the skill unreal-narrative).
    fn csv(&self) -> String {
        let cell = |s: &str| if s.contains([',', '"', '\n']) { format!("\"{}\"", s.replace('"', "\"\"")) } else { s.to_string() };
        let mut out = "Name,Speaker,To,Text,Start,Seconds,Mood,MoodWeight,Hands,Does,Looks,See,Stress,Sound,When,Next\n".to_string();
        for l in &self.lines {
            let mood = l.get("mood").unwrap_or("");
            let (mood, weight) = mood.rsplit_once(' ').filter(|(_, w)| w.parse::<f32>().is_ok()).unwrap_or((mood, if mood.is_empty() { "0" } else { "1" }));
            let see = l.more.iter().filter(|m| m.0 == "see").map(|m| m.1.as_str()).collect::<Vec<_>>().join("; ");
            let more = |key: &str| l.get(key).unwrap_or("").to_string();
            let cells = [l.id.clone(), l.who.clone(), l.to.clone(), if l.is_beat() { String::new() } else { l.text.clone() }, format!("{:.2}", l.start), format!("{:.2}", l.end - l.start), mood.into(), weight.into(),
                more("hands"), if l.is_beat() { l.text.clone() } else { more("does") }, more("looks"), see, l.stress.join(" "), more("sound"), more("when"), more("next")];
            out += &(cells.iter().map(|c| cell(c)).collect::<Vec<_>>().join(",") + "\n");
        }
        out
    }
}

fn read_gap(words: &[&str]) -> Result<Option<f32>> {
    match words {
        [] => Ok(None),
        [one] if one.starts_with(['+', '-']) => Ok(Some(one.parse().map_err(|_| anyhow!("{one:?} is no pause; `+0.5` waits, `-0.3` speaks into the line before"))?)),
        other => bail!("{:?} is not understood here", other.join(" ")),
    }
}

/// The words without [directions] and *marks*, and which were marked.
fn heard(raw: &str) -> (String, Vec<String>) {
    let (mut text, mut depth) = (String::new(), 0);
    for c in raw.chars() {
        match c { '[' => depth += 1, ']' if depth > 0 => depth -= 1, _ if depth == 0 => text.push(c), _ => {} }
    }
    let parts: Vec<&str> = text.split('*').collect();
    // An odd star out marks nothing.
    let stress = if parts.len() % 2 == 1 { parts.iter().skip(1).step_by(2).map(|w| w.to_string()).collect() } else { Vec::new() };
    (parts.concat().split_whitespace().collect::<Vec<_>>().join(" "), stress)
}

/// Rows of at most `wide` characters.
fn wrapped(text: &str, wide: usize) -> usize {
    let (mut rows, mut used) = (1, 0);
    for word in text.split(' ') {
        let n = word.chars().count();
        if used > 0 && used + 1 + n > wide { rows += 1; used = n; } else { used += n + usize::from(used > 0); }
    }
    rows
}

/// How long a wav file is, from its head.
pub fn wav_seconds(raw: &[u8]) -> Option<f32> {
    if raw.get(..4)? != b"RIFF" || raw.get(8..12)? != b"WAVE" { return None }
    let word = |at: usize| Some(u32::from_le_bytes(raw.get(at..at + 4)?.try_into().ok()?));
    let (mut at, mut per_second) = (12, 0);
    while let Some(size) = word(at + 4) {
        match raw.get(at..at + 4)? {
            b"fmt " => per_second = word(at + 16)?,
            // A recorder that never finished its file leaves a size of nothing or everything.
            b"data" => return (per_second > 0).then(|| (size as usize).min(raw.len() - at - 8) as f32 / per_second as f32),
            _ => {}
        }
        at += 8 + size as usize + (size as usize & 1);
    }
    None
}

#[cfg(test)]
mod tests {
    use super::*;

    const DINNER: &str = "scene Dinner
why: Lily wants to tell them about the job.
takes: takes
person Maria: at 62 30, faces 180, sits
person Lily: at -62 45, faces 0, sits, tall 158
person Elias: at -62 -40, faces 0, sits
thing table: at 0 0, size 90 190 75

D06 Maria > Lily: [tired] The clinic was *crazy* today.
  see wide
  hands puts the pot down
D07 Lily > Maria +0.35: Did you at least get a break?
  see Lily
beat B1 2: Lily pushes the book over.
  see Elias at 0.5
D08 Elias > Lily -0.4: Is that me? I never sat still, for you.
  mood Warm 0.7
  see over Elias at Lily on still
";

    fn wav(seconds: f32) -> Vec<u8> {
        let data = vec![0u8; (seconds * 16_000.0) as usize * 2];
        let mut out = b"RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0".to_vec();
        out.extend(16_000u32.to_le_bytes());
        out.extend(32_000u32.to_le_bytes());
        out.extend(b"\x02\0\x10\0junk\x03\0\0\0abc\0data");
        out.extend((data.len() as u32).to_le_bytes());
        out.extend(data);
        out
    }

    fn scene(text: &str) -> (tempfile::TempDir, PathBuf) {
        let dir = tempfile::tempdir().unwrap();
        std::fs::create_dir(dir.path().join("takes")).unwrap();
        let file = dir.path().join("dinner.story");
        std::fs::write(&file, text).unwrap();
        (dir, file)
    }

    #[test]
    fn lines_cuts_and_beats_get_their_seconds() {
        let (dir, file) = scene(DINNER);
        std::fs::write(dir.path().join("takes/D06.wav"), wav(3.0)).unwrap();
        let story = Story::open(&file).unwrap();
        let near = |a: f32, b: f32| (a - b).abs() < 0.02;
        let l = &story.lines;
        assert!(near(l[0].start, 0.0) && near(l[0].end, 3.0), "as long as its take: {} {}", l[0].start, l[0].end);
        assert!(near(l[1].start, 3.35) && near(l[1].end, 3.35 + 29.0 / 15.0), "by its letters: {}", l[1].end);
        assert!(near(l[2].end - l[2].start, 2.0) && near(l[3].start, l[2].end - 0.4), "a beat waits, a minus speaks into it");
        assert_eq!((l[0].text.as_str(), &l[0].stress, l[0].say.as_str()), ("The clinic was crazy today.", &vec!["crazy".to_string()], "[tired] The clinic was crazy today."));
        let from: Vec<f32> = story.shots.iter().map(|s| s.from).collect();
        assert!(near(from[0], 0.0) && near(from[1], 3.15) && near(from[2], l[2].start + 0.5) && from[3] > l[3].start + 1.0, "{from:?}");
        assert!(story.table().contains("shot 4") && story.at(4.0) == 1);
        let json = story.json();
        assert_eq!(json["lines"][0]["see"], json!(["wide"]));
        assert!(near(json["lines"][0]["stress"][0]["about"].as_f64().unwrap() as f32, 3.0 * 15.0 / 27.0), "{json}");
        let csv = story.csv();
        assert!(csv.contains("D08,Elias,Lily,\"Is that me? I never sat still, for you.\",") && csv.contains(",Warm,0.7,") && csv.contains("B1,,,,"), "{csv}");
        let columns: HashSet<usize> = csv.lines().filter(|l| !l.contains('"')).map(|l| l.split(',').count()).collect();
        assert_eq!(columns, HashSet::from([16]));
    }

    #[test]
    fn a_line_that_changed_after_its_take_is_told_until_it_is_recorded_again() {
        let (dir, file) = scene(DINNER);
        let take = dir.path().join("takes/D07.wav");
        std::fs::write(&take, wav(2.0)).unwrap();
        let told = |file: &Path| Story::open(file).unwrap().wrong().into_iter().filter(|w| w.contains("other words")).collect::<Vec<_>>();
        assert!(told(&file).is_empty());
        std::fs::write(&file, DINNER.replace("at least get a break", "get any rest")).unwrap();
        assert!(told(&file)[0].starts_with("D07 says other words than its take") && told(&file)[0].contains("at least"), "{:?}", told(&file));
        std::fs::write(&take, wav(1.5)).unwrap();
        assert!(told(&file).is_empty(), "a new take says the new words");
        std::fs::write(&take, "version https://git-lfs.github.com/spec/v1\noid sha256:00\nsize 9\n").unwrap();
        assert!(Story::open(&file).unwrap().wrong().iter().any(|w| w.contains("git lfs pull")));
    }

    #[test]
    fn what_is_wrong_is_said_with_its_line() {
        let error = |text: &str| { let (_dir, file) = scene(text); format!("{:#}", Story::open(&file).err().unwrap()) };
        assert!(error(&DINNER.replace("  mood Warm", "  mod Warm")).contains("line 17: mod Warm 0.7: no word \"mod\" here; there are see, mood"), "{}", error(&DINNER.replace("  mood Warm", "  mod Warm")));
        assert!(error(&DINNER.replace("see Lily\n", "see Lilly\n")).contains("nobody and nothing here is called Lilly"));
        assert!(error(&DINNER.replace("on still", "on dancing")).contains("does not say \"dancing\""));
        let (_dir, file) = scene(&(DINNER.replace("why: Lily wants to tell them about the job.\n", "") + "D07 Tom: Hello.\n  see over Elias at Lily\nD09 Lily: Hm.\n  see Elias medium\nD10 Lily: Yes.\n  see Lily at 0.1\n"));
        let wrong = Story::open(&file).unwrap().wrong().join("\n");
        for one in ["no `why:`", "line 18, D07: this id was used before", "line 18, D07: nobody is called Tom", "are the same picture (over Elias at Lily)", "no take of D06, D07, D08"] { assert!(wrong.contains(one), "{one} in {wrong}"); }
        let (_dir, file) = scene(DINNER);
        let story = Story::open(&file).unwrap();
        assert!(!story.wrong().iter().any(|w| w.starts_with("line ") || w.contains("same picture") || w.contains("in the way")), "{:?}", story.wrong());
    }

    #[test]
    fn a_note_stays_with_its_line() {
        let (_dir, file) = scene(DINNER);
        run(StoryCommand::At { file: file.clone(), seconds: 4.0, note: Some("she says it too\nsadly".into()) }).unwrap();
        let text = std::fs::read_to_string(&file).unwrap();
        let rows: Vec<&str> = text.lines().collect();
        let at = rows.iter().position(|r| r.contains("note")).unwrap();
        assert!(rows[at].ends_with("s in: she says it too sadly") && rows[at - 1] == "  see Lily" && rows[at + 1].starts_with("beat B1"), "{text}");
        assert_eq!(text.lines().filter(|r| !r.contains("note")).collect::<Vec<_>>(), DINNER.lines().collect::<Vec<_>>());
        assert!(Story::open(&file).unwrap().json()["lines"][1]["note"][0].as_str().unwrap().contains("sadly"));
    }

    /// Every camera stays on one side of the talk, and sees the face it is for.
    #[test]
    fn the_rough_film_is_as_long_as_the_script_and_keeps_its_line() {
        let (dir, file) = scene(DINNER);
        std::fs::write(dir.path().join("takes/D06.wav"), wav(3.0)).unwrap();
        let story = Story::open(&file).unwrap();
        // The talk runs from Maria to Lily: x from 62 to -62, so the side is y, less the little it runs askew.
        let sides: Vec<bool> = ["wide", "Lily", "Maria", "over Maria at Lily", "over Lily at Maria"].iter().map(|see| { let c = story.sight(see).unwrap(); c.at[1] - 37.5 > (c.at[0]) * -15.0 / 124.0 }).collect();
        assert!(sides.iter().all(|s| *s == sides[0]), "{sides:?}");
        let out = dir.path().join("rough.mp4");
        if std::process::Command::new("ffmpeg").arg("-version").output().is_err() { eprintln!("no ffmpeg; skipping"); return }
        let said = crate::story_cut::film(&story, &out).unwrap();
        assert!(said.starts_with("1 take, 2 "), "{said}");
        let probe = std::process::Command::new("ffprobe").args(["-v", "error", "-show_entries", "stream=codec_type,duration", "-of", "csv=p=0"]).arg(&out).output().unwrap();
        let streams = String::from_utf8_lossy(&probe.stdout).into_owned();
        for kind in ["video", "audio"] {
            let long: f32 = streams.lines().find_map(|l| l.strip_prefix(&format!("{kind},"))).unwrap_or_else(|| panic!("{kind}: {streams}")).parse().unwrap();
            assert!((long - story.seconds()).abs() < 0.1, "{kind} {long} for {}", story.seconds());
        }
    }
}
