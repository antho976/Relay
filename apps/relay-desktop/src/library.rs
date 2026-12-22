//! Library (design 55, sheet 17): what was made, on one page: the designs and videos of every
//! project and the clips that have a file. A video or clip opens its file in the machine's own
//! player; one that has none says so and opens nothing. A design's tile shows its first artboard
//! as the engine draws it (`design.thumb`), again only when the
//! design changed, and opens the Design tab beside the chat that drew it, else its project's
//! newest chat. A video's or a clip's frame is made small off the window's thread when its tile
//! is first drawn, again when its file was written since, and given back when the page is left.
use std::collections::{HashMap, HashSet};
use std::ops::Range;
use std::path::PathBuf;
use std::sync::Arc;
use std::time::SystemTime;

use gpui::{AnyElement, Context, Div, EventEmitter, FontWeight, ObjectFit, RenderImage, SharedString, UniformListScrollHandle, Window, canvas, div, img, prelude::*, px, rgb, uniform_list};
use gpui_component::scroll::ScrollableElement as _;
use serde_json::{Value, json};

use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::notes::day;
use crate::theme::*;

#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug)]
enum Kind {
    Video,
    Clip,
    Design,
}

/// A design's tile was pressed: the shell opens it beside this chat.
pub struct Opened {
    pub design: i64,
    pub session: String,
}

impl EventEmitter<Opened> for Library {}

/// The longest side a design's picture is asked at: twice a tile's plate, for a sharp screen.
const PICTURE_SIDE: u32 = 576;
/// Pictures kept for tiles out of view (`Library::forget`), so a scroll back does not make them again.
const KEPT_OUT: usize = 24;
/// Designs' pictures asked for at once.
const AT_ONCE: usize = 3;
/// A tile's plate: how wide it is for its height.
const PLATE: f32 = 288. / 162.;
/// The narrowest a tile is: the page fits as many as it can side by side, each as wide as the
/// room shared out, so the grid always reaches both edges.
const NARROWEST: f32 = 250.;
/// Between tiles, both ways, and the line of words under a plate.
const GAP: f32 = 18.;
const WORDS: f32 = 52.;
/// The page's sides.
const SIDE: f32 = 36.;

/// One thing made.
#[derive(Debug, PartialEq)]
struct Made {
    kind: Kind,
    id: i64,
    title: String,
    /// The project it was made in: a clip's is its VOD's.
    project: Option<i64>,
    /// A frame of it, and when its file was last written, as read with the list.
    poster: Option<PathBuf>,
    poster_at: Option<SystemTime>,
    seconds: f64,
    /// When it last changed.
    at: String,
    /// The file a player opens.
    file: Option<PathBuf>,
    /// Where it stands, when that is worth a word: "Not rendered", "Not posted".
    stands: Option<&'static str>,
    /// A design's layers, the revision it stands at, and the chat that drew it.
    layers: i64,
    rev: i64,
    session: Option<String>,
}

pub struct Library {
    link: Arc<Link>,
    projects: Vec<(i64, String)>,
    made: Vec<Made>,
    /// Every chat's project and session, newest first, and the projects where designs are
    /// drawn (the Design plugin is on): what a design's tile opens beside.
    chats: Vec<(i64, String)>,
    draws: Vec<i64>,
    /// Each design's picture and the revision it is of; none where the engine drew nothing.
    drawn: HashMap<i64, (i64, Option<Arc<RenderImage>>)>,
    picturing: bool,
    /// Each video's and clip's frame made small, for its file as it was when made: none while
    /// it is made, nor for a file that is gone. Not GPUI's own `img` of a path, which keeps
    /// every one whole for as long as the program runs.
    posters: HashMap<PathBuf, (Option<SystemTime>, Option<Arc<RenderImage>>)>,
    posting: bool,
    /// When each picture came (a design's by its id, a frame by its file): it appears
    /// (`theme::appears`) while that is fresh, and is simply there when scrolled back to.
    came: HashMap<String, std::time::Instant>,
    /// Only this kind, and only this project.
    kind: Option<Kind>,
    project: Option<i64>,
    menu: bool,
    error: Option<String>,
    /// How wide the grid is drawn, measured as it is laid out, and the designs and frames of
    /// the rows in view (and one each side): only those have their pictures made.
    width: f32,
    in_view: HashSet<(Kind, i64)>,
    scroll: UniformListScrollHandle,
    /// When the page was opened, until its first list and its first pictures are in.
    opened: Option<std::time::Instant>,
    read_once: bool,
    reading: bool,
    stale: bool,
}

