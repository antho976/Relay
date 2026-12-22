//! What a reply points at, as cards among its words (`relay_chat::links`): a design or a 3D model
//! with its picture and the key that opens it in the Design tab, a file, what changed in one, a
//! video, a picture. A picture is asked for when its card is first drawn, made off the window's
//! thread at the size it is shown, and again when what it shows changed and the card is drawn.
//! [`HELD_PICTURES`] pictures are kept at most, and none when the chat leaves the window. A video
//! file in the folder is a poster that plays in the card (`player`), [`PLAYS`] wide once played.
use std::cell::Cell;
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::Arc;
use std::sync::atomic::{AtomicU64, AtomicUsize, Ordering::Relaxed};
use std::time::Duration;

use gpui::{BackgroundExecutor, Context, Div, Entity, EventEmitter, FontWeight, MouseButton, ObjectFit, RenderImage, SharedString, Stateful, Window, div, img, prelude::*, px, rgb};
use relay_chat::links::Place;
use serde_json::json;

use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::player::{Played, Player, Postered};
use crate::theme::*;

/// How wide a card is, alone and beside another, and its plate's width for its height.
pub const WIDE: f32 = 440.;
pub const PAIRED: f32 = 354.;
/// How wide a video plays in its card.
pub const PLAYS: f32 = 640.;
const PLATE: f32 = 16. / 9.;
/// The most cards that keep their pictures; of the rest, those
/// out of view and drawn longest ago give theirs back.
pub const HELD_PICTURES: usize = 12;
/// The tallest a picture of the agent's own is shown.
const TALLEST: f32 = 320.;

/// A card was pressed: the window opens what it points at.
#[derive(Clone)]
pub struct Pressed(pub Place);
/// A card has a new picture: the chat looks at how many are held.
pub struct Pictured;

/// What a card shows over its line.
enum Look {
    /// Not read yet.
    Nothing,
    Still(Arc<RenderImage>),
    /// There is no picture of it, for this reason when one is worth saying.
    None(Option<SharedString>),
}

pub struct Card {
    link: Arc<Link>,
    to: Place,
    /// What the agent called it.
    words: String,
    /// Where a picture's path starts from.
    root: String,
    title: SharedString,
    /// What follows the title: a file's folder, a video's length.
    about: SharedString,
    /// Lines added and taken away in a file the chat changed.
    figures: (u32, u32),
    /// How wide it is drawn: another card beside it makes it narrower, and its picture is kept.
    pub wide: f32,
    look: Look,
    /// What a press opens in the machine's own player or viewer.
    file: Option<PathBuf>,
    /// What it pointed at was deleted: there is nothing to open.
    gone: bool,
    reading: bool,
    stale: bool,
    /// How many times it gave its picture back: a read under way since then keeps none.
    forgot: u64,
    /// When it was last drawn, counted over every card.
    pub seen: u64,
    /// A video file's player, made when the card is first drawn, and whether it holds a picture.
    player: Option<(Entity<Player>, Rc<Cell<bool>>)>,
    /// It has played: the card is [`PLAYS`] wide.
    played: bool,
}

impl EventEmitter<Pressed> for Card {}
impl EventEmitter<Pictured> for Card {}

static DRAWN: AtomicU64 = AtomicU64::new(0);

/// How many times a card has been drawn, over every chat.
pub fn drawn() -> u64 {
    DRAWN.load(Relaxed)
}

/// A picture off the engine's file or the agent's, in the painter's order (blue first): cut to its
/// top when `cut` and it is taller than the box `fit` (pixels across, down) lets it be read, then
/// made small enough to fit that box, never larger.
pub fn painted(path: &Path, cut: bool, fit: (u32, u32)) -> Option<Arc<RenderImage>> {
    let mut pixels = crate::attach::decoded(&crate::attach::read(path)?)?;
    let (w, h) = (pixels.width(), pixels.height());
    if cut && w < h {
        let tall = ((w as f32 * fit.1 as f32 / fit.0.max(1) as f32) as u32).clamp(1, h);
        pixels = pixels.crop_imm(0, 0, w, tall);
    }
    if pixels.width() > fit.0 || pixels.height() > fit.1 {
        pixels = pixels.thumbnail(fit.0, fit.1);
    }
    let mut pixels = pixels.into_rgba8();
    pixels.as_chunks_mut::<4>().0.iter_mut().for_each(|pixel| pixel.swap(0, 2));
    Some(Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])))
}

