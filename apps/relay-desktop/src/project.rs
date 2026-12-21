//! A project's settings: its name, the branch new chats start from, the commands that build and
//! run it (`project.update`), as v4's project settings set them, and whether its agents' commands
//! run in Claude Code's sandbox, with the folders they may write in from there, and what its
//! agents ask before (`asks`, or Settings' choice). Under them, what the person chose or turned down
//! when its agents asked, which a new chat is told of when it fits (`past.answers`), each with a key that
//! drops it for good. A page in the chat's place, opened from the
//! project's key in the side list.
use std::sync::Arc;

use gpui::{Context, Div, Entity, FontWeight, SharedString, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::input::{Input, InputEvent, InputState};
use gpui_component::scroll::ScrollableElement as _;
use gpui_component::Sizable as _;
use gpui_component::switch::Switch;
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::link::{Link, Refused};
use crate::theme::*;

/// The fields, in order: what `project.update` calls each, what the page calls it, a line about
/// it, and whether it reads as code. The last is drawn under the sandbox's switch, and only while
/// it is on.
const FIELDS: [(&str, &str, &str, bool); 5] = [
    ("name", "Name", "How the side list names it.", false),
    ("base_branch", "Base branch", "New chats start from it. Those made before stay where they are.", true),
    ("build_cmd", "Build command", "Runs when an integration builds the merged work. Empty: no build step.", true),
    ("run_cmd", "Run command", "Installs the build on a device. Empty: an Android project uses its Gradle wrapper, any other has none.", true),
    ("sandbox_dirs", "Folders it may write", "Besides the checkout, as ~/.cache/my-tool or /data/build, separated by commas. Build tools' and game engines' folders already are.", true),
];
/// Where the folders' field is in [`FIELDS`].
const DIRS: usize = 4;
/// What its agents may ask before, short enough for a row: as `project.update {asks}` takes it.
/// The notes are Settings' (`settings::ASKS`), in the same order.
const ASKS: [(&str, &str); 2] = [("Only risky changes", "risky"), ("Most commands", "most")];

pub struct ProjectPage {
    link: Arc<Link>,
    pub id: i64,
    /// What the engine holds of it, as last read.
    stored: Value,
    fields: [Entity<InputState>; 5],
    /// What the person typed differs from what is stored.
    dirty: bool,
    saving: bool,
    /// What new chats are told of the person's answers, newest first.
    answers: Vec<Answer>,
    /// The engine said the project changed: read again when next drawn.
    stale: bool,
    /// What the last save or read said: words, and whether they are a refusal.
    said: Option<(String, bool)>,
    _subs: Vec<Subscription>,
}

/// An answer of the person's that is kept: what was asked, and what they chose or said.
#[derive(Debug, Clone, PartialEq)]
struct Answer {
    id: i64,
    asked: String,
    said: String,
}

fn answers(got: &Value) -> Vec<Answer> {
    let text = |value: &Value| value.as_str().unwrap_or_default().to_string();
    got["answers"].as_array().into_iter().flatten().filter_map(|one| Some(Answer { id: one["id"].as_i64()?, asked: text(&one["asked"]), said: text(&one["said"]) })).collect()
}

/// What a field holds as `project.update` takes it: a name and a branch as typed, a command trimmed
/// and none when empty, the folders as a list.
fn sent(field: &str, typed: &str) -> Value {
    match (field, typed.trim()) {
        ("sandbox_dirs", typed) => typed.split(',').map(str::trim).filter(|dir| !dir.is_empty()).collect(),
        ("build_cmd" | "run_cmd", "") => Value::Null,
        ("build_cmd" | "run_cmd" | "name" | "base_branch", trimmed) => json!(trimmed),
        _ => json!(typed),
    }
}

/// What a stored value reads as in its field.
fn shown(stored: &Value, field: &str) -> String {
    match &stored[field] {
        Value::Array(dirs) => dirs.iter().filter_map(Value::as_str).collect::<Vec<_>>().join(", "),
        value => value.as_str().unwrap_or_default().to_string(),
    }
}

/// What of the typed values differs from the stored ones, as `project.update` takes it.
fn changes(stored: &Value, typed: &[String; 5]) -> serde_json::Map<String, Value> {
    FIELDS.iter().zip(typed).filter(|((field, ..), typed)| sent(field, typed) != sent(field, &shown(stored, field)))
        .map(|((field, ..), typed)| (field.to_string(), sent(field, typed))).collect()
}

impl ProjectPage {
    pub fn new(link: Arc<Link>, id: i64, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let fields = FIELDS.map(|(field, ..)| cx.new(|cx| InputState::new(window, cx).placeholder(match field { "build_cmd" | "run_cmd" => "None", "sandbox_dirs" => "None", _ => "" })));
        let subs = fields.iter().map(|field| cx.subscribe_in(field, window, |page: &mut ProjectPage, _, event: &InputEvent, window, cx| match event {
            InputEvent::Change => page.typed(cx),
            InputEvent::PressEnter { .. } => page.save(window, cx),
            _ => {}
        })).collect();
        let mut page = ProjectPage { link, id, stored: Value::Null, fields, dirty: false, saving: false, answers: Vec::new(), stale: false, said: None, _subs: subs };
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

    fn values(&self, cx: &Context<Self>) -> [String; 5] {
        [0, 1, 2, 3, 4].map(|at| self.fields[at].read(cx).value().to_string())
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
            let (got, kept) = cx.background_executor().spawn(async move {
                // An engine from before it keeps no answers, and the page shows none.
                (link.call("project.get", json!({"project_id": id})), link.call("past.answers", json!({"project_id": id})).unwrap_or_default())
            }).await;
            this.update_in(cx, |page, window, cx| {
                page.answers = answers(&kept);
                match got {
                    // What was typed while it was read stays: Discard shows what is stored.
                    Ok(project) if page.dirty || page.saving => {
                        page.stored = project;
                        page.typed(cx);
                    }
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

    /// Switches the sandbox at once, as Settings' switches are, and keeps what is typed.
    fn sandbox(&mut self, on: bool, window: &mut Window, cx: &mut Context<Self>) {
        let said = if on { "Agents started from now on run their commands in the sandbox." } else { "Agents started from now on run their commands outside the sandbox." };
        self.change(json!({"sandbox": on}), said, window, cx);
    }

    /// Chooses what its agents ask before at once: `null` follows Settings.
    fn asks(&mut self, asks: Value, window: &mut Window, cx: &mut Context<Self>) {
        self.change(json!({"asks": asks}), "Its agents ask this way from their next command.", window, cx);
    }

    /// Stores one change at once, keeps what is typed, and says `said` when it is stored.
    fn change(&mut self, change: Value, said: &'static str, window: &mut Window, cx: &mut Context<Self>) {
        if self.saving {
            return;
        }
        (self.saving, self.said) = (true, None);
        let (link, id) = (self.link.clone(), self.id);
        let mut payload = change;
        payload["project_id"] = json!(id);
        cx.spawn_in(window, async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call("project.update", payload) }).await;
            this.update_in(cx, |page, window, cx| {
                page.saving = false;
                match done {
                    Ok(project) if page.dirty => {
                        page.stored = project;
                        page.typed(cx);
                    }
                    Ok(project) => page.fill(project, window, cx),
                    Err(refused) => page.said = Some((refused.words(), true)),
                }
                if page.said.is_none() {
                    page.said = Some((said.into(), false));
                }
                cx.notify();
            }).ok();
        }).detach();
        cx.notify();
    }

    /// Drops an answer for good: gone from the list at once, back if the engine refuses.
    fn forget(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        let Some(at) = self.answers.iter().position(|answer| answer.id == id) else { return };
        let answer = self.answers.remove(at);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call("past.answer.drop", json!({"id": id})) }).await;
            this.update(cx, |page, cx| {
                if let Err(refused) = done {
                    page.answers.insert(at.min(page.answers.len()), answer);
                    page.said = Some((refused.words(), true));
                    cx.notify();
                }
            }).ok();
        }).detach();
        cx.notify();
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
        let field = |at: usize| div().w(px(300.)).h(px(32.)).flex_none().px(px(4.)).flex().items_center().rounded(px(8.)).bg(rgb(CONTROL)).text_size(px(13.))
            .when(FIELDS[at].3, |field| field.font_family(MONO).text_size(px(12.5)))
            .child(Input::new(&self.fields[at]).appearance(false).context_menu(crate::fields::menu(&self.fields[at])));
        for (at, (_, title, note, _)) in FIELDS.iter().enumerate().take(DIRS) {
            rows = rows.child(row(title, note, field(at)));
        }
        // An engine from before the sandbox says nothing of it, and the page offers nothing.
        if let Some(on) = self.stored["sandbox"].as_bool() {
            let note = if on {
                "Agents' commands write only in their checkout and the folders below, and reach only the sites a build needs, so they are not asked about each one. From an agent's next start."
            } else {
                "Agents' commands can write anywhere you can, and each that is not plain work is asked about. From an agent's next start."
            };
            let switch = Switch::new("sandbox").small().checked(on).on_click(cx.listener(|page, on: &bool, window, cx| page.sandbox(*on, window, cx)));
            rows = rows.child(row("Sandbox", note, div().flex_none().child(switch)));
            if on {
                let (_, title, note, _) = FIELDS[DIRS];
                rows = rows.child(row(title, note, field(DIRS)));
            }
        }
        // An engine from before it says nothing of what agents ask before.
        if let Some(asks) = self.stored.get("asks").cloned() {
            let at = ASKS.iter().position(|(_, sent)| asks.as_str() == Some(*sent));
            let note = match at {
                Some(at) => crate::settings::ASKS[at].2,
                None => "As Settings, New chats, says for every project.",
            };
            let mut choices = div().flex_none().p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).flex().items_center().gap(px(2.));
            for (one, (name, sent)) in [("As in Settings", None)].into_iter().chain(ASKS.map(|(name, sent)| (name, Some(sent)))).enumerate() {
                let on = sent == asks.as_str();
                choices = choices.child(div().id(("asks", one)).h(px(28.)).px(px(10.)).flex().items_center().rounded(px(7.)).text_size(px(12.5)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                    .text_color(rgb(if on { INK } else { INK2 })).when(on, |seg| seg.bg(rgb(SELECTED)).font_weight(FontWeight::MEDIUM)).when(!on, |seg| seg.hover(|s| s.text_color(rgb(INK))))
                    .child(name)
                    .on_click(cx.listener(move |page, _, window, cx| page.asks(json!(sent), window, cx))));
            }
            rows = rows.child(row("Before agents act", note, choices));
        }
        let ready = self.dirty && !self.saving;
        let foot = div().w_full().max_w(px(680.)).pt(px(16.)).flex().items_center().gap(px(8.))
            .child(div().flex_1().min_w_0().text_size(px(12.5)).children(self.said.clone().map(|(words, refused)| div().text_color(rgb(if refused { HELD } else { INK3 })).child(SharedString::from(words)))))
            .children(self.dirty.then(|| key("discard", "Discard").on_click(cx.listener(|page, _, window, cx| page.discard(window, cx)))))
            .children(ready.then(|| primary("save", "Save").on_click(cx.listener(|page, _, window, cx| page.save(window, cx)))));
        let kept = (!self.answers.is_empty()).then(|| {
            let mut list = div().w_full().max_w(px(680.)).pt(px(28.)).flex().flex_col()
                .child(div().text_size(px(15.)).font_weight(FontWeight::SEMIBOLD).child("What you chose"))
                .child(div().pt(px(2.)).pb(px(6.)).text_size(px(12.)).text_color(rgb(INK3)).child("Your answers to this project's agents. A new chat is told of one when it bears on your message."));
            for answer in &self.answers {
                let id = answer.id;
                list = list.child(div().w_full().min_h(px(48.)).py(px(8.)).flex().items_start().gap(px(24.))
                    .child(div().flex_1().min_w_0().flex().flex_col().gap(px(2.))
                        .child(div().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(SharedString::from(answer.asked.clone())))
                        .child(div().text_size(px(12.5)).text_color(rgb(INK2)).child(SharedString::from(answer.said.clone()))))
                    .child(key(("forget", id as usize), "Forget").on_click(cx.listener(move |page, _, window, cx| page.forget(id, window, cx)))));
            }
            list
        });
        div().id("project").size_full().overflow_y_scrollbar().p(px(36.)).flex().flex_col()
            .child(div().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child(SharedString::from(name)))
            .child(div().pt(px(4.)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(path)))
            .child(rows)
            .child(foot)
            .children(kept)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn answers_are_read_as_kept_and_an_older_engine_has_none() {
        let got = json!({"answers": [{"id": 4, "asked": "Which compass?", "said": "Chose \"A strip\" over \"Round\".", "session": "calm-otter"}]});
        assert_eq!(answers(&got), [Answer { id: 4, asked: "Which compass?".into(), said: "Chose \"A strip\" over \"Round\".".into() }]);
        assert!(answers(&Value::Null).is_empty());
    }

    #[test]
    fn only_what_changed_is_sent_and_an_empty_command_is_none() {
        let stored = json!({"name": "relay", "base_branch": "main", "build_cmd": "cargo build", "run_cmd": null, "sandbox_dirs": ["~/.ue"]});
        let same = ["relay".to_string(), "main".into(), "cargo build".into(), "".into(), "~/.ue".into()];
        assert!(changes(&stored, &same).is_empty());
        // Spaces around a command or a folder are not a change; a command emptied is one, sent as none.
        let typed = ["relay".to_string(), "main".into(), " cargo build ".into(), "".into(), " ~/.ue, ".into()];
        assert!(changes(&stored, &typed).is_empty());
        let typed = ["Relay".to_string(), "dev".into(), "".into(), "./run.sh".into(), "~/.ue,/data/ddc".into()];
        assert_eq!(Value::Object(changes(&stored, &typed)),
            json!({"name": "Relay", "base_branch": "dev", "build_cmd": null, "run_cmd": "./run.sh", "sandbox_dirs": ["~/.ue", "/data/ddc"]}));
        assert_eq!(shown(&stored, "sandbox_dirs"), "~/.ue");
    }
}
