//! What is picked as a picture: a PNG file each in the person's Pictures folder, at its own size,
//! twice or three times that, or one picture of it all on the clipboard. The renderer that
//! answers `design.render` (`relay_draw`) draws it from the page as it stands here, on a thread
//! of its own, each layer alone on nothing: an artboard brings its ground, a text only its words.
use super::{Design, clip};
use gpui::Context;
use relay_client::design::layout::{self, Placed};
use relay_client::design::{Rect, Scene, bounds::painted_bounds, boxes, edit, names};
use relay_draw::paint::{Shot, layer};
use std::io::Write as _;
use std::path::{Path, PathBuf};

/// The longest side of a picture, which every program still opens, and the most it covers: past
/// that a long page would ask for more memory than the machine may have.
const MAX_SIDE: u32 = 8192;
const MAX_AREA: f64 = 40e6;

/// The page to draw from: a copy, which shares all of it, so it is drawn on any thread.
struct Sheet {
    scene: Scene,
    page: String,
    assets: PathBuf,
}

/// A layer as a picture: how wide and tall, its pixels with their share laid in, and its scale.
struct Picture {
    size: (u32, u32),
    drawn: relay_draw::paint::Drawn,
    scale: f64,
}

impl Sheet {
    /// `ids` drawn over each other as one picture, `scale` px to a point of the design, or as
    /// many as a picture may have. `None` when nothing of them shows.
    fn picture(&self, placed: &Placed, fonts: &relay_draw::fonts::Fonts, ids: &[String], scale: f64) -> Option<Picture> {
        let area = ids.iter().filter_map(|id| painted_bounds(&self.scene, placed, fonts, id)).reduce(|a, b| a.union(&b)).map(|area| boxes::whole_px(&area))?;
        let area = Rect::new(area.x, area.y, area.w.max(1.), area.h.max(1.));
        let scale = boxes::fit_scale(&area, scale, MAX_SIDE, MAX_AREA);
        let side = |long: f64| ((long * scale).ceil() as u32).clamp(1, MAX_SIDE);
        let size = (side(area.w), side(area.h));
        let shot = Shot { scene: &self.scene, placed, fonts, page: &self.page, area, scale, assets: &self.assets, poses: None, at_ms: None };
        let mut all = ids.iter().filter_map(|id| layer(&shot, id, false, size).ok());
        let mut drawn = all.next()?;
        for over in all {
            lay_over(drawn.pixmap.data_mut(), over.pixmap.data());
        }
        Some(Picture { size, drawn, scale })
    }
}

/// `over` laid on `under`, both with their share of themselves laid in.
fn lay_over(under: &mut [u8], over: &[u8]) {
    for (under, over) in under.as_chunks_mut::<4>().0.iter_mut().zip(over.as_chunks::<4>().0) {
        let left = 255 - u16::from(over[3]);
        for (under, over) in under.iter_mut().zip(over) {
            *under = (u16::from(*over) + (u16::from(*under) * left + 127) / 255).min(255) as u8;
        }
    }
}

/// The person's Pictures folder as their desktop has it (`user-dirs.dirs`), or the one of that
/// name; their home when neither is there.
fn pictures(home: &Path, dirs: Option<&str>) -> PathBuf {
    let named = dirs.and_then(|dirs| dirs.lines().find_map(|line| line.trim().strip_prefix("XDG_PICTURES_DIR=")))
        .map(|path| path.trim().trim_matches('"'))
        .map(|path| path.strip_prefix("$HOME").map_or_else(|| PathBuf::from(path), |under| home.join(under.trim_start_matches('/'))));
    [named, Some(home.join("Pictures"))].into_iter().flatten().find(|dir| dir.is_dir()).unwrap_or_else(|| home.to_path_buf())
}

/// A layer's name as a file's, with how many times its size it is; the `nth` of that name, from 1.
fn file_name(name: &str, times: u8, nth: u32) -> String {
    let size = if times > 1 { format!("@{times}x") } else { String::new() };
    let again = if nth > 1 { format!(" ({nth})") } else { String::new() };
    format!("{}{size}{again}.png", names::file_stem(name, 200))
}

