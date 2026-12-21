//! Skills and plugins, switched from a chat: the key under the field beside the model's opens a
//! list of them, each on or off for the chat's project (`skill.enable`, `plugin.enable`), from
//! its agents' next start. Read when the list opens, so a chat that never opens it asks nothing.
//! Only the person switches them, so every switch here is theirs.
use std::sync::Arc;

use gpui::{Context, Div, FontWeight, SharedString, Stateful, Window, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::scroll::ScrollableElement as _;
use gpui_component::switch::Switch;
use serde_json::{Value, json};

use crate::chat::key;
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;

/// A skill or a plugin: what it is called, what it is for, and where it is on.
struct Kit {
    id: Value,
    name: String,
    about: String,
    on_in: Vec<i64>,
}

fn kits(list: &Value, about: &str) -> Vec<Kit> {
    list.as_array().into_iter().flatten().map(|kit| Kit {
        id: kit["id"].clone(),
        name: kit["name"].as_str().unwrap_or_default().to_string(),
        about: kit[about].as_str().unwrap_or_default().lines().next().unwrap_or_default().to_string(),
        on_in: kit["enabled_in"].as_array().into_iter().flatten().filter_map(Value::as_i64).collect(),
    }).collect()
}

/// A switch that shows one page at a time (Settings, this list).
pub fn switch_bar() -> Div {
    div().flex_none().p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).flex().items_center().gap(px(2.))
}

