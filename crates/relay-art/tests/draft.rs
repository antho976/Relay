//! A draft of an edited garment: only that one and those over it fall, as a coarser sheet; it says so, and nothing of it
//! comes into the finished one.

mod room;

use relay_art::engine::{Engine, Made};
use relay_art::recipe::Draft;
use relay_art::want::Want;
use relay_art::{cache, cloth, shelf, tex};
use room::Room;

const TEXT: &str = "f = Figure('SK_A')
f.human(tris=4000, masc=.6, muscle=.5)
f.add(cloth.wear('tshirt', on=f, fabric='cotton', step=.02), 'Top')
f.add(cloth.wear('skirt', on=f, step=.02, leg=.5), 'Wool')
f.texture(tex.body(f, skin='#c4906f') | {'Top': tex.like('cotton'), 'Wool': tex.like('wool')}, size=256)
f.done()
f.clip('Walk', loop=True).walk(1.4)
f.clip('Run', loop=True).walk(2.2)
";

fn made(e: &Engine, text: &str, draft: bool, want: &Want) -> Made {
    let mut r = relay_art::recipe::Recipe::clone(&*e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}")));
    if draft { r.figures.iter_mut().for_each(|f| f.draft = Draft::May) }
    e.figures_for(None, &r, &[], want).unwrap_or_else(|e| panic!("{e}")).remove(0)
}

fn bytes(m: &Made) -> Vec<u8> { relay_art::rig::glb::write(&m.figure) }

#[test]
fn a_draft_falls_coarser_and_leaves_the_finished_one_alone() {
    let room = Room::new("draft");
    let dir = room.to_path_buf();
    shelf::worth(0);
    tex::shelf::keep_in(None, 0.);
    let edit = TEXT.replace("leg=.5", "leg=.7");
    // With nothing kept at all: what the finished one is to be.
    let fresh = bytes(&made(&Engine::default(), &edit, false, &Want::All));
    cloth::forget();
    cloth::keep_in(dir.clone());
    let engine = || Engine::new(cache::Cache::new(256 << 20, Some(dir.clone())));
    let points = |m: &Made| m.figure.cloth.iter().map(|c| c.points).collect::<Vec<_>>();
    let e = engine();
    let whole = made(&e, TEXT, false, &Want::All);
    // What is there whole is not made less of.
    let same = made(&e, TEXT, true, &Want::All);
    assert!(!same.draft && bytes(&same) == bytes(&whole));
    // One clip asked for, one clip made; the shirt is the one there was.
    let walk = Want::In(vec!["Walk".into()]);
    let d = made(&e, &edit, true, &walk);
    let (a, b) = (points(&whole), points(&d));
    assert!(d.draft && d.unmade == ["Run"], "{} {:?}", d.draft, d.unmade);
    assert!(a.len() == 2 && b.len() == 2 && a[0] == b[0] && b[1] * 3 < a[1] * 2, "{a:?} {b:?}");
    // The same draft again is the same, and is still one.
    let again = made(&engine(), &edit, true, &walk);
    assert!(again.draft && bytes(&again) == bytes(&d));
    shelf::settled();
    // And the finished one after it is as if there had been none, in the same process and in another.
    for e in [e, engine()] {
        let now = made(&e, &edit, false, &Want::All);
        assert!(!now.draft && bytes(&now) == fresh, "a draft came into the finished one");
    }
}

/// Where no cloth falls anew a draft is one all the same: nothing of it is mended nor made for a game, and what is finished
/// after it is as if there had been none.
#[test]
fn one_without_cloth_is_drafted_too() {
    let text = "f = Figure('SK_B')\nf.human(tris=4000)\nf.add(solid.ball(.05).move((0, -.2, 1.2)), 'Iron', bone='chest')\nf.texture(tex.body(f, skin='#c4906f') | {'Iron': tex.like('iron')}, size=256)\nf.done()\nf.clip('Walk', loop=True).walk(1.4)\n";
    let whole = bytes(&made(&Engine::default(), text, false, &Want::All));
    let e = Engine::default();
    let d = made(&e, text, true, &Want::Still);
    assert!(d.draft, "a draft that says nothing of it");
    let now = made(&e, text, false, &Want::All);
    assert!(!now.draft && bytes(&now) == whole, "a draft came into the finished one");
}
