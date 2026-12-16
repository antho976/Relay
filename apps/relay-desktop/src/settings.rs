//! Settings (design 55, sheet 14): how the window looks, when the person is told, and what a new
//! chat starts with. What it stores is under `v5` in the engine's settings (`settings.set`), which
//! the window reads back when the engine says they changed; how many threads agents get during a
//! game is the engine's own `performance.gaming.threads`.
use std::sync::Arc;

use gpui::{AnyElement, Context, Div, FontWeight, SharedString, Window, anchored, deferred, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::scroll::ScrollableElement as _;
use gpui_component::switch::Switch;
use serde_json::{Value, json};

use crate::chat::key;
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::shell::{EFFORTS, MODELS};
use crate::theme::*;

/// The sizes text is read at, as stored.
pub const SIZES: [&str; 3] = ["small", "normal", "large"];
/// Where a new chat's work happens, as `session.create` names it.
const PLACES: [(&str, &str); 2] = [("New worktree", "new"), ("The project's folder", "primary")];

#[derive(Clone, Copy, PartialEq)]
enum Menu {
    Model,
    Place,
    Threads,
}

pub struct Settings {
    link: Arc<Link>,
    /// What is stored under `v5`; what is missing is read as its default.
    v5: Value,
    /// Threads agents share while a game is open.
    threads: u64,
    menu: Option<Menu>,
    error: Option<String>,
    reading: bool,
    stale: bool,
}

/// The accent stored, when it is one of the six.
pub fn accent_of(v5: &Value) -> u32 {
    let stored = v5["look"]["accent"].as_str().and_then(|hex| u32::from_str_radix(hex.trim_start_matches('#'), 16).ok());
    stored.filter(|hex| ACCENTS.contains(hex)).unwrap_or(ACCENTS[0])
}

/// The text size stored: 0 small, 1 normal, 2 large.
pub fn text_of(v5: &Value) -> usize {
    SIZES.iter().position(|size| v5["look"]["text"] == *size).unwrap_or(1)
}

/// Where in a list of names and what they are sent as the stored one is; the first when none is.
pub fn picked(list: &[(&str, Option<&str>)], stored: &Value) -> usize {
    list.iter().position(|(_, sent)| sent.is_some() && stored.as_str() == *sent).unwrap_or(0)
}

/// Where new chats work: `primary` when the person chose the project's own folder.
pub fn place_of(v5: &Value) -> &'static str {
    if v5["new"]["worktree"] == "primary" { "primary" } else { "new" }
}

fn label(text: &'static str) -> Div {
    div().pt(px(20.)).pb(px(4.)).text_size(px(12.)).text_color(rgb(INK3)).child(text)
}

/// One setting: what it is, a line about it when it needs one, and its control at the right.
fn row(title: &'static str, note: Option<String>, control: impl IntoElement) -> Div {
    div().w_full().min_h(px(44.)).py(px(8.)).flex().items_center().gap(px(24.))
        .child(div().flex_1().min_w_0().flex().flex_col().gap(px(2.))
            .child(div().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(title))
            .children(note.map(|note| div().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(note)))))
        .child(div().flex_none().child(control))
}

impl Settings {
    pub fn new(link: Arc<Link>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let mut settings = Settings { link, v5: Value::Null, threads: 2, menu: None, error: None, reading: false, stale: false };
        settings.read(window, cx);
        settings
    }

