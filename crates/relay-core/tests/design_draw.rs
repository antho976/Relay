//! `design.draw` and `design.read` (V5.md, step 7): a design written as markup is the nodes the
//! same edits would make, in one undo step; a tag with an id the design has changes that node,
//! so a markup sent twice draws once; a screen that names no place is put beside what the page
//! holds; a refusal names the line; and what is read back as markup draws the same design.

mod common;

use common::{call, committed_repo, engine_with_project, ok, refused};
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
    // A value the field does not take: design.apply's own refusal, by line.
    let bad = refused(call(&e, "design.draw", json!({"design_id": design, "markup": "<frame id=a w=10 h=10>\n  <rect w=4 h=4 fill=red/>\n</frame>"})));
    assert_eq!(bad.code, "design.node_invalid");
    assert!(bad.message.starts_with("line 2: add \"rect-") && bad.message.contains("fill"), "{}", bad.message);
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
  <row id=go w=fill h=52 fill=#141414 r=12 shadow="0 4 16 #0000001F" justify=center items=center>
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