/// A design as the engine draws it for a box of `fit` pixels (across, down), at the size it is
/// shown: one layer of it, or its first artboard. The engine keeps the picture until the design
/// changes (`design.thumb`), so one seen before is a file read. A screen taller than it is wide
/// (a phone's) is cut to its top at the box's shape, where it can be read. `Err` says why there is
/// none.
pub fn still(link: &Link, design: i64, layer: Option<&str>, fit: (u32, u32)) -> Result<Arc<RenderImage>, Refused> {
    let mut ask = json!({"design_id": design, "w": fit.0, "h": fit.1});
    if let Some(layer) = layer {
        ask["node"] = json!(layer);
    }
    match link.call("design.thumb", ask) {
        Ok(drawn) => drawn["png"]["path"].as_str().and_then(|path| painted(Path::new(path), false, fit)).ok_or_else(|| Refused::local("Nothing is drawn in it yet.")),
        Err(refused) if refused.code == "bus.unknown_op" => rendered(link, design, layer, fit),
        Err(refused) => Err(refused),
    }
}

/// [`still`] on an engine from before `design.thumb` (run.sh leaves one that holds live sessions
/// running). Measured first, then drawn at the scale that
/// fills the box, as the engine allows (twice its own size at most), so a picture is never made
/// larger after. Read at once: the engine keeps a picture's file for a while only. A wider one
/// is whole, and so is a 3D model, which half shown is no picture of it.
fn rendered(link: &Link, design: i64, layer: Option<&str>, fit: (u32, u32)) -> Result<Arc<RenderImage>, Refused> {
    let first = match layer {
        Some(layer) => Some(layer.to_string()),
        None => link.call("design.find", json!({"design_id": design, "kind": ["frame"]}))?["ids"][0].as_str().map(str::to_string),
    };
    let mut ask = json!({"design_id": design, "png": false, "boxes_limit": 0});
    if let Some(first) = &first {
        ask["nodes"] = json!([first]);
    }
    let measured = link.call("design.render", ask.clone())?;
    let (w, h) = (measured["area"]["w"].as_f64().unwrap_or(0.).max(1.), measured["area"]["h"].as_f64().unwrap_or(0.).max(1.));
    // Asked of the few that would be cut: a frame's answer holds all that is in it.
    let whole = h <= w || first.as_ref().and_then(|first| link.call("design.get", json!({"design_id": design, "nodes": [first]})).ok())
        .is_some_and(|got| got["nodes"][0]["model"].is_object());
    let (across, down) = (fit.0 as f64, fit.1 as f64);
    let scale = if whole { (across / w).min(down / h) } else { across / w }.clamp(0.25, 2.);
    ask["png"] = json!(true);
    ask["scale"] = json!(scale);
    ask["max_side"] = json!(((w.max(h) * scale).ceil() as u32).clamp(64, 2560));
    let drawn = link.call("design.render", ask)?;
    drawn["png"]["path"].as_str().and_then(|path| painted(Path::new(path), !whole, fit)).ok_or_else(|| Refused::local("Nothing is drawn in it yet."))
}

/// Cards' pictures being drawn, of every chat. The engine keeps four renders waiting at most, for
/// the window and every agent together (`design.render.busy`): a reply of many designs has them
/// drawn in turn, two at a time.
static DRAWING: AtomicUsize = AtomicUsize::new(0);
const DRAWN_AT_ONCE: usize = 2;

/// [`still`] for a card: in its turn among the others, and again a while later while the engine
/// has too many waiting (others than cards draw too).
async fn still_in_turn(link: &Link, executor: &BackgroundExecutor, design: i64, layer: Option<&str>, fit: (u32, u32)) -> Result<Arc<RenderImage>, String> {
    let mut tried = 0;
    loop {
        while DRAWING.fetch_add(1, Relaxed) >= DRAWN_AT_ONCE {
            DRAWING.fetch_sub(1, Relaxed);
            executor.timer(Duration::from_millis(100)).await;
        }
        let got = still(link, design, layer, fit);
        DRAWING.fetch_sub(1, Relaxed);
        match got {
            Err(refused) if refused.code == "design.render.busy" && tried < 8 => {
                tried += 1;
                executor.timer(Duration::from_millis(250 << tried.min(4))).await;
            }
            got => return got.map_err(|refused| refused.words()),
        }
    }
}

/// Whether a refusal says the thing asked for is not there: anything else (the engine away, a
/// request that waited too long) passes, and the card is not taken for gone.
fn missing(refused: &Refused) -> bool {
    refused.code.ends_with("not_found")
}

