use crate::app::{button, clear, field, label, rows, text, Ui};
use gtk::prelude::*;
use gtk4 as gtk;
use serde_json::{json, Value};
use std::cell::RefCell;
use std::rc::Rc;

#[path = "guardrail_pages.rs"]
mod guardrail_pages;
#[path = "note_pages.rs"]
mod note_pages;
#[path = "notes_window.rs"]
mod notes_window;
#[path = "task_pages.rs"]
mod task_pages;
#[path = "board_view.rs"]
mod board_view;
pub use notes_window::{refresh_notes, show_notes, NotesWindow};
pub use note_pages::{close_all_notes, discard_note, notes_prefs, open_draft, set_notes_prefs, shown_project, unsaved_notes, Prefs as NotesPrefs};
pub use guardrail_pages::{exception_card, guardrail_event, restore_prompts, settings_editor as guardrail_settings};
#[allow(unused_imports)] // entry points for the workspace and project menus
pub use guardrail_pages::{open_project_guardrails, open_workspace_guardrails};
pub fn verify_note_tools() {
    note_pages::verify_tools();
}
/// Open notes list the tasks made from them; a task event refreshes those lists.
pub fn note_tasks_changed(ui: &Rc<Ui>) {
    note_pages::tasks_changed(ui);
}
pub fn open_note(ui: &Rc<Ui>, note: Value) {
    notes_window::show_project(ui, note["project_id"].as_i64().unwrap_or(ui.project.get()));
    note_pages::edit(ui, note);
}
thread_local! {
    /// What the Modules page was last drawn from.
    static MODULES_SHOWN: RefCell<String> = const { RefCell::new(String::new()) };
}

pub fn task_event(ev: &str, payload: &Value) {
    task_pages::event(ev, payload);
}
pub fn open_task(ui: &Rc<Ui>, id: i64) {
    task_pages::open(ui, id);
}
pub fn open_module_board(ui: &Rc<Ui>, module: i64) {
    board_view::open_module(ui, module);
}
pub fn new_module(ui: &Rc<Ui>, project: i64) {
    task_pages::compose_module(ui, project);
}
pub fn new_task(ui: &Rc<Ui>, project: i64, column: &str) {
    task_pages::compose(ui, project, column, None);
}

fn paragraph(value: &str) -> gtk::Label {
    let l = label(value, "body");
    l.set_wrap(true);
    l.set_selectable(true);
    l
}

/// How many mailbox messages the page asks for at first, and the most "Show older" reaches
/// (the engine's own ceiling for one page).
const MAILBOX_PAGE: u32 = 200;
const MAILBOX_PAGE_MAX: u32 = 1000;
thread_local! {
    static MAILBOX_LIMIT: std::cell::Cell<u32> = const { std::cell::Cell::new(MAILBOX_PAGE) };
}

/// A project page with no project chosen: what it would hold, and the way to a first project,
/// instead of an empty pane.
pub fn no_project(ui: &Rc<Ui>, name: &str) {
    let (glyph, title, detail) = match name {
        "board" => ("kanban", "No board yet", "Each project keeps its own board of tasks for you and its agents."),
        "modules" => ("modules", "No modules yet", "Modules group a project's tasks into the larger pieces of work they belong to."),
        "guardrails" => ("shield", "No guardrails yet", "Guardrails hold what a project's agents may run and change, and the exceptions they ask for."),
        "mailbox" => ("send", "No mailbox yet", "Agents in a project write to each other here, and you can write to them."),
        _ => return,
    };
    if ui.page_projects.borrow().get(name) == Some(&0) {
        return;
    }
    let page = &ui.pages[name];
    if name == "board" {
        board_view::unmount(page);
    }
    clear(page);
    page.remove_css_class("modules-page");
    ui.page_projects.borrow_mut().insert(name.into(), 0);
    let empty = gtk::Box::new(gtk::Orientation::Vertical, 6);
    empty.add_css_class("wall-empty");
    empty.set_valign(gtk::Align::Center);
    empty.set_halign(gtk::Align::Center);
    empty.set_vexpand(true);
    let icon = crate::icons::image_with_stroke(glyph, 28, 1.0);
    icon.add_css_class("empty-glyph");
    empty.append(&icon);
    let heading = label(title, "title");
    heading.set_halign(gtk::Align::Center);
    empty.append(&heading);
    let about = label(&format!("{detail} Add a project to start."), "empty-description");
    about.set_wrap(true);
    about.set_max_width_chars(52);
    about.set_justify(gtk::Justification::Center);
    empty.append(&about);
    let add = button("", "primary");
    add.set_widget_name("no-project-add");
    let content = gtk::Box::new(gtk::Orientation::Horizontal, 6);
    content.append(&crate::icons::image_with_stroke("plus", 14, 2.0));
    content.append(&label("Add project", ""));
    add.set_child(Some(&content));
    add.set_halign(gtk::Align::Center);
    let weak = Rc::downgrade(ui);
    add.connect_clicked(move |_| {
        if let Some(ui) = weak.upgrade() {
            ui.open_repository();
        }
    });
    empty.append(&add);
    page.append(&empty);
}

