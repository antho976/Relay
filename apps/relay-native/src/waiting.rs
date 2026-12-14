//! "Waiting for you", at the top of the bell's popover: every question, clip, request and held
//! action of every project in one list, answered there (`ask.waiting`, D171).

use super::{button, icon_button, label, rows, text, Ui};
use gtk::prelude::*;
use gtk4 as gtk;
use serde_json::{json, Value};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::rc::{Rc, Weak};

pub(super) struct Waiting {
    ui: Weak<Ui>,
    pub root: gtk::Box,
    count: gtk::Label,
    all: gtk::Button,
    list: gtk::Box,
    /// What is on the list, by kind and id: one still waiting keeps its row, and the words being
    /// typed in it.
    shown: RefCell<HashMap<String, (gtk::Widget, gtk::Label)>>,
    /// What "Yes to all" answers: the questions, and the requests.
    yes: RefCell<(Vec<i64>, Vec<i64>)>,
    /// "Yes to all" was pressed once. A yes cannot be taken back, so it asks for a second.
    sure: Cell<bool>,
    /// Closes the popover before a page or window is opened.
    leave: Box<dyn Fn()>,
}

impl Waiting {
    pub fn new(ui: &Rc<Ui>, leave: impl Fn() + 'static) -> Rc<Waiting> {
        let root = gtk::Box::new(gtk::Orientation::Vertical, 0);
        root.add_css_class("waiting");
        root.set_visible(false);
        let head = gtk::Box::new(gtk::Orientation::Horizontal, 8);
        head.add_css_class("notification-heading");
        let titles = gtk::Box::new(gtk::Orientation::Vertical, 1);
        titles.set_hexpand(true);
        titles.append(&label("Waiting for you", "notification-title"));
        let count = label("", "notification-summary");
        titles.append(&count);
        head.append(&titles);
        let all = button("Yes to all", "quiet");
        all.set_widget_name("waiting-yes-all");
        all.set_valign(gtk::Align::Center);
        head.append(&all);
        root.append(&head);
        let list = gtk::Box::new(gtk::Orientation::Vertical, 0);
        let scroll = gtk::ScrolledWindow::builder().child(&list).hscrollbar_policy(gtk::PolicyType::Never)
            .propagate_natural_height(true).max_content_height(420).build();
        root.append(&scroll);
        let waiting = Rc::new(Waiting {
            ui: Rc::downgrade(ui), root, count, all, list, shown: RefCell::default(), yes: RefCell::default(), sure: Cell::default(), leave: Box::new(leave),
        });
        let of = Rc::downgrade(&waiting);
        waiting.all.connect_clicked(move |_| if let Some(waiting) = of.upgrade() { waiting.yes_to_all() });
        waiting
    }

    /// Show what `ask.waiting` answered.
    pub fn render(self: &Rc<Self>, data: &Value) {
        let Some(ui) = self.ui.upgrade() else { return };
        let mut items: Vec<(String, Value, &str)> = Vec::new();
        for ask in rows(data, "asks") { items.push((format!("ask {}", ask["id"]), ask, "ask")); }
        for hold in rows(data, "holds") {
            let kind = if text(&hold, "policy") == "exception" { "request" } else { "held" };
            items.push((format!("hold {}", hold["id"]), hold, kind));
        }
        for at in rows(data, "terminals") { items.push((format!("terminal {}", text(&at, "session")), at, "terminal")); }
        // The one that has waited longest is answered first.
        items.sort_by(|(_, a, _), (_, b, _)| since(a).cmp(since(b)));
        self.root.set_visible(!items.is_empty());
        self.count.set_text(&if items.len() == 1 { "1 session needs an answer".into() } else { format!("{} things need an answer", items.len()) });

        let mut before = std::mem::take(&mut *self.shown.borrow_mut());
        let mut shown = HashMap::new();
        let mut last: Option<gtk::Widget> = None;
        for (key, item, kind) in &items {
            let (row, when) = before.remove(key).unwrap_or_else(|| self.row(&ui, item, kind));
            when.set_text(&self.corner(&ui, item, since(item)));
            if row.parent().is_some() { self.list.reorder_child_after(&row, last.as_ref()) } else { self.list.insert_child_after(&row, last.as_ref()) }
            last = Some(row.clone());
            shown.insert(key.clone(), (row, when));
        }
        for (row, _) in before.into_values() { self.list.remove(&row); }
        *self.shown.borrow_mut() = shown;

        let ids = |of: &str, fits: fn(&Value) -> bool| items.iter().filter(|(_, item, kind)| *kind == of && fits(item)).filter_map(|(_, item, _)| item["id"].as_i64()).collect::<Vec<_>>();
        let yes = (ids("ask", |a| text(a, "kind") == "question" && a["options"].as_array().is_none_or(Vec::is_empty)), ids("request", |_| true));
        // One more since the first press: the second would say yes to something unseen.
        if *self.yes.borrow() != yes { self.sure.set(false); }
        let many = yes.0.len() + yes.1.len();
        *self.yes.borrow_mut() = yes;
        self.all.set_visible(many > 1);
        self.all.set_sensitive(true);
        self.all.set_label(&if self.sure.get() { format!("Sure? Yes to {many}") } else { "Yes to all".to_string() });
    }

