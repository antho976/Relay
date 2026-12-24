//! Layers cut, copied and pasted: within a page, between pages and designs, and between this
//! window and v4's, which write the same thing on the clipboard ([`KIND`]) beside the layers'
//! words for any other program. The layers go there twice: as they draw, for another design, and
//! as they are stored, naming the design's own colours and styles, for a paste back into it. A
//! picture on the clipboard (or the files of some) is pasted as image layers, words as a text.
//!
//! The toolkit's clipboard offers words and pictures only, so layers go by the compositor's
//! (`wl-clipboard-rs`), off the window's thread. Where there is none that a program may write,
//! what was copied last is remembered here, and pasted while its words are still the clipboard's.
use super::{Design, Fit, Read, moves};
use crate::canvas::Picture;
use gpui::{ClipboardEntry, Context, ImageFormat};
use relay_bus::design::{MAX_TEXT, Node, NodeKind, NodeOp, Sizing, Styles};
use relay_bus::ops::design::AssetAddOut;
use relay_client::design::layout::Placed;
use relay_client::design::{Rect, Scene, edit, names, shapes};
use serde_json::{Value, json};
use std::collections::HashMap;
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::atomic::{AtomicU32, Ordering::Relaxed};
use std::sync::{Arc, Mutex};

/// What layers on the clipboard are called, as v4 calls them.
const KIND: &str = "application/x-relay-design+json";

/// How far a paste stands from what it would lie exactly on, and an artboard from the one before.
const BESIDE: f64 = 16.;
const BETWEEN: f64 = 80.;

/// A picture pasted is no longer than this either way: a screenshot of a large screen would
/// cover the page.
const LONGEST: f64 = 960.;

/// The most of the clipboard that is read.
const MOST: u64 = 64 << 20;

/// Whether the clipboard took what was copied.
#[derive(Clone, Copy, PartialEq)]
enum Stands {
    Going,
    Taken,
    Refused,
}

/// What was copied last in this window.
struct Copied {
    layers: Arc<Vec<u8>>,
    words: String,
    stands: Stands,
}

static LAST: Mutex<Option<Copied>> = Mutex::new(None);

fn last() -> std::sync::MutexGuard<'static, Option<Copied>> {
    LAST.lock().unwrap_or_else(std::sync::PoisonError::into_inner)
}

