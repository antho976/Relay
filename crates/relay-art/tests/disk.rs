//! A figure's body, clothes, hair and what its paint is made from, read back by a call with no daemon: the same to the last
//! byte as made anew, and never those of another recipe.

mod room;

use relay_art::engine::{Engine, Made};
use relay_art::{cache, shelf, tex};
use room::Room;

const TEXT: &str = "f = Figure('SK_A')
f.human(tris=4000, masc=.6, muscle=.5)
f.hair('crop', 'brown', beard=.4)
f.twist()
f.shoes('pump', 'Boot')
f.add(cloth.wear('tshirt', on=f, fabric='cotton', step=.03), 'Top')
f.add(cloth.wear('skirt', on=f, step=.03), 'Wool')
f.socket('grip_r', 'hand_r')
f.add(solid.cyl(.0145, .34, at=(0, 0, .04), seg=16), 'Ash', at='grip_r')
f.grip('hand_r')
f.armor(['pauldron'], 'Steel', trim='Brass')
f.stain('blood', at='chest')
f.texture(tex.body(f, skin='#c4906f') | {'Top': tex.like('cotton', color='#59626b'), 'Wool': tex.like('wool', wear=.3), 'Ash': tex.like('ash'), 'Steel': tex.like('steel'), 'Brass': tex.like('brass'), 'Boot': tex.like('leather')}, size=256)
f.done(lods=[.5])
f.clip('Walk', loop=True).walk(1.4)
s = f.clip('Sit')
s.scene({'bench': solid.box((1.1, .4, .45), at=(0, .42, .225), bev=.01)})
s.go('sit', hold=.4)
";

fn made(e: &Engine, text: &str) -> Made {
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0)
}

fn bytes(m: &Made) -> Vec<Vec<u8>> { std::iter::once(&m.figure).chain(&m.lods).map(|f| relay_art::rig::glb::write(f)).collect() }

/// What of two figures is not the same.
fn unlike(a: &Made, b: &Made) -> Vec<String> {
    let mut out = Vec::new();
    for (k, (a, b)) in std::iter::once((&a.figure, &b.figure)).chain(a.lods.iter().zip(&b.lods)).enumerate() {
        let mut say = |what: &str, same: bool| if !same { out.push(format!("{k}: {what}")) };
        say("points", a.mesh.positions == b.mesh.positions);
        say("faces", a.mesh.corner_verts == b.mesh.corner_verts);
        say("weights", a.skin == b.skin);
        say("bones", a.joints.len() == b.joints.len() && a.joints.iter().zip(&b.joints).all(|(a, b)| a.name == b.name && a.parent == b.parent && a.rest == b.rest));
        say("shapes", a.morphs.len() == b.morphs.len() && a.morphs.iter().zip(&b.morphs).all(|(a, b)| a.name == b.name && a.moves == b.moves));
        say("hair", a.grooms.len() == b.grooms.len() && a.grooms.iter().zip(&b.grooms).all(|(a, b)| a == b));
        say("materials", a.mats == b.mats);
        for (a, b) in a.clips.iter().zip(&b.clips) {
            say(&format!("{} frames", a.name), a.frames == b.frames);
            say(&format!("{} shapes", a.name), a.morphs == b.morphs);
            say(&format!("{} all", a.name), a == b);
        }
        for (a, b) in a.maps.iter().flat_map(|m| m.all()).zip(b.maps.iter().flat_map(|m| m.all())) { for (x, y) in a.files.iter().zip(&b.files) { say(&format!("{} {:?}", a.material, x.0), x == y) } }
    }
    out
}

