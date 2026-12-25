//! `design.draw` and `design.read` (V5.md, step 7): a design written as markup is the nodes the
//! same edits would make, in one undo step; a tag with an id the design has changes that node,
//! so a markup sent twice draws once; a screen that names no place is put beside what the page
//! holds; a refusal names the line; and what is read back as markup draws the same design.

mod common;

use common::{call, committed_repo, engine_with_project, ok, ok_as, refused};
use relay_bus::Actor;
use relay_core::engine::Engine;
use serde_json::{json, Value};
use std::sync::Arc;

fn project() -> (Arc<Engine>, tempfile::TempDir) {
    let root = tempfile::tempdir().unwrap();
    let ws = root.path().join("ws");
    let repo = ws.join("app");
    committed_repo(&repo, &[("README.md", "# app\n")]);
    let engine = engine_with_project(root.path(), &ws, &repo);
    (engine, root)
}

fn nodes(e: &Engine, design: i64) -> Vec<Value> {
    ok(e, "design.get", json!({"design_id": design}))["nodes"].as_array().unwrap().clone()
}

fn node(e: &Engine, design: i64, id: &str) -> Value {
    nodes(e, design).into_iter().find(|n| n["id"] == id).unwrap_or_else(|| panic!("no node {id}"))
}

const LOGIN: &str = r##"<col id=login name="Log in" w=390 h=844 fill=#fff gap=16 pad="72 24 32" color=#141414>
  <text size=30 weight=700>Welcome back</text>
  <row id=go w=fill h=52 r=12 fill=#141414 justify=center items=center color=#fff>Continue</row>
</col>"##;