pub async fn refresh(ui: &Rc<Ui>, name: &str, project: i64) {
    let (op, key) = match name {
        "board" => ("task.list", "tasks"),
        "mailbox" => ("mailbox.list", "messages"),
        "guardrails" => ("guardrail.holds.list", "holds"),
        "modules" => ("module.list", "modules"),
        _ => return,
    };
    // A page shown for another project starts again from the newest mailbox page.
    if name == "mailbox" && ui.page_projects.borrow().get(name).copied() != Some(project) {
        MAILBOX_LIMIT.with(|limit| limit.set(MAILBOX_PAGE));
    }
    let payload = match name {
        "modules" => json!({"project_id":project,"include_archived":true}),
        // mailbox.list answers a page, newest messages last; "Show older" widens it.
        "mailbox" => json!({"project_id":project,"limit":MAILBOX_LIMIT.with(|limit| limit.get())}),
        // Cards show no body: a summary keeps hundreds of tasks well under the client's line
        // limit. The board reads a body when it searches, peeks at or copies one.
        "board" => json!({"project_id":project,"summary":true}),
        _ => json!({"project_id":project}),
    };
    // The board labels cards with each row's `module_name`, which task.list joins in itself
    // (completed modules included), so the board needs no module.list of its own. Its view as
    // the last run left it is read first, once a run.
    if name == "board" {
        board_view::load_view(ui).await;
    }
    let result = ui.call(op, payload).await;
    if ui.project.get() != project || *ui.page.borrow() != name {
        return;
    }
    let (data, older) = match result {
        Ok(v) => (rows(&v, key), v.get("next_before").is_some_and(|before| !before.is_null())),
        Err(e) => {
            ui.show_error(&e.to_string());
            return;
        }
    };
    if name == "board" {
        board_view::show(ui, &ui.pages[name], project, data);
        return;
    }
    let page = &ui.pages[name];
    // Keep forms mounted while events update the list below them.
    let owner = ui.page_projects.borrow().get(name).copied();
    if owner != Some(project) {
        clear(page);
        ui.page_projects.borrow_mut().insert(name.into(), project);
        if name == "modules" {
            page.add_css_class("modules-page");
            // The board's header: its tabs, and New module where the board has New task.
            let head = gtk::Box::new(gtk::Orientation::Horizontal, 8);
            head.add_css_class("modules-head");
            head.append(&board_switcher(ui, "modules"));
            let gap = gtk::Box::new(gtk::Orientation::Horizontal, 0);
            gap.set_hexpand(true);
            head.append(&gap);
            let add = button("", "primary");
            add.add_css_class("board-add");
            add.set_valign(gtk::Align::Center);
            let content = gtk::Box::new(gtk::Orientation::Horizontal, 6);
            content.append(&crate::icons::image("plus", 12));
            content.append(&label("New module", ""));
            add.set_child(Some(&content));
            let weak = Rc::downgrade(ui);
            add.connect_clicked(move |_| {
                if let Some(ui) = weak.upgrade() {
                    task_pages::compose_module(&ui, project);
                }
            });
            head.append(&add);
            page.append(&head);
        }
        // The mailbox reads as a column: its form and messages at most 760px wide.
        let holder = if name == "mailbox" {
            let column = gtk::Box::new(gtk::Orientation::Vertical, page.spacing());
            page.append(&crate::clamp::Clamp::new(&column, 760));
            column
        } else {
            page.clone()
        };
        if name != "modules" {
        // A page's title and the line under it, as Tally's, Skills' and Settings' pages have them.
        let heading = label(if name == "mailbox" { "Mailbox" } else { "Guardrails" }, "page-title");
        heading.set_xalign(0.0);
        holder.append(&heading);
        let lede = paragraph(if name == "mailbox" {
            "Write to one agent in this project, or to every one with *. Messages between agents show here too."
        } else {
            "Answer agents that need an exception, decide which held actions may proceed, and see the exceptions still in force."
        });
        lede.remove_css_class("body");
        lede.add_css_class("page-lede");
        holder.append(&lede);
        if name == "mailbox" {
            mail_composer(ui, &holder, project);
        }
        }
        let body = gtk::Box::new(gtk::Orientation::Vertical, 8);
        body.set_vexpand(true);
        holder.append(&body);
    }
    let mut last = page.last_child().unwrap();
    if last.is::<crate::clamp::Clamp>() {
        last = last.first_child().and_then(|column| column.last_child()).unwrap();
    }
    let body = last.downcast::<gtk::Box>().unwrap();
    // Guardrails reconciles its cards instead of rebuilding them (`guardrail_pages::page`).
    if name == "guardrails" {
        guardrail_pages::page(ui, &body, project, data).await;
        return;
    }
    // The mailbox keeps the rows it has, so a new message leaves a selection in another alone.
    if name == "mailbox" {
        mailbox(ui, &body, &data, older);
        return;
    }
    // Modules draws its own empty state (`board_view::modules`). Every task and module event
    // asks again; one that changed nothing leaves the page, and the keyboard, where they are,
    // and a rebuild puts the focus back on the card it was on.
    if name == "modules" {
        let shown = Value::Array(data.clone()).to_string();
        if body.first_child().is_some() && MODULES_SHOWN.with(|s| *s.borrow() == shown) {
            return;
        }
        MODULES_SHOWN.with(|s| *s.borrow_mut() = shown);
        let focused = gtk::prelude::GtkWindowExt::focus(&ui.window)
            .filter(|f| f.is_ancestor(&body))
            .and_then(|f| std::iter::successors(Some(f), |w| w.parent()).find(|w| w.widget_name().starts_with("module-card-")))
            .map(|card| card.widget_name());
        clear(&body);
        board_view::modules(ui, &body, &data);
        if let Some(card) = focused.and_then(|name| widgets(&body).into_iter().find(|w| w.widget_name() == name)) {
            card.grab_focus();
        }
        return;
    }
    clear(&body);
}

