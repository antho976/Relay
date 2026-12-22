//! What an art export let through with a reason (`relay-art/src/accept.rs` writes it), said again of
//! the bodies and things a film shows: a warning that was waved away once is what a player sees.

use crate::unreal_motion::{Film, Person};
use serde_json::{json, Map, Value};
use std::path::Path;

/// Where relay-art keeps it, in the worktree the recipe is of.
const RECORD: &str = ".relay-art/accepted.json";

/// One problem that was let through, and the body of the film it is of.
pub struct Accepted {
    name: String,
    clip: Option<String>,
    check: String,
    says: String,
    why: String,
    /// The garment, what came through it, the bone.
    pub of: Vec<String>,
    /// The person of the film made of that mesh; none for a thing, or when it is not found.
    pub who: Option<String>,
    filmed: bool,
}

/// An asset's name without what a studio puts before it.
fn plain(name: &str) -> String {
    let name = name.to_ascii_lowercase();
    ["skm_", "sk_", "sm_"].iter().find_map(|p| name.strip_prefix(p)).unwrap_or(&name).to_string()
}

fn made_of(p: &Person, name: &str) -> bool { p.meshes.iter().any(|m| plain(m) == plain(name)) }

/// The record of this project's worktree: the project may be a folder of it.
pub fn read(root: &Path, film: &Film) -> Vec<Accepted> {
    let mut at = Some(root);
    let raw = loop {
        let Some(dir) = at else { return Vec::new() };
        if let Ok(raw) = std::fs::read(dir.join(RECORD)) { break raw }
        at = if dir.join(".git").exists() { None } else { dir.parent() };
    };
    let Ok(record) = serde_json::from_slice::<Value>(&raw) else { return Vec::new() };
    let things = || film.things.iter().chain(film.loose.iter().map(|l| &l.1)).chain(film.people.values().flat_map(|p| p.items.keys()));
    record["accepted"].as_array().into_iter().flatten().filter_map(|a| {
        let text = |k: &str| a[k].as_str().map(str::to_string);
        let name = text("name")?;
        let who = film.people.iter().find(|(_, p)| made_of(p, &name)).map(|(n, _)| n.clone());
        let filmed = who.is_some() || things().any(|t| plain(t.split(' ').next().unwrap_or(t)) == plain(&name));
        let of = a["of"].as_array().into_iter().flatten().filter_map(|x| x.as_str().map(str::to_string)).collect();
        Some(Accepted { clip: text("clip"), check: text("check")?, says: text("says").unwrap_or_default(), why: text("why").unwrap_or_default(), of, who, filmed, name })
    }).collect()
}

/// What `ue_film` answers of them.
pub fn said(all: &[Accepted], film: &Film) -> Map<String, Value> {
    let mut out = Map::new();
    let lines: Vec<String> = all.iter().filter(|a| a.filmed).map(|a| {
        let of = a.who.as_ref().map_or(String::new(), |w| format!(" ({w})"));
        format!("{}{of}{}: {}: {}. Let through because: {}", a.name, a.clip.as_ref().map_or(String::new(), |c| format!(" {c}")), a.check, a.says, a.why)
    }).collect();
    if !lines.is_empty() {
        out.insert("accepted_problems".into(), json!(lines));
        out.insert("accepted_note".into(), json!("The export let these through. Look whether the film shows them, and name them in your report."));
    }
    let mut other: Vec<String> = all.iter().filter(|a| !a.filmed).map(|a| format!("{} ({})", a.name, a.check)).collect();
    other.dedup();
    if !other.is_empty() {
        let unnamed = film.people.values().any(|p| p.meshes.is_empty() || p.meshes.iter().any(|m| m == "?"));
        let more = if other.len() > 6 { format!(" and {} more", other.len() - 6) } else { String::new() };
        other.truncate(6);
        out.insert("accepted_elsewhere".into(), json!(format!("let through too, but nothing filmed has that name{}, so whether it is in the film cannot be told: {}{more}", if unnamed { " and a body's mesh is not known" } else { "" }, other.join(", "))));
    }
    out
}

#[cfg(test)]
pub mod tests {
    use super::*;

    pub fn record(root: &Path) {
        std::fs::create_dir_all(root.join(".relay-art")).unwrap();
        std::fs::write(root.join(RECORD), json!({"accepted": [
            {"name": "SK_Giant", "clip": "Rise", "check": "poke", "says": "Skin comes through Robe by 30 mm at 2.6 s, 1050 cm2 of it, near calf_l at (0.1, 0, 0.5)", "of": ["Robe", "Skin", "calf_l"], "why": "his legs stand in the dark behind the door", "recipe": "Art/giant.star"},
            {"name": "SM_Sword", "check": "open", "says": "2 open edges", "why": "the pommel hides the open end", "recipe": "Art/sword.star"},
            {"name": "SK_Crow", "check": "jump", "says": "wing_l jumps", "why": "it takes off in one frame", "recipe": "Art/crow.star"},
        ]}).to_string()).unwrap();
    }

    #[test]
    fn what_was_let_through_is_said_again_of_what_is_filmed() {
        let dir = tempfile::tempdir().unwrap();
        let Some(film) = crate::unreal_motion::tests::filmed(&dir.path().join("film"), &["--pair", "--seconds", "4"]) else { return };
        assert!(read(dir.path(), &film).is_empty());
        record(dir.path());
        // The Unreal project is a folder of the worktree.
        let game = dir.path().join("Game");
        std::fs::create_dir(&game).unwrap();
        let all = read(&game, &film);
        assert_eq!(all.iter().map(|a| a.who.as_deref()).collect::<Vec<_>>(), [Some("Scene Giant"), None, None]);
        let said = said(&all, &film);
        let lines = said["accepted_problems"].as_array().unwrap();
        assert_eq!(lines.len(), 2, "{lines:?}");
        assert!(lines[0].as_str().unwrap().starts_with("SK_Giant (Scene Giant) Rise: poke: Skin comes through Robe") && lines[0].as_str().unwrap().ends_with("because: his legs stand in the dark behind the door"), "{lines:?}");
        assert!(said["accepted_elsewhere"].as_str().unwrap().ends_with("cannot be told: SK_Crow (jump)"), "{said:?}");
        // Another worktree's record is not this one's.
        std::fs::write(game.join(".git"), "").unwrap();
        assert!(read(&game, &film).is_empty());
    }
}
