//! `ue_model`: one model in both places. A mesh of the game, with its materials as they look and
//! its clips, is put on Relay's design canvas, where the person turns it and plays it; a model
//! drawn there is made a static mesh of the game; what an Art recipe makes is brought in whole
//! (`unreal_art.rs`). Each goes one way: what was made in Unreal is
//! shown as it is, and what was drawn is made again, never over an edit somebody made in Unreal.

use super::*;
#[path = "unreal_ui.rs"]
mod ui;
#[path = "unreal_art.rs"]
mod art;
use relay_bus::design::{model::Model, Styles};
use relay_bus::ops::design::GetOut;

const PY_EXPORT_MODEL: &str = include_str!("unreal_py/export_model.py");
const PY_IMPORT_MODEL: &str = include_str!("unreal_py/import_model.py");
/// The design a project's game models are shown on.
const SHOWN_ON: &str = "Game models";
const MAX_FILE: usize = relay_bus::design::MAX_ASSET_FILE as usize;

pub(super) fn model(project: &Project, args: &Value) -> Result<Value> {
    match (args["asset"].as_str(), args["design"].as_str(), !args["art"].is_null()) {
        (Some(_), None, false) if !args["to"].is_null() => take(project, args),
        (Some(_), None, false) => show(project, args),
        (None, Some(design), false) => make(project, design, args),
        (None, None, true) => art::bring(project, args),
        _ => bail!("give asset (a mesh or animation of the game, to show in Relay), design (the link of a model drawn in Relay, to make in the game) or art (a recipe or .glb files, to bring into the game)"),
    }
}

/// Whether there is a Relay to show anything in. Tests run inside agent sessions and must not
/// reach the live engine.
fn in_relay() -> bool {
    !cfg!(test) && std::env::var("RELAY_SESSION").is_ok_and(|session| !session.is_empty())
}

fn relay(op: &'static str, payload: Value) -> Result<Value> {
    anyhow::ensure!(in_relay(), "this runs outside a Relay session, so there is no Design tab to reach");
    crate::mcp::session_call(op, payload)
}

/// What an import just brought is shown too (`blender_to_unreal`): its meshes, or the body a clip
/// was made for. `None` outside Relay; what goes wrong here is told and fails nothing.
pub(crate) fn show_imported(imported: &Value) -> Option<Value> {
    if !in_relay() {
        return None;
    }
    let shown = imported.as_array()?.iter().filter(|asset| matches!(asset["class"].as_str(), Some("StaticMesh" | "SkeletalMesh" | "AnimSequence"))).take(4);
    let shown: Vec<Value> = shown.map(|asset| {
        let path = asset["path"].as_str().unwrap_or_default();
        Project::find().and_then(|project| show(&project, &json!({"asset": path}))).unwrap_or_else(|why| json!({"asset": path, "not_shown": format!("{why:#}")}))
    }).collect();
    (!shown.is_empty()).then(|| json!(shown))
}

/// The id a game asset's card has: its path, so the next version finds the same one.
fn card(asset: &str) -> String {
    let path = asset.strip_prefix("/Game/").unwrap_or(asset).trim_matches('/');
    let id: String = path.chars().map(|c| if c == '/' { '.' } else if c.is_ascii_alphanumeric() || matches!(c, '-' | '_') { c } else { '-' }).collect();
    id[id.len().saturating_sub(64)..].to_string()
}

/// What a person calls it: `SKM_Big_Crab` is "Big Crab".
fn spoken(name: &str) -> String {
    let name = ["SKM_", "SK_", "SM_", "S_"].iter().find_map(|kind| name.strip_prefix(kind)).unwrap_or(name);
    name.chars().map(|c| if c.is_alphanumeric() { c } else { ' ' }).collect::<String>().split_whitespace().collect::<Vec<_>>().join(" ")
}

/// A folder of its own for the files in between, gone when it is dropped.
struct Between(PathBuf);

impl Between {
    fn new(project: &Project) -> Result<Between> {
        let dir = project.root.join("Saved/Relay/Exports").join(uuid::Uuid::new_v4().to_string());
        std::fs::create_dir_all(&dir).with_context(|| format!("creating {}", dir.display()))?;
        Ok(Between(dir))
    }
}

