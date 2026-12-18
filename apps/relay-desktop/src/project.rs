//! A project's settings: its name, the branch new chats start from, and the commands that build
//! and run it (`project.update`), as v4's project settings set them. A page in the chat's place,
//! opened from the project's key in the side list.
use std::sync::Arc;

use gpui::{Context, Div, Entity, FontWeight, SharedString, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::input::{Input, InputEvent, InputState};
use gpui_component::scroll::ScrollableElement as _;
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::link::{Link, Refused};
use crate::theme::*;

/// The fields, in order: what `project.update` calls each, what the page calls it, a line about
/// it, and whether it reads as code.
const FIELDS: [(&str, &str, &str, bool); 4] = [
    ("name", "Name", "How the side list names it.", false),
    ("base_branch", "Base branch", "New chats start from it. Those made before stay where they are.", true),
    ("build_cmd", "Build command", "Runs when an integration builds the merged work. Empty: no build step.", true),
    ("run_cmd", "Run command", "Installs the build on a device. Empty: an Android project uses its Gradle wrapper, any other has none.", true),
];

pub struct ProjectPage {
    link: Arc<Link>,
    pub id: i64,
    /// What the engine holds of it, as last read.
    stored: Value,
    fields: [Entity<InputState>; 4],
    /// What the person typed differs from what is stored.
    dirty: bool,
    saving: bool,
    /// The engine said the project changed: read again when next drawn.
    stale: bool,
    /// What the last save or read said: words, and whether they are a refusal.
    said: Option<(String, bool)>,
    _subs: Vec<Subscription>,
}

/// What a field holds as `project.update` takes it: a name and a branch as typed, a command trimmed
/// and none when empty.
fn sent(field: &str, typed: &str) -> Value {
    match (field, typed.trim()) {
        ("build_cmd" | "run_cmd", "") => Value::Null,
        ("build_cmd" | "run_cmd" | "name", trimmed) => json!(trimmed),
        _ => json!(typed),
    }
}

/// What a stored value reads as in its field.
fn shown(stored: &Value, field: &str) -> String {
    stored[field].as_str().unwrap_or_default().to_string()
}

/// What of the typed values differs from the stored ones, as `project.update` takes it.
fn changes(stored: &Value, typed: &[String; 4]) -> serde_json::Map<String, Value> {
    FIELDS.iter().zip(typed).filter(|((field, ..), typed)| sent(field, typed) != sent(field, &shown(stored, field)))
        .map(|((field, ..), typed)| (field.to_string(), sent(field, typed))).collect()
}

impl ProjectPage {
    pub fn new(link: Arc<Link>, id: i64, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let fields = FIELDS.map(|(field, ..)| cx.new(|cx| InputState::new(window, cx).placeholder(if matches!(field, "build_cmd" | "run_cmd") { "None" } else { "" })));
        let subs = fields.iter().map(|field| cx.subscribe_in(field, window, |page: &mut ProjectPage, _, event: &InputEvent, window, cx| match event {
            InputEvent::Change => page.typed(cx),
            InputEvent::PressEnter { .. } => page.save(window, cx),
            _ => {}
        })).collect();
        let mut page = ProjectPage { link, id, stored: Value::Null, fields, dirty: false, saving: false, stale: false, said: None, _subs: subs };
        page.read(window, cx);
        page
    }

    /// The engine said a project changed: one with nothing typed shows what it holds now.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        if !self.dirty && !self.saving {
            self.stale = true;
            cx.notify();
        }
    }

    fn values(&self, cx: &Context<Self>) -> [String; 4] {
        [0, 1, 2, 3].map(|at| self.fields[at].read(cx).value().to_string())
    }

    fn typed(&mut self, cx: &mut Context<Self>) {
        let dirty = !changes(&self.stored, &self.values(cx)).is_empty();
        if dirty != self.dirty || (dirty && self.said.is_some()) {
            self.dirty = dirty;
            self.said = None;
            cx.notify();
        }
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let (link, id) = (self.link.clone(), self.id);
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("project.get", json!({"project_id": id})) }).await;
            this.update_in(cx, |page, window, cx| {
                match got {
                    Ok(project) => page.fill(project, window, cx),
                    Err(refused) => page.said = Some((refused.words(), true)),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    fn fill(&mut self, project: Value, window: &mut Window, cx: &mut Context<Self>) {
        for (at, (field, ..)) in FIELDS.iter().enumerate() {
            let value = shown(&project, field);
            self.fields[at].update(cx, |state, cx| state.set_value(value, window, cx));
        }
        (self.stored, self.dirty) = (project, false);
    }

    fn discard(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let stored = self.stored.clone();
        self.fill(stored, window, cx);
        self.said = None;
        cx.notify();
    }

    fn save(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let mut payload = changes(&self.stored, &self.values(cx));
        if payload.is_empty() || self.saving {
            return;
        }
        if payload.get("name").is_some_and(|name| name.as_str().is_none_or(str::is_empty)) {
            self.said = Some(("A project needs a name.".into(), true));
            cx.notify();
            return;
        }
        payload.insert("project_id".into(), json!(self.id));
        (self.saving, self.said) = (true, None);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call("project.update", Value::Object(payload)) }).await;
            this.update_in(cx, |page, window, cx| {
                page.saving = false;
                match done {
                    Ok(project) => {
                        page.fill(project, window, cx);
                        page.said = Some(("Saved.".into(), false));
                    }
                    Err(refused) => page.said = Some((Refused::words(&refused), true)),
                }
                cx.notify();
            }).ok();
        }).detach();
        cx.notify();
    }
}