    fn yes_to_all(self: &Rc<Self>) {
        let (asks, requests) = self.yes.borrow().clone();
        if !self.sure.replace(true) {
            self.all.set_label(&format!("Sure? Yes to {}", asks.len() + requests.len()));
            return;
        }
        self.sure.set(false);
        self.all.set_sensitive(false);
        let Some(ui) = self.ui.upgrade() else { return };
        glib::spawn_future_local(async move {
            let answers = asks.into_iter().map(|id| ("ask.answer", json!({"ask_id": id, "yes": true})))
                .chain(requests.into_iter().map(|id| ("guardrail.confirm", json!({"hold_id": id}))));
            for (op, payload) in answers {
                // Answered elsewhere meanwhile, or refused: the rest still get their yes.
                if let Err(e) = ui.call(op, payload).await { ui.show_error(&e.to_string()); }
            }
            super::notification_center::changed();
        });
    }

    fn corner(&self, ui: &Ui, item: &Value, since: &str) -> String {
        let when = crate::relative::ago(since, crate::relative::Form::Compact).unwrap_or_default();
        let project = item["project_id"].as_i64().filter(|p| *p != ui.project.get())
            .and_then(|p| ui.projects.borrow().iter().find(|row| row["id"].as_i64() == Some(p)).map(|row| text(row, "name").to_string()));
        match project {
            Some(project) => format!("{project} · {when}"),
            None => when,
        }
    }

    fn row(self: &Rc<Self>, ui: &Rc<Ui>, item: &Value, kind: &str) -> (gtk::Widget, gtk::Label) {
        let row = gtk::Box::new(gtk::Orientation::Vertical, 0);
        row.add_css_class("waiting-item");
        let when = label("", "notification-time");
        let session = text(item, "session").to_string();
        match kind {
            "request" => {
                let (card, approve) = crate::pages::exception_card(ui, item, true);
                // The bell was opened to answer: no click lands here by surprise, as on a prompt.
                for key in approve { key.set_sensitive(true); }
                card.remove_css_class("guardrail-prompt");
                card.add_css_class("waiting-request");
                card.set_widget_name("");
                hide_later(card.upcast_ref());
                row.append(&card);
            }
            "ask" if text(item, "kind") == "question" => self.question(ui, &row, item, &when),
            "ask" => {
                let clip = &item["clips"][0];
                let what = match (text(item, "kind"), text(clip, "media")) {
                    ("pick", _) => format!("{session} asks you to pick one"),
                    (_, "picture") => format!("{session} sent a picture"),
                    (_, "sound") => format!("{session} sent a sound"),
                    _ => format!("{session} sent a clip"),
                };
                let detail = match text(item, "detail") { "" => text(item, "title").to_string(), d => format!("{}{} {d}", text(item, "title"), if text(item, "title").ends_with(['.', '?', '!']) { "" } else { "." }) };
                let body = head(&what, &detail, &when);
                let content = gtk::Box::new(gtk::Orientation::Horizontal, 12);
                if let Some(poster) = clip["poster"].as_str() {
                    let picture = gtk::Picture::for_filename(poster);
                    picture.set_content_fit(gtk::ContentFit::Cover);
                    picture.set_can_shrink(true);
                    picture.set_size_request(104, 58);
                    let frame = gtk::Box::new(gtk::Orientation::Vertical, 0);
                    frame.add_css_class("waiting-poster");
                    frame.set_overflow(gtk::Overflow::Hidden);
                    frame.set_valign(gtk::Align::Start);
                    frame.append(&picture);
                    content.append(&frame);
                }
                content.append(&body);
                let id = item["id"].as_i64().unwrap_or(0);
                row.append(&self.opens(&content, "Look at it", move |ui| crate::review::open(ui, id)));
            }
            "terminal" => {
                let body = head(&format!("{session} is stopped at a question"), "It asks in its own terminal and can only be answered there.", &when);
                let project = item["project_id"].as_i64().unwrap_or(0);
                row.append(&self.opens(&body, "Go to its terminal", move |ui| {
                    ui.open_project(project, "agents");
                    if ui.project.get() == project { ui.focus_session(&session); }
                }));
            }
            _ => {
                let what = if text(item, "actor") == "user" { "Your own action is held".to_string() } else { format!("{session} did something that needs your yes") };
                let body = head(&what, "Relay held it. Read the exact action before you allow it.", &when);
                let project = item["project_id"].as_i64().unwrap_or(0);
                row.append(&self.opens(&body, "Review it in Guardrails", move |ui| {
                    if project > 0 { ui.open_project(project, "guardrails") } else { ui.navigate("guardrails") }
                }));
            }
        }
        (row.upcast(), when)
    }