/// Puts every kind of `kinds` on the compositor's clipboard at once. `false` where it takes none
/// from a program that has not just been typed in (not every compositor has the protocol).
pub(super) fn offer(kinds: Vec<(&'static str, Vec<u8>)>) -> bool {
    use wl_clipboard_rs::copy::{MimeSource, MimeType, Options, Source};
    let sources = kinds.into_iter().map(|(kind, bytes)| MimeSource { source: Source::Bytes(bytes.into_boxed_slice()), mime_type: MimeType::Specific(kind.to_string()) }).collect();
    Options::new().copy_multi(sources).inspect_err(|error| eprintln!("design: the clipboard did not take it: {error}")).is_ok()
}

/// The layers on the compositor's clipboard; `Ok(None)` when it holds something else, and `Err`
/// when it cannot be asked.
fn offered() -> Result<Option<Vec<u8>>, ()> {
    use std::io::Read as _;
    use wl_clipboard_rs::paste::{ClipboardType, Error, MimeType, Seat, get_contents};
    match get_contents(ClipboardType::Regular, Seat::Unspecified, MimeType::Specific(KIND)) {
        Ok((pipe, _)) => {
            let mut bytes = Vec::new();
            Ok(pipe.take(MOST).read_to_end(&mut bytes).ok().map(|_| bytes))
        }
        Err(Error::NoSeats | Error::ClipboardEmpty | Error::NoMimeType) => Ok(None),
        Err(_) => Err(()),
    }
}

/// `ids` as the clipboard holds them, and their words.
fn written(scene: &Scene, placed: &Placed, design: i64, ids: &[String]) -> Option<(Value, String)> {
    let linked = edit::gather(scene, placed, ids);
    if linked.is_empty() {
        return None;
    }
    let nodes = edit::baked(scene, &linked);
    let words: Vec<&str> = nodes.iter().filter_map(|node| node.text.as_deref()).filter(|text| !text.is_empty()).collect();
    let list = |nodes: &[Node]| Value::Array(nodes.iter().map(|node| Value::Object(node.to_map())).collect());
    Some((json!({"relay_design": 1, "design": design, "nodes": list(&nodes), "linked": list(&linked)}), words.join("\n")))
}

/// The layers `clip` holds for a design: as they were stored, when they were copied from it and
/// it still has every colour and style they name; else as they drew.
fn read(clip: &Value, design: i64, styles: &Styles) -> Vec<Node> {
    let list = |nodes: &Value| -> Option<Vec<Node>> { nodes.as_array()?.iter().map(|node| Node::read(node.clone()).ok()).collect() };
    let linked = (clip["design"].as_i64() == Some(design)).then(|| list(&clip["linked"])).flatten();
    linked.filter(|nodes| nodes.iter().all(|node| styles.check(node).is_ok())).or_else(|| list(&clip["nodes"])).unwrap_or_default()
}

/// Where a paste goes that was not given a place: into the frame or group picked, beside the
/// layers picked when they are together in one; with nothing picked, on the artboard in the middle
/// of the view, else on the page.
fn onto(scene: &Scene, placed: &Placed, &There { page, picked, middle, .. }: &There) -> String {
    if picked.is_empty() {
        let open = |id: &&String| scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame && !node.is_locked() && !node.is_hidden()) && placed.rect(id).is_some_and(|r| r.contains(middle.0, middle.1));
        return scene.children(page).iter().rev().find(open).map_or(page, String::as_str).to_string();
    }
    if let [one] = picked && scene.node(one).is_some_and(|node| matches!(node.kind, NodeKind::Frame | NodeKind::Group) && !node.is_locked()) {
        return one.clone();
    }
    let mut parents = picked.iter().map(|id| scene.parent(id));
    let first = parents.next().flatten().filter(|first| parents.all(|parent| parent == Some(first)));
    first.unwrap_or(page).to_string()
}

/// The page something is pasted on: what is picked there, the point it was asked for at, if one
/// was, and the middle of what is in view.
struct There<'a> {
    page: &'a str,
    picked: &'a [String],
    at: Option<(f64, f64)>,
    middle: (f64, f64),
}

/// How big a layer is, about: a text as wide as its words stores no size of its own.
fn about(node: &Node) -> (f64, f64) {
    let (size, text) = (node.font_size.unwrap_or(16.), node.text.as_deref().unwrap_or_default());
    let long = text.lines().map(|line| line.chars().count()).max().unwrap_or(0) as f64;
    let or = |side: f64, words: f64| if side > 0. || node.kind != NodeKind::Text { side } else { words };
    (or(node.w, long * size * 0.5), or(node.h, text.lines().count() as f64 * size * node.line_height.unwrap_or(1.3)))
}

