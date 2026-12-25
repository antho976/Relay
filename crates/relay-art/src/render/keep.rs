//! What pictures are made of, kept for the next one: models as they were read, and their materials with the pictures on
//! them unpacked. Whoever looks, changes a word and looks again waits for what changed alone; and what lies here in the
//! same place as before the graphics card knows without a look at it.

use super::material::{of_look, Material};
use crate::rig::{Clip, Figure};
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::{Duration, Instant};

/// After so long without a picture all of it is let go of.
const QUIET: Duration = Duration::from_secs(90);
/// The most of it that is kept, where a machine has not much more memory, and of how many models.
const BYTES: usize = 768 << 20;
const MANY: usize = 512;

/// A model's materials, and what is to be said of them.
type Look = (Vec<Material>, Vec<String>);

/// A clip, and the time in it.
type Posed = (Option<String>, u32);

struct Kept {
    /// What it was read from, when that is known.
    key: Option<[u8; 32]>,
    figure: Arc<Figure>,
    look: Option<Look>,
    /// What is broken in it as it stood lately.
    broken: Vec<(Posed, Vec<String>)>,
    bytes: usize,
    used: Instant,
}

/// The one used last comes last.
static KEPT: Mutex<Vec<Kept>> = Mutex::new(Vec::new());

fn kept() -> MutexGuard<'static, Vec<Kept>> {
    KEPT.lock().unwrap_or_else(|e| e.into_inner())
}

/// The model `key` says all of, read when it is not here.
pub fn figure<E>(key: [u8; 32], read: impl FnOnce() -> Result<Arc<Figure>, E>) -> Result<Arc<Figure>, E> {
    if let Some(f) = again(|k| k.key == Some(key)).map(|k| k.figure) {
        return Ok(f);
    }
    let figure = read()?;
    put(Kept { key: Some(key), bytes: size(&figure, None), figure: figure.clone(), look: None, broken: Vec::new(), used: Instant::now() });
    Ok(figure)
}

/// The materials of a model, their pictures unpacked once.
pub fn look(of: &Arc<Figure>) -> Look {
    let had = again(|k| Arc::ptr_eq(&k.figure, of));
    if let Some(l) = had.as_ref().and_then(|k| k.look.clone()) {
        return l;
    }
    let mut notes = Vec::new();
    let look = (of_look(&of.look, &of.mats, &mut notes), notes);
    let (key, broken) = had.map_or((None, Vec::new()), |k| (k.key, k.broken));
    put(Kept { key, bytes: size(of, Some(&look)), figure: of.clone(), look: Some(look.clone()), broken, used: Instant::now() });
    look
}

/// What is broken in a model as it stands at `time` of a clip ([`crate::rig::broken::posed`]), looked for once.
pub fn broken(of: &Arc<Figure>, clip: Option<&Clip>, time: f32) -> Vec<String> {
    let at = (clip.map(|c| c.name.clone()), clip.map_or(0, |_| time.to_bits()));
    if let Some(b) = again(|k| Arc::ptr_eq(&k.figure, of)).and_then(|k| k.broken.into_iter().find(|b| b.0 == at)) { return b.1 }
    let found = crate::rig::broken::posed(of, clip, time);
    if let Some(k) = kept().iter_mut().find(|k| Arc::ptr_eq(&k.figure, of)) {
        k.broken.insert(0, (at, found.clone()));
        k.broken.truncate(8);
    }
    found
}

/// Hair as it lay in the last pictures, by all that says how: another camera and another colour have the same.
type Lain = ([u8; 32], Arc<super::hair::Lie>, Instant);
static LIES: Mutex<Vec<Lain>> = Mutex::new(Vec::new());
/// The most bytes of it that are kept, where a machine has not much more memory.
const LAIN: usize = 384 << 20;