    /// The engine said a setting changed.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                (link.call("settings.get", json!({"path": "v5"})), link.call("settings.get", json!({"path": "performance.gaming.threads"})))
            }).await;
            this.update(cx, |settings, cx| {
                settings.reading = false;
                match got {
                    (Ok(v5), Ok(threads)) => {
                        settings.v5 = v5["value"].clone();
                        settings.threads = threads["value"].as_u64().unwrap_or(2);
                    }
                    (Err(refused), _) | (_, Err(refused)) => settings.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Stores one setting. It shows at once; a refusal is said and the stored value read back.
    fn set(&mut self, path: &'static str, value: Value, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(under) = path.strip_prefix("v5.") {
            let mut at = &mut self.v5;
            for part in under.split('.') {
                if !at.is_object() {
                    *at = json!({});
                }
                at = &mut at[part];
            }
            *at = value.clone();
        } else if let Some(threads) = value.as_u64() {
            self.threads = threads;
        }
        (self.menu, self.error) = (None, None);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let answer = cx.background_executor().spawn(async move { link.call("settings.set", json!({"path": path, "value": value})) }).await;
            if let Err(refused) = answer {
                this.update(cx, |settings, cx| {
                    settings.error = Some(Refused::words(&refused));
                    settings.told(cx);
                }).ok();
            }
        }).detach();
        cx.notify();
    }

    fn on(&self, key: &str) -> bool {
        self.v5["tell"][key].as_bool().unwrap_or(true)
    }

    fn switch(&self, id: &'static str, path: &'static str, on: bool, cx: &mut Context<Self>) -> Switch {
        Switch::new(id).small().checked(on).on_click(cx.listener(move |settings, on: &bool, window, cx| settings.set(path, json!(*on), window, cx)))
    }

    /// A key that says what is chosen and opens the choices under it.
    fn chooser(&self, id: &'static str, which: Menu, chosen: String, choices: Vec<AnyElement>, cx: &mut Context<Self>) -> Div {
        let open = self.menu == Some(which);
        let card = open.then(|| {
            let card = div().occlude().mt(px(6.)).min_w(px(180.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down_out(cx.listener(|settings, _, _, cx| {
                    settings.menu = None;
                    cx.notify();
                }))
                .children(choices);
            deferred(anchored().snap_to_window().child(card)).with_priority(1)
        });
        div().child(key(id, chosen).child(icon("chevron-down", 12, INK3)).on_click(cx.listener(move |settings, _, _, cx| {
            settings.menu = if open { None } else { Some(which) };
            cx.notify();
        }))).children(card)
    }

    fn choice(&self, id: impl Into<gpui::ElementId>, name: impl Into<SharedString>, on: bool, path: &'static str, value: Value, cx: &mut Context<Self>) -> AnyElement {
        div().id(id).h(px(30.)).px(px(10.)).flex().items_center().rounded(px(8.)).text_size(px(13.)).cursor_pointer()
            .text_color(rgb(if on { INK } else { INK2 })).when(on, |row| row.bg(rgb(SELECTED))).hover(|s| s.bg(rgb(HOVER)))
            .child(name.into())
            .on_click(cx.listener(move |settings, _, window, cx| settings.set(path, value.clone(), window, cx)))
            .into_any_element()
    }

    fn look(&self, cx: &mut Context<Self>) -> Div {
        let (accent, text) = (accent_of(&self.v5), text_of(&self.v5));
        let mut swatches = div().flex().items_center().gap(px(4.));
        for (at, hex) in ACCENTS.into_iter().enumerate() {
            // The one chosen wears a ring, so it reads without telling the colours apart.
            swatches = swatches.child(div().id(("accent", at)).size(px(28.)).flex().items_center().justify_center().rounded_full().cursor_pointer()
                .border_2().border_color(if hex == accent { rgb(INK2) } else { clear() }).tab_index(0).focus_visible(ring_in)
                .child(div().size(px(16.)).rounded_full().bg(rgb(hex)))
                .on_click(cx.listener(move |settings, _, window, cx| settings.set("v5.look.accent", json!(format!("#{hex:06X}")), window, cx))));
        }
        let mut sizes = div().p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).flex().items_center().gap(px(2.));
        for (at, name) in ["Small", "Normal", "Large"].into_iter().enumerate() {
            let on = at == text;
            sizes = sizes.child(div().id(("size", at)).h(px(28.)).px(px(12.)).flex().items_center().rounded(px(7.)).text_size(px(13.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_color(rgb(if on { INK } else { INK2 })).when(on, |seg| seg.bg(rgb(SELECTED)).font_weight(FontWeight::MEDIUM)).when(!on, |seg| seg.hover(|s| s.text_color(rgb(INK))))
                .child(name)
                .on_click(cx.listener(move |settings, _, window, cx| settings.set("v5.look.text", json!(SIZES[at]), window, cx))));
        }
        div().w_full().flex().flex_col()
            .child(label("Look"))
            .child(row("Accent", Some("Marks what needs you, and nothing else.".into()), swatches))
            .child(row("Text size", Some("Chats, files and the terminal.".into()), sizes))
    }

    fn tell(&self, cx: &mut Context<Self>) -> Div {
        div().w_full().flex().flex_col()
            .child(label("Tell me when"))
            .child(row("A chat needs me", Some("A permission, a question or a choice.".into()), self.switch("needs", "v5.tell.needs", self.on("needs"), cx)))
            .child(row("A chat is done", Some("Its turn is over. Nothing is said while this window is in front.".into()), self.switch("done", "v5.tell.done", self.on("done"), cx)))
            .child(row("While I play", Some("Hold everything until the game closes, then say it once.".into()), self.switch("hold", "v5.tell.hold", self.on("hold"), cx)))
    }

    fn new_chats(&self, cx: &mut Context<Self>) -> Div {
        let (model, effort) = (picked(MODELS, &self.v5["new"]["model"]), picked(EFFORTS, &self.v5["new"]["effort"]));
        let chosen = match (MODELS[model], EFFORTS[effort]) {
            ((name, None), (_, None)) => name.to_string(),
            ((name, Some(_)), (_, None)) => name.to_string(),
            ((_, None), (effort, _)) => format!("{effort} effort"),
            ((name, _), (effort, _)) => format!("{name} \u{b7} {effort}"),
        };
        let mut models: Vec<AnyElement> = MODELS.iter().enumerate().map(|(at, (name, sent))| self.choice(("model", at), *name, at == model, "v5.new.model", json!(sent), cx)).collect();
        models.push(div().px(px(10.)).pt(px(10.)).pb(px(4.)).text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child("Effort").into_any_element());
        models.extend(EFFORTS.iter().enumerate().map(|(at, (name, sent))| self.choice(("effort", at), *name, at == effort, "v5.new.effort", json!(sent), cx)));

        let place = place_of(&self.v5);
        let places = PLACES.iter().enumerate().map(|(at, (name, sent))| self.choice(("place", at), *name, *sent == place, "v5.new.worktree", json!(sent), cx)).collect();
        let place_name = PLACES.iter().find(|(_, sent)| *sent == place).map_or(PLACES[0].0, |(name, _)| name);

        // As many as the machine has, in steps a person would pick.
        let all = std::thread::available_parallelism().map_or(1, |threads| threads.get() as u64);
        let said = |threads: u64| if threads == 1 { "1 thread".to_string() } else { format!("{threads} threads") };
        let steps = [1, 2, 4, 6, 8, 12, 16].into_iter().filter(|threads| *threads <= all).chain((!matches!(self.threads, 1 | 2 | 4 | 6 | 8 | 12 | 16)).then_some(self.threads));
        let threads = steps.map(|threads| self.choice(("threads", threads), said(threads), threads == self.threads, "performance.gaming.threads", json!(threads), cx)).collect();

        div().w_full().flex().flex_col()
            .child(label("New chats"))
            .child(row("Model", None, self.chooser("model", Menu::Model, chosen, models, cx)))
            .child(row("Where code work happens", Some("A worktree keeps each chat's changes apart.".into()), self.chooser("place", Menu::Place, place_name.to_string(), places, cx)))
            .child(row("Agents use while I play", Some(format!("Of {all} processor threads.")), self.chooser("threads", Menu::Threads, said(self.threads), threads, cx)))
    }
}

impl Render for Settings {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        div().id("settings").size_full().overflow_y_scrollbar().p(px(36.)).flex().flex_col()
            .child(div().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Settings"))
            .children(self.error.clone().map(|error| div().pt(px(12.)).text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().w_full().max_w(px(680.)).flex().flex_col()
                .child(self.look(cx))
                .child(self.tell(cx))
                .child(self.new_chats(cx)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_not_stored_reads_as_its_default() {
        let none = Value::Null;
        assert_eq!((accent_of(&none), text_of(&none), place_of(&none)), (ACCENTS[0], 1, "new"));
        assert_eq!(picked(MODELS, &none["new"]["model"]), 0);
        let set = json!({"look": {"accent": "#6CB6FF", "text": "large"}, "new": {"model": "opus", "effort": "high", "worktree": "primary"}});
        assert_eq!((accent_of(&set), text_of(&set), place_of(&set)), (0x6CB6FF, 2, "primary"));
        assert_eq!((MODELS[picked(MODELS, &set["new"]["model"])].0, EFFORTS[picked(EFFORTS, &set["new"]["effort"])].0), ("Opus", "High"));
        // A colour that is not one of the six, typed into the store by hand, is not drawn.
        assert_eq!(accent_of(&json!({"look": {"accent": "#FF00FF"}})), ACCENTS[0]);
    }
}