/// The edits that put `nodes` on the page, and the new layers they stand in: with their corner at
/// the point asked for; else where they were when they fit there, or in the middle of the view;
/// never exactly on a layer that is the same. An artboard goes beside those there are.
fn pasted(scene: &mut Scene, placed: &Placed, nodes: &[Node], there: &There) -> (Vec<NodeOp>, Vec<String>) {
    let roots: Vec<&Node> = nodes.iter().filter(|node| node.parent.as_deref().is_none_or(|parent| !nodes.iter().any(|other| other.id == parent))).collect();
    let Some(bounds) = Rect::bounds(roots.iter().map(|node| { let (w, h) = about(node); Rect::new(node.x, node.y, w, h) }).collect::<Vec<_>>().iter()) else { return Default::default() };
    let mut target = there.at.map_or_else(|| onto(scene, placed, there), |at| moves::lands(scene, placed, there.page, at, &[]));
    // Artboards go beside the others, not into the one in view.
    let boards = roots.iter().all(|node| node.kind == NodeKind::Frame);
    if there.at.is_none() && there.picked.is_empty() && boards {
        target = there.page.to_string();
    }
    // A frame copied and still picked is not pasted into itself.
    if there.at.is_none() && let Some(root) = roots.iter().find(|node| node.id == target) {
        target = root.parent.clone().filter(|parent| scene.node(parent).is_some()).unwrap_or_else(|| there.page.to_string());
    }
    let same = roots.iter().all(|node| node.parent.as_deref() == Some(target.as_str()) && scene.node(&node.id).is_some());
    let (mut dx, mut dy) = if let Some(at) = there.at {
        let (at, from) = (shapes::to_local(scene, placed, &target, at.0, at.1), placed.origin(&target));
        ((at.0 - from.0 - bounds.x).round(), (at.1 - from.1 - bounds.y).round())
    } else if same {
        (0., 0.)
    } else if target == there.page || there.picked.is_empty() {
        let (at, from) = (shapes::to_local(scene, placed, &target, there.middle.0, there.middle.1), placed.origin(&target));
        ((at.0 - from.0 - bounds.cx()).round(), (at.1 - from.1 - bounds.cy()).round())
    } else if placed.rect(&target).is_some_and(|r| bounds.x >= 0. && bounds.y >= 0. && bounds.x < r.w && bounds.y < r.h) {
        (0., 0.)
    } else {
        (BESIDE - bounds.x, BESIDE - bounds.y)
    };
    if there.at.is_none() && !edit::lays_out(scene, &target) {
        let beside: Vec<&Node> = scene.children(&target).iter().filter_map(|id| scene.stored(id)).collect();
        if target == there.page && boards {
            let boards: Vec<&Rect> = scene.children(&target).iter().filter_map(|id| placed.rects.get(id.as_str())).collect();
            // Each step goes past one of them, so there are no more steps than there are.
            for _ in 0..boards.len() {
                let Some(on) = boards.iter().find(|r| r.intersects(&bounds.translate(dx, dy))) else { break };
                dx = (on.right() + BETWEEN - bounds.x).round();
            }
        } else {
            let lies = |node: &Node, dx: f64, dy: f64| beside.iter().any(|other| other.kind == node.kind && (other.x, other.y, other.w, other.h) == ((node.x + dx).round(), (node.y + dy).round(), node.w, node.h));
            for _ in 0..200 {
                if !roots.iter().any(|node| lies(node, dx, dy)) {
                    break;
                }
                (dx, dy) = (dx + BESIDE, dy + BESIDE);
            }
        }
    }
    edit::clone_into(scene, nodes, &target, None, dx, dy)
}

/// Pasted words as a text layer: its corner at the point asked for, or in the middle of the view.
fn worded(scene: &mut Scene, placed: &Placed, words: &str, there: &There) -> Option<(NodeOp, String)> {
    let words = words.trim_end();
    if !names::visible(words) {
        return None;
    }
    let (words, _) = names::cut_text(words, MAX_TEXT);
    let target = there.at.map_or_else(|| onto(scene, placed, there), |at| moves::lands(scene, placed, there.page, at, &[]));
    let at = there.at.unwrap_or(there.middle);
    let (at, from) = (shapes::to_local(scene, placed, &target, at.0, at.1), placed.origin(&target));
    let mut node = Node::new(NodeKind::Text);
    (node.id, node.x, node.y) = (scene.fresh_id(NodeKind::Text), (at.0 - from.0).round(), (at.1 - from.1).round());
    node.parent = Some(target);
    if words.chars().count() > 60 {
        (node.w, node.w_sizing) = (360., Some(Sizing::Fixed));
    }
    node.text = Some(words);
    let id = node.id.clone();
    Some((NodeOp::Add { node, index: None }, id))
}

/// A picture the engine keeps for the design now: what it answered, what the layer is called, and
/// the picture itself.
type Kept = (AssetAddOut, Option<String>, Option<Read>);