#[test]
fn a_markup_makes_its_design_and_draws_it_in_one_step_that_undo_takes_back() {
    let (e, _root) = project();
    let drawn = ok(&e, "design.draw", json!({"project_id": 1, "title": "Sign in", "markup": LOGIN}));
    let design = drawn["design_id"].as_i64().unwrap();
    assert_eq!((drawn["ids"].clone(), drawn["added"].clone(), drawn["changed"].clone(), drawn.get("warnings")), (json!(["login"]), json!(4), json!(0), None));
    let all = nodes(&e, design);
    assert_eq!(all.iter().map(|n| n["id"].as_str().unwrap()).collect::<Vec<_>>(), ["page-1", "login", "text-2", "go", "text-3"]);
    assert_eq!(ok(&e, "design.get", json!({"design_id": design}))["design"]["title"], "Sign in");
    let go = node(&e, design, "go");
    assert_eq!((go["layout"].clone(), go["w_sizing"].clone(), go["radius"].clone(), go["parent"].clone()), (json!("row"), json!("fill"), json!(12.0), json!("login")));
    assert_eq!((node(&e, design, "text-3")["text"].clone(), node(&e, design, "text-3")["color"].clone()), (json!("Continue"), json!("#fff")));
    // The same markup again changes what is there and adds only what had no id: nothing of
    // the screen is drawn twice.
    let again = ok(&e, "design.draw", json!({"design_id": design, "markup": r##"<col id=login fill=#F4F4F4><row id=go fill=#2EC469/></col>"##}));
    assert_eq!((again["added"].clone(), again["changed"].clone()), (json!(0), json!(2)));
    assert_eq!((node(&e, design, "login")["fill"].clone(), node(&e, design, "go")["fill"].clone(), nodes(&e, design).len()), (json!("#F4F4F4"), json!("#2EC469"), 5));
    // One undo step for the whole markup.
    ok(&e, "audit.undo", json!({"audit_id": again["audit_id"]}));
    assert_eq!((node(&e, design, "login")["fill"].clone(), node(&e, design, "go")["fill"].clone()), (json!("#fff"), json!("#141414")));
    // Taking back the first draw takes the design it made.
    ok(&e, "audit.undo", json!({"audit_id": drawn["audit_id"]}));
    let gone = call(&e, "design.get", json!({"design_id": design}));
    assert!(gone.error.is_some() || gone.result.as_ref().is_some_and(|got| got["design"]["deleted_at"].is_string()), "the design is still there");
}

#[test]
fn a_screen_that_names_no_place_goes_beside_what_the_page_holds() {
    let (e, _root) = project();
    let design = ok(&e, "design.draw", json!({"project_id": 1, "markup": LOGIN}))["design_id"].as_i64().unwrap();
    ok(&e, "design.draw", json!({"design_id": design, "markup": "<frame id=two w=200 h=100/><col id=three gap=4><text>Hug</text></col><frame id=four w=10 h=10/><rect id=placed x=5 y=900 w=4 h=4/>"}));
    let at = |id: &str| (node(&e, design, id)["x"].as_f64().unwrap(), node(&e, design, id)["y"].as_f64().unwrap());
    // 390 wide, then 80 between; one that hugs is given 400.
    assert_eq!((at("login"), at("two"), at("three"), at("four"), at("placed")), ((0., 0.), (470., 0.), (750., 0.), (1230., 0.), (5., 900.)));
}

#[test]
fn what_is_off_is_told_by_its_line_and_nothing_of_a_refused_markup_stays() {
    let (e, _root) = project();
    let design = ok(&e, "design.draw", json!({"project_id": 1, "markup": LOGIN}))["design_id"].as_i64().unwrap();
    let before = nodes(&e, design);
    // A markup of which nothing runs is refused by its line.
    let bad = refused(call(&e, "design.draw", json!({"design_id": design, "markup": "\n<del id=nowhere/>"})));
    assert_eq!(bad.code, "design.node_not_found");
    assert!(bad.message.starts_with("line 2: delete \"nowhere\""), "{}", bad.message);
    assert_eq!(bad.details.unwrap()["line"], 2);
    // A tag that is no node.
    let unknown = refused(call(&e, "design.draw", json!({"design_id": design, "markup": "<frame id=b w=10 h=10/>\n<marquee/>"})));
    assert_eq!((unknown.code.as_str(), unknown.message.starts_with("line 2: <marquee> is no kind of node")), ("design.markup", true));
    assert_eq!(refused(call(&e, "design.draw", json!({"design_id": design, "markup": "just words"}))).code, "design.markup");
    assert_eq!(refused(call(&e, "design.draw", json!({"markup": "<frame/>"}))).code, "design.draw");
    assert_eq!(nodes(&e, design), before);
    // What is only off is put right and said: the node is drawn.
    let loose = ok(&e, "design.draw", json!({"design_id": design, "markup": "<div id=c width=10 height=10 z-index=2><circle w=4 h=4 radius=2>"}));
    let warned: Vec<String> = serde_json::from_value(loose["warnings"].clone()).unwrap();
    assert_eq!(warned.len(), 4, "{warned:?}");
    assert_eq!((node(&e, design, "c")["w"].clone(), node(&e, design, "ellipse-4")["parent"].clone()), (json!(10.0), json!("c")));
    // So is a value a field cannot hold: it alone is left out, and a web colour is read.
    let kept = ok(&e, "design.draw", json!({"design_id": design, "markup": "<frame id=d w=10 h=10 fill=red>\n  <rect id=d1 w=4 h=4 fill=reddish/>\n</frame>"}));
    assert_eq!(kept["warnings"].as_array().map(Vec::len), Some(1), "{}", kept["warnings"]);
    assert!(kept["warnings"][0].as_str().unwrap().starts_with("line 2 <rect>: fill: \"reddish\""), "{}", kept["warnings"]);
    assert_eq!((node(&e, design, "d")["fill"].clone(), node(&e, design, "d1")["w"].clone()), (json!("#FF0000"), json!(4.0)));
}

#[test]
fn a_design_read_as_markup_draws_the_same_design() {
    let (e, _root) = project();
    let design = ok(&e, "design.draw", json!({"project_id": 1, "markup": r##"<color ink=#141414/><style name=title size=30 weight=700 color=$ink/>
<col id=login name="Log in" x=40 y=20 w=390 h=844 fill=#fff gap=16 pad="72 24 32">
  <text id=hello style=title>Welcome <b>back</b></text>
  <row id=go w=fill h=52 r=12 fill=#141414 justify=center items=center shadow="0 4 16 #0000001F"><text id=go-label color=#fff>Continue</text></row>
  <icon id=lock icon=lock size=16 stroke=#888/>
</col>"##}))["design_id"].as_i64().unwrap();
    let read = ok(&e, "design.read", json!({"design_id": design}));
    assert_eq!(read["markup"], r##"<page id=page-1 name="Page 1">
 <col id=login name="Log in" x=40 y=20 w=390 h=844 fill=#fff gap=16 pad="72 24 32 24">
  <text id=hello style=title>Welcome <span weight=700>back</span></text>
  <row id=go h=52 fill=#141414 r=12 shadow="0 4 16 #0000001F" justify=center items=center>
   <text id=go-label color=#fff>Continue</text>
  </row>
  <icon id=lock size=16 stroke=#888 icon=lock/>
 </col>
</page>
"##);
    assert_eq!((read["colors"].clone(), read["styles"]["title"]["font_size"].clone(), read["title"].clone()), (json!({"ink": "#141414"}), json!(30.0), json!("Untitled design")));
    // One screen of it, and that screen drawn on a new design, is the same nodes.
    let part = ok(&e, "design.read", json!({"design_id": design, "nodes": ["login"]}))["markup"].as_str().unwrap().to_string();
    assert!(part.starts_with("<col id=login") && !part.contains("<page"), "{part}");
    let copy = ok(&e, "design.draw", json!({"project_id": 1, "markup": format!("<color ink=#141414/><style name=title size=30 weight=700 color=$ink/>{part}")}))["design_id"].as_i64().unwrap();
    assert_eq!(nodes(&e, copy), nodes(&e, design));
}

const NAV: &str = r##"<part name=nav-row icon=file label="">
  <row w=fill h=32 pad="0 10" gap=8 items=center r=8><icon icon={icon} size=16 stroke=#888/><text id=label size=13 color=#141414>{label}</text><slot/></row>
</part>"##;

#[test]
fn a_part_is_named_once_kept_by_the_design_and_placed_with_one_tag() {
    let (e, _root) = project();
    // Parts alone are kept, with nothing drawn and the design as it was.
    let made = ok(&e, "design.draw", json!({"project_id": 1, "markup": NAV}));
    let design = made["design_id"].as_i64().unwrap();
    assert_eq!((made["parts"].clone(), made["added"].clone(), made["rev"].clone(), nodes(&e, design).len()), (json!(["nav-row"]), json!(0), made["prev_rev"].clone(), 1));
    // A later call places them: one tag a row, with what it says filled in.
    let drawn = ok(&e, "design.draw", json!({"design_id": design, "markup": r##"<col id=side w=240 h=400 fill=#fff pad=8 gap=2>
  <nav-row id=home icon=home label=Home fill=#F0F0F0/>
  <nav-row icon=layers label=Library><text size=11 color=#141414>3</text></nav-row>
</col>"##}));
    assert_eq!((drawn["added"].clone(), drawn.get("parts"), drawn.get("warnings")), (json!(8), None, None));
    let home = node(&e, design, "home");
    assert_eq!((home["kind"].clone(), home["layout"].clone(), home["fill"].clone(), home["parent"].clone()), (json!("frame"), json!("row"), json!("#F0F0F0"), json!("side")));
    assert_eq!((node(&e, design, "home.1")["icon"].clone(), node(&e, design, "home-label")["text"].clone()), (json!("home"), json!("Home")));
    let words: Vec<String> = nodes(&e, design).iter().filter_map(|n| n["text"].as_str().map(str::to_string)).collect();
    assert_eq!(words, ["Home", "Library", "3"]);
    // The same use again changes its nodes; none is drawn twice.
    let again = ok(&e, "design.draw", json!({"design_id": design, "markup": "<nav-row id=home icon=star label=Start/>"}));
    assert_eq!((again["added"].clone(), again["changed"].clone()), (json!(0), json!(3)));
    assert_eq!((node(&e, design, "home.1")["icon"].clone(), node(&e, design, "home-label")["text"].clone(), nodes(&e, design).len()), (json!("star"), json!("Start"), 9));
    // The design answers its parts with a whole read, and a copy of it keeps them.
    let read = ok(&e, "design.read", json!({"design_id": design}));
    assert!(read["parts"]["nav-row"].as_str().unwrap().starts_with("<part name=nav-row icon=file label=\"\"><row w=fill"), "{}", read["parts"]);
    assert_eq!(ok(&e, "design.read", json!({"design_id": design, "nodes": ["home"]})).get("parts"), None);
    let copy = ok(&e, "design.duplicate", json!({"design_id": design}))["id"].as_i64().unwrap();
    assert_eq!(ok(&e, "design.draw", json!({"design_id": copy, "markup": "<nav-row id=more label=More/>"}))["added"], 3);
    // Named again it is another part from then on; holding nothing, it is taken away.
    ok(&e, "design.draw", json!({"design_id": design, "markup": "<part name=nav-row><rect w=10 h=10/></part><nav-row id=dot/>"}));
    assert_eq!((node(&e, design, "dot")["kind"].clone(), node(&e, design, "home")["kind"].clone()), (json!("rect"), json!("frame")));
    assert_eq!(ok(&e, "design.draw", json!({"design_id": design, "markup": "<part name=nav-row/>"}))["parts"], json!(["nav-row"]));
    assert_eq!(ok(&e, "design.read", json!({"design_id": design})).get("parts"), None);
    let unknown = refused(call(&e, "design.draw", json!({"design_id": design, "markup": "<nav-row/>"})));
    assert_eq!(unknown.code, "design.markup");
    // A part that cannot be one keeps nothing.
    let pair = refused(call(&e, "design.draw", json!({"design_id": design, "markup": "<part name=ok><rect/></part>\n<part name=pair><rect/><rect/></part>"})));
    assert!(pair.message.starts_with("line 2: part \"pair\" holds 2 nodes"), "{}", pair.message);
    assert_eq!(ok(&e, "design.read", json!({"design_id": design})).get("parts"), None);
}

/// Relay's own window is in every design: its parts are placed with nothing named first, a part
/// the design names under one of their names comes first, and the page that teaches them names
/// each one.
#[test]
fn relays_window_is_ready_in_every_design() {
    let (e, _root) = project();
    let drawn = ok(&e, "design.draw", json!({"project_id": 1, "markup": r##"<relay-window id=win title="Notes">
  <relay-sidebar id=side><relay-nav id=notes icon=note label=Notes fill=#242424/><relay-project label=relay><relay-chat id=one title="Tidy the wire"/></relay-project></relay-sidebar>
  <relay-page id=page><relay-said id=said>Hello</relay-said><relay-work/><relay-field id=field hint="Add a note"/></relay-page>
  <relay-panel><relay-tab icon=folder label=Files/></relay-panel>
</relay-window>"##}));
    assert!(drawn.get("warnings").is_none() && drawn.get("parts").is_none(), "{drawn}");
    let design = drawn["design_id"].as_i64().unwrap();
    let win = node(&e, design, "win");
    assert_eq!((win["w"].as_f64(), win["h"].as_f64(), win["fill"].as_str()), (Some(1440.), Some(900.), Some("#070707")));
    assert_eq!(node(&e, design, "notes")["fill"], "#242424");
    let words: Vec<String> = nodes(&e, design).iter().filter_map(|node| node["text"].as_str().map(str::to_string)).collect();
    for said in ["Notes", "relay", "Tidy the wire", "Hello", "Add a note", "Files", "Nothing running"] {
        assert!(words.iter().any(|word| word == said), "{said} is not among {words:?}");
    }
    // The design keeps none of them: they are Relay's, not its own.
    assert!(ok(&e, "design.read", json!({"design_id": design})).get("parts").is_none());
    ok(&e, "design.draw", json!({"design_id": design, "markup": "<part name=relay-chat title=x><row h=40><text>{title}</text></row></part><relay-chat id=two title=Mine/>"}));
    assert_eq!(node(&e, design, "two")["h"].as_f64(), Some(40.));

    let set = relay_core::plugins::get("design").unwrap().file("parts/relay.markup").unwrap();
    let page = include_str!("../../../plugins/design/skills/design-canvas/reference/relay.md");
    let names: Vec<&str> = set.split("<part name=").skip(1).map(|rest| rest.split([' ', '>']).next().unwrap()).collect();
    assert!(names.len() >= 10, "{names:?}");
    for name in names {
        assert!(page.contains(&format!("`{name}`")), "reference/relay.md does not name {name}");
    }
}

/// One edit that cannot run costs itself, not the screen it stands in: an icon by a name Relay has
/// not is the one it means, and what is not there to delete or to move into is said.
#[test]
fn one_edit_that_cannot_run_does_not_cost_the_drawing() {
    let (e, _root) = project();
    let warned = |drawn: &Value| -> Vec<String> { serde_json::from_value(drawn["warnings"].clone()).unwrap_or_default() };
    let drawn = ok(&e, "design.draw", json!({"project_id": 1, "markup": "<col id=home w=390 h=844>\n<icon id=bin icon=trash-can size=16/><icon id=odd icon=qzxv/>\n<text id=words>Hello</text></col>\n<del id=nowhere/>\n<move id=words into=attic/>"}));
    let design = drawn["design_id"].as_i64().unwrap();
    assert_eq!((node(&e, design, "bin")["icon"].clone(), node(&e, design, "odd")["icon"].clone(), node(&e, design, "words")["text"].clone()), (json!("trash"), json!("circle"), json!("Hello")));
    let said = warned(&drawn);
    assert_eq!(said.len(), 4, "{said:#?}");
    assert!(said[0].contains("\"trash-can\", so it is \"trash\"") && said[1].contains("a circle stands there"), "{said:#?}");
    assert!(said[2].starts_with("line 4: delete \"nowhere\"") && said[2].ends_with("Left out; the rest is drawn.") && said[3].starts_with("line 5: move"), "{said:#?}");
    // It is one step to take back, whatever was put right on the way.
    assert_eq!(drawn["added"], 4);
    // A tag that is nothing round what is drawn is the frame that holds it.
    let round = ok(&e, "design.draw", json!({"design_id": design, "markup": "<mainframe id=two w=390 h=844><text>Hi</text></mainframe>"}));
    assert_eq!((node(&e, design, "two")["kind"].clone(), warned(&round).len()), (json!("frame"), 1), "{round}");
}

/// The parts nearly every screen has: each is named by the skill, places with nothing named first
/// and nothing to warn of, and leaves out what a use does not say.
#[test]
fn the_ready_parts_of_a_screen_place_in_any_design() {
    let (e, _root) = project();
    let markup = "<phone id=bills title=Bills icon=settings><row w=fill gap=12><stat id=due label=Due value=$95/></row>\
        <section title=Soon action=All><list-row id=rent icon=home title=Rent sub=\"Due on the 1st\" side=$9 next/><list-row id=gym title=Gym/></section>\
        <empty title=None sub=Yet/><action id=add label=Add/><tab-bar><tab-item label=Home/></tab-bar></phone>\
        <desktop id=desk><side-nav title=Ledger><nav-item label=Home badge=4/></side-nav><main title=Home sub=Now/><sheet absolute x=560 y=300 title=Pay/></desktop>";
    let drawn = ok(&e, "design.draw", json!({"project_id": 1, "markup": markup}));
    assert_eq!(drawn["ids"], json!(["bills", "desk"]));
    assert!(drawn.get("warnings").is_none_or(|warnings| warnings.as_array().is_some_and(Vec::is_empty)), "{drawn}");
    let design = drawn["design_id"].as_i64().unwrap();
    let inside = |id: &str| nodes(&e, design).iter().filter(|node| node["id"].as_str().is_some_and(|at| at.starts_with(&format!("{id}.")))).count();
    assert_eq!((inside("rent"), inside("gym")), (6, 2), "the icon, two texts in their column, the side and the arrow; one text in its column");
    let set = relay_core::plugins::get("design").unwrap().file("parts/screens.markup").unwrap();
    let skill = include_str!("../../../plugins/design/skills/design-canvas/SKILL.md");
    for name in set.split("<part name=").skip(1).map(|rest| rest.split([' ', '>']).next().unwrap()) {
        assert!(skill.contains(&format!("`{name}`")), "the skill does not name {name}");
        assert!(markup.contains(&format!("<{name}")), "{name} is not tried here");
    }
}

#[test]
fn an_agent_that_names_no_design_draws_a_new_one_in_its_own_project() {
    let (e, _root) = project();
    let name = ok(&e, "session.create", json!({"project_id": 1, "provider": "claude", "role": "builder"}))["name"].as_str().unwrap().to_string();
    let drawn = ok_as(&e, Actor::agent(&name), "design.draw", json!({"title": "Log in", "markup": LOGIN}));
    let design = ok(&e, "design.get", json!({"design_id": drawn["design_id"]}))["design"].clone();
    assert_eq!((design["project_id"].as_i64(), design["session"].as_str(), design["title"].as_str()), (Some(1), Some(name.as_str()), Some("Log in")));
    // The person reaches every project, so theirs must say which.
    assert_eq!(refused(call(&e, "design.draw", json!({"markup": LOGIN}))).code, "design.draw");
}