pub fn lie(key: [u8; 32], make: impl FnOnce() -> super::hair::Lie) -> Arc<super::hair::Lie> {
    let held = || LIES.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(l) = held().iter_mut().find(|l| l.0 == key) { l.2 = Instant::now(); return l.1.clone() }
    let made = Arc::new(make());
    let mut all = held();
    all.retain(|l| l.0 != key);
    all.sort_by_key(|l| l.2);
    all.push((key, made.clone(), Instant::now()));
    while all.iter().map(|l| l.1.bytes()).sum::<usize>() > crate::shelf::room(LAIN, 20) { all.remove(0); }
    drop(all);
    sweep();
    made
}

/// One of them, which is then the last used.
fn again(is: impl Fn(&Kept) -> bool) -> Option<Kept> {
    let mut all = kept();
    let i = all.iter().position(is)?;
    let mut k = all.remove(i);
    k.used = Instant::now();
    let same = Kept { key: k.key, figure: k.figure.clone(), look: k.look.clone(), broken: k.broken.clone(), ..k };
    all.push(k);
    Some(same)
}

fn put(new: Kept) {
    let mut all = kept();
    all.retain(|k| !Arc::ptr_eq(&k.figure, &new.figure) && (k.key.is_none() || k.key != new.key));
    all.push(new);
    while all.len() > 1 && (all.len() > MANY || all.iter().map(|k| k.bytes).sum::<usize>() > crate::shelf::room(BYTES, 10)) {
        all.remove(0);
    }
    drop(all);
    sweep();
}

/// Bytes a model takes, about.
fn size(f: &Figure, look: Option<&Look>) -> usize {
    let mut seen = Vec::new();
    let pictures: usize = look.iter().flat_map(|l| &l.0).flat_map(Material::pictures).filter(|p| { let at = Arc::as_ptr(p); !seen.contains(&at) && { seen.push(at); true } }).map(|p| p.whole().2.len()).sum();
    f.mesh.corners() * 48 + f.mesh.positions.len() * 12 + f.look.images.iter().map(|i| i.2.len()).sum::<usize>() + pictures
}

/// One thread looks after them while there are any.
fn sweep() {
    use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
    static ON: AtomicBool = AtomicBool::new(false);
    if ON.swap(true, SeqCst) {
        return;
    }
    let made = std::thread::Builder::new().name("render-quiet".into()).spawn(|| loop {
        std::thread::sleep(Duration::from_secs(5));
        LIES.lock().unwrap_or_else(|e| e.into_inner()).retain(|l| l.2.elapsed() < QUIET);
        let mut all = kept();
        if all.iter().all(|k| k.used.elapsed() >= QUIET) && LIES.lock().unwrap_or_else(|e| e.into_inner()).is_empty() {
            all.clear();
            ON.store(false, SeqCst);
            return;
        }
    });
    if made.is_err() {
        ON.store(false, SeqCst);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_model_is_read_once_and_not_kept_for_ever() {
        let read = |name: &str| -> Result<Arc<Figure>, String> { Ok(Arc::new(Figure { name: name.into(), mats: vec!["M_Gold".into()], ..Default::default() })) };
        let a = figure([250; 32], || read("a")).unwrap();
        let b = figure([250; 32], || Err("read twice".to_string())).unwrap();
        assert!(Arc::ptr_eq(&a, &b));
        assert_eq!(look(&a).0.len(), 1);
        assert!(kept().iter().any(|k| k.key == Some([250; 32]) && k.look.is_some()));
        assert!(broken(&a, None, 1.).is_empty());
        look(&a);
        assert!(kept().iter().any(|k| Arc::ptr_eq(&k.figure, &a) && k.broken == [((None, 0), vec![])]), "what is wrong with it is looked for once, whatever the time where it has no clip");
        assert!(figure([251; 32], || Err::<Arc<Figure>, _>("broken")).is_err());
        assert!(!kept().iter().any(|k| k.key == Some([251; 32])), "what could not be read is tried again");
    }
}