/// The mailbox's rows, newest first, reconciled by message id as the Guardrails page keeps its
/// cards: a row already shown stays put (and its selection with it), a new message gets a row
/// in its place and a message gone from the page takes its row with it.
fn mailbox(ui: &Rc<Ui>, body: &gtk::Box, data: &[Value], older: bool) {
    let listed: std::collections::HashSet<i64> = data.iter().filter_map(|m| m["id"].as_i64()).collect();
    let mut shown = std::collections::HashMap::new();
    let mut child = body.first_child();
    while let Some(widget) = child {
        child = widget.next_sibling();
        match widget.widget_name().strip_prefix("mail-").and_then(|id| id.parse::<i64>().ok()) {
            Some(id) if listed.contains(&id) => {
                shown.insert(id, widget);
            }
            // A message no longer on the page, the empty line, Show older and its limit.
            _ => body.remove(&widget),
        }
    }
    if data.is_empty() {
        body.append(&paragraph("No messages in this project."));
    }
    // Newest first, as the phone lists them; the engine answers oldest first.
    let mut previous: Option<gtk::Widget> = None;
    for message in data.iter().rev() {
        // "5 min ago", the moment itself on hover: it showed the engine's nanoseconds.
        let sent = text(message, "sent_at");
        let ago = crate::relative::ago(sent, crate::relative::Form::Long).unwrap_or_else(|| sent.to_string());
        let row = match message["id"].as_i64().and_then(|id| shown.remove(&id)) {
            Some(row) => {
                // A kept row's message cannot change; only how long ago it was sent does.
                if let Some(when) = row.last_child().and_downcast::<gtk::Label>() {
                    when.set_label(&ago);
                }
                if row.prev_sibling() != previous {
                    body.reorder_child_after(&row, previous.as_ref());
                }
                row
            }
            None => {
                let row = gtk::Box::new(gtk::Orientation::Vertical, 6);
                row.add_css_class("record");
                row.add_css_class("mail-row");
                row.set_widget_name(&format!("mail-{}", message["id"]));
                row.append(&label(
                    &format!(
                        "{} → {}{}",
                        who(text(message, "from")),
                        who(text(message, "to")),
                        if message["priority"].as_bool() == Some(true) {
                            " · priority"
                        } else {
                            ""
                        }
                    ),
                    "dim",
                ));
                row.append(&paragraph(text(message, "text")));
                let when = label(&ago, "dim");
                when.set_tooltip_text(Some(sent));
                row.append(&when);
                body.insert_child_after(&row, previous.as_ref());
                row.upcast()
            }
        };
        previous = Some(row);
    }
    // Older messages sit below the oldest one shown.
    let widest = MAILBOX_LIMIT.with(|limit| limit.get()) >= MAILBOX_PAGE_MAX;
    if older && !widest {
        let more = button("Show older messages", "secondary");
        let weak = Rc::downgrade(ui);
        more.connect_clicked(move |_| {
            MAILBOX_LIMIT.with(|limit| limit.set((limit.get() + MAILBOX_PAGE).min(MAILBOX_PAGE_MAX)));
            if let Some(ui) = weak.upgrade() {
                ui.refresh_page();
            }
        });
        body.append(&more);
    } else if older {
        body.append(&label(&format!("Showing the newest {MAILBOX_PAGE_MAX} messages."), "dim"));
    }
}
/// A mail address as the page shows it: your own messages are "You", a broadcast "everyone".
fn who(name: &str) -> &str {
    match name {
        "user" => "You",
        "*" => "everyone",
        name => name,
    }
}