/// What a design is called, read before it is drawn: the engine draws a deleted one too, until it
/// is emptied. `Ok(None)` when it is gone.
fn called(link: &Link, design: i64) -> Result<Option<String>, Refused> {
    let got = match link.call("design.get", json!({"design_id": design, "pages_only": true})) {
        Err(refused) if missing(&refused) => return Ok(None),
        got => got?,
    };
    Ok(got["design"]["deleted_at"].is_null().then(|| got["design"]["title"].as_str().unwrap_or("Design").to_string()))
}

/// Opens a file in the machine's own player or viewer, off the window's thread. `xdg-open` can
/// last as long as the player it started does, so it is waited for on a thread of its own, not
/// one of the executor's, which would be one fewer for every request that long.
pub fn open(file: PathBuf, _: &gpui::App) {
    let _ = std::thread::Builder::new().name("open".into()).spawn(move || {
        use std::process::{Command, Stdio};
        let _ = Command::new("xdg-open").arg(&file).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).status();
    });
}

/// A video's rendered file and its frame, title and length.
pub fn video(link: &Link, id: i64) -> Result<(Option<PathBuf>, Option<PathBuf>, String, String), Refused> {
    let got = link.call("video.get", json!({"video_id": id}))?;
    let (video, render) = (&got["video"], &got["video"]["last_render"]);
    let file = render["path"].as_str().filter(|_| render["state"] == "done").map(PathBuf::from).filter(|path| path.exists());
    let seconds = (video["duration_frames"].as_f64().unwrap_or_default() / video["fps"].as_f64().filter(|fps| *fps > 0.).unwrap_or(30.)).round() as u64;
    let about = if file.is_none() { "Not rendered".to_string() } else { format!("{}:{:02}", seconds / 60, seconds % 60) };
    Ok((file, video["poster"].as_str().map(PathBuf::from), video["title"].as_str().unwrap_or("Video").to_string(), about))
}

impl Card {
    pub fn new(link: Arc<Link>, to: Place, words: &str, root: &str, wide: f32, figures: (u32, u32)) -> Self {
        let named = |path: &str| path.rsplit_once('/').map_or((path.to_string(), String::new()), |(folder, name)| (name.to_string(), folder.to_string()));
        let (title, about) = match &to {
            Place::Design { .. } => ("Design".to_string(), String::new()),
            Place::File(path) | Place::Change(Some(path)) => named(path),
            Place::Change(None) => ("Changes in this chat".to_string(), String::new()),
            Place::Picture(_) => (String::new(), String::new()),
            Place::Video(_) => ("Video".to_string(), String::new()),
            Place::Web(to) => (to.clone(), String::new()),
        };
        let title = if words.is_empty() { title } else { words.to_string() };
        Card { link, to, words: words.to_string(), root: root.to_string(), title: title.into(), about: about.into(), figures, wide, look: Look::Nothing, file: None, gone: false, reading: false, stale: true, forgot: 0, seen: 0, player: None, played: false }
    }

    /// Whether it shows a picture over its line: such cards stand two in a row.
    pub fn pictured(to: &Place) -> bool {
        matches!(to, Place::Design { .. } | Place::Video(_)) || Self::plays(to)
    }

    /// Whether it is a video file of the folder, played in the card.
    fn plays(to: &Place) -> bool {
        matches!(to, Place::File(path) if crate::player::is_video(path))
    }

    /// Whether it is the card of this link still: one rewritten while it streams gets a new one.
    pub fn is(&self, to: &Place, words: &str) -> bool {
        self.to == *to && self.words == words
    }

    pub fn holds(&self) -> bool {
        matches!(self.look, Look::Still(_)) || self.player.as_ref().is_some_and(|(_, holds)| holds.get())
    }

    /// Gives its picture back; it is read again if the card is drawn again.
    pub fn forget(&mut self, window: &mut Window) {
        if let Look::Still(old) = std::mem::replace(&mut self.look, Look::Nothing) {
            let _ = window.drop_image(old);
        }
        // A player that goes stops what it ran, and its pictures go with it.
        (self.player, self.played) = (None, false);
        self.stale = true;
        self.forgot += 1;
    }