/// Writes `png` to a file of its own in `dir`, beside whatever is there.
fn write(dir: &Path, name: &str, times: u8, png: &[u8]) -> std::io::Result<String> {
    for nth in 1.. {
        let name = file_name(name, times, nth);
        match std::fs::OpenOptions::new().write(true).create_new(true).open(dir.join(&name)) {
            Ok(mut file) => return file.write_all(png).map(|()| name),
            Err(error) if error.kind() == std::io::ErrorKind::AlreadyExists => {}
            Err(error) => return Err(error),
        }
    }
    unreachable!("some number is free")
}

/// What is said of `saved`, the names of the files written to `dir`.
fn told(saved: &[String], dir: &Path, home: &Path) -> String {
    let folder = if dir == home { "your home folder".into() } else { dir.file_name().map_or_else(|| dir.display().to_string(), |name| name.to_string_lossy().into_owned()) };
    match saved {
        [one] => format!("Saved {one} in {folder}."),
        many => format!("Saved {} pictures in {folder}.", many.len()),
    }
}

impl Design {
    /// Saves each layer picked as a PNG `times` its size, or, with 0, puts them on the clipboard
    /// as one picture, at twice their size.
    pub(super) fn export(&mut self, times: u8, cx: &mut Context<Self>) {
        let (Some((scene, _)), Some(shown)) = (self.page(), &self.shown) else { return };
        let ids = edit::outermost(&scene, &shown.selected);
        let sheet = Sheet { scene: (*scene).clone(), page: shown.page.clone(), assets: self.solids.borrow().assets.clone() };
        let named: Vec<(String, String)> = ids.iter().filter_map(|id| Some((id.clone(), names::display_name(scene.node(id)?)))).collect();
        cx.spawn(async move |this, cx| {
            let said = cx.background_executor().spawn(async move {
                let fonts = relay_draw::fonts::Fonts::new(&sheet.scene);
                let placed = layout::place(&sheet.scene, &sheet.page, &fonts);
                let said = if times == 0 { copied(&sheet, &placed, &fonts, &ids) } else { saved(&sheet, &placed, &fonts, &named, times) };
                drop((placed, fonts));
                relay_draw::let_go();
                super::give_back();
                said
            }).await;
            this.update(cx, |this, cx| this.say(said, cx)).ok();
        }).detach();
    }
}

const NOTHING: &str = "What is picked shows nothing to make a picture of.";

fn copied(sheet: &Sheet, placed: &Placed, fonts: &relay_draw::fonts::Fonts, ids: &[String]) -> String {
    let Some(picture) = sheet.picture(placed, fonts, ids, 2.) else { return NOTHING.into() };
    let (w, h) = picture.size;
    match picture.drawn.png() {
        Ok(png) => if clip::offer(vec![("image/png", png)]) { format!("Copied as a picture, {w} × {h}.") } else { "This desktop does not let a picture be copied from here. Save it as PNG instead.".into() },
        Err(why) => format!("The picture could not be made: {why}"),
    }
}