/// "0:41".
fn length(seconds: f64) -> String {
    let whole = seconds.round().max(0.) as u64;
    match whole / 3600 {
        0 => format!("{}:{:02}", whole / 60, whole % 60),
        hours => format!("{hours}:{:02}:{:02}", whole % 3600 / 60, whole % 60),
    }
}

fn path(value: &Value) -> Option<PathBuf> {
    value.as_str().filter(|path| !path.is_empty()).map(PathBuf::from)
}

/// A video as `video.list` gives it.
fn video(video: &Value) -> Option<Made> {
    let render = &video["last_render"];
    let file = (render["state"] == "done").then(|| path(&render["path"])).flatten();
    Some(Made {
        kind: Kind::Video, id: video["id"].as_i64()?, title: video["title"].as_str()?.to_string(), project: video["project_id"].as_i64(), poster: path(&video["poster"]), poster_at: None,
        seconds: video["duration_frames"].as_f64().unwrap_or_default() / video["fps"].as_f64().filter(|fps| *fps > 0.).unwrap_or(30.),
        at: video["updated_at"].as_str()?.to_string(), stands: file.is_none().then_some("Not rendered"), file, layers: 0, rev: 0, session: None,
    })
}

/// A design as `design.list` gives it, once something is drawn in it.
fn design(design: &Value) -> Option<Made> {
    let layers = design["nodes"].as_i64()? - design["pages"].as_i64()?;
    (layers > 0).then_some(Made {
        kind: Kind::Design, id: design["id"].as_i64()?, title: design["title"].as_str()?.to_string(), project: design["project_id"].as_i64(), poster: None, poster_at: None, seconds: 0.,
        at: design["updated_at"].as_str()?.to_string(), file: None, stands: None, layers, rev: design["rev"].as_i64()?, session: design["session"].as_str().map(str::to_string),
    })
}

/// A clip as `clips.clip.list` gives it, when it has a file: one still being found or drawn is
/// not made yet. `vods` are each VOD's id and project.
fn clip(clip: &Value, vods: &[(i64, i64)]) -> Option<Made> {
    let file = path(&clip["file"])?;
    let stands = match clip["state"].as_str()? {
        "posted" => "Posted",
        "scheduled" => "Scheduled",
        "posting" => "Posting",
        "rejected" => return None,
        _ => "Not posted",
    };
    Some(Made {
        kind: Kind::Clip, id: clip["id"].as_i64()?, title: clip["title"].as_str()?.to_string(), poster: path(&clip["poster"]), poster_at: None,
        project: clip["vod_id"].as_i64().and_then(|vod| vods.iter().find(|(id, _)| *id == vod)).map(|(_, project)| *project),
        seconds: clip["length_s"].as_f64().unwrap_or_default(), at: clip["updated_at"].as_str()?.to_string(), file: Some(file), stands: Some(stands), layers: 0, rev: 0, session: None,
    })
}

impl Library {
    pub fn new(link: Arc<Link>, projects: Vec<(i64, String)>, chats: Vec<(i64, String)>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let mut library = Library { link, projects, made: Vec::new(), chats, draws: Vec::new(), drawn: HashMap::new(), picturing: false, posters: HashMap::new(), posting: false, came: HashMap::new(), kind: None, project: None, menu: false, error: None, width: 0., in_view: HashSet::new(), scroll: UniformListScrollHandle::new(), opened: Some(std::time::Instant::now()), read_once: false, reading: false, stale: false };
        library.read(window, cx);
        library
    }

