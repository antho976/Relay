//! Skills and rules (design 55, sheet 8): what agents start with, each switched on or off.
//! A rule is the person's own text, told to every chat of the projects it is for (`rule.*`);
//! a skill and a plugin are on for a project (`skill.enable`, `plugin.enable`). Only the person
//! changes any of them, so every key here is theirs.
use std::sync::Arc;

use gpui::{AnyElement, Context, Div, Entity, FontWeight, SharedString, Stateful, Subscription, Window, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::input::{InputEvent, Textarea, TextareaState};
use gpui_component::scroll::ScrollableElement as _;
use gpui_component::switch::Switch;
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;

#[derive(Clone, Copy, PartialEq)]
enum Which {
    Skills,
    Plugins,
    Rules,
}

#[derive(Clone)]
struct Rule {
    id: i64,
    name: String,
    text: String,
    project: Option<i64>,
    on: bool,
    changed: String,
}

/// A skill or a plugin: what it is called, what it is for, and where it is on.
struct Kit {
    id: Value,
    name: String,
    about: String,
    /// A plugin's skills, tools and docs as a line; empty for a skill.
    counts: String,
    on_in: Vec<i64>,
}

#[derive(Clone, Copy, PartialEq)]
enum Menu {
    /// Which project's skills and plugins are switched.
    Project,
    /// Which projects the rule in the card is for.
    Scope,
}

pub struct Rules {
    link: Arc<Link>,
    projects: Vec<(i64, String)>,
    which: Which,
    rules: Vec<Rule>,
    skills: Vec<Kit>,
    plugins: Vec<Kit>,
    /// Skills and plugins are on per project: the one being switched.
    project: Option<i64>,
    /// The rule in the card; none with `fresh` is a rule being written.
    picked: Option<i64>,
    fresh: bool,
    name: Entity<TextareaState>,
    text: Entity<TextareaState>,
    /// The card's rule is for this project; none is every project.
    scope: Option<i64>,
    /// The card differs from what is stored.
    dirty: bool,
    /// Delete was pressed once: the next press deletes.
    sure: bool,
    menu: Option<Menu>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    _subs: Vec<Subscription>,
}

fn words(text: &str) -> usize {
    text.split_whitespace().count()
}

fn kits(list: &Value, about: &str, counts: impl Fn(&Value) -> String) -> Vec<Kit> {
    list.as_array().into_iter().flatten().map(|kit| Kit {
        id: kit["id"].clone(),
        name: kit["name"].as_str().unwrap_or_default().to_string(),
        about: kit[about].as_str().unwrap_or_default().lines().next().unwrap_or_default().to_string(),
        counts: counts(kit),
        on_in: kit["enabled_in"].as_array().into_iter().flatten().filter_map(Value::as_i64).collect(),
    }).collect()
}

/// What a plugin holds, as `plugin.list` gives it: its skills, the tools of its MCP servers, its docs.
fn plugin_counts(plugin: &Value) -> String {
    let count = |list: &Value| list.as_array().map_or(0, Vec::len);
    let tools: usize = plugin["mcp_servers"].as_array().into_iter().flatten().map(|server| count(&server["tools"])).sum();
    let plural = |n: usize, one: &str, many: &str| format!("{n} {}", if n == 1 { one } else { many });
    format!("{}, {}, {}", plural(count(&plugin["skills"]), "skill", "skills"), plural(tools, "tool", "tools"), plural(count(&plugin["docs"]), "doc", "docs"))
}

/// One tab of a switch that shows one page at a time (Skills and rules, Settings).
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

impl Rules {
    pub fn new(link: Arc<Link>, projects: Vec<(i64, String)>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let name = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 1).submit_on_enter(true).placeholder("What the rule is about"));
        let text = cx.new(|cx| TextareaState::new(window, cx).auto_grow(4, 24).placeholder("What every agent should do, in your words"));
        fn changed(rules: &mut Rules, event: &InputEvent, cx: &mut Context<Rules>) {
            if matches!(event, InputEvent::Change) {
                (rules.dirty, rules.sure) = (true, false);
                cx.notify();
            }
        }
        let subs = vec![
            cx.subscribe_in(&name, window, |rules: &mut Rules, _, event: &InputEvent, _, cx| changed(rules, event, cx)),
            cx.subscribe_in(&text, window, |rules: &mut Rules, _, event: &InputEvent, _, cx| changed(rules, event, cx)),
        ];
        let project = projects.first().map(|(id, _)| *id);
        let mut rules = Rules {
            link, projects, which: Which::Rules, rules: Vec::new(), skills: Vec::new(), plugins: Vec::new(), project, picked: None, fresh: false, name, text, scope: None,
            dirty: false, sure: false, menu: None, error: None, reading: false, stale: false, _subs: subs,
        };
        rules.read(window, cx);
        rules
    }

    /// The card holds words that are not stored: the window keeps the page while it does.
    pub fn unsaved(&self) -> bool {
        self.dirty
    }

    /// The engine said a rule, a skill or a plugin changed.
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
                (link.call("rule.list", json!({})), link.call("skill.list", json!({"summary": true})), link.call("plugin.list", json!({})))
            }).await;
            this.update_in(cx, |rules, window, cx| {
                rules.reading = false;
                rules.error = [&got.0, &got.1, &got.2].into_iter().find_map(|read| read.as_ref().err()).map(Refused::words);
                if let Ok(out) = &got.0 {
                    rules.rules = out["rules"].as_array().into_iter().flatten().filter_map(|rule| Some(Rule {
                        id: rule["id"].as_i64()?, name: rule["name"].as_str()?.to_string(), text: rule["text"].as_str()?.to_string(),
                        project: rule["project_id"].as_i64(), on: rule["on"].as_bool()?, changed: rule["updated_at"].as_str().unwrap_or_default().to_string(),
                    })).collect();
                    // What is being written stays; otherwise the card follows what is stored.
                    if !rules.dirty && !rules.fresh {
                        let keep = rules.picked.filter(|id| rules.rules.iter().any(|rule| rule.id == *id)).or(rules.rules.first().map(|rule| rule.id));
                        rules.pick(keep, window, cx);
                    }
                }
                if let Ok(out) = &got.1 {
                    rules.skills = kits(&out["skills"], "description", |_| String::new());
                }
                if let Ok(out) = &got.2 {
                    rules.plugins = kits(&out["plugins"], "summary", plugin_counts);
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Puts a rule in the card, or none.
    fn pick(&mut self, id: Option<i64>, window: &mut Window, cx: &mut Context<Self>) {
        let rule = id.and_then(|id| self.rules.iter().find(|rule| rule.id == id)).cloned();
        (self.picked, self.fresh, self.scope) = (rule.as_ref().map(|rule| rule.id), false, rule.as_ref().and_then(|rule| rule.project));
        let (name, text) = rule.map(|rule| (rule.name, rule.text)).unwrap_or_default();
        self.name.update(cx, |field, cx| field.set_value(name, window, cx));
        self.text.update(cx, |field, cx| field.set_value(text, window, cx));
        (self.dirty, self.sure, self.menu) = (false, false, None);
        cx.notify();
    }

    fn begin(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.dirty {
            self.error = Some("Save this rule or discard what you changed first.".into());
            return cx.notify();
        }
        self.pick(None, window, cx);
        self.fresh = true;
        self.name.update(cx, |field, cx| field.focus(window, cx));
    }

    /// Sends one change and reads the lists again; a refusal is said above the lists.
    fn send(&mut self, op: &'static str, payload: Value, then: impl FnOnce(&mut Rules, &Value, &mut Window, &mut Context<Rules>) + 'static, window: &mut Window, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let answer = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update_in(cx, |rules, window, cx| {
                match answer {
                    Ok(out) => {
                        rules.error = None;
                        then(rules, &out, window, cx);
                    }
                    Err(refused) => rules.error = Some(refused.words()),
                }
                rules.read(window, cx);
                cx.notify();
            }).ok();
        }).detach();
    }

    fn save(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let (name, text) = (self.name.read(cx).value().trim().to_string(), self.text.read(cx).value().trim().to_string());
        let mut rule = json!({"name": name, "text": text, "project_id": self.scope});
        if let Some(id) = self.picked {
            rule["id"] = json!(id);
        }
        self.send("rule.set", rule, |rules, saved, _, _| {
            (rules.picked, rules.fresh, rules.dirty) = (saved["id"].as_i64(), false, false);
        }, window, cx);
    }

    fn delete(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let Some(id) = self.picked else { return };
        if !std::mem::replace(&mut self.sure, true) {
            cx.notify();
            return;
        }
        self.send("rule.delete", json!({"id": id}), |rules, _, _, _| (rules.picked, rules.dirty) = (None, false), window, cx);
    }

    /// The rules that are on.
    fn reaching(&self) -> impl Iterator<Item = &Rule> {
        self.rules.iter().filter(|rule| rule.on)
    }

    fn project_name(&self, id: Option<i64>) -> String {
        id.and_then(|id| self.projects.iter().find(|(project, _)| *project == id)).map_or("All projects".to_string(), |(_, name)| name.clone())
    }

    /// A list of projects dropping from the key that opened it.
    fn projects_menu(&self, which: Menu, cx: &mut Context<Self>) -> AnyElement {
        let mut card = div().occlude().mt(px(6.)).min_w(px(180.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|rules, _, _, cx| {
                rules.menu = None;
                cx.notify();
            }));
        let every = (which == Menu::Scope).then_some((None, "All projects".to_string()));
        let now = if which == Menu::Scope { self.scope } else { self.project };
        for (at, (id, name)) in every.into_iter().chain(self.projects.iter().map(|(id, name)| (Some(*id), name.clone()))).enumerate() {
            card = card.child(div().id(("project", at)).h(px(30.)).px(px(10.)).flex().items_center().rounded(px(8.)).text_size(px(13.)).cursor_pointer()
                .text_color(rgb(if id == now { INK } else { INK2 })).when(id == now, |row| row.bg(rgb(SELECTED))).hover(|s| s.bg(rgb(HOVER)))
                .child(SharedString::from(name))
                .on_click(cx.listener(move |rules, _, _, cx| {
                    if which == Menu::Scope {
                        rules.dirty |= rules.scope != id;
                        rules.scope = id;
                    } else {
                        rules.project = id;
                    }
                    rules.menu = None;
                    cx.notify();
                })));
        }
        crate::theme::dropped("rule-menu", card).into_any_element()
    }

    /// A key that names a project and opens the list of them.
    fn project_key(&self, which: Menu, cx: &mut Context<Self>) -> Div {
        let label = self.project_name(if which == Menu::Scope { self.scope } else { self.project });
        let open = self.menu == Some(which);
        div().flex_none().child(crate::theme::drops(key(if which == Menu::Scope { "scope" } else { "project" }, label).child(icon("chevron-down", 12, INK3)), open, cx.listener(move |rules, open: &bool, _, cx| {
            rules.menu = if *open { None } else { Some(which) };
            cx.notify();
        }))).children(open.then(|| self.projects_menu(which, cx)))
    }

    fn rules_tab(&self, cx: &mut Context<Self>) -> Div {
        // The figure is what every agent reads; a project's own rules are said beside it.
        let (on, reach): (usize, usize) = self.reaching().filter(|rule| rule.project.is_none()).fold((0, 0), |(on, reach), rule| (on + 1, reach + words(&rule.text)));
        let mut said = match on {
            0 => "No rule is on for every project. An agent starts with Relay's own short text: where it is, who else works there, what is refused.".to_string(),
            1 => "One rule is on for every project. It comes after Relay's own short text and outranks a folder's own instructions.".to_string(),
            on => format!("{on} rules are on for every project. They come after Relay's own short text and outrank a folder's own instructions."),
        };
        for (id, name) in &self.projects {
            let more: usize = self.reaching().filter(|rule| rule.project == Some(*id)).map(|rule| words(&rule.text)).sum();
            if more > 0 {
                said.push_str(&format!(" In {name}, {more} more."));
            }
        }
        let mut list = div().w_full().flex().flex_col().gap(px(2.));
        for rule in &self.rules {
            let (id, picked) = (rule.id, self.picked == Some(rule.id));
            list = list.child(div().id(("rule", id as u64)).w_full().h(px(44.)).px(px(12.)).flex().items_center().gap(px(12.)).rounded(px(8.)).cursor_pointer()
                .when(picked, |row| row.bg(rgb(SELECTED))).when(!picked, |row| row.hover(|s| s.bg(rgb(HOVER))))
                .child(Switch::new(("on", id as u64)).small().checked(rule.on).on_click(cx.listener(move |rules, on: &bool, window, cx| {
                    rules.send("rule.set", json!({"id": id, "on": *on}), |_, _, _, _| {}, window, cx);
                })))
                .child(div().flex_none().max_w(px(260.)).truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if rule.on { INK } else { INK2 })).child(SharedString::from(rule.name.clone())))
                .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(self.project_name(rule.project))))
                .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(words(&rule.text).to_string())))
                .on_click(cx.listener(move |rules, _, window, cx| {
                    if rules.dirty && rules.picked != Some(id) {
                        rules.error = Some("Save this rule or discard what you changed first.".into());
                        cx.notify();
                    } else if rules.picked != Some(id) {
                        rules.pick(Some(id), window, cx);
                    }
                })));
        }
        let left = div().w(px(520.)).flex_none().flex().flex_col().gap(px(14.))
            .child(div().flex().items_end().gap(px(12.))
                .child(div().text_size(px(34.)).line_height(px(36.)).font_weight(FontWeight::SEMIBOLD).child(SharedString::from(reach.to_string())))
                .child(div().pb(px(5.)).text_size(px(13.)).text_color(rgb(INK2)).child(if reach == 1 { "word of yours reaches an agent before its task" } else { "words of yours reach an agent before its task" })))
            .child(div().w_full().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(said)))
            .child(list);
        div().w_full().flex().items_start().gap(px(40.)).child(left).children((self.picked.is_some() || self.fresh).then(|| self.card(cx)))
    }

    /// The rule being read or written.
    fn card(&self, cx: &mut Context<Self>) -> Div {
        let text = self.text.read(cx).value();
        let stored = self.picked.and_then(|id| self.rules.iter().find(|rule| rule.id == id));
        let mut facts = vec![match words(&text) { 1 => "1 word".to_string(), count => format!("{count} words") }];
        if let Some(rule) = stored {
            facts.push(format!("changed {} ago", crate::changes::ago(&rule.changed)).replace("now ago", "just now"));
        }
        facts.push("only you can change it".into());
        let ready = self.dirty && !self.name.read(cx).value().trim().is_empty() && !text.trim().is_empty();
        div().flex_1().min_w(px(320.)).max_w(px(720.)).p(px(20.)).rounded(px(14.)).bg(rgb(CARD)).flex().flex_col().gap(px(12.))
            .child(div().w_full().flex().items_center().gap(px(8.))
                .child(div().flex_1().min_w_0().text_size(px(15.)).font_weight(FontWeight::SEMIBOLD).child(Textarea::new(&self.name).appearance(false).text_size(px(15.)).context_menu(crate::fields::menu(&self.name))))
                .child(self.project_key(Menu::Scope, cx)))
            .child(div().w_full().text_size(px(14.)).child(Textarea::new(&self.text).appearance(false).context_menu(crate::fields::menu(&self.text))))
            .child(div().w_full().pl(px(10.)).flex().items_center().gap(px(8.))
                .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(facts.join("   "))))
                .children(self.dirty.then(|| key("discard", "Discard").on_click(cx.listener(|rules, _, window, cx| {
                    let back = rules.picked.or(rules.rules.first().map(|rule| rule.id));
                    rules.error = None;
                    rules.pick(back, window, cx);
                }))))
                .children((stored.is_some() && !self.dirty).then(|| key("delete", if self.sure { "Delete this rule" } else { "Delete" })
                    .when(self.sure, |key| key.text_color(rgb(HELD)).hover(|s| s.text_color(rgb(HELD)))).on_click(cx.listener(|rules, _, window, cx| rules.delete(window, cx)))))
                .children(ready.then(|| primary("save", if stored.is_some() { "Save" } else { "Add rule" }).on_click(cx.listener(|rules, _, window, cx| rules.save(window, cx))))))
    }

    /// Skills or plugins, each switched for the project picked.
    fn kits_tab(&self, plugins: bool, cx: &mut Context<Self>) -> Div {
        let (kits, op, field) = if plugins { (&self.plugins, "plugin.enable", "plugin_id") } else { (&self.skills, "skill.enable", "skill_id") };
        let Some(project) = self.project else { return div().child(crate::panel::quiet("No project yet.")) };
        let mut list = div().w_full().max_w(px(860.)).flex().flex_col().gap(px(2.));
        for (at, kit) in kits.iter().enumerate() {
            let (id, on) = (kit.id.clone(), kit.on_in.contains(&project));
            list = list.child(div().w_full().min_h(px(44.)).px(px(12.)).flex().items_center().gap(px(12.))
                .child(Switch::new(("kit", at)).small().checked(on).on_click(cx.listener(move |rules, on: &bool, window, cx| {
                    let mut payload = json!({"project_id": project, "enabled": *on});
                    payload[field] = id.clone();
                    rules.send(op, payload, |_, _, _, _| {}, window, cx);
                })))
                .child(div().flex_none().w(px(160.)).truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if on { INK } else { INK2 })).child(SharedString::from(kit.name.clone())))
                .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(kit.about.clone())))
                .children((!kit.counts.is_empty()).then(|| div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(kit.counts.clone())))));
        }
        if kits.is_empty() {
            list = list.child(crate::panel::quiet(if plugins { "No plugins." } else { "No skills yet." }));
        }
        list
    }
}