    /// A row that is one press, which leaves the popover for `go`.
    fn opens(self: &Rc<Self>, content: &gtk::Box, hint: &str, go: impl Fn(&Rc<Ui>) + 'static) -> gtk::Button {
        let key = button("", "notification-open");
        key.set_tooltip_text(Some(hint));
        key.set_child(Some(content));
        let of = Rc::downgrade(self);
        key.connect_clicked(move |_| {
            let Some(waiting) = of.upgrade() else { return };
            (waiting.leave)();
            if let Some(ui) = waiting.ui.upgrade() { go(&ui); }
        });
        key
    }

    fn question(self: &Rc<Self>, ui: &Rc<Ui>, row: &gtk::Box, item: &Value, when: &gtk::Label) {
        let body = gtk::Box::new(gtk::Orientation::Vertical, 8);
        body.add_css_class("waiting-question");
        let copy = head(&format!("{} asks", text(item, "session")), text(item, "detail"), when);
        let asked = label(text(item, "title"), "waiting-asked");
        asked.set_wrap(true);
        asked.set_wrap_mode(gtk::pango::WrapMode::WordChar);
        asked.set_max_width_chars(46);
        copy.insert_child_after(&asked, copy.first_child().as_ref());
        body.append(&copy);
        let options: Vec<String> = item["options"].as_array().into_iter().flatten().filter_map(|o| o.as_str().map(str::to_string)).collect();
        let words = gtk::Entry::builder().placeholder_text("Say more, or answer in your own words").visible(false).build();
        let keys = gtk::Box::new(gtk::Orientation::Horizontal, 8);
        let choices = gtk::FlowBox::builder().selection_mode(gtk::SelectionMode::None).column_spacing(6).row_spacing(6)
            .max_children_per_line(6).min_children_per_line(1).hexpand(true).homogeneous(false).build();
        let id = item["id"].clone();
        let answer = {
            let (ui, body, words) = (Rc::downgrade(ui), body.downgrade(), words.downgrade());
            Rc::new(move |mut answer: Value| {
                let (Some(ui), Some(body), Some(words)) = (ui.upgrade(), body.upgrade(), words.upgrade()) else { return };
                let said = words.text();
                if !said.trim().is_empty() { answer["note"] = json!(said.trim()); }
                answer["ask_id"] = id.clone();
                body.set_sensitive(false);
                glib::spawn_future_local(async move {
                    // Its ask.changed takes the row away.
                    if let Err(e) = ui.call("ask.answer", answer).await {
                        ui.show_error(&e.to_string());
                        body.set_sensitive(true);
                    }
                });
            })
        };
        let picks: Vec<(String, Value)> = if options.is_empty() {
            vec![("Yes".into(), json!({"yes": true})), ("No".into(), json!({"yes": false}))]
        } else {
            options.into_iter().enumerate().map(|(n, o)| (o, json!({"choice": n + 1}))).collect()
        };
        for (name, value) in picks {
            let key = button(&name, "");
            if let Some(label) = key.child().and_downcast::<gtk::Label>() {
                label.set_ellipsize(gtk::pango::EllipsizeMode::End);
                label.set_max_width_chars(40);
            }
            let answer = answer.clone();
            key.connect_clicked(move |_| answer(value.clone()));
            choices.append(&key);
            if let Some(cell) = key.parent() { cell.set_focusable(false); }
        }
        keys.append(&choices);
        let more = icon_button("edit", "Answer in your own words");
        more.set_valign(gtk::Align::Start);
        keys.append(&more);
        body.append(&keys);
        body.append(&words);
        let field = words.downgrade();
        more.connect_clicked(move |_| if let Some(words) = field.upgrade() {
            words.set_visible(!WidgetExt::is_visible(&words));
            words.grab_focus();
        });
        words.connect_activate(move |words| if !words.text().trim().is_empty() { answer(json!({})) });
        row.append(&body);
    }
}

fn since(item: &Value) -> &str {
    item["created_at"].as_str().or(item["since"].as_str()).unwrap_or_default()
}

/// Who and when on one line, and what under it.
fn head(title: &str, detail: &str, when: &gtk::Label) -> gtk::Box {
    let copy = gtk::Box::new(gtk::Orientation::Vertical, 3);
    copy.set_hexpand(true);
    let top = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    let title = label(title, "waiting-title");
    title.set_hexpand(true);
    title.set_ellipsize(gtk::pango::EllipsizeMode::End);
    top.append(&title);
    top.append(when);
    copy.append(&top);
    if !detail.is_empty() {
        let said = label(detail, "notification-body");
        said.set_wrap(true);
        said.set_wrap_mode(gtk::pango::WrapMode::WordChar);
        said.set_lines(4);
        said.set_ellipsize(gtk::pango::EllipsizeMode::End);
        said.set_max_width_chars(46);
        said.set_tooltip_text(Some(detail));
        copy.append(&said);
    }
    copy
}

/// A prompt's "Answer later" has nothing to put off here.
fn hide_later(widget: &gtk::Widget) {
    if widget.widget_name() == "guardrail-later" { widget.set_visible(false); }
    let mut child = widget.first_child();
    while let Some(widget) = child {
        hide_later(&widget);
        child = widget.next_sibling();
    }
}