fn saved(sheet: &Sheet, placed: &Placed, fonts: &relay_draw::fonts::Fonts, named: &[(String, String)], times: u8) -> String {
    let Some(home) = std::env::var_os("HOME").map(PathBuf::from) else { return "There is no home folder to save it in.".into() };
    let config = std::env::var_os("XDG_CONFIG_HOME").map_or_else(|| home.join(".config"), PathBuf::from);
    let dir = pictures(&home, std::fs::read_to_string(config.join("user-dirs.dirs")).ok().as_deref());
    let (mut saved, mut smaller) = (Vec::new(), None);
    for (id, name) in named {
        let Some(picture) = sheet.picture(placed, fonts, std::slice::from_ref(id), f64::from(times)) else { continue };
        if picture.scale < f64::from(times) {
            smaller = Some(picture.size);
        }
        match picture.drawn.png().and_then(|png| write(&dir, name, times, &png).map_err(|error| error.to_string())) {
            Ok(name) => saved.push(name),
            Err(why) => return format!("It could not be saved in {}: {why}", dir.display()),
        }
    }
    if saved.is_empty() {
        return NOTHING.into();
    }
    let mut said = told(&saved, &dir, &home);
    if let Some((w, h)) = smaller {
        said.push_str(&format!(" It is {w} × {h}, as big as a picture is made."));
    }
    said
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn sheet() -> Sheet {
        Sheet { scene: Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page", "fill": "#101010"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 100, "y": 50, "w": 40, "h": 30, "fill": "#FF0000"},
            {"id": "dot", "kind": "rect", "parent": "home", "x": 10, "y": 10, "w": 10, "h": 10, "fill": "#0000FF", "radius": 0},
            {"id": "beside", "kind": "rect", "parent": "page-1", "x": 150, "y": 50, "w": 10, "h": 10, "fill": "#00FF00", "radius": 0},
            {"id": "gone", "kind": "rect", "parent": "page-1", "w": 10, "h": 10, "hidden": true},
        ])).unwrap()), page: "page-1".into(), assets: PathBuf::new() }
    }

    #[test]
    fn a_picture_is_what_is_picked_and_nothing_round_it() {
        let sheet = sheet();
        let fonts = relay_draw::fonts::Fonts::new(&sheet.scene);
        let placed = layout::place(&sheet.scene, "page-1", &fonts);
        let ids = |ids: &[&str]| ids.iter().map(|id| id.to_string()).collect::<Vec<_>>();
        let picture = sheet.picture(&placed, &fonts, &ids(&["home"]), 2.).unwrap();
        assert_eq!(picture.size, (80, 60));
        let at = |picture: &Picture, x: usize, y: usize| { let at = (y * picture.size.0 as usize + x) * 4; picture.drawn.pixmap.data()[at..at + 4].to_vec() };
        assert_eq!((at(&picture, 4, 30), at(&picture, 30, 30)), (vec![255, 0, 0, 255], vec![0, 0, 255, 255]));
        // Two together keep their places, and the page between them is not drawn.
        let picture = sheet.picture(&placed, &fonts, &ids(&["home", "beside"]), 1.).unwrap();
        assert_eq!((picture.size, at(&picture, 55, 5), at(&picture, 45, 5)[3]), ((60, 30), vec![0, 255, 0, 255], 0));
        assert!(sheet.picture(&placed, &fonts, &ids(&["gone"]), 1.).is_none());
        // One that would be too big is made as big as it may be.
        assert!(sheet.picture(&placed, &fonts, &ids(&["home"]), 1000.).is_some_and(|picture| picture.size.0 <= MAX_SIDE && picture.scale < 1000.));
    }

    #[test]
    fn a_file_is_named_after_its_layer_and_takes_no_others_place() {
        let dir = std::env::temp_dir().join(format!("relay-v5-export-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let put = |times| write(&dir, "Home / start", times, b"x").unwrap();
        assert_eq!([put(1), put(1), put(3)], ["Home - start.png", "Home - start (2).png", "Home - start@3x.png"]);
        assert_eq!(told(&["a.png".into()], &dir.join("Pictures"), &dir), "Saved a.png in Pictures.");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn pictures_go_where_the_desktop_keeps_them() {
        let home = std::env::temp_dir().join(format!("relay-v5-home-{}", std::process::id()));
        std::fs::create_dir_all(home.join("Images")).unwrap();
        assert_eq!(pictures(&home, Some("XDG_MUSIC_DIR=\"$HOME/Music\"\nXDG_PICTURES_DIR=\"$HOME/Images\"\n")), home.join("Images"));
        assert_eq!(pictures(&home, None), home);
        std::fs::create_dir_all(home.join("Pictures")).unwrap();
        assert_eq!(pictures(&home, Some("XDG_PICTURES_DIR=\"/nowhere\"")), home.join("Pictures"));
        std::fs::remove_dir_all(&home).unwrap();
    }
}