/// What `mailbox.send`'s `delivery` means for the person who sent it to `recipients` agents;
/// an error when nobody got it.
fn delivery(value: &str, recipients: usize) -> Result<&'static str, &'static str> {
    match value {
        "session_parked" if recipients > 1 => Ok("Sent · the agents are parked and read it when they wake"),
        "session_parked" => Ok("Sent · the agent is parked and reads it when it wakes"),
        "not_running" => Ok("Sent · no recipient is running yet"),
        "no_recipients" => Err("No agent to deliver to"),
        _ => Ok("Sent"),
    }
}

pub fn workspace_picker(ui: &Rc<Ui>, project: i64, destination: &str) -> gtk::MenuButton {
    let picker = gtk::MenuButton::new();
    picker.add_css_class("workspace-picker");
    picker.set_valign(gtk::Align::Center);
    let projects = ui.projects.borrow();
    let spaces = ui.workspaces.borrow();
    let current = projects.iter().find(|p| p["id"].as_i64() == Some(project));
    let workspace = current.and_then(|p| spaces.iter().find(|w| w["id"] == p["workspace_id"]));
    let content = gtk::Box::new(gtk::Orientation::Horizontal, 5);
    let caption = label(
        &format!(
            "{} / {}",
            workspace.map(|w| text(w, "name")).unwrap_or("Workspace"),
            current.map(|p| text(p, "name")).unwrap_or("Project")
        ),
        "workspace-picker-label",
    );
    caption.set_ellipsize(gtk::pango::EllipsizeMode::End);
    caption.set_max_width_chars(30);
    content.append(&caption);
    content.append(&crate::icons::image("chevron-down", 12));
    picker.set_child(Some(&content));
    let popover = gtk::Popover::new();
    let menu = gtk::Box::new(gtk::Orientation::Vertical, 0);
    menu.set_size_request(240, -1);
    for space in spaces.iter() {
        let owned: Vec<_> = projects
            .iter()
            .filter(|p| p["workspace_id"] == space["id"])
            .collect();
        if owned.is_empty() {
            continue;
        }
        menu.append(&label(text(space, "name"), "section-label"));
        for item in owned {
            let key = button(text(item, "name"), "workspace-project");
            let id = item["id"].as_i64().unwrap_or(0);
            if id == project {
                key.add_css_class("selected");
            }
            let weak = Rc::downgrade(ui);
            let pop = popover.downgrade();
            let destination = destination.to_string();
            key.connect_clicked(move |_| {
                if let Some(pop) = pop.upgrade() {
                    pop.popdown();
                }
                if let Some(ui) = weak.upgrade() {
                    if destination == "notes" {
                        notes_window::show_project(&ui, id);
                    } else if ui.project.get() != id {
                        ui.open_project(id, &destination);
                    }
                }
            });
            menu.append(&key);
        }
    }
    let scroll = crate::app::scrolled(&menu);
    scroll.set_max_content_height(480);
    scroll.set_propagate_natural_height(true);
    popover.set_child(Some(&scroll));
    picker.set_popover(Some(&popover));
    picker
}

