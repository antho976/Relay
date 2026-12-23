//! What a chat's agent showed, as `relay-art` leaves it in the chat's folder
//! (`.relay-art/viewport/state.json`, docs/ART.md "Showing it"): the last few things shown, the
//! newest last, and the `.glb` of each beside it. Read here, and which of them is in view decided,
//! with no window.
use serde::Deserialize;
use serde_json::Value;
use std::path::{Path, PathBuf};

/// Where a folder's is, under it.
pub const PLACE: &str = ".relay-art/viewport";

/// One thing shown.
#[derive(Clone, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct Step {
    /// Each thing shown has its own; one shown again as it is keeps it.
    pub id: u64,
    pub title: String,
    pub note: Option<String>,
    pub file: String,
    /// When its file last changed, in seconds since 1970.
    pub at: u64,
    pub from: From,
    pub clip: Option<String>,
    pub time: Option<f32>,
    pub overlay: Option<String>,
    pub camera: Option<Camera>,
    pub pins: Vec<Pin>,
    /// A picture of the folder it is made after.
    pub reference: Option<String>,
    /// The file it was before this one.
    pub before: Option<String>,
    /// Opens held against what it was before.
    pub compare: bool,
}

/// The file it was made from, and which things of it.
#[derive(Clone, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct From {
    pub path: String,
    pub of: Vec<String>,
}

/// Where the agent looks at it from: degrees, how much nearer than the whole of it, and what at,
/// metres with Y up.
#[derive(Clone, Copy, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct Camera {
    pub turn: Option<f32>,
    pub tilt: Option<f32>,
    pub zoom: Option<f32>,
    pub at: Option<[f32; 3]>,
}

/// A place the agent points at: a part by its name, or a point.
#[derive(Clone, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct Pin {
    pub text: String,
    pub part: Option<String>,
    pub at: Option<[f32; 3]>,
}

/// A name of a file of the place, and nothing else: what is read here was written by a program.
fn sound(name: &str) -> bool {
    name.ends_with(".glb") && name.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'.') && !name.starts_with('.')
}

/// The steps a state holds, oldest first. A step that cannot be read, or whose file is no name of
/// one, is left out; a state that cannot be read has none.
pub fn read(text: &str) -> Vec<Step> {
    let state: Value = serde_json::from_str(text).unwrap_or_default();
    let mut steps: Vec<Step> = state["steps"].as_array().into_iter().flatten().filter_map(|step| serde_json::from_value(step.clone()).ok()).filter(|step: &Step| sound(&step.file)).collect();
    for step in &mut steps {
        step.before = step.before.take().filter(|file| sound(file));
        // A picture outside the folder is none of what this chat shows.
        step.reference = step.reference.take().filter(|path| Path::new(path).components().all(|part| matches!(part, std::path::Component::Normal(_))));
    }
    steps
}

/// The step in view once `steps` is what there is: the newest while the newest was in view
/// (`was` is what there was, and `shown` the one of it), else the one looked at, as long as it is
/// there.
pub fn follow(was: &[Step], shown: Option<u64>, steps: &[Step]) -> Option<u64> {
    let newest = steps.last().map(|step| step.id);
    let behind = shown.filter(|id| was.last().is_some_and(|last| last.id != *id));
    behind.filter(|id| steps.iter().any(|step| step.id == *id)).or(newest)
}

impl Step {
    pub fn model(&self, folder: &Path) -> PathBuf {
        folder.join(PLACE).join(&self.file)
    }

    pub fn older(&self, folder: &Path) -> Option<PathBuf> {
        self.before.as_ref().map(|file| folder.join(PLACE).join(file))
    }

    /// Whether it is of the same thing as another: looked at from where that one was.
    pub fn alike(&self, other: &Step) -> bool {
        self.from == other.from
    }

    /// How long ago its file was made, as the strip says it.
    pub fn ago(&self, now: u64) -> String {
        match now.saturating_sub(self.at) / 60 {
            0 => "now".into(),
            minutes @ 1..60 => format!("{minutes} m"),
            minutes @ 60..1440 => format!("{} h", minutes / 60),
            minutes => format!("{} d", minutes / 1440),
        }
    }
}

/// Metres, as a person says them: "1.72 m", "24 cm", "8 mm".
pub fn metres(n: f32) -> String {
    match n.abs() {
        far if far >= 100. => format!("{n:.0} m"),
        far if far >= 1. => format!("{n:.2} m"),
        far if far >= 0.1 => format!("{:.0} cm", n * 100.),
        far if far >= 0.01 => format!("{:.1} cm", n * 100.),
        _ => format!("{:.1} mm", n * 1000.),
    }
}

/// A count with its thousands apart: "95,412".
pub fn count(n: usize) -> String {
    let digits = n.to_string();
    let mut out = String::with_capacity(digits.len() + digits.len() / 3);
    for (at, digit) in digits.chars().enumerate() {
        if at > 0 && (digits.len() - at).is_multiple_of(3) {
            out.push(',');
        }
        out.push(digit);
    }
    out
}