/// One setting: what it is and a line about it, its field at the right.
fn row(title: &'static str, note: &'static str, field: Div) -> Div {
    div().w_full().min_h(px(52.)).py(px(8.)).flex().items_center().gap(px(24.))
        .child(div().flex_1().min_w_0().flex().flex_col().gap(px(2.))
            .child(div().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(title))
            .child(div().text_size(px(12.)).text_color(rgb(INK3)).child(note)))
        .child(field)
}

impl Render for ProjectPage {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if std::mem::take(&mut self.stale) {
            self.read(window, cx);
        }
        let name = self.stored["name"].as_str().unwrap_or_default().to_string();
        let path = self.stored["path"].as_str().unwrap_or_default().to_string();
        let mut rows = div().w_full().max_w(px(680.)).pt(px(12.)).flex().flex_col();
        for (at, (_, title, note, code)) in FIELDS.iter().enumerate() {
            let field = div().w(px(300.)).h(px(32.)).flex_none().px(px(4.)).flex().items_center().rounded(px(8.)).bg(rgb(CONTROL)).text_size(px(13.))
                .when(*code, |field| field.font_family(MONO).text_size(px(12.5)))
                .child(Input::new(&self.fields[at]).appearance(false));
            rows = rows.child(row(title, note, field));
        }
        let ready = self.dirty && !self.saving;
        let foot = div().w_full().max_w(px(680.)).pt(px(16.)).flex().items_center().gap(px(8.))
            .child(div().flex_1().min_w_0().text_size(px(12.5)).children(self.said.clone().map(|(words, refused)| div().text_color(rgb(if refused { HELD } else { INK3 })).child(SharedString::from(words)))))
            .children(self.dirty.then(|| key("discard", "Discard").on_click(cx.listener(|page, _, window, cx| page.discard(window, cx)))))
            .children(ready.then(|| primary("save", "Save").on_click(cx.listener(|page, _, window, cx| page.save(window, cx)))));
        div().id("project").size_full().overflow_y_scrollbar().p(px(36.)).flex().flex_col()
            .child(div().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child(SharedString::from(name)))
            .child(div().pt(px(4.)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(path)))
            .child(rows)
            .child(foot)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_what_changed_is_sent_and_an_empty_command_is_none() {
        let stored = json!({"name": "relay", "base_branch": "main", "build_cmd": "cargo build", "run_cmd": null});
        let same = ["relay".to_string(), "main".into(), "cargo build".into(), "".into()];
        assert!(changes(&stored, &same).is_empty());
        // Spaces around a command are not a change; a command emptied is one, sent as none.
        let typed = ["relay".to_string(), "main".into(), " cargo build ".into(), "".into()];
        assert!(changes(&stored, &typed).is_empty());
        let typed = ["Relay".to_string(), "dev".into(), "".into(), "./run.sh".into()];
        assert_eq!(Value::Object(changes(&stored, &typed)), json!({"name": "Relay", "base_branch": "dev", "build_cmd": null, "run_cmd": "./run.sh"}));
    }
}