/// The edits that show `pictures`, side by side.
fn pictured(scene: &mut Scene, placed: &Placed, pictures: &[Kept], there: &There) -> (Vec<NodeOp>, Vec<String>) {
    let target = there.at.map_or_else(|| onto(scene, placed, there), |at| moves::lands(scene, placed, there.page, at, &[]));
    let from = placed.origin(&target);
    let (mut x, y) = there.at.unwrap_or(there.middle);
    let mut made = (Vec::new(), Vec::new());
    for (kept, name, _) in pictures {
        let share = (LONGEST / f64::from(kept.w.max(kept.h).max(1))).min(1.);
        let (w, h) = ((f64::from(kept.w) * share).round().max(1.), (f64::from(kept.h) * share).round().max(1.));
        let corner = if there.at.is_some() { (x, y) } else { (x - w / 2., y - h / 2.) };
        let at = shapes::to_local(scene, placed, &target, corner.0, corner.1);
        let mut node = Node::new(NodeKind::Image);
        (node.id, node.parent, node.name, node.src) = (scene.fresh_id(NodeKind::Image), Some(target.clone()), name.clone(), Some(kept.src.clone()));
        (node.x, node.y, node.w, node.h) = ((at.0 - from.0).round(), (at.1 - from.1).round(), w, h);
        x += w + 24.;
        made.1.push(node.id.clone());
        made.0.push(NodeOp::Add { node, index: None });
    }
    made
}

/// Where a pasted picture is written until the engine has its own copy: memory that goes with the
/// login, in a folder only the person reads.
fn put_down(bytes: &[u8], kind: &str) -> Option<PathBuf> {
    use std::os::unix::fs::DirBuilderExt;
    static SERIAL: AtomicU32 = AtomicU32::new(0);
    let dir = std::env::var_os("XDG_RUNTIME_DIR").map_or_else(std::env::temp_dir, PathBuf::from).join("relay-v5");
    std::fs::DirBuilder::new().recursive(true).mode(0o700).create(&dir).ok()?;
    let path = dir.join(format!("design-paste-{}-{}.{kind}", std::process::id(), SERIAL.fetch_add(1, Relaxed)));
    std::fs::write(&path, bytes).ok()?;
    Some(path)
}