/// A part as its agent is told of it: a point of the file is a point of the recipe, Z up, less
/// where it was put.
pub fn as_made(at: [f32; 3], put: [f32; 3]) -> [f32; 3] {
    let [x, y, z] = [at[0] - put[0], at[1] - put[1], at[2] - put[2]];
    [x, -z, y]
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn steps(ids: &[u64]) -> Vec<Step> {
        ids.iter().map(|id| Step { id: *id, file: format!("{id}.glb"), ..Default::default() }).collect()
    }

    /// The state as `relay-art` writes it (`crates/relay-art/src/show.rs`, `State`).
    #[test]
    fn a_state_is_read_as_it_was_written() {
        let state = json!({"v": 1, "steps": [
            {"id": 3, "title": "Saint", "note": "The armour now follows her.", "file": "0a1b.glb", "at": 1780000000u64, "from": {"path": "art/saint.star", "of": ["saint"]},
             "clip": "Walk", "time": 0.5, "overlay": "clay", "camera": {"turn": 30.0, "zoom": 2.0, "at": [0.0, 1.5, 0.1]},
             "pins": [{"text": "Look here", "part": "Veil"}, {"text": "And here", "at": [0.0, 1.0, 0.2]}], "reference": "ref/saint.png", "before": "ffff.glb", "compare": true},
        ]});
        let read = read(&state.to_string());
        assert_eq!(read.len(), 1);
        let step = &read[0];
        assert_eq!((step.id, step.title.as_str(), step.clip.as_deref(), step.compare), (3, "Saint", Some("Walk"), true));
        assert_eq!(step.camera, Some(Camera { turn: Some(30.), tilt: None, zoom: Some(2.), at: Some([0., 1.5, 0.1]) }));
        assert_eq!((step.pins[0].part.as_deref(), step.pins[1].at), (Some("Veil"), Some([0., 1., 0.2])));
        assert_eq!(step.model(Path::new("/w")), Path::new("/w/.relay-art/viewport/0a1b.glb"));
        assert_eq!(step.older(Path::new("/w")).unwrap(), Path::new("/w/.relay-art/viewport/ffff.glb"));
    }

    #[test]
    fn what_is_no_step_is_left_out() {
        assert!(read("").is_empty() && read("{").is_empty() && read("[1]").is_empty() && read(r#"{"steps": 3}"#).is_empty());
        let odd = json!({"steps": [{"id": "three"}, {"id": 1, "file": "../../etc/passwd"}, {"id": 2, "file": "a/b.glb"}, {"id": 4, "file": "ok.glb", "before": "../x.glb", "reference": "/etc/shadow.png"}, {"id": 5, "file": "ok.glb", "reference": "../up.png"}]});
        let read = read(&odd.to_string());
        assert_eq!(read.iter().map(|step| step.id).collect::<Vec<_>>(), [4, 5]);
        assert!(read.iter().all(|step| step.before.is_none() && step.reference.is_none()));
    }

    #[test]
    fn the_newest_is_followed_until_another_is_looked_at() {
        let (two, three) = (steps(&[1, 2]), steps(&[1, 2, 3]));
        assert_eq!(follow(&[], None, &two), Some(2), "the first thing shown");
        assert_eq!(follow(&two, Some(2), &three), Some(3), "a new one takes the newest's place");
        assert_eq!(follow(&two, Some(1), &three), Some(1), "an older one looked at stays");
        assert_eq!(follow(&two, Some(1), &steps(&[2, 3])), Some(3), "until it is gone");
        assert_eq!(follow(&two, Some(2), &[]), None);
    }

    #[test]
    fn what_is_said_of_it_is_short() {
        assert_eq!([metres(1.724), metres(0.243), metres(0.0312), metres(0.008), metres(240.)], ["1.72 m", "24 cm", "3.1 cm", "8.0 mm", "240 m"]);
        assert_eq!([count(7), count(950), count(95_412), count(1_234_567)], ["7", "950", "95,412", "1,234,567"]);
        let step = Step { at: 1000, ..Default::default() };
        assert_eq!([step.ago(1030), step.ago(1000 + 60 * 5), step.ago(1000 + 7200), step.ago(1000 + 86400 * 3), step.ago(0)], ["now", "5 m", "2 h", "3 d", "now"]);
    }

    /// A point of the file, Y up, is one of the recipe, Z up; what stands beside another is told
    /// of as if it stood alone.
    #[test]
    fn a_place_is_told_as_its_recipe_has_it() {
        assert_eq!(as_made([1., 2., 3.], [0.; 3]), [1., -3., 2.]);
        assert_eq!(as_made([3., 2., 3.], [2., 0., 0.]), [1., -3., 2.]);
    }
}
