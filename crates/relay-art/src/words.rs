//! A word a recipe uses that is not there, and where the thing it wanted is: `a.cyl(..)` for
//! `a.add(solid.cyl(..), mat)`. An agent that is told so writes the next line right; one that is told
//! "no attribute" reads the whole guide again.

use crate::starlib::nearest;
use starlark::docs::{DocItem, DocType};
use std::collections::BTreeMap;
use std::sync::OnceLock;

/// What others call it.
const ALSO: &[(&str, &str)] = &[
    ("cylinder", "cyl"), ("sphere", "ball"), ("cube", "box"), ("plane", "rect"), ("pipe", "tube"), ("extrude", "sheet"), ("revolve", "lathe"), ("union", "join"), ("subtract", "cut"),
    ("difference", "cut"), ("intersect", "keep"), ("material", "texture"), ("paint", "texture"), ("anim", "clip"), ("animation", "clip"), ("animate", "clip"), ("armour", "armor"), ("clothes", "wear"), ("finish", "done"),
];

/// What others call the light of a picture.
const LIGHTS: &[(&str, &str)] = &[("noon", "day"), ("midday", "day"), ("daylight", "day"), ("sun", "day"), ("sunny", "day"), ("morning", "day"), ("dawn", "sunset"), ("dusk", "sunset"), ("evening", "sunset"), ("golden", "sunset"), ("midnight", "night"), ("fire", "forge"), ("candle", "crypt")];

/// There is no light of that name: which one is meant, and all there are.
pub fn no_light(name: &str, all: &[&str]) -> String {
    let near = LIGHTS.iter().find(|l| l.0 == name.to_lowercase()).map(|l| l.1).or_else(|| nearest(name, all));
    format!("no light named {name:?}{}; there are {}", near.map_or(String::new(), |n| format!("; did you mean `{n}`?")), all.join(", ")).replace("?;", "?")
}

struct Words {
    /// `solid`, `tex`, `cloth`, ..: what each has.
    spaces: BTreeMap<String, Vec<String>>,
    /// `Asset`, `Figure`, `clip`, ..: the calls on each.
    kinds: BTreeMap<&'static str, Vec<String>>,
}

fn words() -> &'static Words {
    static ALL: OnceLock<Words> = OnceLock::new();
    ALL.get_or_init(|| {
        let spaces = crate::globals().documentation().members.into_iter().filter_map(|(n, d)| match d { DocItem::Module(m) => Some((n, m.members.keys().cloned().collect())), _ => None }).collect();
        let of = |t: DocType| t.members.keys().cloned().collect();
        let kinds = [
            ("Asset", of(DocType::from_starlark_value::<crate::starlib::AssetHandle>())), ("Figure", of(DocType::from_starlark_value::<crate::star_figure::FigureHandle>())),
            ("clip", of(DocType::from_starlark_value::<crate::star_figure::ClipHandle>())), ("solid", of(DocType::from_starlark_value::<crate::star_solid::SolidValue>())),
            ("Sim", of(DocType::from_starlark_value::<crate::star_physics::SimHandle>())),
        ].into_iter().collect();
        Words { spaces, kinds }
    })
}

/// What to write instead, when `message` says a name is not there; and what there is, to add to it.
pub fn instead(message: &str) -> (Option<String>, String) {
    let mut in_ticks = message.split('`').skip(1).step_by(2);
    let (of, name) = if message.contains("has no attribute") { (in_ticks.next().unwrap_or(""), in_ticks.next()) } else if message.starts_with("Variable `") { ("", in_ticks.next()) } else { return (None, String::new()) };
    let Some(name) = name else { return (None, String::new()) };
    let all = words();
    let has = |l: Option<&Vec<String>>, w: &str| l.is_some_and(|l| l.iter().any(|x| x == w));
    let own = all.kinds.get(of);
    let also = ALSO.iter().find(|a| a.0 == name).map(|a| a.1);
    for w in std::iter::once(name).chain(also) {
        if has(own, w) { return (Some(format!("use `{w}`")), String::new()) }
        let takes = match of { "Asset" => Some(("a", "")), "Figure" => Some(("f", ", at=\"hand_r\"")), _ => None };
        if let Some((a, more)) = takes {
            if let Some(space) = ["solid", "cloth"].into_iter().find(|s| has(all.spaces.get(*s), w)) {
                return (Some(format!("{space}.{w}(..) makes it, and {a}.add({space}.{w}(..), \"Steel\"{more}) puts it on")), String::new());
            }
        }
        let on = match of {
            "Figure" if has(all.kinds.get("clip"), w) => Some(format!("on a clip: f.clip(\"Name\").{w}(..)")),
            "clip" if has(all.kinds.get("Figure"), w) => Some(format!("on the figure, not on its clip: f.{w}(..)")),
            "Asset" | "Figure" if has(all.kinds.get("solid"), w) => Some(format!("on a solid, before it is put on: solid.box(..).{w}(..)")),
            "solid" if has(all.kinds.get("Asset"), w) => Some(format!("on the asset it is put on: a.add(solid, \"Mat\"), then a.{w}(..)")),
            _ => None,
        };
        if on.is_some() { return (on, String::new()) }
        if let Some((space, _)) = all.spaces.iter().find(|s| s.1.iter().any(|x| x == w)) {
            return (Some(format!("use `{space}.{w}`")), String::new());
        }
    }
    let Some(own) = own else { return (None, String::new()) };
    let names: Vec<&str> = own.iter().map(String::as_str).collect();
    (nearest(name, &names).map(|n| format!("use `{n}`")), format!("; it has {}", names.join(", ")))
}

/// What Python has and a recipe has not, where its text could not be read: what to write instead.
pub fn python(source: &str, at: &crate::recipe::Span) -> Option<String> {
    let line = source.lines().nth((at.line as usize).checked_sub(1)?)?;
    let from = line.char_indices().nth((at.col as usize).saturating_sub(1)).map_or(line.len(), |c| c.0);
    let here = &line[from..];
    if here.starts_with("**") || line[..from].ends_with('*') && here.starts_with('*') { return Some("a power is math.pow(a, b); for a square, x * x".into()) }
    let word: String = here.chars().take_while(|c| c.is_alphanumeric() || *c == '_').collect();
    Some(match word.as_str() {
        "while" => "there is no while: for i in range(n), with break".into(),
        "try" | "except" | "raise" | "assert" if !here[word.len()..].trim_start().starts_with('=') => "there are no exceptions: fail(\"why\") stops a recipe".into(),
        "import" | "from" => "nothing is imported: solid, tex, cloth, physics, math and the rest are there, and a recipe is one file".into(),
        "class" => "there are no classes: struct(a=1, b=2), or a def that gives one".into(),
        "is" => "is None is == None".into(),
        "global" | "nonlocal" => "a def cannot change a name outside it: give the value back, or change a list".into(),
        "raise" | "with" | "as" | "del" | "yield" | "async" | "await" | "finally" => format!("`{word}` is a word of the language and cannot name an option: `relay-art spec` names it otherwise"),
        _ => return None,
    })
}