/// What a paste brings that is no layers.
enum Brings {
    /// Pictures: their files, whether the file is this window's to remove, and a name.
    Files(Vec<(PathBuf, bool, Option<String>)>),
    Pasted(Vec<(Vec<u8>, &'static str)>),
    Words(String),
}

impl Design {
    /// Puts what is picked on the clipboard. Says whether there was anything to.
    pub(super) fn copy(&mut self, cx: &mut Context<Self>) -> bool {
        let (Some((scene, placed)), Some(shown)) = (self.page(), &self.shown) else { return false };
        let Some((clip, words)) = written(&scene, &placed, shown.id, &shown.selected) else { return false };
        let layers = Arc::new(serde_json::to_vec(&clip).unwrap_or_default());
        *last() = Some(Copied { layers: layers.clone(), words: words.clone(), stands: Stands::Going });
        cx.spawn(async move |_, cx| {
            let (mine, text) = (layers.clone(), words.clone());
            let taken = cx.background_executor().spawn(async move {
                let mut kinds = vec![(KIND, mine.to_vec())];
                if !text.is_empty() {
                    kinds.extend(["text/plain;charset=utf-8", "text/plain", "UTF8_STRING"].map(|kind| (kind, text.clone().into_bytes())));
                }
                offer(kinds)
            }).await;
            let newest = {
                let mut last = last();
                let copied = last.as_mut().filter(|copied| Arc::ptr_eq(&copied.layers, &layers));
                copied.map(|copied| copied.stands = if taken { Stands::Taken } else { Stands::Refused }).is_some()
            };
            if newest && !taken {
                cx.update(|cx| cx.write_to_clipboard(gpui::ClipboardItem::new_string(words)));
            }
        }).detach();
        true
    }

    /// Pastes what the clipboard holds: at a point of the page, or where pastes go.
    pub(super) fn paste(&mut self, at: Option<(f64, f64)>, cx: &mut Context<Self>) {
        let Some(design) = self.shown.as_ref().filter(|_| self.editable()).map(|shown| shown.id) else { return };
        cx.spawn(async move |this, cx| {
            // Copied a moment ago, it may not be on the clipboard yet.
            let going = last().as_ref().filter(|copied| copied.stands == Stands::Going).map(|copied| copied.layers.to_vec());
            let layers = match going {
                Some(layers) => Ok(Some(layers)),
                None => cx.background_executor().spawn(async { offered() }).await,
            };
            this.update(cx, |this, cx| {
                if this.shown.as_ref().is_none_or(|shown| shown.id != design) || !this.editable() {
                    return;
                }
                let words = || cx.read_from_clipboard().and_then(|item| item.text()).unwrap_or_default();
                let layers = layers.unwrap_or_else(|()| last().as_ref().filter(|copied| copied.stands == Stands::Refused && copied.words == words()).map(|copied| copied.layers.to_vec()));
                match layers.and_then(|layers| serde_json::from_slice::<Value>(&layers).ok()) {
                    Some(clip) => this.paste_layers(&clip, at, cx),
                    None => this.paste_other(design, at, cx),
                }
            }).ok();
        }).detach();
    }

    /// Runs `make` on a copy of the page with where a paste would go, and keeps and picks what it
    /// answers.
    fn put(&mut self, at: Option<(f64, f64)>, make: impl FnOnce(&mut Scene, &Placed, &There) -> (Vec<NodeOp>, Vec<String>), cx: &mut Context<Self>) {
        self.settle(cx);
        let (Some((scene, placed)), Some(shown), Some(spot)) = (self.page(), &self.shown, self.spot.get()) else { return };
        let middle = self.camera.get().to_page(f64::from(f32::from(spot.size.width)) / 2., f64::from(f32::from(spot.size.height)) / 2.);
        let mut next = (*scene).clone();
        let (ops, made) = make(&mut next, &placed, &There { page: &shown.page, picked: &shown.selected, at, middle });
        if !ops.is_empty() && self.keep(ops, cx) {
            // Its artboard comes into view when it went somewhere out of it.
            if let Some(first) = made.first() {
                self.fit.set(Some(Fit::Reveal(first.clone())));
            }
            self.choose(made, cx);
        }
    }

    fn paste_layers(&mut self, clip: &Value, at: Option<(f64, f64)>, cx: &mut Context<Self>) {
        let Some(shown) = &self.shown else { return };
        let nodes = read(clip, shown.id, shown.scene.styles());
        if nodes.is_empty() {
            return self.say("What was copied could not be read.", cx);
        }
        self.put(at, |scene, placed, there| pasted(scene, placed, &nodes, there), cx);
    }

    fn paste_other(&mut self, design: i64, at: Option<(f64, f64)>, cx: &mut Context<Self>) {
        let (mut pasted, mut files, mut words, mut unread) = (Vec::new(), Vec::new(), String::new(), false);
        for entry in cx.read_from_clipboard().iter().flat_map(|item| item.entries()) {
            match entry {
                ClipboardEntry::Image(picture) => match picture.format {
                    ImageFormat::Png => pasted.push((picture.bytes.clone(), "png")),
                    ImageFormat::Jpeg => pasted.push((picture.bytes.clone(), "jpg")),
                    ImageFormat::Gif => pasted.push((picture.bytes.clone(), "gif")),
                    ImageFormat::Webp => pasted.push((picture.bytes.clone(), "webp")),
                    ImageFormat::Svg => pasted.push((picture.bytes.clone(), "svg")),
                    _ => unread = true,
                },
                ClipboardEntry::ExternalPaths(paths) => files.extend(paths.paths().iter().filter(|path| takes(path))
                    .map(|path| (path.clone(), false, path.file_stem().and_then(|stem| names::layer_name(&stem.to_string_lossy()))))),
                ClipboardEntry::String(text) => words.push_str(text.text()),
            }
        }
        let brings = if !files.is_empty() { Brings::Files(files) } else if !pasted.is_empty() { Brings::Pasted(pasted) } else { Brings::Words(words) };
        match brings {
            Brings::Words(words) => {
                if !names::visible(&words) {
                    return self.say(if unread { "A picture of that kind cannot be pasted: copy it as PNG." } else { "Nothing is copied that can be pasted here." }, cx);
                }
                self.put(at, |scene, placed, there| worded(scene, placed, &words, there).map(|(op, id)| (vec![op], vec![id])).unwrap_or_default(), cx);
                if words.trim_end().chars().count() > MAX_TEXT {
                    self.say(format!("A text holds {MAX_TEXT} characters at most: the rest was left out."), cx);
                }
            }
            brings => self.paste_pictures(design, brings, at, cx),
        }
    }

    /// Gives pictures to the engine to keep, and shows them on the page once it has them.
    fn paste_pictures(&mut self, design: i64, brings: Brings, at: Option<(f64, f64)>, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let (kept, said) = cx.background_executor().spawn(async move {
                let files = match brings {
                    Brings::Files(files) => files,
                    Brings::Pasted(pasted) => pasted.iter().filter_map(|(bytes, kind)| Some((put_down(bytes, kind)?, true, Some("Pasted picture".to_string())))).collect(),
                    Brings::Words(_) => Vec::new(),
                };
                let (mut kept, mut said): (Vec<Kept>, Option<String>) = (Vec::new(), files.is_empty().then(|| "The picture could not be written to disk.".to_string()));
                for (path, ours, name) in files {
                    match link.read::<AssetAddOut>("design.asset.add", json!({"design_id": design, "path": path})) {
                        Ok(added) => {
                            let read = super::picture(std::path::Path::new(&added.path));
                            kept.push((added, name, read));
                        }
                        Err(refused) => said = Some(format!("The picture was not taken: {}", refused.words())),
                    }
                    if ours {
                        let _ = std::fs::remove_file(&path);
                    }
                }
                (kept, said)
            }).await;
            this.update(cx, |this, cx| {
                if this.shown.as_ref().is_none_or(|shown| shown.id != design) || !this.editable() {
                    return;
                }
                if !kept.is_empty() {
                    this.hold(&kept);
                    this.put(at, |scene, placed, there| pictured(scene, placed, &kept, there), cx);
                }
                if let Some(said) = said {
                    this.say(said, cx);
                }
            }).ok();
        }).detach();
    }