pub fn task_mark(kind: &str, size: i32) -> gtk::DrawingArea {
    let mark = gtk::DrawingArea::new();
    mark.set_content_width(size);
    mark.set_content_height(size);
    mark.set_valign(gtk::Align::Center);
    let kind = kind.to_string();
    mark.set_draw_func(move |widget, cr, width, height| {
        let Some(color) = widget.style_context().lookup_color("secondary") else {
            return;
        };
        cr.set_source_rgba(
            color.red() as f64,
            color.green() as f64,
            color.blue() as f64,
            color.alpha() as f64,
        );
        let w = width as f64;
        let h = height as f64;
        cr.set_line_width(1.);
        match kind.as_str() {
            "feature" => {
                cr.rectangle(0., 0., w, h);
                let _ = cr.fill();
            }
            "chore" => {
                for y in [1., 4., 7.] {
                    cr.rectangle(0., y, w, 1.);
                }
                let _ = cr.fill();
            }
            "spike" => {
                let _ = cr.save();
                cr.translate(w / 2., h / 2.);
                cr.rotate(std::f64::consts::FRAC_PI_4);
                cr.rectangle(-w / 2. + 1.5, -h / 2. + 1.5, w - 3., h - 3.);
                let _ = cr.stroke();
                let _ = cr.restore();
            }
            _ => {
                cr.rectangle(0.5, 0.5, w - 1., h - 1.);
                let _ = cr.stroke();
                if kind == "bug" {
                    cr.rectangle(3., 3., w - 6., h - 6.);
                    let _ = cr.fill();
                }
            }
        }
    });
    mark
}

fn board_switcher(ui: &Rc<Ui>, selected: &str) -> gtk::Box {
    let tabs = gtk::Box::new(gtk::Orientation::Horizontal, 2);
    tabs.add_css_class("board-switcher");
    tabs.set_valign(gtk::Align::Center);
    for (name, caption) in [("board", "Board"), ("modules", "Modules")] {
        let key = button(caption, "quiet");
        if name == selected {
            key.add_css_class("selected");
        }
        let weak = Rc::downgrade(ui);
        key.connect_clicked(move |_| {
            if let Some(ui) = weak.upgrade() {
                // Either tab leaves a module's board for the whole project.
                board_view::leave_module();
                if name == "board" && ui.page.borrow().as_str() == "board" {
                    ui.refresh_page();
                } else {
                    ui.navigate(name);
                }
            }
        });
        tabs.append(&key);
    }
    tabs
}

fn widgets(root: &impl IsA<gtk::Widget>) -> Vec<gtk::Widget> {
    let mut result = Vec::new();
    let mut child = root.first_child();
    while let Some(widget) = child {
        child = widget.next_sibling();
        result.extend(widgets(&widget));
        result.push(widget);
    }
    result
}

