//! What a call without the daemon finds of the last one: painted pictures, by all they came from.

mod room;

use relay_art::engine::Engine;
use relay_art::tex::shelf;
use room::Room;

fn glb(blade: &str) -> (Vec<u8>, Vec<(String, f32)>) {
    let text = format!("a = Asset('SM_A')\na.box((.2, .2, .2), mat='Blade', bev=.01)\na.box((.1, .1, .3), at=(0, 0, .25), mat='Grip')\na.texture({{'Blade': tex.like('steel', wear={blade}), 'Grip': tex.like('leather')}}, size=256, sets={{'Grip': ['Grip']}})\na.done()\n");
    let b = Engine::default().build("t.star", &text, &[]).unwrap_or_else(|e| panic!("{e}")).1.remove(0).built;
    let maps = b.finished.maps.as_ref().unwrap();
    (b.glb.clone(), maps.all().map(|m| (m.material.clone(), m.said.paint_ms)).collect())
}

/// One test: the folder is the whole program's.
#[test]
fn pictures_are_read_back_and_only_what_changed_is_painted() {
    let room = Room::new("kept");
    let plain = glb(".4").0;
    shelf::keep_in(Some(room.to_path_buf()), 0.);
    let files = || { let mut f: Vec<_> = std::fs::read_dir(room.join("maps")).unwrap().map(|e| e.unwrap().path()).collect(); f.sort(); f };
    let first = glb(".4");
    assert!(first.0 == plain && first.1.iter().all(|m| m.1 > 0.) && files().len() == 2, "{:?}", first.1);
    let again = glb(".4");
    assert!(again.0 == plain, "the same bytes from the disk");
    assert!(again.1.iter().all(|m| m.1 == 0.), "nothing is painted: {:?}", again.1);
    // The blade's paint is no business of the grip's.
    let other = glb(".9");
    assert!(other.0 != plain && files().len() == 3, "{:?}", other.1);
    assert!(other.1.iter().all(|(name, ms)| (*ms == 0.) == name.ends_with("Grip")), "{:?}", other.1);
    // One cut short, or changed, is painted again.
    for f in files() { let mut b = std::fs::read(&f).unwrap(); let n = b.len() / 2; b[n] ^= 1; std::fs::write(&f, b).unwrap(); }
    let hurt = glb(".4");
    assert!(hurt.0 == plain && hurt.1.iter().all(|m| m.1 > 0.), "{:?}", hurt.1);
    shelf::keep_in(None, 0.);
}