impl Drop for Between {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// A mesh of the game and its clips as one .glb in `between`: what the editor said of it, and the file's bytes.
fn out_of_the_game(args: &Value, clips: &Value, between: &Between) -> Result<(Value, Vec<u8>)> {
    let out = python_json(&script(PY_EXPORT_MODEL, &json!({"asset": args["asset"], "clips": clips, "clip": args["clip"], "folder": between.0})), Duration::from_secs(900))?;
    let read = |path: &Value| { let path = path.as_str().unwrap_or_default(); std::fs::read(path).with_context(|| format!("reading {path}")) };
    let clips = out["clips"].as_array().into_iter().flatten().map(|clip| Ok((clip["name"].as_str().unwrap_or_default().to_string(), read(&clip["file"])?))).collect::<Result<Vec<_>>>()?;
    let file = relay_solid::join(&read(&out["file"])?, &clips).map_err(|why| anyhow!("{}: {why}", out["asset"]))?;
    Ok((out, file))
}

/// The same as a file a maker works on: a body of the game to lay clothes and armour on. It needs no Design tab.
fn take(project: &Project, args: &Value) -> Result<Value> {
    let to = args["to"].as_str().filter(|to| to.ends_with(".glb")).ok_or_else(|| anyhow!("to is the file it becomes, art/in/body.glb"))?;
    let to = project.root.join(to);
    let none = json!([]);
    let between = Between::new(project)?;
    let (out, file) = out_of_the_game(args, if args["clips"].is_null() { &none } else { &args["clips"] }, &between)?;
    if let Some(folder) = to.parent() { std::fs::create_dir_all(folder).with_context(|| format!("creating {}", folder.display()))?; }
    // Written beside it first: a file somebody works on is never half there.
    let half = to.with_extension("glb.new");
    std::fs::write(&half, &file).and_then(|()| std::fs::rename(&half, &to)).with_context(|| format!("writing {}", to.display()))?;
    let mut told = json!({"asset": out["asset"], "file": to, "bytes": file.len(), "seconds": out["seconds"]});
    for key in ["skeleton", "bones", "lods"] { if !out[key].is_null() { told[key] = out[key].clone(); } }
    let clips: Vec<&Value> = out["clips"].as_array().into_iter().flatten().map(|clip| &clip["name"]).collect();
    if !clips.is_empty() { told["clips"] = json!(clips); }
    if !out["skeleton"].is_null() { told["next"] = json!(format!("body = ra.read(file); each piece .hung(body); skin = body.under(pieces); write(.., hides=skin); then ue_model {{art: the piece, into: a folder, on: {}}}", out["asset"].as_str().unwrap_or_default())); }
    if !out["asset"].as_str().is_some_and(|asset| asset.starts_with("/Game/")) { told["licence"] = json!("it is of a plugin or the engine, not of this game: keep the file on this machine and out of git"); }
    Ok(told)
}

fn show(project: &Project, args: &Value) -> Result<Value> {
    // Asked before an export that can take a while.
    let who = relay("bus.whoami", json!({}))?;
    let home = who["project_id"].as_i64().ok_or_else(|| anyhow!("this session works in no project, and a design belongs to one"))?;
    let between = Between::new(project)?;
    let (out, file) = out_of_the_game(args, &args["clips"], &between)?;
    if file.len() > MAX_FILE {
        bail!("{} is {} MiB with {} clips and Relay shows at most {}; pass fewer clips, or a mesh with fewer triangles", out["asset"], file.len() >> 20, out["clips"].as_array().map_or(0, Vec::len), MAX_FILE >> 20);
    }
    let whole = between.0.join("whole.glb");
    std::fs::write(&whole, file)?;

    let designs = relay("design.list", json!({"project_id": home}))?;
    let design = match designs["designs"].as_array().into_iter().flatten().find(|design| design["title"] == SHOWN_ON).and_then(|design| design["id"].as_i64()) {
        Some(design) => design,
        None => relay("design.create", json!({"project_id": home, "title": SHOWN_ON}))?["design"]["id"].as_i64().ok_or_else(|| anyhow!("design.create answered no design"))?,
    };
    let stored = relay("design.asset.add", json!({"design_id": design, "path": whole}))?;
    let id = card(out["asset"].as_str().unwrap_or_default());
    let there = relay("design.find", json!({"design_id": design, "kind": ["frame"]}))?["ids"].as_array().is_some_and(|ids| ids.iter().any(|had| *had == json!(id)));
    let mut tag = format!("<model id={id} src={}", stored["src"].as_str().unwrap_or_default());
    if let Some(clip) = out["clip"].as_str() {
        tag += &format!(" clip=\"{clip}\"");
    }
    if !there {
        tag += &format!(" name=\"{}\" w=480 h=400 turn=30 fill=#1E2124", spoken(out["name"].as_str().unwrap_or_default()));
    }
    relay("design.draw", json!({"design_id": design, "markup": tag + "/>"}))?;
    let mut told = json!({"asset": out["asset"], "link": format!("relay:design/{design}/{id}"), "again": there, "triangles": stored["model"]["triangles"],
        "size_m": stored["model"]["size"], });
    if !stored["model"]["clips"].is_null() {
        told["clips"] = stored["model"]["clips"].clone();
    }
    if let Some(left) = out["left_out"].as_u64().filter(|left| *left > 0) {
        told["left_out"] = json!(format!("{left} more clips of this skeleton; name the ones you want in clips"));
    }
    Ok(told)
}

/// `relay:design/12/stool`, or `12/stool`.
fn named(link: &str) -> Option<(i64, &str)> {
    let (design, node) = link.trim().trim_start_matches("relay:design/").split_once('/')?;
    Some((design.parse().ok()?, Some(node).filter(|node| !node.is_empty())?))
}

/// `"Bar stool"` as an asset's name: `SM_BarStool`.
fn asset_name(said: &str) -> String {
    let words = said.split(|c: char| !c.is_ascii_alphanumeric()).filter(|word| !word.is_empty());
    let joined: String = words.map(|word| word[..1].to_ascii_uppercase() + &word[1..]).collect();
    format!("SM_{}", if joined.is_empty() { "Model" } else { &joined })
}

/// Where each drawn model was put in this checkout, so the next version needs only its link.
fn places(project: &Project) -> PathBuf {
    project.root.join("Saved/Relay/models.json")
}

fn make(project: &Project, link: &str, args: &Value) -> Result<Value> {
    let (design, node) = named(link).ok_or_else(|| anyhow!("{link:?} names no model; give its link, relay:design/12/stool"))?;
    let got = relay("design.get", json!({"design_id": design, "nodes": [node]}))?;
    let got: GetOut = serde_json::from_value(got).context("reading the design")?;
    let found = got.nodes.iter().find(|found| found.id == node).ok_or_else(|| anyhow!("design {design} has no layer {node:?}"))?;
    let said = found.name.clone().unwrap_or_else(|| node.to_string());
    let key = format!("{design}/{node}");
    let mut known: Value = std::fs::read(places(project)).ok().and_then(|text| serde_json::from_slice(&text).ok()).filter(Value::is_object).unwrap_or_else(|| json!({}));
    if found.kind == relay_bus::design::NodeKind::Frame && found.model.is_none() {
        let mut place = known[&key].take();
        let told = ui::make(project, &format!("relay:design/{design}/{node}"), design, node, args, &mut place)?;
        known[&key] = place;
        std::fs::write(places(project), serde_json::to_vec_pretty(&known)?)?;
        return Ok(told);
    }
    // The colours it names are the design's.
    let drawn = Styles { colors: got.colors, styles: got.styles }.resolve(found).model.ok_or_else(|| anyhow!("{said:?} is neither a 3D model nor a frame: a <model> becomes a mesh, a <frame> a widget"))?;
    let drawn: &Model = &drawn;
    anyhow::ensure!(drawn.src.is_none(), "{said:?} shows a file, which was made elsewhere: put it in the game from there (blender_to_unreal, or it is the game's own)");

    let last = |field: &str| args[field].as_str().map(String::from).or_else(|| known[&key][field].as_str().map(String::from));
    let into = last("into").ok_or_else(|| anyhow!("into is needed the first time: the folder in the game, such as /Game/Props"))?;
    let name = last("name").unwrap_or_else(|| asset_name(&said));
    let into = into.trim_end_matches('/').to_string();
    let plain = |text: &str| !text.is_empty() && text.chars().all(|c| c.is_ascii_alphanumeric() || matches!(c, '_' | '-'));
    anyhow::ensure!(plain(&name), "{name:?} is no asset name; use letters, digits and _");
    anyhow::ensure!(into.strip_prefix('/').is_some_and(|rest| rest.split('/').all(plain)), "{into:?} is no content folder; they are written /Game/Props");
    let unit = match last("unit").as_deref() {
        None | Some("cm") => 0.01,
        Some("m") => 1.,
        Some(other) => bail!("unit is cm or m, not {other:?}"),
    };
    let file = into.strip_prefix("/Game").map(|under| project.root.join(format!("Content{under}/{name}.uasset")));
    crate::mcp::plugin_gate("ue_model", None, &file.iter().map(PathBuf::as_path).collect::<Vec<_>>())?;

    let between = Between::new(project)?;
    let path = between.0.join(format!("{name}.glb"));
    let (bytes, colors) = relay_solid::write(&relay_solid::Mesh::new(drawn, None), name.strip_prefix("SM_").unwrap_or(&name), unit);
    std::fs::write(&path, bytes)?;
    let colors: Map<String, Value> = colors.into_iter().map(|(slot, color)| (slot, json!(color))).collect();
    let start = log_len(project);
    let mut told = python_json(&script(PY_IMPORT_MODEL, &json!({"file": path, "into": into, "name": name, "from": format!("relay:design/{design}/{node}"), "colors": colors, "replace": args["replace"]})), Duration::from_secs(600))
        .map_err(|error| if error.is::<Refused>() { error } else { anyhow!("{error:#}\n{}", cap_lines(log_since(project, start, Some("Interchange|Error")), 40).join("\n")) })?;
    known[&key] = json!({"into": into, "name": name, "unit": if unit == 1. { "m" } else { "cm" }});
    std::fs::write(places(project), serde_json::to_vec_pretty(&known)?)?;
    let largest = told["size_cm"].as_array().into_iter().flatten().filter_map(Value::as_f64).fold(0., f64::max);
    if largest < 5. && unit != 1. {
        told["check"] = json!(format!("it is {largest} cm at its largest; drawn in metres, it needs unit: \"m\""));
    }
    told["link"] = json!(format!("relay:design/{design}/{node}"));
    Ok(told)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game_asset_has_one_card_and_a_name_a_person_reads() {
        assert_eq!(card("/Game/Enemies/Crab/SKM_Crab"), "Enemies.Crab.SKM_Crab");
        let long = card(&format!("/Game/{}/SM_Last", "Folder/".repeat(20)));
        assert!(long.len() == 64 && long.ends_with(".SM_Last"));
        assert_eq!(card("/MyFeature/Props/SM_A b"), "MyFeature.Props.SM_A-b");
        assert_eq!((spoken("SKM_Big_Crab"), spoken("Chest")), ("Big Crab".into(), "Chest".into()));
    }

    #[test]
    fn a_drawn_model_is_named_by_its_link_and_gets_an_asset_name() {
        assert_eq!(named("relay:design/12/stool"), Some((12, "stool")));
        assert_eq!(named("12/stool"), Some((12, "stool")));
        assert!(named("relay:design/12").is_none() && named("stool").is_none() && named("12/").is_none());
        assert_eq!((asset_name("Bar stool"), asset_name("oil-lamp 2"), asset_name("椅子")), ("SM_BarStool".into(), "SM_OilLamp2".into(), "SM_Model".into()));
    }

    #[test]
    fn it_asks_for_one_thing_and_says_so_outside_relay() {
        let project = Project { uproject: "Game.uproject".into(), root: std::env::temp_dir(), name: "Game".into(), descriptor: json!({}) };
        for args in [json!({}), json!({"asset": "/Game/A", "design": "1/a"})] {
            assert!(model(&project, &args).unwrap_err().to_string().starts_with("give asset"));
        }
        assert!(model(&project, &json!({"asset": "/Game/A", "art": "a.glb"})).unwrap_err().to_string().starts_with("give asset"));
        assert!(model(&project, &json!({"art": "nowhere/SK_Man.glb"})).unwrap_err().to_string().contains("is not there"));
        let file = tempfile::Builder::new().suffix(".glb").tempfile().unwrap();
        for (args, why) in [(json!({"art": file.path()}), "into is needed the first time"), (json!({"art": [file.path()], "into": "Game/Man"}), "is no content folder"), (json!({"art": []}), "art is an Art recipe")] {
            assert!(model(&project, &args).unwrap_err().to_string().contains(why), "{args}");
        }
        assert!(model(&project, &json!({"asset": "/Game/A"})).unwrap_err().to_string().contains("outside a Relay session"));
        assert!(show_imported(&json!([{"class": "StaticMesh", "path": "/Game/A"}])).is_none());
    }
}