/// One tab of `switch_bar`: its label, with the figure a caller adds beside it.
pub fn switch_tab(id: (&'static str, usize), label: &'static str, on: bool) -> Stateful<Div> {
    div().id(id).h(px(28.)).px(px(12.)).flex().items_center().gap(px(8.)).rounded(px(7.)).text_size(px(13.)).cursor_pointer()
        .text_color(rgb(if on { INK } else { INK2 })).when(on, |tab| tab.bg(rgb(SELECTED)).font_weight(FontWeight::MEDIUM)).when(!on, |tab| tab.hover(|s| s.text_color(rgb(INK))))
        .child(label)
}

/// A key with an edge, for an act beside the filled one.
pub fn edged(id: impl Into<gpui::ElementId>, label: impl Into<SharedString>) -> Stateful<Div> {
    key(id, label).border_1().border_color(edge2())
}

pub struct Kits {
    link: Arc<Link>,
    project: i64,
    open: bool,
    plugins: bool,
    skills: Vec<Kit>,
    plugin_list: Vec<Kit>,
    read_once: bool,
    error: Option<String>,
}

impl Kits {
    pub fn new(link: Arc<Link>, project: i64) -> Self {
        Kits { link, project, open: false, plugins: false, skills: Vec::new(), plugin_list: Vec::new(), read_once: false, error: None }
    }

    /// A skill or plugin changed elsewhere: read again if the list is open.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        if self.open {
            self.read(cx);
        }
    }

    /// Closes the list; whether it was open.
    pub fn close(&mut self, cx: &mut Context<Self>) -> bool {
        let open = std::mem::take(&mut self.open);
        if open {
            cx.notify();
        }
        open
    }

    fn read(&mut self, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let got: Result<(Value, Value), Refused> = cx.background_executor().spawn(async move {
                Ok((link.call("skill.list", json!({"summary": true}))?, link.call("plugin.list", json!({}))?))
            }).await;
            this.update(cx, |kits, cx| {
                match got {
                    Ok((skills, plugins)) => {
                        (kits.skills, kits.plugin_list, kits.error) = (crate::kits::kits(&skills["skills"], "description"), crate::kits::kits(&plugins["plugins"], "summary"), None);
                    }
                    Err(refused) => kits.error = Some(refused.words()),
                }
                kits.read_once = true;
                cx.notify();
            }).ok();
        }).detach();
    }

    fn switch(&mut self, plugin: bool, at: usize, on: bool, cx: &mut Context<Self>) {
        let project = self.project;
        let list = if plugin { &mut self.plugin_list } else { &mut self.skills };
        let Some(kit) = list.get_mut(at) else { return };
        // Shown at once; the answer, or a refusal, puts it right.
        kit.on_in.retain(|id| *id != project);
        if on {
            kit.on_in.push(project);
        }
        let (op, field) = if plugin { ("plugin.enable", "plugin_id") } else { ("skill.enable", "skill_id") };
        let mut payload = json!({"project_id": project, "enabled": on});
        payload[field] = kit.id.clone();
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |kits, cx| {
                if let Err(refused) = got {
                    kits.error = Some(refused.words());
                }
                kits.read(cx);
            }).ok();
        }).detach();
        cx.notify();
    }

    fn on(&self) -> usize {
        self.skills.iter().chain(&self.plugin_list).filter(|kit| kit.on_in.contains(&self.project)).count()
    }

    fn list(&self, cx: &mut Context<Self>) -> Div {
        let caption = |words: SharedString| div().px(px(10.)).pt(px(8.)).pb(px(4.)).text_size(px(11.5)).text_color(rgb(INK3)).child(words);
        let mut tabs = switch_bar();
        for (at, (label, plugins)) in [("Skills", false), ("Plugins", true)].into_iter().enumerate() {
            tabs = tabs.child(switch_tab(("kits-tab", at), label, self.plugins == plugins).on_click(cx.listener(move |kits, _, _, cx| {
                kits.plugins = plugins;
                cx.notify();
            })));
        }
        let shown = if self.plugins { &self.plugin_list } else { &self.skills };
        let mut rows = div().w_full().flex().flex_col();
        for (at, kit) in shown.iter().enumerate() {
            let (on, plugin) = (kit.on_in.contains(&self.project), self.plugins);
            rows = rows.child(div().w_full().min_h(px(40.)).px(px(10.)).py(px(4.)).flex().items_center().gap(px(10.)).rounded(px(8.)).hover(|s| s.bg(rgb(HOVER)))
                .child(div().flex_1().min_w_0().flex().flex_col()
                    .child(div().truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if on { INK } else { INK2 })).child(SharedString::from(kit.name.clone())))
                    .children((!kit.about.is_empty()).then(|| div().truncate().text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(kit.about.clone())))))
                .child(Switch::new(("kit", at)).small().checked(on).on_click(cx.listener(move |kits, on: &bool, _, cx| kits.switch(plugin, at, *on, cx)))));
        }
        if shown.is_empty() && self.read_once {
            rows = rows.child(caption(if self.plugins { "No plugins." } else { "No skills yet." }.into()));
        }
        let card = div().occlude().w(px(340.)).p(px(6.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col().gap(px(4.))
            .on_mouse_down_out(cx.listener(|kits, _, _, cx| {
                kits.open = false;
                cx.notify();
            }))
            .child(div().px(px(4.)).pt(px(2.)).flex().items_center().child(tabs))
            .child(caption("On for this project, from its agents' next start".into()))
            .children(self.error.clone().map(|error| div().px(px(10.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().id("kits-list").w_full().max_h(px(360.)).overflow_y_scrollbar().child(rows));
        div().absolute().bottom(px(34.)).right_0().child(crate::theme::rises("kits", card))
    }
}

impl Render for Kits {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let on = self.on();
        let label = if self.read_once && on > 0 { format!("Skills {on}") } else { "Skills".to_string() };
        let key = crate::theme::drops(key("kits", label).text_color(rgb(INK3)).gap(px(6.)).child(icon("sparkles", 12, INK3)), self.open, cx.listener(|kits, open: &bool, _, cx| {
            kits.open = !*open;
            if kits.open {
                kits.read(cx);
            }
            cx.notify();
        }));
        div().relative().flex_none().child(key).children(self.open.then(|| self.list(cx)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_kit_reads_its_first_line_and_where_it_is_on() {
        let listed = kits(&json!([{"id": "s1", "name": "deploy", "description": "Ship it.\nMore words.", "enabled_in": [1, 3]}]), "description");
        assert_eq!((listed[0].name.as_str(), listed[0].about.as_str(), listed[0].on_in.clone()), ("deploy", "Ship it.", vec![1, 3]));
    }
}