fn mail_composer(ui: &Rc<Ui>, page: &gtk::Box, project: i64) {
    let form = gtk::Box::new(gtk::Orientation::Vertical, 8);
    let to = gtk::Entry::builder()
        .placeholder_text("Session name, or * for everyone")
        .build();
    let message = gtk::TextView::new();
    message.set_wrap_mode(gtk::WrapMode::WordChar);
    message.set_size_request(-1, 90);
    message.update_property(&[gtk::accessible::Property::Placeholder("What should they know?")]);
    // A text view draws no edge of its own: the field around it does, as an entry's would.
    let message_field = gtk::Box::new(gtk::Orientation::Vertical, 0);
    message_field.add_css_class("mail-message");
    message_field.append(&message);
    let focus = gtk::EventControllerFocus::new();
    let field_ref = message_field.downgrade();
    focus.connect_enter(move |_| if let Some(f) = field_ref.upgrade() { f.add_css_class("focused") });
    let field_ref = message_field.downgrade();
    focus.connect_leave(move |_| if let Some(f) = field_ref.upgrade() { f.remove_css_class("focused") });
    message.add_controller(focus);
    // Who there is to write to, a click away: everyone, or one of the project's agents.
    let to_row = gtk::Box::new(gtk::Orientation::Horizontal, 6);
    to.set_hexpand(true);
    to_row.append(&to);
    let pick = gtk::MenuButton::new();
    pick.set_child(Some(&crate::icons::image("chevron-down", 12)));
    pick.set_tooltip_text(Some("Pick who to write to"));
    pick.add_css_class("mail-pick");
    let choices = gtk::Box::new(gtk::Orientation::Vertical, 2);
    let popover = gtk::Popover::new();
    popover.set_child(Some(&choices));
    pick.set_popover(Some(&popover));
    // Listed as the popup opens, so an agent started since the page was built is there too.
    let weak = Rc::downgrade(ui);
    let (entry, shown) = (to.clone(), popover.downgrade());
    pick.set_create_popup_func(move |_| {
        let Some(ui) = weak.upgrade() else { return };
        clear(&choices);
        let mut names = vec![(String::from("*"), String::from("Everyone"))];
        names.extend(
            ui.sessions
                .borrow()
                .iter()
                .filter(|s| s["project_id"].as_i64() == Some(project) && text(s, "state") != "closed")
                .map(|s| (text(s, "name").to_string(), format!("{} · {}", text(s, "name"), crate::terminal::kind_words(s).replace(" · ", " ")))),
        );
        for (name, caption) in names {
            let choice = button(&caption, "nav");
            choice.set_halign(gtk::Align::Fill);
            let (to, popover) = (entry.clone(), shown.clone());
            choice.connect_clicked(move |_| {
                to.set_text(&name);
                if let Some(popover) = popover.upgrade() {
                    popover.popdown();
                }
            });
            choices.append(&choice);
        }
    });
    to_row.append(&pick);
    field("To", &to_row, &form);
    field("Message", &message_field, &form);
    // Send on the right of its row, as a composer's key is, the priority choice beside it.
    let priority =
        gtk::CheckButton::with_label("Priority: ask this agent to read it at the next safe point");
    priority.set_hexpand(true);
    let send = button("Send message", "primary");
    let send_row = gtk::Box::new(gtk::Orientation::Horizontal, 12);
    send_row.append(&priority);
    send_row.append(&send);
    form.append(&send_row);
    page.append(&form);
    let weak = Rc::downgrade(ui);
    send.connect_clicked(move |b| {
        let Some(ui) = weak.upgrade() else {
            return;
        };
        let recipient = to.text().trim().to_string();
        let buffer = message.buffer();
        let text = buffer
            .text(&buffer.start_iter(), &buffer.end_iter(), false)
            .to_string();
        if recipient.is_empty() || text.trim().is_empty() {
            ui.show_error("Enter a recipient and a message.");
            return;
        }
        let priority_control = priority.clone();
        let recipient_control = to.clone();
        let priority = priority.is_active();
        if priority && recipient == "*" {
            ui.show_error("Priority mail needs one session name.");
            return;
        }
        b.set_sensitive(false);
        let b = b.clone();
        glib::spawn_future_local(async move {
            match ui
                .call(
                    "mailbox.send",
                    json!({"project_id":project,"to":recipient,"text":text,"priority":priority}),
                )
                .await
            {
                Ok(v) => {
                    if buffer
                        .text(&buffer.start_iter(), &buffer.end_iter(), false)
                        .as_str()
                        == text
                        && recipient_control.text().trim() == recipient
                        && priority_control.is_active() == priority
                    {
                        buffer.set_text("");
                        // As on the phone: the next message is ordinary unless asked again.
                        priority_control.set_active(false);
                    }
                    match delivery(crate::app::text(&v, "delivery"), rows(&v, "recipients").len()) {
                        Ok(info) => ui.show_info(info),
                        Err(error) => ui.show_error(error),
                    }
                    ui.refresh_page();
                }
                Err(e) => ui.show_error(&e.to_string()),
            }
            b.set_sensitive(true);
        });
    });
}