impl Render for Rules {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        let tabs = [(Which::Skills, "Skills", self.skills.len()), (Which::Plugins, "Plugins", self.plugins.len()), (Which::Rules, "Rules", self.rules.len())];
        // The key of the tab (a project's, or New rule) sits before the switch, so the switch keeps its place on every tab.
        let mut seg = switch_bar();
        for (at, (which, label, count)) in tabs.into_iter().enumerate() {
            seg = seg.child(switch_tab(("tab", at), label, self.which == which)
                .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(count.to_string())))
                .on_click(cx.listener(move |rules, _, _, cx| {
                    (rules.which, rules.menu) = (which, None);
                    cx.notify();
                })));
        }
        let head = div().w_full().flex().items_center().gap(px(12.))
            .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Skills and rules"))
            .children((self.which != Which::Rules).then(|| self.project_key(Menu::Project, cx)))
            .children((self.which == Which::Rules).then(|| edged("new", "New rule").child(icon("plus", 14, INK2)).flex_row_reverse().on_click(cx.listener(|rules, _, window, cx| rules.begin(window, cx)))))
            .child(seg);
        let body = match self.which {
            Which::Rules => self.rules_tab(cx),
            Which::Skills => self.kits_tab(false, cx),
            Which::Plugins => self.kits_tab(true, cx),
        };
        div().id("rules").size_full().overflow_y_scrollbar().p(px(36.)).flex().flex_col().gap(px(24.))
            .child(head)
            .children(self.error.clone().map(|error| div().w_full().text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(body)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_plugin_says_what_it_holds() {
        let plugin = json!({"skills": [{"name": "a"}, {"name": "b"}], "mcp_servers": [{"name": "x", "tools": ["t1", "t2"]}, {"name": "y", "tools": ["t3"]}], "docs": ["docs/setup.md"]});
        assert_eq!(plugin_counts(&plugin), "2 skills, 3 tools, 1 doc");
        assert_eq!(plugin_counts(&json!({"skills": [], "mcp_servers": [], "docs": []})), "0 skills, 0 tools, 0 docs");
    }
}