    /// A design or a video changed: a card of it is read again when next drawn.
    pub fn told(&mut self, event: &str, id: Option<i64>, cx: &mut Context<Self>) {
        let mine = match self.to {
            Place::Design { id: mine, .. } => event.starts_with("design.") && id == Some(mine),
            Place::Video(_) => event.starts_with("video."),
            _ => false,
        };
        if mine {
            self.stale = true;
            cx.notify();
        }
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        self.stale = false;
        let side = |points: f32| (points * window.scale_factor()).ceil() as u32;
        let (link, to, wide, root) = (self.link.clone(), self.to.clone(), side(self.wide), PathBuf::from(&self.root));
        // The plate's room inside its 10 px edge, where a design or a video's frame is shown.
        let fit = (side(self.wide - 20.).max(1), side(self.wide / PLATE - 20.).max(1));
        let tallest = side(TALLEST);
        if matches!(to, Place::File(_) | Place::Change(_) | Place::Web(_)) {
            return;
        }
        self.reading = true;
        let forgot = self.forgot;
        cx.spawn_in(window, async move |this, cx| {
            let began = std::time::Instant::now();
            let executor = cx.background_executor().clone();
            let got = cx.background_executor().spawn(async move {
                match to {
                    Place::Design { id, layer } => {
                        let title = called(&link, id).map_err(|refused| (false, refused.words()))?.ok_or((true, "This design was deleted.".to_string()))?;
                        let still = still_in_turn(&link, &executor, id, layer.as_deref(), fit).await.map_err(|why| (false, why))?;
                        Ok((Some(still), None, Some((title, String::new()))))
                    }
                    Place::Video(id) => video(&link, id).map_err(|refused| (missing(&refused), refused.words())).map(|(file, poster, title, about)| (poster.and_then(|path| painted(&path, true, fit)), file, Some((title, about)))),
                    // A path the folder does not hold is read from where it says.
                    Place::Picture(path) => {
                        let file = root.join(path);
                        painted(&file, false, (wide.max(tallest), wide.max(tallest))).map(|still| (Some(still), Some(file), None)).ok_or_else(|| (true, "The picture is gone.".to_string()))
                    }
                    _ => Ok((None, None, None)),
                }
            }).await;
            this.update_in(cx, |card, window, cx| {
                card.reading = false;
                // With `V5_TIMES` set: how long a card took to get its picture.
                if std::env::var_os("V5_TIMES").is_some() {
                    eprintln!("card {:.1} ms", began.elapsed().as_secs_f64() * 1000.);
                }
                card.gone = matches!(got, Err((true, _)));
                let look = match got {
                    Ok((still, file, named)) => {
                        card.file = file;
                        if let Some((title, about)) = named {
                            card.about = about.into();
                            if card.words.is_empty() {
                                card.title = title.into();
                            }
                        }
                        still.map_or(Look::None(None), Look::Still)
                    }
                    Err((_, why)) => Look::None(Some(why.into())),
                };
                // Given back while it was read (the chat left the window, or held too many): it
                // is read again when next drawn.
                let look = match look {
                    Look::Still(still) if card.forgot != forgot => {
                        let _ = window.drop_image(still);
                        Look::Nothing
                    }
                    look => look,
                };
                if let Look::Still(old) = std::mem::replace(&mut card.look, look) {
                    let _ = window.drop_image(old);
                }
                cx.emit(Pictured);
                cx.notify();
            }).ok();
        }).detach();
    }

    fn press(&mut self, cx: &mut Context<Self>) {
        // Opened in Files, a video plays there.
        if let Some((player, _)) = &self.player {
            player.update(cx, |player, cx| player.stop(cx));
        }
        match (&self.to, &self.file) {
            _ if self.gone => {}
            (Place::Video(_) | Place::Picture(_), Some(file)) => open(file.clone(), cx),
            (Place::Video(_) | Place::Picture(_), None) => {}
            (to, _) => cx.emit(Pressed(to.clone())),
        }
    }
}

/// A file's icon by its kind.
fn kind(path: &str) -> gpui::AnyElement {
    let (glyph, color) = crate::kinds::of(path);
    icon(glyph, 14, color).into_any_element()
}

/// The key a card ends with. The whole card is pressed, so it is drawn and not pressed itself.
fn opens(words: &'static str) -> Div {
    div().flex_none().h(px(28.)).px(px(10.)).rounded(px(8.)).flex().items_center().bg(rgb(SELECTED)).text_size(px(12.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK))
        .group_hover("card", |s| s.bg(rgb(PRESSABLE))).child(words)
}

