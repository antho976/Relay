//! Library (design 55, sheet 17): what was made, on one page: the videos of every project and
//! the clips that have a file. A tile opens its file in the machine's own player; one that has
//! none says so and opens nothing. Designs join when the window can draw one (step 7), and a
//! tile opens its tab beside a chat when those tabs exist (steps 7 and 8).
use std::path::PathBuf;
use std::sync::Arc;

use gpui::{AnyElement, Context, Div, FontWeight, ObjectFit, SharedString, Window, anchored, deferred, div, img, prelude::*, px, rgb};
use gpui_component::scroll::ScrollableElement as _;
use serde_json::{Value, json};

use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::notes::day;
use crate::theme::*;

#[derive(Clone, Copy, PartialEq, Debug)]
enum Kind {
    Video,
    Clip,
}

/// One thing made.
#[derive(Debug, PartialEq)]
struct Made {
    kind: Kind,
    id: i64,
    title: String,
    /// The project it was made in: a clip's is its VOD's.
    project: Option<i64>,
    /// A frame of it.
    poster: Option<PathBuf>,
    seconds: f64,
    /// When it last changed.
    at: String,
    /// The file a player opens.
    file: Option<PathBuf>,
    /// Where it stands, when that is worth a word: "Not rendered", "Not posted".
    stands: Option<&'static str>,
}

pub struct Library {
    link: Arc<Link>,
    projects: Vec<(i64, String)>,
    made: Vec<Made>,
    /// Only this kind, and only this project.
    kind: Option<Kind>,
    project: Option<i64>,
    menu: bool,
    error: Option<String>,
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
        kind: Kind::Video, id: video["id"].as_i64()?, title: video["title"].as_str()?.to_string(), project: video["project_id"].as_i64(), poster: path(&video["poster"]),
        seconds: video["duration_frames"].as_f64().unwrap_or_default() / video["fps"].as_f64().filter(|fps| *fps > 0.).unwrap_or(30.),
        at: video["updated_at"].as_str()?.to_string(), stands: file.is_none().then_some("Not rendered"), file,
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
        kind: Kind::Clip, id: clip["id"].as_i64()?, title: clip["title"].as_str()?.to_string(), poster: path(&clip["poster"]),
        project: clip["vod_id"].as_i64().and_then(|vod| vods.iter().find(|(id, _)| *id == vod)).map(|(_, project)| *project),
        seconds: clip["length_s"].as_f64().unwrap_or_default(), at: clip["updated_at"].as_str()?.to_string(), file: Some(file), stands: Some(stands),
    })
}

impl Library {
    pub fn new(link: Arc<Link>, projects: Vec<(i64, String)>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let mut library = Library { link, projects, made: Vec::new(), kind: None, project: None, menu: false, error: None, read_once: false, reading: false, stale: false };
        library.read(window, cx);
        library
    }