    /// The page shows these pictures too, before it is read again.
    fn hold(&mut self, kept: &[Kept]) {
        let Some(shown) = self.shown.as_mut() else { return };
        let mut pictures: HashMap<String, Picture> = shown.pictures.iter().filter_map(|(src, picture)| match picture {
            Picture::Ready(image, size) => Some((src.clone(), Picture::Ready(image.clone(), *size))),
            Picture::Missing => None,
        }).collect();
        pictures.extend(kept.iter().map(|(added, _, read)| (added.src.clone(), read.clone().map_or(Picture::Missing, |(image, size)| Picture::Ready(image, size)))));
        shown.pictures = Rc::new(pictures);
    }
}

/// Whether a file is a picture a design keeps, whose path the engine can be sent.
fn takes(path: &std::path::Path) -> bool {
    path.to_str().is_some() && path.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| matches!(ext.to_ascii_lowercase().as_str(), "png" | "jpg" | "jpeg" | "gif" | "webp" | "svg"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::{Measure, place};

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    fn scene() -> (Scene, Placed) {
        let styles = serde_json::from_value(json!({"colors": {"sea": "#2F6FED"}})).unwrap();
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 100, "y": 50, "w": 400, "h": 300},
            {"id": "card", "kind": "rect", "parent": "home", "x": 20, "y": 30, "w": 80, "h": 40, "fill": "$sea"},
            {"id": "title", "kind": "text", "parent": "home", "x": 20, "y": 90, "text": "Trips"},
            {"id": "next", "kind": "frame", "parent": "page-1", "x": 580, "y": 50, "w": 400, "h": 300},
        ])).unwrap()).with_styles(styles);
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    fn ids(ids: &[&str]) -> Vec<String> {
        ids.iter().map(|id| id.to_string()).collect()
    }

    fn put(clip: &Value, design: i64, picked: &[&str], at: Option<(f64, f64)>) -> (Scene, Vec<Node>) {
        let (mut next, placed) = scene();
        let picked = ids(picked);
        let nodes = read(clip, design, next.styles());
        let (ops, made) = pasted(&mut next, &placed, &nodes, &There { page: "page-1", picked: &picked, at, middle: (300., 200.) });
        next.apply_all(&ops).unwrap();
        let made = made.iter().map(|id| next.stored(id).unwrap().clone()).collect();
        (next, made)
    }

    #[test]
    fn layers_are_written_as_v4_writes_them_and_come_back_by_name_only_to_their_own_design() {
        let (scene, placed) = scene();
        let (clip, words) = written(&scene, &placed, 4, &ids(&["card", "title"])).unwrap();
        assert_eq!((clip["relay_design"].as_i64(), clip["design"].as_i64(), words.as_str()), (Some(1), Some(4), "Trips"));
        assert_eq!((clip["nodes"][0]["fill"].as_str(), clip["linked"][0]["fill"].as_str()), (Some("#2F6FED"), Some("$sea")));
        let fill = |design| read(&clip, design, scene.styles())[0].fill.clone();
        assert_eq!((fill(4).as_deref(), fill(5).as_deref()), (Some("$sea"), Some("#2F6FED")));
        assert!(read(&clip, 4, &Styles::default())[0].fill.as_deref() == Some("#2F6FED"), "its colour has gone: as it drew");
        assert!(written(&scene, &placed, 4, &[]).is_none());
    }

    #[test]
    fn a_paste_goes_where_it_is_asked_or_beside_what_it_was_copied_from() {
        let (scene, placed) = scene();
        let clip = written(&scene, &placed, 4, &ids(&["card"])).unwrap().0;
        let one = |picked: &[&str], at| { let (_, made) = put(&clip, 4, picked, at); (made[0].parent.clone().unwrap(), made[0].x, made[0].y) };
        assert_eq!(one(&["card"], None), ("home".into(), 36., 46.), "not exactly on it");
        assert_eq!(one(&["card", "title"], None), ("home".into(), 36., 46.), "they are both there");
        assert_eq!(one(&["next"], None), ("next".into(), 20., 30.), "where it stood in the other");
        assert_eq!(one(&[], Some((600., 70.))), ("next".into(), 20., 20.));
        // The middle of the view is on Home; its own card is there already.
        assert_eq!(one(&[], None), ("home".into(), 36., 46.));
        let clip = written(&scene, &placed, 4, &ids(&["card", "next"])).unwrap().0;
        assert_eq!(put(&clip, 5, &[], None).1[0].parent.as_deref(), Some("home"));
    }

    #[test]
    fn a_text_with_no_size_of_its_own_is_reckoned_by_its_words() {
        let node = |json: &str| serde_json::from_str::<Node>(json).unwrap();
        let (w, h) = about(&node(r#"{"id":"t","kind":"text","text":"Lisbon\nby","font_size":20}"#));
        assert_eq!((w, h.round()), (60., 52.));
        assert_eq!(about(&node(r#"{"id":"r","kind":"rect","w":30,"h":0}"#)), (30., 0.));
    }

    #[test]
    fn an_artboard_is_pasted_beside_the_others_and_not_into_itself() {
        let (scene, placed) = scene();
        let clip = written(&scene, &placed, 4, &ids(&["home"])).unwrap().0;
        let (next, made) = put(&clip, 4, &["home"], None);
        assert_eq!((made[0].parent.as_deref(), made[0].x, made[0].y), (Some("page-1"), 1060., 50.));
        assert_eq!(next.children(&made[0].id).len(), 2);
    }

    #[test]
    fn words_and_pictures_become_layers() {
        let (mut next, placed) = scene();
        let there = There { page: "page-1", picked: &[], at: Some((120., 60.)), middle: (0., 0.) };
        let (op, id) = worded(&mut next, &placed, "Lisbon\n", &there).unwrap();
        next.apply_all(&[op]).unwrap();
        let text = next.node(&id).unwrap();
        assert_eq!((text.text.as_deref(), text.parent.as_deref(), text.x, text.y), (Some("Lisbon"), Some("home"), 20., 10.));
        assert!(worded(&mut next, &placed, " \n", &there).is_none());
        let added = |w, h| AssetAddOut { src: "0123456789abcdef0123.png".into(), path: String::new(), w, h, model: None };
        let there = There { page: "page-1", picked: &[], at: None, middle: (1000., 1000.) };
        let (ops, made) = pictured(&mut next, &placed, &[(added(1920, 1080), None, None), (added(100, 50), Some("Logo".into()), None)], &there);
        next.apply_all(&ops).unwrap();
        let first = next.node(&made[0]).unwrap();
        assert_eq!((first.x, first.y, first.w, first.h, next.node(&made[1]).unwrap().w), (520., 730., 960., 540., 100.));
    }
}