impl Render for Card {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.seen = DRAWN.fetch_add(1, Relaxed);
        if self.stale {
            self.read(window, cx);
        }
        let gone = self.gone;
        let pressed = |card: Stateful<Div>, cx: &mut Context<Self>| if gone { card } else { card.cursor_pointer().tab_index(0).focus_visible(ring).on_click(cx.listener(|card, _, _, cx| card.press(cx))) };
        // The agent's own picture: itself, at its own shape, and what it is called under it.
        if matches!(self.to, Place::Picture(_)) {
            let shown = match &self.look {
                Look::Still(still) => {
                    let (w, h) = (still.size(0).width.0 as f32, (still.size(0).height.0 as f32).max(1.));
                    let by = (self.wide / w).min(TALLEST / h).min(1. / window.scale_factor());
                    pressed(div().id("picture").w(px(w * by)).h(px(h * by)), cx).rounded(px(10.)).border_1().border_color(edge()).child(img(still.clone()).size_full().rounded(px(9.)).object_fit(ObjectFit::Cover)).into_any_element()
                }
                Look::Nothing => div().w(px(self.wide)).h(px(self.wide / PLATE)).rounded(px(10.)).bg(rgb(CONTROL)).into_any_element(),
                Look::None(why) => div().text_size(px(12.5)).text_color(rgb(INK3)).children(why.clone()).into_any_element(),
            };
            return div().flex().flex_col().gap(px(6.)).child(shown)
                .children((!self.title.is_empty()).then(|| div().max_w(px(self.wide)).text_size(px(12.)).text_color(rgb(INK3)).child(self.title.clone()))).into_any_element();
        }
        if Self::plays(&self.to) && self.player.is_none() {
            let file = Path::new(&self.root).join(match &self.to { Place::File(path) => path.as_str(), _ => "" });
            let player = cx.new(|_| Player::new(file, true, Some(PLAYS)));
            cx.subscribe(&player, |card, _, played: &Played, cx| {
                card.played |= played.0;
                cx.notify();
            }).detach();
            cx.subscribe(&player, |_, _, _: &Postered, cx| cx.emit(Pictured)).detach();
            let holds = player.read(cx).holds.clone();
            self.player = Some((player, holds));
        }
        let (mark, key) = match &self.to {
            Place::Design { .. } => (icon("pen-tool", 14, INK2).into_any_element(), Some("Open in Design")),
            Place::File(path) => (kind(path), Some("Open")),
            Place::Change(Some(path)) => (kind(path), Some("See changes")),
            Place::Change(None) => (icon("git-branch", 14, INK2).into_any_element(), Some("See changes")),
            Place::Video(_) => (icon("file-video", 14, INK2).into_any_element(), self.file.is_some().then_some("Play")),
            _ => (icon("external-link", 14, INK2).into_any_element(), Some("Open")),
        };
        let (plus, minus) = self.figures;
        let figures = (plus + minus > 0).then(|| div().flex_none().flex().gap(px(6.)).font_family(MONO).text_size(px(11.5))
            .children((plus > 0).then(|| div().text_color(rgb(LIVE)).child(SharedString::from(format!("+{plus}")))))
            .children((minus > 0).then(|| div().text_color(rgb(HELD)).child(SharedString::from(format!("\u{2212}{minus}"))))));
        let line = div().w_full().h(px(44.)).pl(px(12.)).pr(px(8.)).flex().items_center().gap(px(8.))
            .child(div().flex_none().child(mark))
            .child(div().flex_1().min_w_0().flex().items_baseline().gap(px(8.))
                .child(div().flex_shrink_0().max_w(px(self.wide * 0.6)).truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(self.title.clone()))
                .child(div().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(self.about.clone())))
            .children(figures)
            // A video has the machine's own player too, a key of its own beside the card's.
            .children(self.player.as_ref().map(|(player, _)| {
                let player = player.downgrade();
                opens("Open in player").id("own").border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|key| key.bg(rgb(PRESSABLE)))
                    .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                    .on_click(move |_, _, cx| {
                        cx.stop_propagation();
                        player.update(cx, |player, cx| {
                            player.stop(cx);
                            open(player.file.clone(), cx);
                        }).ok();
                    })
            }))
            .children(key.filter(|_| !self.gone).map(opens));
        // Once it has played, a video is wider and has its bar under it.
        let wide = if self.played { PLAYS } else { self.wide };
        let plate = Self::pictured(&self.to).then(|| div().w_full().h(px(wide / PLATE + if self.played { 36. } else { 0. })).flex().items_center().justify_center().bg(rgb(CONTROL)).map(|plate| match (&self.player, &self.look) {
            (Some((player, _)), _) => plate.child(player.clone()),
            (_, Look::Still(still)) => plate.p(px(10.)).child(img(still.clone()).size_full().object_fit(ObjectFit::Contain)),
            (_, Look::None(why)) => plate.px(px(24.)).text_center().text_size(px(12.5)).text_color(rgb(INK3)).children(why.clone()),
            (_, Look::Nothing) => plate,
        }));
        // Two in a row share what width the chat has.
        pressed(div().id("card").group("card"), cx).map(|card| if wide < WIDE { card.flex_1().min_w(px(240.)).max_w(px(wide)) } else { card.w(px(wide)).max_w_full() }).flex().flex_col().rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge()).overflow_hidden()
            .children(plate).child(line).into_any_element()
    }
}