    /// The engine said a design, a video or a clip changed, or a plugin was switched.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let (link, projects) = (self.link.clone(), self.projects.iter().map(|project| project.0).collect::<Vec<_>>());
        cx.spawn_in(window, async move |this, cx| {
            let got: Result<(Vec<Made>, Vec<i64>), Refused> = cx.background_executor().spawn(async move {
                // Each project's lists and the plugins' at once: one after another, the page waited
                // for the sum.
                let (lists, draws, clips) = std::thread::scope(|scope| {
                    let link = &link;
                    let draws = scope.spawn(|| {
                        let listed = link.call("plugin.list", json!({})).ok()?;
                        let design = listed["plugins"].as_array()?.iter().find(|plugin| plugin["id"] == "design")?;
                        Some(design["enabled_in"].as_array()?.iter().filter_map(Value::as_i64).collect::<Vec<i64>>())
                    });
                    // Clips are a plugin: where it is off the engine refuses, and there are none.
                    let clips = scope.spawn(|| Some((link.call("clips.clip.list", json!({})).ok()?, link.call("clips.vod.list", json!({})).ok()?)));
                    let asked: Vec<_> = projects.iter().map(|&project| {
                        scope.spawn(move || -> Result<Vec<Made>, Refused> {
                            let mut made: Vec<Made> = link.call("video.list", json!({"project_id": project}))?["videos"].as_array().into_iter().flatten().filter_map(video).collect();
                            made.extend(link.call("design.list", json!({"project_id": project}))?["designs"].as_array().into_iter().flatten().filter_map(design));
                            Ok(made)
                        })
                    }).collect();
                    let lists: Vec<Result<Vec<Made>, Refused>> = asked.into_iter().map(|asked| asked.join().unwrap_or_else(|_| Ok(Vec::new()))).collect();
                    (lists, draws.join().ok().flatten().unwrap_or_default(), clips.join().ok().flatten())
                });
                let mut made = Vec::new();
                for list in lists {
                    made.extend(list?);
                }
                if let Some((clips, vods)) = clips {
                    let vods: Vec<(i64, i64)> = vods["vods"].as_array().into_iter().flatten().filter_map(|vod| Some((vod["id"].as_i64()?, vod["project_id"].as_i64()?))).collect();
                    made.extend(clips["clips"].as_array().into_iter().flatten().filter_map(|made| clip(made, &vods)));
                }
                made.sort_by(|a, b| b.at.cmp(&a.at));
                // A frame written again in place (a video rendered again) is read again.
                for made in &mut made {
                    made.poster_at = made.poster.as_deref().and_then(|poster| std::fs::metadata(poster).ok()?.modified().ok());
                }
                Ok((made, draws))
            }).await;
            this.update_in(cx, |library, window, cx| {
                (library.reading, library.read_once) = (false, true);
                if std::env::var_os("V5_TIMES").is_some() && let Some(opened) = library.opened {
                    eprintln!("library listed {:.0} ms", opened.elapsed().as_secs_f64() * 1000.);
                }
                match got {
                    Ok((made, draws)) => {
                        (library.made, library.draws, library.error) = (made, draws, None);
                        let made = &library.made;
                        let gone: Vec<i64> = library.drawn.keys().copied().filter(|id| !made.iter().any(|made| made.kind == Kind::Design && made.id == *id)).collect();
                        for id in gone {
                            if let Some((_, Some(picture))) = library.drawn.remove(&id) {
                                let _ = window.drop_image(picture);
                            }
                        }
                        // A frame no tile shows, or of a file written since, is given back.
                        let made = &library.made;
                        let gone: Vec<PathBuf> = library.posters.iter().filter(|(path, (at, _))| !made.iter().any(|made| made.poster.as_ref() == Some(*path) && made.poster_at == *at))
                            .map(|(path, _)| path.clone()).collect();
                        for path in gone {
                            if let Some((_, Some(poster))) = library.posters.remove(&path) {
                                let _ = window.drop_image(poster);
                            }
                        }
                        library.picture(window, cx);
                        // A tile still in view whose frame was new or written again has it made
                        // now: the tiles in view did not change, which is when frames are made.
                        library.posters(cx);
                    }
                    Err(refused) => library.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Asks the engine for the picture of each design that has none of its revision, a few at
    /// once and off the window's thread. A design it draws nothing of is not asked again
    /// until it changes.
    fn picture(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let wanted: Vec<(i64, i64)> = self.made.iter().filter(|made| made.kind == Kind::Design && self.in_view.contains(&(Kind::Design, made.id)) && self.drawn.get(&made.id).is_none_or(|(rev, _)| *rev != made.rev))
            .map(|made| (made.id, made.rev)).collect();
        if self.picturing || wanted.is_empty() {
            return;
        }
        self.picturing = true;
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let (began, count) = (std::time::Instant::now(), wanted.len());
            // From the first tile down, a few at once: the engine draws them side by side.
            let (queue, (made, pictures)) = (Arc::new(std::sync::Mutex::new(wanted.into_iter())), async_channel::unbounded());
            for _ in 0..AT_ONCE {
                let (link, queue, made) = (link.clone(), queue.clone(), made.clone());
                cx.background_executor().spawn(async move {
                    loop {
                        let Some((id, rev)) = queue.lock().unwrap().next() else { return };
                        let picture = crate::cards::still(&link, id, None, (PICTURE_SIDE, (PICTURE_SIDE as f32 / PLATE) as u32)).ok();
                        if made.send(((id, rev), picture)).await.is_err() {
                            return;
                        }
                    }
                }).detach();
            }
            drop(made);
            while let Ok(((id, rev), picture)) = pictures.recv().await {
                let here = this.update_in(cx, |library, window, cx| {
                    // The picture of a revision that is gone stays until the next one is drawn,
                    // and its texture goes when it is replaced.
                    match library.drawn.get_mut(&id) {
                        Some(drawn) if picture.is_none() => drawn.0 = rev,
                        _ => {
                            library.came(format!("design {id}"));
                            if let Some((_, Some(old))) = library.drawn.insert(id, (rev, picture)) {
                                let _ = window.drop_image(old);
                            }
                        }
                    }
                    cx.notify();
                });
                if here.is_err() {
                    return;
                }
            }
            // With `V5_TIMES` set: how long the tiles took to get their pictures.
            this.update_in(cx, |library, window, cx| {
                if std::env::var_os("V5_TIMES").is_some() {
                    eprintln!("library {count} pictures {:.0} ms", began.elapsed().as_secs_f64() * 1000.);
                    if let Some(opened) = library.opened.take() {
                        eprintln!("library pictured in view {:.0} ms", opened.elapsed().as_secs_f64() * 1000.);
                    }
                }
                library.picturing = false;
                // What changed while these were drawn.
                library.picture(window, cx);
            }).ok();
        }).detach();
    }

    /// Makes small the frames of the tiles shown that have none, one at a time and off the
    /// window's thread, at the size of a design's picture.
    fn posters(&mut self, cx: &mut Context<Self>) {
        if self.posting {
            return;
        }
        let wanted: Vec<(PathBuf, Option<SystemTime>)> = self.shown().filter(|made| self.in_view.contains(&(made.kind, made.id))).filter_map(|made| Some((made.poster.clone()?, made.poster_at))).filter(|(path, _)| !self.posters.contains_key(path)).collect();
        if wanted.is_empty() {
            return;
        }
        self.posting = true;
        for (path, at) in &wanted {
            self.posters.insert(path.clone(), (*at, None));
        }
        cx.spawn(async move |this, cx| {
            for (path, at) in wanted {
                let file = path.clone();
                let poster = cx.background_executor().spawn(async move { crate::cards::painted(&file, false, (PICTURE_SIDE, (PICTURE_SIDE as f32 / PLATE) as u32)) }).await;
                let here = this.update(cx, |library, cx| {
                    // Only for the file it was asked for: one written since, or let go, is not this.
                    if let Some((made_at, kept)) = library.posters.get_mut(&path) && *made_at == at && kept.is_none() {
                        *kept = poster;
                        library.came(path.to_string_lossy().into_owned());
                        cx.notify();
                    }
                });
                if here.is_err() {
                    return;
                }
            }
            this.update(cx, |library, cx| {
                library.posting = false;
                // What came into view, or was written again, while these were made.
                library.posters(cx);
            }).ok();
        }).detach();
    }

    /// The page is left: the pictures' textures go with it, and their memory back to the system.
    /// Gives back the pictures of tiles out of view, past the few kept for a scroll back: a page
    /// of hundreds held every one it had drawn until it was left. Made again when back in view.
    fn forget(&mut self, window: &mut Window) {
        let out: Vec<i64> = self.drawn.iter().filter(|(id, (_, picture))| picture.is_some() && !self.in_view.contains(&(Kind::Design, **id))).map(|(id, _)| *id).collect();
        for id in out.into_iter().skip(KEPT_OUT) {
            if let Some((_, Some(picture))) = self.drawn.remove(&id) {
                let _ = window.drop_image(picture);
            }
        }
        let shown: HashSet<&PathBuf> = self.made.iter().filter(|made| self.in_view.contains(&(made.kind, made.id))).filter_map(|made| made.poster.as_ref()).collect();
        let out: Vec<PathBuf> = self.posters.iter().filter(|(path, (_, poster))| poster.is_some() && !shown.contains(path)).map(|(path, _)| path.clone()).collect();
        for path in out.into_iter().skip(KEPT_OUT) {
            if let Some((_, Some(poster))) = self.posters.remove(&path) {
                let _ = window.drop_image(poster);
            }
        }
    }

    pub fn leave(&mut self, window: &mut Window) {
        let posters = self.posters.drain().map(|(_, (_, poster))| poster);
        for picture in self.drawn.drain().map(|(_, (_, picture))| picture).chain(posters).flatten() {
            let _ = window.drop_image(picture);
        }
        crate::design::give_back();
    }

    /// The chat a design opens beside: the one that drew it, else its project's newest. None
    /// where the project draws no designs or has no chat.
    fn beside(&self, made: &Made) -> Option<String> {
        let project = made.project.filter(|project| made.kind == Kind::Design && self.draws.contains(project))?;
        let of = |session: &String| self.chats.iter().any(|chat| chat.0 == project && &chat.1 == session);
        made.session.clone().filter(of).or_else(|| self.chats.iter().find(|chat| chat.0 == project).map(|chat| chat.1.clone()))
    }

    /// Opens a file in the machine's own player, off the window's thread. `xdg-open` can last
    /// as long as the player it started does, so it is waited for on a thread of its own: one of
    /// the executor's held that long was one fewer for every request.
    fn open(&mut self, file: PathBuf, cx: &mut Context<Self>) {
        self.error = None;
        let (done, opened) = async_channel::bounded(1);
        let waits = std::thread::Builder::new().name("open".into()).spawn(move || {
            use std::process::{Command, Stdio};
            let _ = done.send_blocking(Command::new("xdg-open").arg(&file).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).status().is_ok_and(|status| status.success()));
        }).is_ok();
        cx.spawn(async move |this, cx| {
            let opened = waits && opened.recv().await == Ok(true);
            if !opened {
                this.update(cx, |library, cx| {
                    library.error = Some("Nothing on this machine opened it.".into());
                    cx.notify();
                }).ok();
            }
        }).detach();
        cx.notify();
    }

    fn shown(&self) -> impl Iterator<Item = &Made> {
        self.made.iter().filter(|made| self.kind.is_none_or(|kind| kind == made.kind) && self.project.is_none_or(|project| made.project == Some(project)))
    }

    /// The filters: a kind, and a project.
    fn filters(&self, cx: &mut Context<Self>) -> Div {
        let mut kinds = div().p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).flex().items_center().gap(px(2.));
        for (at, (name, kind)) in [("All", None), ("Designs", Some(Kind::Design)), ("Videos", Some(Kind::Video)), ("Clips", Some(Kind::Clip))].into_iter().enumerate() {
            let on = kind == self.kind;
            kinds = kinds.child(div().id(("kind", at)).h(px(28.)).px(px(12.)).flex().items_center().rounded(px(7.)).text_size(px(13.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_color(rgb(if on { INK } else { INK2 })).when(on, |seg| seg.bg(rgb(SELECTED)).font_weight(FontWeight::MEDIUM)).when(!on, |seg| seg.hover(|s| s.text_color(rgb(INK))))
                .child(name)
                .on_click(cx.listener(move |library, _, _, cx| {
                    library.kind = kind;
                    cx.notify();
                })));
        }
        let chosen = self.project.and_then(|id| self.projects.iter().find(|project| project.0 == id)).map_or("All projects".to_string(), |project| project.1.clone());
        let open = self.menu;
        let menu = self.menu.then(|| {
            let mut card = div().occlude().mt(px(6.)).min_w(px(170.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down_out(cx.listener(|library, _, _, cx| {
                    library.menu = false;
                    cx.notify();
                }));
            let choices = std::iter::once((None, "All projects".to_string())).chain(self.projects.iter().map(|project| (Some(project.0), project.1.clone())));
            for (at, (id, name)) in choices.enumerate() {
                let on = id == self.project;
                card = card.child(div().id(("of", at)).h(px(30.)).px(px(10.)).flex().items_center().gap(px(8.)).rounded(px(8.)).text_size(px(13.)).cursor_pointer()
                    .text_color(rgb(if on { INK } else { INK2 })).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
                    .child(div().flex_1().child(SharedString::from(name))).children(on.then(|| icon("check", 13, INK2)))
                    .on_click(cx.listener(move |library, _, _, cx| {
                        (library.project, library.menu) = (id, false);
                        cx.notify();
                    })));
            }
            crate::theme::dropped("projects", card)
        });
        let projects = div().flex_none()
            .child(crate::theme::drops(div().id("projects").h(px(30.)).px(px(10.)).flex().items_center().gap(px(7.)).rounded(px(8.)).text_size(px(13.)).text_color(rgb(INK2)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
                .child(icon("folder", 14, INK3)).child(SharedString::from(chosen)).child(icon("chevron-down", 13, INK3)),
                open, cx.listener(|library, open: &bool, _, cx| {
                    library.menu = !*open;
                    cx.notify();
                })))
            .children(menu);
        div().flex().items_center().gap(px(12.)).child(kinds).children((self.projects.len() > 1).then_some(projects))
    }

    /// A picture came now.
    fn came(&mut self, what: String) {
        self.came.retain(|_, at| crate::theme::fresh(Some(at)));
        self.came.insert(what, std::time::Instant::now());
    }

    /// A tile's picture, appearing when it has just come.
    fn arriving(&self, what: String, picture: gpui::Img) -> AnyElement {
        // Named by when it came, so a design drawn again appears again under the same tile.
        match self.came.get(&what).filter(|at| crate::theme::fresh(Some(at))) {
            Some(at) => crate::theme::appears(crate::theme::named("tile", &format!("{what} {at:?}")), picture).into_any_element(),
            None => picture.into_any_element(),
        }
    }

    fn tile(&self, at: usize, made: &Made, width: f32, cx: &mut Context<Self>) -> AnyElement {
        let plays = made.file.is_some();
        let picture = self.drawn.get(&made.id).filter(|_| made.kind == Kind::Design).and_then(|drawn| drawn.1.clone());
        let bare = made.poster.is_none() && picture.is_none() && !plays;
        let plate = div().w_full().h(px(width / PLATE)).relative().flex().items_center().justify_center().overflow_hidden().rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge())
            .children(made.poster.as_ref().and_then(|path| Some((path, self.posters.get(path)?.1.clone()?))).map(|(path, poster)| self.arriving(path.to_string_lossy().into_owned(), img(poster).size_full().object_fit(ObjectFit::Contain))))
            .children(picture.map(|picture| self.arriving(format!("design {}", made.id), img(picture).size_full().object_fit(ObjectFit::Contain).rounded(px(9.)))))
            // No frame of it was ever drawn: the plate says what it is.
            .children(bare.then(|| icon(if made.kind == Kind::Design { "pen-tool" } else { "film" }, 20, 0x4A4A4A)))
            .children(plays.then(|| div().absolute().inset_0().flex().items_center().justify_center()
                .child(div().size(px(34.)).flex().items_center().justify_center().rounded_full().bg(gpui::rgba(0x070707CC)).child(icon("play", 14, INK)))));
        let what = match made.kind {
            Kind::Video => format!("Video, {}", length(made.seconds)),
            Kind::Clip => format!("Clip, {}", length(made.seconds)),
            Kind::Design => format!("Design, {} {}", made.layers, if made.layers == 1 { "layer" } else { "layers" }),
        };
        let place = made.project.and_then(|id| self.projects.iter().find(|project| project.0 == id)).map(|project| project.1.clone());
        // A design opens beside a chat of its project: with none to open beside, the tile says why.
        let shut = (made.kind == Kind::Design && self.read_once && self.beside(made).is_none()).then_some(made.project).flatten();
        let after = match (made.stands, place, shut) {
            (Some(stands), ..) => stands.to_string(),
            (None, Some(place), Some(project)) if self.draws.contains(&project) => format!("No chat in {place} yet"),
            (None, Some(place), Some(_)) => format!("Design is off in {place}"),
            (None, Some(place), None) => format!("{place}, {}", day(&made.at)),
            (None, None, _) => day(&made.at),
        };
        let tile = div().id(("made", at)).w(px(width)).flex_none().flex().flex_col().gap(px(8.)).rounded(px(10.))
            .child(plate)
            .child(div().px(px(2.)).flex().flex_col().gap(px(4.))
                .child(div().w_full().truncate().text_size(px(13.5)).font_weight(FontWeight::MEDIUM).child(SharedString::from(made.title.clone())))
                .child(div().w_full().flex().items_center().gap(px(8.)).text_size(px(12.))
                    .child(div().flex_none().text_color(rgb(INK2)).child(SharedString::from(what)))
                    .child(div().min_w_0().truncate().text_color(rgb(INK3)).child(SharedString::from(after)))));
        let tile = tile.border_2().border_color(clear());
        let pressed = |tile: gpui::Stateful<Div>| tile.cursor_pointer().tab_index(0).focus_visible(ring_in).hover(|s| s.opacity(0.85));
        match (made.file.clone(), self.beside(made)) {
            (Some(file), _) => pressed(tile).on_click(cx.listener(move |library, _, _, cx| library.open(file.clone(), cx))).into_any_element(),
            (None, Some(session)) => {
                let design = made.id;
                pressed(tile).on_click(cx.listener(move |_, _, _, cx| cx.emit(Opened { design, session: session.clone() }))).into_any_element()
            }
            (None, None) => tile.into_any_element(),
        }
    }
}

impl Library {
    /// How many tiles a row holds, and how wide each is, for the grid's width.
    fn columns(&self) -> (usize, f32) {
        let width = self.width.max(NARROWEST);
        let columns = (((width + GAP) / (NARROWEST + GAP)).floor() as usize).max(1);
        (columns, (width - GAP * (columns - 1) as f32) / columns as f32)
    }

    /// The rows `range` of the grid. What they show, with a row each side, is what has its
    /// pictures made: a page of hundreds of designs draws only those in view.
    fn rows(&mut self, range: Range<usize>, window: &mut Window, cx: &mut Context<Self>) -> Vec<AnyElement> {
        let (columns, width) = self.columns();
        let near = range.start.saturating_sub(1) * columns..(range.end + 1) * columns;
        let in_view: HashSet<(Kind, i64)> = self.shown().skip(near.start).take(near.len()).map(|made| (made.kind, made.id)).collect();
        if in_view != self.in_view {
            self.in_view = in_view;
            // Asked after this frame: a picture is not made while the grid is laid out.
            cx.defer_in(window, |library, window, cx| {
                library.forget(window);
                library.picture(window, cx);
                library.posters(cx);
            });
        }
        let shown: Vec<usize> = self.shown_at().collect();
        range.map(|row| {
            let mut line = div().w_full().h(px(width / PLATE + WORDS + GAP)).flex().gap(px(GAP));
            for at in shown.iter().skip(row * columns).take(columns) {
                line = line.child(self.tile(*at, &self.made[*at], width, cx));
            }
            line.into_any_element()
        }).collect()
    }

    /// Where in `made` each tile shown is.
    fn shown_at(&self) -> impl Iterator<Item = usize> + '_ {
        self.made.iter().enumerate().filter(|(_, made)| self.kind.is_none_or(|kind| kind == made.kind) && self.project.is_none_or(|project| made.project == Some(project))).map(|(at, _)| at)
    }
}

impl Render for Library {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        let count = self.shown().count();
        // Nothing made is said in the words of what was asked for.
        let none = (count == 0 && self.read_once && self.error.is_none()).then(|| {
            let what = match self.kind {
                None => "designs, videos or clips",
                Some(Kind::Design) => "designs",
                Some(Kind::Video) => "videos",
                Some(Kind::Clip) => "clips",
            };
            let place = self.project.and_then(|id| self.projects.iter().find(|project| project.0 == id)).map(|project| format!(" in {}", project.1)).unwrap_or_default();
            div().text_size(px(13.)).text_color(rgb(INK3)).child(SharedString::from(format!("No {what}{place} yet.")))
        });
        let (columns, _) = self.columns();
        let this = cx.entity().downgrade();
        // The grid's width, as laid out: a new one lays the rows out again.
        let measure = canvas(move |bounds, _, cx| {
            let width = f32::from(bounds.size.width);
            this.update(cx, |library, cx| {
                if (library.width - width).abs() > 0.5 {
                    library.width = width;
                    cx.notify();
                }
            }).ok();
        }, |_, _, _, _| {}).absolute().inset_0();
        let grid = uniform_list("library-rows", count.div_ceil(columns), cx.processor(|library: &mut Library, range: Range<usize>, window, cx| library.rows(range, window, cx)))
            .track_scroll(&self.scroll).size_full();
        div().id("library").size_full().flex().flex_col()
            .child(div().w_full().flex_none().px(px(SIDE)).pt(px(24.)).pb(px(18.)).flex().flex_col().gap(px(12.))
                .child(div().w_full().flex().items_center()
                    .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Library"))
                    .child(self.filters(cx)))
                .children(self.error.clone().map(|error| div().text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
                .children(none))
            .child(div().flex_1().min_h_0().w_full().relative()
                .child(div().absolute().inset_0().px(px(SIDE)).child(div().size_full().relative().child(measure).child(grid)))
                .vertical_scrollbar(&self.scroll))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_length_reads_as_a_clock() {
        assert_eq!(length(41.2), "0:41");
        assert_eq!(length(125.), "2:05");
        assert_eq!(length(3725.), "1:02:05");
    }

    #[test]
    fn a_video_opens_only_what_was_rendered() {
        let made = video(&json!({"id": 3, "project_id": 1, "title": "Release reel", "fps": 30.0, "duration_frames": 1230, "poster": "/v/posters/3.png",
            "updated_at": "2026-10-30T10:00:00Z", "last_render": {"id": 9, "state": "done", "path": "/v/out/reel.mp4"}})).unwrap();
        assert_eq!((made.seconds, made.file.as_deref(), made.stands), (41., Some(std::path::Path::new("/v/out/reel.mp4")), None));
        // A render that failed, or none: nothing to open, and the tile says so.
        for render in [json!(null), json!({"id": 9, "state": "failed", "path": null})] {
            let made = video(&json!({"id": 3, "project_id": 1, "title": "Reel", "fps": 30.0, "duration_frames": 300, "updated_at": "2026-10-30T10:00:00Z", "last_render": render})).unwrap();
            assert_eq!((made.file, made.stands), (None, Some("Not rendered")));
        }
    }

    #[test]
    fn a_clip_is_in_the_library_once_it_has_a_file() {
        let clip_of = |state: &str, file: Value| clip(&json!({"id": 5, "vod_id": 2, "title": "He had ONE health left", "state": state, "file": file, "length_s": 38.4, "updated_at": "2026-12-01T10:00:00Z"}), &[(2, 7)]);
        assert!(clip_of("draft", json!(null)).is_none());
        assert!(clip_of("rejected", json!("/c/5/clip.mp4")).is_none());
        assert_eq!(clip_of("ready", json!("/c/5/clip.mp4")).unwrap().stands, Some("Not posted"));
        let posted = clip_of("posted", json!("/c/5/clip.mp4")).unwrap();
        assert_eq!((posted.stands, posted.project), (Some("Posted"), Some(7)));
    }

    #[test]
    fn a_design_is_in_the_library_once_something_is_drawn_in_it() {
        let design_of = |nodes: i64| design(&json!({"id": 4, "project_id": 1, "session": "calm-otter", "title": "Login", "rev": 6, "pages": 1, "nodes": nodes, "updated_at": "2026-12-16T10:00:00Z"}));
        assert!(design_of(1).is_none());
        let made = design_of(32).unwrap();
        assert_eq!((made.layers, made.rev, made.session.as_deref(), made.file), (31, 6, Some("calm-otter"), None));
    }
}