/// One test: the folder and what is worth keeping are the whole program's.
#[test]
fn what_is_read_back_is_what_would_be_made() {
    let room = Room::new("disk");
    let dir = room.to_path_buf();
    shelf::worth(0);
    let plain = |text: &str| { tex::shelf::keep_in(None, 0.); made(&Engine::default(), text) };
    let kept = |text: &str| {
        tex::shelf::keep_in(Some(dir.clone()), 0.);
        let m = made(&Engine::new(cache::Cache::new(256 << 20, Some(dir.clone()))), text);
        shelf::settled();
        m
    };
    // What was made for a call, by its kind.
    let news = |text: &str| {
        let had = shelf::puts();
        let m = kept(text);
        let new: Vec<String> = shelf::puts().into_iter().filter(|(k, n)| had.get(k) != Some(n)).map(|x| x.0).collect();
        (m, new)
    };
    kept(TEXT);
    let first = plain(TEXT);
    let (again, new) = news(TEXT);
    assert!(new.is_empty(), "made again: {new:?}");
    assert!(bytes(&again) == bytes(&first), "read back it is another: {:?}", unlike(&again, &first));
    for kind in ["bodies", "clips", "mended", "hair", "rooms", "cards", "baked", "probes", "maps"] { assert!(std::fs::read_dir(dir.join(kind)).is_ok_and(|d| d.count() > 0), "no {kind} were kept") }
    // One thing at a time, each from where the one before it left the folder.
    // With what may be made for it, where that is known: no more than has to do with it.
    // Where a move goes says which faces of clothes are ever seen, and hair grows on those that are.
    let (paint, hair, move_, any) = (Some(&["painted"][..]), Some(&["painted", "cards"][..]), Some(&["clips", "swung", "mended", "swayed", "hair", "rooms", "cards"][..]), None);
    let edits: [(&str, &str, Option<&[&str]>); 8] = [("color='#59626b'", "color='#6b5a50'", paint), ("'brown'", "'black'", hair), ("at='chest'", "at='belly'", any), ("walk(1.4)", "walk(1.1)", move_),
        ("at=(0, .42", "at=(0, .47", move_), ("'cotton', step", "'cotton', sleeve=.5, step", any), (".34, at", ".40, at", any), ("size=256", "size=512", Some(&["baked", "painted", "probes", "cards", "size"]))];
    let mut had = vec![bytes(&first)];
    for (a, b, may) in edits {
        let text = TEXT.replace(a, b);
        assert_ne!(text, TEXT, "{a}");
        let (now, made) = news(&text);
        eprintln!("{b}: {made:?}");
        if let Some(may) = may { assert!(made.iter().all(|m| may.contains(&m.as_str())), "{b}: made {made:?}, and {may:?} is all it has to do with") }
        let anew = plain(&text);
        let (new, now) = (bytes(&anew), (bytes(&now), now));
        assert!(now.0 == new, "{b}: another than one made anew: {:?}", unlike(&now.1, &anew));
        let now = now.0;
        assert!(!had.contains(&now), "{b}: what was there before the edit");
        had.push(now);
    }
    // A file that was cut short or changed is not read.
    for f in ["bodies", "clips", "mended", "hair", "rooms", "cards", "baked", "probes"].iter().flat_map(|k| std::fs::read_dir(dir.join(k)).unwrap()).map(|f| f.unwrap().path()) {
        let mut b = std::fs::read(&f).unwrap();
        let n = b.len() / 2;
        b[n] ^= 1;
        std::fs::write(&f, b).unwrap();
    }
    assert!(bytes(&kept(TEXT)) == bytes(&first));
    // The smoke of a picture too, and none of another moment.
    let plume = relay_art::fluid::plume::Plume { n: [32, 32, 64], fine: 2, points: 60_000, ..relay_art::fluid::plume::Plume::named("smoke").unwrap() };
    let smoke = |step: usize| {
        relay_art::keep::within(0, &[relay_art::keep::next()]);
        let had = shelf::puts().get("smoke").copied().unwrap_or(0);
        let c = plume.at(&[step], &[]).remove(0);
        shelf::settled();
        (c, shelf::puts().get("smoke").copied().unwrap_or(0) - had)
    };
    let (a, b, c) = (smoke(20), smoke(20), smoke(24));
    assert!(a.0 == b.0 && a.0 != c.0 && !std::sync::Arc::ptr_eq(&a.0, &b.0));
    assert_eq!((a.1, b.1, c.1), (1, 0, 1), "made, read, made");
}