    /// The engine said a video or a clip changed.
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
            let got: Result<Vec<Made>, Refused> = cx.background_executor().spawn(async move {
                let mut made = Vec::new();
                for project in projects {
                    made.extend(link.call("video.list", json!({"project_id": project}))?["videos"].as_array().into_iter().flatten().filter_map(video));
                }
                // Clips are a plugin: where it is off the engine refuses, and there are none.
                if let (Ok(clips), Ok(vods)) = (link.call("clips.clip.list", json!({})), link.call("clips.vod.list", json!({}))) {
                    let vods: Vec<(i64, i64)> = vods["vods"].as_array().into_iter().flatten().filter_map(|vod| Some((vod["id"].as_i64()?, vod["project_id"].as_i64()?))).collect();
                    made.extend(clips["clips"].as_array().into_iter().flatten().filter_map(|made| clip(made, &vods)));
                }
                made.sort_by(|a, b| b.at.cmp(&a.at));
                Ok(made)
            }).await;
            this.update(cx, |library, cx| {
                (library.reading, library.read_once) = (false, true);
                match got {
                    Ok(made) => (library.made, library.error) = (made, None),
                    Err(refused) => library.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Opens a file in the machine's own player, off the window's thread.
    fn open(&mut self, file: PathBuf, cx: &mut Context<Self>) {
        self.error = None;
        cx.spawn(async move |this, cx| {
            let opened = cx.background_executor().spawn(async move {
                use std::process::{Command, Stdio};
                Command::new("xdg-open").arg(&file).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).status().is_ok_and(|status| status.success())
            }).await;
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
        for (at, (name, kind)) in [("All", None), ("Videos", Some(Kind::Video)), ("Clips", Some(Kind::Clip))].into_iter().enumerate() {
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
            deferred(anchored().snap_to_window().child(card)).with_priority(1)
        });
        let projects = div().flex_none()
            .child(div().id("projects").h(px(30.)).px(px(10.)).flex().items_center().gap(px(7.)).rounded(px(8.)).text_size(px(13.)).text_color(rgb(INK2)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
                .child(icon("folder", 14, INK3)).child(SharedString::from(chosen)).child(icon("chevron-down", 13, INK3))
                .on_click(cx.listener(|library, _, _, cx| {
                    library.menu = !library.menu;
                    cx.notify();
                })))
            .children(menu);
        div().flex().items_center().gap(px(12.)).child(kinds).children((self.projects.len() > 1).then_some(projects))
    }

    fn tile(&self, at: usize, made: &Made, cx: &mut Context<Self>) -> AnyElement {
        let plays = made.file.is_some();
        let plate = div().w_full().h(px(162.)).relative().flex().items_center().justify_center().overflow_hidden().rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge())
            .children(made.poster.clone().map(|poster| img(poster).size_full().object_fit(ObjectFit::Contain)))
            // No frame of it was ever drawn: the plate says what it is.
            .children((made.poster.is_none() && !plays).then(|| icon("film", 20, 0x4A4A4A)))
            .children(plays.then(|| div().absolute().inset_0().flex().items_center().justify_center()
                .child(div().size(px(34.)).flex().items_center().justify_center().rounded_full().bg(gpui::rgba(0x070707CC)).child(icon("play", 14, INK)))));
        let kind = match made.kind {
            Kind::Video => "Video",
            Kind::Clip => "Clip",
        };
        let place = made.project.and_then(|id| self.projects.iter().find(|project| project.0 == id)).map(|project| project.1.clone());
        let after = match (made.stands, place) {
            (Some(stands), _) => stands.to_string(),
            (None, Some(place)) => format!("{place}, {}", day(&made.at)),
            (None, None) => day(&made.at),
        };
        let tile = div().id(("made", at)).w(px(288.)).flex_none().flex().flex_col().gap(px(8.)).rounded(px(10.))
            .child(plate)
            .child(div().px(px(2.)).flex().flex_col().gap(px(4.))
                .child(div().w_full().truncate().text_size(px(13.5)).font_weight(FontWeight::MEDIUM).child(SharedString::from(made.title.clone())))
                .child(div().w_full().flex().items_center().gap(px(8.)).text_size(px(12.))
                    .child(div().flex_none().text_color(rgb(INK2)).child(SharedString::from(format!("{kind}, {}", length(made.seconds)))))
                    .child(div().min_w_0().truncate().text_color(rgb(INK3)).child(SharedString::from(after)))));
        match made.file.clone() {
            Some(file) => tile.cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.opacity(0.85))
                .on_click(cx.listener(move |library, _, _, cx| library.open(file.clone(), cx))).into_any_element(),
            None => tile.border_2().border_color(clear()).into_any_element(),
        }
    }
}

impl Render for Library {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        let mut grid = div().w_full().flex().flex_wrap().gap(px(18.));
        let mut any = false;
        for (at, made) in self.shown().enumerate() {
            any = true;
            grid = grid.child(self.tile(at, made, cx));
        }
        // Nothing made is said in the words of what was asked for.
        let none = (!any && self.read_once && self.error.is_none()).then(|| {
            let what = match self.kind {
                None => "videos or clips",
                Some(Kind::Video) => "videos",
                Some(Kind::Clip) => "clips",
            };
            let place = self.project.and_then(|id| self.projects.iter().find(|project| project.0 == id)).map(|project| format!(" in {}", project.1)).unwrap_or_default();
            div().text_size(px(13.)).text_color(rgb(INK3)).child(SharedString::from(format!("No {what}{place} yet.")))
        });
        div().id("library").size_full().overflow_y_scrollbar()
            .child(div().w_full().px(px(36.)).py(px(24.)).flex().flex_col().gap(px(22.))
                .child(div().w_full().flex().items_center()
                    .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Library"))
                    .child(self.filters(cx)))
                .children(self.error.clone().map(|error| div().text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
                .children(none)
                .child(grid))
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
}
