//! Terminal: the chat's own shell, in the chat's folder. Nothing runs until the tab is first
//! shown. Then the engine starts the person's login shell beside the chat's session
//! (`session.create {provider: "shell", beside}`), and this draws what it prints
//! (`session.attach`) and types into it (`session.input`). A closed panel only stops listening:
//! the shell runs on in the engine, is found again when the tab is next shown, and is closed
//! with the chat. A terminal moves to a window of its own ([`Own`]) and back: the same shell,
//! and while it is there the panel only says so.
//!
//! Its size is the room it is drawn in, wherever that is: the screen follows at once, and the
//! shell is told (`session.resize`) once the room has stayed the same for a moment. Then what it
//! printed is laid out again at the new size from what was heard ([`Heard`]), as a terminal that
//! rewraps does: a line that was wrapped is one line again in a wider screen, and what a narrower
//! one cut off is there again.
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{
    App, Bounds, Context, DismissEvent, Entity, FocusHandle, Focusable, Hsla, KeyBinding, KeyDownEvent, Keystroke, MouseButton, MouseDownEvent, MouseMoveEvent,
    Pixels, Point, ScrollEvent, ShapedLine, SharedString, Size, Subscription, Task, TextRun, UnderlineStyle, Window, anchored, canvas, deferred, div, fill, outline,
    point, prelude::*, px, rgb, size,
};
use gpui_component::menu::{PopupMenu, PopupMenuItem};
use relay_bus::ops::chat::ChatView;
use serde_json::{Value, json};
use std::collections::{HashMap, VecDeque};
use std::sync::{Arc, Mutex};

const CONTEXT: &str = "Terminal";
/// The letters' size and their line's height, as the person's text size has them.
fn size_now() -> Pixels { crate::theme::terminal().0 }
fn line_now() -> Pixels { crate::theme::terminal().1 }
const PAD: Pixels = px(10.);
/// Lines kept above the screen to scroll back to.
const KEPT: usize = 2000;
/// What the shell printed that is kept to lay out again, at most: some thousands of lines, and
/// parsed again in tens of milliseconds, off the window's thread. Older lines than these are not
/// in the screen after a change of size.
const HEARD: usize = 2 << 20;
/// The longest line whose end is looked for when the oldest of what is kept go: past it they go
/// mid-line.
const LINE: usize = 64 << 10;
/// How long the room stays the same before the shell is told its new size: a drag of the panel's
/// edge is one change, not one a frame.
const SETTLE: std::time::Duration = std::time::Duration::from_millis(150);

gpui::actions!(terminal, [Forward, Back, Interrupt]);

/// The three keys the window binds for itself (Tab, Shift Tab, Ctrl C) go to the shell while
/// the keyboard is in a terminal.
pub fn init(cx: &mut App) {
    cx.bind_keys([
        KeyBinding::new("tab", Forward, Some(CONTEXT)),
        KeyBinding::new("shift-tab", Back, Some(CONTEXT)),
        KeyBinding::new("ctrl-c", Interrupt, Some(CONTEXT)),
    ]);
}

enum State {
    /// Not asked for yet: the first drawing says how many rows and columns there are.
    Fresh,
    Opening,
    Open,
    Ended,
    Refused(String),
    /// Its chat was closed, and the shell with it: nothing starts another beside it.
    Closed,
}

/// A place on the screen: row, column.
type Cell = (u16, u16);

pub struct Terminal {
    link: Arc<Link>,
    /// The chat's session, and its project.
    chat: String,
    project: i64,
    /// The shell's session, once there is one.
    shell: Option<String>,
    screen: Arc<Mutex<Heard>>,
    /// Rows and columns of the room it is drawn in, which the screen has.
    grid: Cell,
    /// Rows and columns the shell was last told.
    told: Cell,
    /// Waits for the room to settle, then tells the shell and lays out what it printed again.
    settling: Option<Task<()>>,
    /// Where the first cell is in the window, and a cell's size: what a click is read against.
    origin: Point<Pixels>,
    cell: Size<Pixels>,
    focus: FocusHandle,
    state: State,
    /// What the pointer selected, from where it went down to where it is.
    picked: Option<(Cell, Cell)>,
    picking: bool,
    /// The Copy and Paste a right press offers, where it was pressed.
    menu: Option<(Point<Pixels>, Entity<PopupMenu>, Subscription)>,
    /// The part of a line the wheel has turned that is not scrolled yet.
    wheel: f32,
    /// What is sent to the engine, in order, off the window's thread.
    out: async_channel::Sender<(&'static str, Value)>,
    feed: Option<Task<()>>,
}

/// What a program asked the terminal about itself, and the answers to type back to it. A shell
/// waits for some of them before its first prompt.
#[derive(Default)]
struct Asked {
    answers: String,
}

impl vt100::Callbacks for Asked {
    fn unhandled_csi(&mut self, screen: &mut vt100::Screen, mark: Option<u8>, _: Option<u8>, params: &[&[u16]], end: char) {
        let first = params.first().and_then(|param| param.first()).copied().unwrap_or(0);
        match (mark, end, first) {
            // What it is: a VT220 that does colour. And which one, to those who ask further.
            (None, 'c', 0) => self.answers.push_str("\x1b[?62;22c"),
            (Some(b'>'), 'c', 0) => self.answers.push_str("\x1b[>1;10;0c"),
            (Some(b'>'), 'q', 0) => self.answers.push_str("\x1bP>|Relay\x1b\\"),
            // That it works, and where the cursor is.
            (None, 'n', 5) => self.answers.push_str("\x1b[0n"),
            (None, 'n', 6) => {
                let (row, col) = screen.cursor_position();
                self.answers.push_str(&format!("\x1b[{};{}R", row + 1, col + 1));
            }
            _ => {}
        }
    }

    /// Its ink and its ground, for a program that picks its colours to suit them.
    fn unhandled_osc(&mut self, _: &mut vt100::Screen, params: &[&[u8]]) {
        let colour = match params {
            [b"10", b"?"] => (10, INK),
            [b"11", b"?"] => (11, PAGE),
            _ => return,
        };
        let [_, r, g, b] = colour.1.to_be_bytes();
        self.answers.push_str(&format!("\x1b]{};rgb:{r:02x}{r:02x}/{g:02x}{g:02x}/{b:02x}{b:02x}\x1b\\", colour.0));
    }
}

/// A screen of this size that keeps `kept` lines above it.
fn screen(grid: Cell, kept: usize) -> vt100::Parser<Asked> {
    vt100::Parser::new_with_callbacks(grid.0, grid.1, kept, Asked::default())
}

/// The screen, and what the shell printed to it: `vt100` cuts a line that no longer fits and
/// never wraps it again, so a change of size is a new screen that reads it all again.
struct Heard {
    parser: vt100::Parser<Asked>,
    /// What was printed, from the start of a line, [`HEARD`] at most. A ring: the oldest bytes
    /// that go cost what they were, where a list moved all it kept down for each frame heard.
    bytes: VecDeque<u8>,
    /// How many bytes were ever heard: what came while a screen was laid out again is the end.
    count: u64,
}

/// The modes a program set that the screen is in: whether it has the whole screen, and the rest
/// (the keys', the mouse's, a hidden cursor) as what sets them.
type Modes = (bool, Vec<u8>);

impl Heard {
    fn new(grid: Cell, kept: usize) -> Self {
        Heard { parser: screen(grid, kept), bytes: VecDeque::new(), count: 0 }
    }

    /// Prints what the shell sent, and gives what it asked the terminal.
    fn hear(&mut self, bytes: &[u8]) -> String {
        self.parser.process(bytes);
        self.count += bytes.len() as u64;
        self.keep(bytes);
        std::mem::take(&mut self.parser.callbacks_mut().answers)
    }

    /// Keeps what was printed. The oldest go first, to the end of the line they leave half
    /// printed, so what is kept is never more than [`HEARD`] and its room never outgrows that.
    fn keep(&mut self, bytes: &[u8]) {
        let held = self.bytes.len();
        let over = (held + bytes.len()).saturating_sub(HEARD);
        let cut = match over {
            0 => 0,
            // The line's end is looked for as far as a long line goes: a screen a program draws
            // by moving the cursor may have none, and all that is kept was searched each frame.
            over => {
                let (front, back) = self.bytes.as_slices();
                let mut at = 0;
                let end = [front, back, bytes].into_iter().find_map(|piece| {
                    let (from, to) = (over.saturating_sub(at).min(piece.len()), (over + LINE).saturating_sub(at).min(piece.len()));
                    let found = piece[from..to].iter().position(|byte| *byte == b'\n').map(|nth| at + from + nth);
                    at += piece.len();
                    found
                });
                end.map_or(over, |end| end + 1)
            }
        };
        self.bytes.drain(..cut.min(held));
        let new = &bytes[cut.saturating_sub(held).min(bytes.len())..];
        // Doubled as it fills, as a list's room is, but to what is kept and no further: a ring
        // goes round all its room, so each page of a larger one would come to be held.
        let room = self.bytes.len() + new.len();
        if room > self.bytes.capacity() {
            let grown = (self.bytes.capacity() * 2).clamp(room, HEARD.max(room));
            self.bytes.reserve_exact(grown - self.bytes.len());
        }
        self.bytes.extend(new);
    }

    /// What came after the first `count` bytes, in the two pieces the ring holds it in.
    fn since(&self, count: u64) -> (&[u8], &[u8]) {
        let new = usize::try_from(self.count - count).unwrap_or(usize::MAX).min(self.bytes.len());
        let (front, back) = self.bytes.as_slices();
        match (self.bytes.len() - new).checked_sub(front.len()) {
            Some(skip) => (&[], &back[skip..]),
            None => (&front[front.len() + back.len() - new..], back),
        }
    }

    /// What is kept, in one piece: what a screen of another size reads.
    fn copy(&self) -> Vec<u8> {
        let (front, back) = self.bytes.as_slices();
        [front, back].concat()
    }

    /// The modes the screen is in now.
    fn modes(&self) -> Modes {
        let screen = self.parser.screen();
        let mut set = screen.input_mode_formatted();
        if screen.hide_cursor() {
            set.extend_from_slice(b"\x1b[?25l");
        }
        (screen.alternate_screen(), set)
    }
}

/// What was heard, printed again on a screen of `grid`. Nothing it asks is answered again.
/// What set the screen's modes may be older than what is kept: it starts in the modes the screen
/// is in (`modes`), and what is kept sets again any it changes. A program that has had the whole
/// screen since before what is kept is laid out on it again, with nothing kept under it.
fn again(bytes: &[u8], grid: Cell, (whole, set): &Modes) -> vt100::Parser<Asked> {
    let parse = |whole: bool| {
        let mut parser = screen(grid, KEPT);
        if whole {
            parser.process(b"\x1b[?1049h");
        }
        parser.process(set);
        parser.process(bytes);
        parser.callbacks_mut().answers.clear();
        parser
    };
    let parser = parse(false);
    // Only a screen kept whole that what is kept never took or gave back differs.
    if *whole && !parser.screen().alternate_screen() { parse(true) } else { parser }
}

/// The chat's shell, what it prints from here on, and whether it was started just now.
type Started = (String, async_channel::Receiver<Vec<u8>>, bool, Cell);

/// Finds the chat's shell or starts one, and asks for what it prints. Off the window's thread.
fn start(link: &Link, chat: &str, project: i64, (rows, cols): Cell) -> Result<Started, Refused> {
    let listed = link.call("session.list", json!({"project_id": project}))?;
    let sessions = listed["sessions"].as_array().map_or(&[][..], Vec::as_slice);
    // A closed chat is not listed: the engine would start a shell beside it that nothing closes.
    if !sessions.iter().any(|session| session["name"] == chat) {
        return Err(Refused { code: String::new(), message: "This chat is closed, and its shell with it".into(), hint: None });
    }
    let mut shell = None;
    for session in sessions {
        let name = session["name"].as_str().unwrap_or_default();
        if session["provider"] != "shell" || session["beside"] != chat || shell.is_some() {
            continue;
        }
        match session["state"].as_str() {
            Some("running" | "idle" | "blocked") => shell = Some(name.to_string()),
            // One that ended, or that the engine's restart left behind, kept nothing: a new one
            // takes its place.
            _ => drop(link.call("session.close", json!({"session": name}))),
        }
    }
    let fresh = shell.is_none();
    let shell = match shell {
        // Its size first, so what it prints from here on is laid out for this grid.
        Some(shell) => {
            link.call("session.resize", json!({"session": shell, "cols": cols, "rows": rows}))?;
            shell
        }
        None => {
            let made = link.call("session.create", json!({"project_id": project, "provider": "shell", "beside": chat}))?;
            let name = made["name"].as_str().unwrap_or_default().to_string();
            link.call("session.spawn", json!({"session": name, "cols": cols, "rows": rows}))?;
            name
        }
    };
    let frames = link.stream(&shell);
    link.call("session.attach", json!({"session": shell})).inspect_err(|_| link.unstream(&shell))?;
    Ok((shell, frames, fresh, (rows, cols)))
}

impl Terminal {
    pub fn new(link: Arc<Link>, chat: &ChatView, cx: &mut Context<Self>) -> Self {
        let (out, queued) = async_channel::unbounded::<(&'static str, Value)>();
        let writer = link.clone();
        cx.background_spawn(async move {
            while let Ok((op, payload)) = queued.recv().await {
                writer.tell(op, payload);
            }
        }).detach();
        Terminal {
            link, chat: chat.session.clone(), project: chat.project_id, shell: None,
            screen: Arc::new(Mutex::new(Heard::new((24, 80), 0))), grid: (0, 0), told: (0, 0), settling: None, origin: Point::default(), cell: size(px(7.5), line_now()),
            focus: cx.focus_handle(), state: State::Fresh, picked: None, picking: false, menu: None, wheel: 0., out, feed: None,
        }
    }

    /// What takes the keyboard to it.
    pub fn handle(&self) -> FocusHandle {
        self.focus.clone()
    }

    /// The drawing says where the grid is and how many cells fit. The screen takes a new size at
    /// once, the shell when it has stayed so for [`SETTLE`]; the shell is started the first time.
    fn fit(&mut self, grid: Cell, origin: Point<Pixels>, cell: Size<Pixels>, cx: &mut Context<Self>) {
        (self.origin, self.cell) = (origin, cell);
        if grid != self.grid {
            self.grid = grid;
            self.picked = None;
            let mut heard = self.screen.lock().unwrap();
            let parser = &mut heard.parser;
            // Made shorter, a terminal keeps the line the cursor is on: what no longer fits goes
            // up into the lines kept above, as a shell expects when it draws its prompt again.
            let ((rows, _), (row, col)) = (parser.screen().size(), parser.screen().cursor_position());
            if row >= grid.0 && !parser.screen().alternate_screen() {
                let up = row + 1 - grid.0;
                parser.process(format!("\x1b[{rows};1H{}\x1b[{};{}H", "\n".repeat(up as usize), row + 1 - up, col + 1).as_bytes());
            }
            parser.screen_mut().set_size(grid.0, grid.1);
            drop(heard);
            if self.shell.is_some() {
                // A task that is replaced is dropped, and its wait with it.
                self.settling = Some(cx.spawn(async move |this, cx| {
                    cx.background_executor().timer(SETTLE).await;
                    let _ = this.update(cx, |terminal, cx| terminal.settle(cx));
                }));
            }
        }
        if matches!(self.state, State::Fresh) {
            self.open(cx);
        }
    }

    /// Tells the shell the size it is drawn at, and lays out what it printed again at that size,
    /// off the window's thread; what it prints meanwhile is read into the new screen after.
    fn settle(&mut self, cx: &mut Context<Self>) {
        let Some(shell) = &self.shell else { return };
        let grid = self.grid;
        if grid != self.told {
            self.told = grid;
            let _ = self.out.try_send(("session.resize", json!({"session": shell, "cols": grid.1, "rows": grid.0})));
        }
        let screen = self.screen.clone();
        let (bytes, count, modes) = {
            let heard = screen.lock().unwrap();
            (heard.copy(), heard.count, heard.modes())
        };
        self.settling = Some(cx.spawn(async move |this, cx| {
            let mut parser = cx.background_spawn(async move { again(&bytes, grid, &modes) }).await;
            let _ = this.update(cx, |terminal, cx| {
                // Drawn at another size by now: that one is laid out next.
                if terminal.grid != grid {
                    return;
                }
                let mut heard = screen.lock().unwrap();
                let (front, back) = heard.since(count);
                parser.process(front);
                parser.process(back);
                parser.callbacks_mut().answers.clear();
                heard.parser = parser;
                cx.notify();
            });
        }));
    }

    fn open(&mut self, cx: &mut Context<Self>) {
        self.state = State::Opening;
        let (link, chat, project, grid) = (self.link.clone(), self.chat.clone(), self.project, self.grid);
        cx.spawn(async move |this, cx| {
            let asking = link.clone();
            let mut opened = Some(cx.background_spawn(async move { start(&asking, &chat, project, grid) }).await);
            let _ = this.update(cx, |terminal, cx| {
                match opened.take() {
                    Some(Ok((shell, frames, fresh, told))) => terminal.read(shell, frames, fresh, told, cx),
                    Some(Err(refused)) => terminal.state = State::Refused(refused.words()),
                    None => {}
                }
                cx.notify();
            });
            // The terminal went while its shell was found (the panel closed, the chat changed):
            // nobody reads what it prints, and the engine is told so.
            if let Some(Ok((shell, ..))) = opened {
                cx.background_spawn(async move {
                    link.unstream(&shell);
                    link.tell("session.detach", json!({"session": shell}));
                }).detach();
            }
        }).detach();
        cx.notify();
    }

    /// What the shell prints goes through the screen's parser off the window's thread; the
    /// window is told at most once for all that arrived since it last drew. What the shell asks
    /// the terminal is answered, except in what a shell found already running printed before
    /// now: that was answered then, and an answer now would be typed at its prompt.
    /// The shell was started or found at `size`; drawn at another size since, it is told that one.
    fn read(&mut self, shell: String, frames: async_channel::Receiver<Vec<u8>>, fresh: bool, size: Cell, cx: &mut Context<Self>) {
        *self.screen.lock().unwrap() = Heard::new(self.grid, KEPT);
        let (screen, out, name) = (self.screen.clone(), self.out.clone(), shell.clone());
        let (tell, told) = async_channel::bounded::<()>(1);
        cx.background_spawn(async move {
            let mut live = fresh;
            while let Ok(bytes) = frames.recv().await {
                let answers = screen.lock().unwrap().hear(&bytes);
                if live && !answers.is_empty() {
                    let _ = out.try_send(("session.input", json!({"session": name, "data": answers})));
                }
                live = true;
                let _ = tell.try_send(());
            }
        }).detach();
        self.feed = Some(cx.spawn(async move |this, cx| {
            while told.recv().await.is_ok() {
                if this.update(cx, |_, cx| cx.notify()).is_err() {
                    break;
                }
            }
        }));
        self.shell = Some(shell);
        self.state = State::Open;
        self.told = size;
        if size != self.grid {
            self.settle(cx);
        }
    }

    /// A session changed: when it is this shell and it no longer runs, say so. When it is the
    /// chat and it was closed, its shell went with it and none is started again.
    pub fn told(&mut self, session: &Value, cx: &mut Context<Self>) {
        if session["name"] == self.chat.as_str() && (session["state"] == "closed" || session["closed_at"].is_string()) {
            self.leave();
            self.state = State::Closed;
            return cx.notify();
        }
        let ours = self.shell.as_deref().is_some_and(|shell| session["name"] == shell);
        if ours && !matches!(session["state"].as_str(), Some("running" | "idle" | "blocked")) {
            self.leave();
            self.state = State::Ended;
            cx.notify();
        }
    }

    /// A checkout of the project was made: a shell refused while its chat's was still being
    /// made starts now.
    pub fn made(&mut self, cx: &mut Context<Self>) {
        if matches!(self.state, State::Refused(_)) {
            self.open(cx);
        }
    }

    /// The window reached the engine again after it went: what the shell prints was asked for
    /// on the old connection, so it is found (or started) and asked for again.
    pub fn again(&mut self, cx: &mut Context<Self>) {
        if matches!(self.state, State::Open) {
            // Nothing to detach: that went with the old connection, and a detach queued now
            // could reach the engine after the new attach.
            if let Some(shell) = self.shell.take() {
                self.link.unstream(&shell);
            }
            (self.feed, self.settling) = (None, None);
            self.open(cx);
        }
    }

    /// Stops listening to the shell, which runs on.
    fn leave(&mut self) {
        if let Some(shell) = self.shell.take() {
            self.link.unstream(&shell);
            let _ = self.out.try_send(("session.detach", json!({"session": shell})));
        }
        (self.feed, self.settling) = (None, None);
    }

    /// Sends what was typed, and shows the screen's end again.
    fn send(&mut self, data: &str, paste: bool, cx: &mut Context<Self>) {
        let Some(shell) = &self.shell else { return };
        self.screen.lock().unwrap().parser.screen_mut().set_scrollback(0);
        self.picked = None;
        let _ = self.out.try_send(("session.input", json!({"session": shell, "data": data, "paste": paste})));
        cx.notify();
    }

    /// A key the window binds for itself: the shell's while one runs, the window's otherwise.
    fn bound(&mut self, data: &str, cx: &mut Context<Self>) {
        match self.state {
            State::Open => self.send(data, false, cx),
            _ => cx.propagate(),
        }
    }

    fn key(&mut self, event: &KeyDownEvent, _: &mut Window, cx: &mut Context<Self>) {
        let (stroke, mods) = (&event.keystroke, event.keystroke.modifiers);
        match self.state {
            State::Open => {}
            State::Ended | State::Refused(_) if stroke.key == "enter" => {
                self.open(cx);
                return cx.stop_propagation();
            }
            _ => return,
        }
        let rows = self.grid.0 as usize;
        match stroke.key.as_str() {
            "c" if mods.control && mods.shift => {
                if let Some(text) = self.selected() {
                    cx.write_to_clipboard(gpui::ClipboardItem::new_string(text));
                }
            }
            "v" if mods.control && mods.shift => self.paste(cx),
            "insert" if mods.shift => self.paste(cx),
            "pageup" if mods.shift => self.scroll(rows.saturating_sub(1) as i64, cx),
            "pagedown" if mods.shift => self.scroll(-(rows.saturating_sub(1) as i64), cx),
            _ => {
                let keypad = self.screen.lock().unwrap().parser.screen().application_cursor();
                match typed(stroke, keypad) {
                    Some(data) => self.send(&data, false, cx),
                    None => return,
                }
            }
        }
        cx.stop_propagation();
    }

    /// A right press offers Copy (what is picked) and Paste (the clipboard's text), as Ctrl Shift C
    /// and Ctrl Shift V do. Each is greyed when it cannot act; the menu is the kit's, in the
    /// window's colours, and closes on a choice, a press outside it or Escape.
    fn offer_menu(&mut self, at: Point<Pixels>, window: &mut Window, cx: &mut Context<Self>) {
        let picked = self.selected();
        let pasteable = cx.read_from_clipboard().and_then(|item| item.text()).is_some_and(|text| !text.is_empty());
        let open = matches!(self.state, State::Open);
        let me = cx.entity().downgrade();
        let menu = PopupMenu::build(window, cx, move |menu, _, _| {
            let copy = picked.clone();
            menu.item(PopupMenuItem::new("Copy").disabled(picked.is_none()).on_click(move |_, _, cx| {
                if let Some(text) = copy.clone() {
                    cx.write_to_clipboard(gpui::ClipboardItem::new_string(text));
                }
            }))
            .item(PopupMenuItem::new("Paste").disabled(!(open && pasteable)).on_click(move |_, _, cx| {
                let _ = me.update(cx, |terminal, cx| terminal.paste(cx));
            }))
        });
        let dismissed = cx.subscribe(&menu, |terminal, _, _: &DismissEvent, cx| {
            terminal.menu = None;
            cx.notify();
        });
        menu.focus_handle(cx).focus(window, cx);
        self.menu = Some((at, menu, dismissed));
        cx.notify();
    }

    fn paste(&mut self, cx: &mut Context<Self>) {
        if let Some(text) = cx.read_from_clipboard().and_then(|item| item.text()).filter(|text| !text.is_empty()) {
            self.send(&text, true, cx);
        }
    }

    /// Moves the view `lines` towards what was printed earlier (or back, below zero).
    fn scroll(&mut self, lines: i64, cx: &mut Context<Self>) {
        let mut heard = self.screen.lock().unwrap();
        let at = heard.parser.screen().scrollback() as i64 + lines;
        heard.parser.screen_mut().set_scrollback(at.max(0) as usize);
        drop(heard);
        self.picked = None;
        cx.notify();
    }

    fn wheel(&mut self, event: &ScrollEvent, _: &mut Window, cx: &mut Context<Self>) {
        if !matches!(self.state, State::Open) {
            return;
        }
        let turned = f32::from(event.delta.pixel_delta(line_now()).y) / f32::from(line_now()) + self.wheel;
        let lines = turned.trunc();
        self.wheel = turned - lines;
        if lines == 0. {
            return;
        }
        // A program that took the whole screen (an editor, a pager) has no lines above it: the
        // wheel is its arrow keys there.
        let (whole, keypad) = {
            let heard = self.screen.lock().unwrap();
            (heard.parser.screen().alternate_screen(), heard.parser.screen().application_cursor())
        };
        if whole {
            let key = match (lines > 0., keypad) {
                (true, true) => "\x1bOA",
                (true, false) => "\x1b[A",
                (false, true) => "\x1bOB",
                (false, false) => "\x1b[B",
            };
            self.send(&key.repeat((lines.abs() as usize).min(10)), false, cx);
        } else {
            self.scroll(lines as i64, cx);
        }
    }

    /// The cell under a point of the window.
    fn at(&self, position: Point<Pixels>) -> Cell {
        let col = ((position.x - self.origin.x) / self.cell.width).floor().clamp(0., f32::from(self.grid.1.saturating_sub(1)));
        let row = ((position.y - self.origin.y) / self.cell.height).floor().clamp(0., f32::from(self.grid.0.saturating_sub(1)));
        (row as u16, col as u16)
    }

    /// The selection, first cell first.
    fn span(&self) -> Option<(Cell, Cell)> {
        self.picked.filter(|(from, to)| from != to).map(|(from, to)| if from <= to { (from, to) } else { (to, from) })
    }

    fn selected(&self) -> Option<String> {
        let (from, to) = self.span()?;
        let text = self.screen.lock().unwrap().parser.screen().contents_between(from.0, from.1, to.0, to.1 + 1);
        Some(text).filter(|text| !text.is_empty())
    }
}

impl Drop for Terminal {
    fn drop(&mut self) {
        self.leave();
    }
}

/// What a key sends to a terminal, as xterm sends it; `keypad` is the mode a full-screen program
/// asks for, in which the arrows are sent another way. `None` for a key that types nothing.
fn typed(stroke: &Keystroke, keypad: bool) -> Option<String> {
    let mods = &stroke.modifiers;
    if mods.platform {
        return None;
    }
    // xterm's number for the keys held with it.
    let held = 1 + mods.shift as u8 + 2 * mods.alt as u8 + 4 * mods.control as u8;
    let arrow = |letter: char| match (held, keypad) {
        (1, true) => format!("\x1bO{letter}"),
        (1, false) => format!("\x1b[{letter}"),
        _ => format!("\x1b[1;{held}{letter}"),
    };
    let numbered = |number: u8| if held == 1 { format!("\x1b[{number}~") } else { format!("\x1b[{number};{held}~") };
    let early = |letter: char| if held == 1 { format!("\x1bO{letter}") } else { format!("\x1b[1;{held}{letter}") };
    let alt = |text: &str| if mods.alt { format!("\x1b{text}") } else { text.to_string() };
    Some(match stroke.key.as_str() {
        "enter" => alt("\r"),
        "tab" if mods.shift => "\x1b[Z".into(),
        "tab" => "\t".into(),
        "backspace" if mods.control => "\x08".into(),
        "backspace" => alt("\x7f"),
        "escape" => "\x1b".into(),
        "space" if mods.control => alt("\0"),
        "up" => arrow('A'),
        "down" => arrow('B'),
        "right" => arrow('C'),
        "left" => arrow('D'),
        "home" => arrow('H'),
        "end" => arrow('F'),
        "insert" => numbered(2),
        "delete" => numbered(3),
        "pageup" => numbered(5),
        "pagedown" => numbered(6),
        "f1" => early('P'),
        "f2" => early('Q'),
        "f3" => early('R'),
        "f4" => early('S'),
        "f5" => numbered(15),
        "f6" => numbered(17),
        "f7" => numbered(18),
        "f8" => numbered(19),
        "f9" => numbered(20),
        "f10" => numbered(21),
        "f11" => numbered(23),
        "f12" => numbered(24),
        key if mods.control => {
            let mut letters = key.chars();
            let (Some(letter), None) = (letters.next(), letters.next()) else { return None };
            let code = match letter.to_ascii_lowercase() {
                letter @ 'a'..='z' => letter as u8 - b'a' + 1,
                '@' | '2' => 0,
                '[' | '3' => 27,
                '\\' | '4' => 28,
                ']' | '5' => 29,
                '^' | '6' => 30,
                '_' | '-' | '/' | '7' => 31,
                '?' | '8' => 127,
                _ => return None,
            };
            alt(&char::from(code).to_string())
        }
        key => match &stroke.key_char {
            Some(text) if !text.is_empty() => alt(text),
            // Alt with a letter types nothing of its own on most layouts: the letter, after Escape.
            _ if mods.alt && key.chars().count() == 1 => format!("\x1b{}", if mods.shift { key.to_uppercase() } else { key.to_string() }),
            _ => return None,
        },
    })
}

/// A colour a program asked for by number: the sixteen of the theme, xterm's cube, its greys.
fn numbered(index: u8) -> u32 {
    match index {
        0..=15 => ANSI[index as usize],
        16..=231 => {
            let level = |step: u8| if step == 0 { 0 } else { 55 + 40 * step as u32 };
            let cube = index - 16;
            level(cube / 36) << 16 | level(cube / 6 % 6) << 8 | level(cube % 6)
        }
        _ => 0x010101 * (8 + 10 * (index as u32 - 232)),
    }
}

fn colour(colour: vt100::Color) -> Option<u32> {
    match colour {
        vt100::Color::Default => None,
        vt100::Color::Idx(index) => Some(numbered(index)),
        vt100::Color::Rgb(r, g, b) => Some(u32::from_be_bytes([0, r, g, b])),
    }
}

/// Halfway to the page: what a program marked as faint.
fn faint(colour: u32) -> u32 {
    let mix = |shift: u32| (((colour >> shift & 0xff) + (PAGE >> shift & 0xff)) / 2) << shift;
    mix(16) | mix(8) | mix(0)
}

/// How a stretch of cells is drawn.
#[derive(Clone, Copy, PartialEq)]
struct Look {
    ink: u32,
    ground: Option<u32>,
    bold: bool,
    italic: bool,
    underline: bool,
}

/// Cells of one row drawn alike, from `col` on.
struct Run {
    row: u16,
    col: u16,
    cells: u16,
    text: String,
    look: Look,
}

/// The screen as stretches of cells drawn alike. A stretch ends after a character that is not
/// plain ASCII: the next begins on its own column, so a glyph from another face, or one two
/// cells wide, never pushes what follows off the grid.
fn runs(screen: &vt100::Screen) -> Vec<Run> {
    let (rows, cols) = screen.size();
    let mut runs: Vec<Run> = Vec::new();
    for row in 0..rows {
        let first = runs.len();
        let mut open = false;
        for col in 0..cols {
            let Some(cell) = screen.cell(row, col) else { continue };
            if cell.is_wide_continuation() {
                continue;
            }
            let (mut ink, mut ground) = (colour(cell.fgcolor()).unwrap_or(INK), colour(cell.bgcolor()));
            if cell.inverse() {
                (ink, ground) = (ground.unwrap_or(PAGE), Some(ink));
            }
            if cell.dim() {
                ink = faint(ink);
            }
            let look = Look { ink, ground, bold: cell.bold(), italic: cell.italic(), underline: cell.underline() };
            let text = if cell.has_contents() { cell.contents() } else { " " };
            let wide = if cell.is_wide() { 2 } else { 1 };
            match runs.last_mut().filter(|run| open && run.look == look) {
                Some(run) => {
                    run.text.push_str(text);
                    run.cells += wide;
                }
                None => runs.push(Run { row, col, cells: wide, text: text.to_string(), look }),
            }
            open = text.is_ascii();
        }
        // Nothing is drawn for the blank end of a row.
        while runs.len() > first && runs.last().is_some_and(|run| run.look.ground.is_none() && !run.look.underline && run.text.trim_end().is_empty()) {
            runs.pop();
        }
        if let Some(run) = runs[first..].last_mut().filter(|run| run.look.ground.is_none() && !run.look.underline) {
            run.text.truncate(run.text.trim_end().len());
        }
    }
    runs
}

/// What one drawing of the grid paints: grounds, then words, then the cursor.
#[derive(Default)]
struct Drawn {
    grounds: Vec<(Bounds<Pixels>, Hsla)>,
    words: Vec<(Point<Pixels>, ShapedLine)>,
    /// The cursor's cell, and the character under it when the keyboard is here (the cell is
    /// filled then, and only outlined otherwise).
    cursor: Option<(Bounds<Pixels>, Option<ShapedLine>)>,
}

fn shape(text: &str, look: Look, window: &Window) -> ShapedLine {
    let mut font = gpui::font(MONO);
    if look.bold {
        font.weight = gpui::FontWeight::MEDIUM;
    }
    if look.italic {
        font.style = gpui::FontStyle::Italic;
    }
    let ink: Hsla = rgb(look.ink).into();
    let underline = look.underline.then(|| UnderlineStyle { thickness: px(1.), color: Some(ink), wavy: false });
    let run = TextRun { len: text.len(), font, color: ink, background_color: None, underline, strikethrough: None };
    window.text_system().shape_line(SharedString::from(text.to_string()), size_now(), &[run], None)
}

impl Render for Terminal {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let (entity, screen) = (cx.entity(), self.screen.clone());
        let (here, open, span) = (self.focus.is_focused(window), matches!(self.state, State::Open), self.span());
        let grid = canvas(
            move |bounds, window, cx| {
                let face = window.text_system().resolve_font(&gpui::font(MONO));
                let cell = size(window.text_system().ch_advance(face, size_now()).unwrap_or(px(7.5)), line_now());
                let fits = |room: Pixels, each: Pixels, least: f32| ((room - PAD * 2.) / each).floor().clamp(least, 500.) as u16;
                let (rows, cols) = (fits(bounds.size.height, cell.height, 2.), fits(bounds.size.width, cell.width, 8.));
                let origin = bounds.origin + point(PAD, PAD);
                entity.update(cx, |terminal, cx| terminal.fit((rows, cols), origin, cell, cx));
                if !open {
                    return Drawn::default();
                }
                // The screen is held only while it is read: what the shell prints is parsed
                // meanwhile, and the words are shaped after.
                let (runs, cursor) = {
                    let heard = screen.lock().unwrap();
                    let screen = heard.parser.screen();
                    let (row, col) = screen.cursor_position();
                    let cursor = (!screen.hide_cursor() && screen.scrollback() == 0 && row < rows && col < cols).then(|| {
                        let at = screen.cell(row, col);
                        let under = at.filter(|cell| here && cell.has_contents()).map(|cell| (cell.contents().to_string(), Look { ink: PAGE, ground: None, bold: cell.bold(), italic: cell.italic(), underline: false }));
                        (row, col, at.is_some_and(|cell| cell.is_wide()), under)
                    });
                    (runs(screen), cursor)
                };
                let place = |row: u16, col: u16| origin + point(cell.width * f32::from(col), cell.height * f32::from(row));
                let mut drawn = Drawn::default();
                for run in runs {
                    if let Some(ground) = run.look.ground {
                        drawn.grounds.push((Bounds::new(place(run.row, run.col), size(cell.width * f32::from(run.cells), cell.height)), rgb(ground).into()));
                    }
                    if !run.text.trim_end().is_empty() || run.look.underline {
                        drawn.words.push((place(run.row, run.col), shape(&run.text, run.look, window)));
                    }
                }
                // What is selected, row by row, over the grounds and under the words. It was
                // picked on the grid drawn before, which may have been wider.
                if let Some((from, to)) = span {
                    let end = cols.saturating_sub(1);
                    for row in from.0..=to.0.min(rows.saturating_sub(1)) {
                        let (first, last) = (if row == from.0 { from.1.min(end) } else { 0 }, if row == to.0 { to.1.min(end) } else { end });
                        if first <= last {
                            drawn.grounds.push((Bounds::new(place(row, first), size(cell.width * f32::from(last + 1 - first), cell.height)), rgb(PICKED).into()));
                        }
                    }
                }
                if let Some((row, col, wide, under)) = cursor {
                    let under = under.map(|(text, look)| shape(&text, look, window));
                    drawn.cursor = Some((Bounds::new(place(row, col), size(cell.width * if wide { 2. } else { 1. }, cell.height)), under));
                }
                drawn
            },
            move |_, drawn, window, cx| {
                for (bounds, ground) in drawn.grounds {
                    window.paint_quad(fill(bounds, ground));
                }
                for (at, line) in &drawn.words {
                    let _ = line.paint(*at, line_now(), gpui::TextAlign::Left, None, window, cx);
                }
                if let Some((bounds, under)) = drawn.cursor {
                    if here {
                        window.paint_quad(fill(bounds, rgb(INK)));
                    } else {
                        window.paint_quad(outline(bounds, rgb(INK3), gpui::BorderStyle::Solid));
                    }
                    if let Some(line) = under {
                        let _ = line.paint(bounds.origin, line_now(), gpui::TextAlign::Left, None, window, cx);
                    }
                }
            },
        ).size_full();
        let says: Option<SharedString> = match &self.state {
            State::Fresh | State::Open => None,
            State::Opening => Some("Starting your shell.".into()),
            State::Ended => Some("The shell ended. Enter starts another.".into()),
            State::Refused(why) => Some(format!("{why}. Enter tries again.").into()),
            State::Closed => Some("This chat was closed, and its shell with it.".into()),
        };
        div().id("terminal").size_full().relative().cursor_text().track_focus(&self.focus).key_context(CONTEXT)
            .on_key_down(cx.listener(Self::key))
            .on_action(cx.listener(|terminal, _: &Forward, _, cx| terminal.bound("\t", cx)))
            .on_action(cx.listener(|terminal, _: &Back, _, cx| terminal.bound("\x1b[Z", cx)))
            .on_action(cx.listener(|terminal, _: &Interrupt, _, cx| terminal.bound("\x03", cx)))
            .on_scroll(cx.listener(Self::wheel))
            .on_mouse_down(MouseButton::Left, cx.listener(|terminal, event: &MouseDownEvent, window, cx| {
                terminal.focus.focus(window, cx);
                let at = terminal.at(event.position);
                (terminal.picked, terminal.picking) = (Some((at, at)), true);
                cx.notify();
            }))
            .on_mouse_move(cx.listener(|terminal, event: &MouseMoveEvent, _, cx| {
                if terminal.picking && event.pressed_button != Some(MouseButton::Left) {
                    terminal.picking = false;
                } else if terminal.picking {
                    let at = terminal.at(event.position);
                    if let Some((_, to)) = &mut terminal.picked && *to != at {
                        *to = at;
                        cx.notify();
                    }
                }
            }))
            .on_mouse_up(MouseButton::Left, cx.listener(|terminal, _, _, _| terminal.picking = false))
            .on_mouse_down(MouseButton::Right, cx.listener(|terminal, event: &MouseDownEvent, window, cx| terminal.offer_menu(event.position, window, cx)))
            .child(grid)
            .children(says.map(|says| div().absolute().top(PAD).left(PAD).right(PAD).text_size(px(12.5)).text_color(rgb(INK3)).child(says)))
            .children(self.menu.as_ref().map(|(at, menu, _)| deferred(anchored().position(*at).snap_to_window_with_margin(px(8.)).child(menu.clone())).with_priority(gpui_base::POPUP_PRIORITY)))
    }
}

/// The terminals that are in windows of their own, by their chat's session.
#[derive(Default)]
pub struct Apart(HashMap<String, (gpui::AnyWindowHandle, gpui::WeakEntity<Terminal>)>);

impl gpui::Global for Apart {}

impl Apart {
    /// The window `chat`'s terminal is in, when it is in one.
    pub fn window(chat: &str, cx: &App) -> Option<gpui::AnyWindowHandle> {
        cx.try_global::<Apart>().and_then(|apart| apart.0.get(chat).map(|own| own.0))
    }

    /// The window reached the engine again: each terminal no panel holds asks for its shell again.
    pub fn again(cx: &mut App) {
        let terminals: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for terminal in terminals {
            terminal.update(cx, |terminal, cx| terminal.again(cx));
        }
    }

    /// A checkout of `project` was made, for the terminals no panel holds: one whose shell was
    /// refused while its chat's checkout was made starts now.
    pub fn made(project: i64, cx: &mut App) {
        let terminals: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for terminal in terminals {
            terminal.update(cx, |terminal, cx| if terminal.project == project {
                terminal.made(cx);
            });
        }
    }

    /// What a session became, for the terminals no panel holds: one of them may be its shell's.
    pub fn told(session: &Value, cx: &mut App) {
        let terminals: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for terminal in terminals {
            terminal.update(cx, |terminal, cx| terminal.told(session, cx));
        }
    }
}

/// A key drawn as its icon alone, which says what it does when the pointer rests on it. Its
/// press stops there: on a bar that moves the window, the move would take the click.
pub fn corner(id: &'static str, glyph: &'static str, does: &'static str) -> gpui::Stateful<gpui::Div> {
    div().id(id).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
        .hover(|key| key.bg(rgb(HOVER))).child(icon(glyph, 16, INK3))
        .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
        .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(does).build(window, cx))
}

/// A terminal's own window: its chat's name on a bar to move it by, and the terminal. Closed,
/// the terminal is the panel's again.
pub struct Own {
    terminal: gpui::Entity<Terminal>,
    title: SharedString,
}

impl Own {
    /// Opens the window and moves `terminal` into it.
    pub fn open(terminal: gpui::Entity<Terminal>, chat: &ChatView, cx: &mut App) {
        let (session, title) = (chat.session.clone(), SharedString::from(chat.title.clone()));
        let options = gpui::WindowOptions {
            window_bounds: Some(gpui::WindowBounds::Windowed(Bounds::centered(None, size(px(900.), px(560.)), cx))),
            window_min_size: Some(size(px(360.), px(220.))),
            window_decorations: Some(gpui::WindowDecorations::Client),
            app_id: Some("relay-desktop".into()),
            ..Default::default()
        };
        cx.open_window(options, move |window, cx| {
            cx.default_global::<Apart>().0.insert(session.clone(), (window.window_handle(), terminal.downgrade()));
            terminal.read(cx).handle().focus(window, cx);
            let own = cx.new(|cx: &mut Context<Own>| {
                // However the window goes, the panel hears that the terminal is its own again.
                cx.on_release(move |_, cx| {
                    cx.default_global::<Apart>().0.remove(&session);
                }).detach();
                Own { terminal, title }
            });
            cx.new(|cx| gpui_component::Root::new(own, window, cx))
        }).detach_and_log_err(cx);
    }
}

impl Render for Own {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        let bar = div().id("bar").w_full().h(px(38.)).flex_none().flex().items_center().gap(px(8.)).pl(px(14.)).pr(px(6.))
            .on_mouse_down(MouseButton::Left, |event: &MouseDownEvent, window, _| {
                if event.click_count == 2 { window.zoom_window() } else { window.start_window_move() }
            })
            .child(icon("terminal", 15, INK3))
            .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(INK2)).child(self.title.clone()))
            .child(corner("close", "x", "Back to the panel").on_click(|_, window, _| window.remove_window()));
        frame().child(
            div().size_full().flex().flex_col().bg(rgb(GROUND)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.))
                .child(bar)
                .child(div().flex_1().min_h_0().w_full().px(px(8.)).pb(px(8.)).child(div().size_full().rounded(px(12.)).bg(rgb(PAGE)).overflow_hidden().child(self.terminal.clone()))),
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn key(text: &'static str) -> Keystroke {
        let mut stroke = Keystroke::parse(text).unwrap();
        if stroke.key.chars().count() == 1 && !stroke.modifiers.control && !stroke.modifiers.alt {
            stroke.key_char = Some(if stroke.modifiers.shift { stroke.key.to_uppercase() } else { stroke.key.clone() });
        }
        stroke
    }

    #[test]
    fn keys_are_sent_as_xterm_sends_them() {
        let sent = |text: &'static str| typed(&key(text), false);
        assert_eq!(sent("a").as_deref(), Some("a"));
        assert_eq!(sent("shift-a").as_deref(), Some("A"));
        assert_eq!(sent("enter").as_deref(), Some("\r"));
        assert_eq!(sent("backspace").as_deref(), Some("\x7f"));
        assert_eq!(sent("ctrl-d").as_deref(), Some("\x04"));
        assert_eq!(sent("ctrl-space").as_deref(), Some("\0"));
        assert_eq!(sent("alt-b").as_deref(), Some("\x1bb"));
        assert_eq!(sent("up").as_deref(), Some("\x1b[A"));
        assert_eq!(sent("ctrl-right").as_deref(), Some("\x1b[1;5C"));
        assert_eq!(sent("shift-tab").as_deref(), Some("\x1b[Z"));
        assert_eq!(sent("delete").as_deref(), Some("\x1b[3~"));
        assert_eq!(sent("f1").as_deref(), Some("\x1bOP"));
        assert_eq!(sent("f5").as_deref(), Some("\x1b[15~"));
        assert_eq!(sent("cmd-a"), None, "the desktop's own keys type nothing");
        // A full-screen program asks for the arrows another way.
        assert_eq!(typed(&key("up"), true).as_deref(), Some("\x1bOA"));
        assert_eq!(typed(&key("home"), true).as_deref(), Some("\x1bOH"));
    }

    #[test]
    fn a_screen_is_drawn_as_stretches_on_their_own_columns() {
        let mut parser = vt100::Parser::new(3, 20, 0);
        parser.process("ab \x1b[31mred\x1b[0m é!\r\n\x1b[7mx\x1b[0m".as_bytes());
        let runs = runs(parser.screen());
        let read: Vec<(u16, u16, &str, u32, Option<u32>)> = runs.iter().map(|run| (run.row, run.col, run.text.as_str(), run.look.ink, run.look.ground)).collect();
        assert_eq!(read, [
            (0, 0, "ab ", INK, None),
            (0, 3, "red", ANSI[1], None),
            // After a character from outside ASCII the next stretch starts on its own column.
            (0, 6, " é", INK, None),
            (0, 8, "!", INK, None),
            (1, 0, "x", PAGE, Some(INK)),
        ]);
        assert_eq!((numbered(196), numbered(244), numbered(16)), (0xFF0000, 0x808080, 0x000000));
    }

    #[test]
    fn a_new_size_lays_out_again_what_was_printed() {
        let rows = |parser: &vt100::Parser<Asked>| parser.screen().rows(0, parser.screen().size().1).map(|row| row.trim_end().to_string()).filter(|row| !row.is_empty()).collect::<Vec<_>>();
        let mut heard = Heard::new((5, 20), KEPT);
        // A line longer than the screen wraps; a short one stays as it is.
        heard.hear(format!("{}\r\n{}\r\n$ ", "a".repeat(30), "b".repeat(15)).as_bytes());
        assert_eq!(rows(&heard.parser), ["a".repeat(20), "a".repeat(10), "b".repeat(15), "$".into()]);
        // Made narrower in place, `vt100` keeps what fits and loses the rest for good.
        heard.parser.screen_mut().set_size(5, 10);
        heard.parser.screen_mut().set_size(5, 40);
        assert_eq!(rows(&heard.parser), ["a".repeat(10), "a".repeat(10), "b".repeat(10), "$".into()]);
        // Read again, the wrapped line is one at the wider size, and nothing is lost.
        let wide = again(&heard.copy(), (5, 40), &heard.modes());
        assert_eq!(rows(&wide), ["a".repeat(30), "b".repeat(15), "$".into()]);
        assert_eq!(wide.screen().cursor_position(), (2, 2));
        // What came after a count is what was heard since.
        let count = heard.count;
        heard.hear(b"ls\r\n");
        assert_eq!(since(&heard, count), b"ls\r\n");
        // A question asked before is not answered a second time.
        heard.hear(b"\x1b[6n");
        assert!(again(&heard.copy(), (5, 40), &heard.modes()).callbacks().answers.is_empty());
    }

    fn since(heard: &Heard, count: u64) -> Vec<u8> {
        let (front, back) = heard.since(count);
        [front, back].concat()
    }

    #[test]
    fn what_is_kept_to_lay_out_again_is_bounded_and_starts_on_a_line() {
        let mut heard = Heard::new((4, 20), 0);
        let line = format!("{}\r\n", "x".repeat(99));
        for _ in 0..(HEARD / 100 + 500) {
            heard.hear(line.as_bytes());
        }
        assert!(heard.bytes.len() <= HEARD && heard.bytes.len() > HEARD - 101, "{}", heard.bytes.len());
        // The ring never grew past what it keeps.
        assert!(heard.bytes.capacity() <= HEARD, "{}", heard.bytes.capacity());
        assert!(heard.copy().starts_with(line.as_bytes()));
        assert_eq!(since(&heard, heard.count - 202), line.repeat(2).as_bytes());
        // More than is kept came since: all that is kept.
        assert_eq!(since(&heard, 0).len(), heard.bytes.len());
        // A line longer than all that is kept leaves its end.
        heard.hear(&vec![b'y'; HEARD + 10]);
        assert_eq!((heard.bytes.len(), heard.bytes.front()), (HEARD, Some(&b'y')));
    }

    #[test]
    fn a_new_size_keeps_the_modes_set_before_what_is_kept() {
        let rows = |parser: &vt100::Parser<Asked>| parser.screen().rows(0, parser.screen().size().1).map(|row| row.trim_end().to_string()).filter(|row| !row.is_empty()).collect::<Vec<_>>();
        let mut heard = Heard::new((5, 20), KEPT);
        // A pager takes the whole screen and the keypad, then prints more than is kept.
        heard.hear(b"$ less log\r\n\x1b[?1049h\x1b[?1h\x1b=\x1b[?2004h\x1b[?25l");
        let screenful = "line\r\n".repeat(HEARD / 6 + 10);
        heard.hear(screenful.as_bytes());
        heard.hear(b"\x1b[Hlast");
        assert!(!heard.copy().windows(8).any(|seq| seq == b"\x1b[?1049h"), "what set it is no longer kept");
        let wide = again(&heard.copy(), (5, 40), &heard.modes());
        let screen = wide.screen();
        assert!(screen.alternate_screen() && screen.application_cursor() && screen.application_keypad() && screen.bracketed_paste() && screen.hide_cursor());
        assert_eq!(rows(&wide)[0], "last");
        // What is kept that leaves the whole screen leaves it: the modes are set before it.
        heard.hear(b"\x1b[?1049l\x1b[?1l\x1b[?25h$ ");
        let back = again(&heard.copy(), (5, 40), &heard.modes());
        assert!(!back.screen().alternate_screen() && !back.screen().application_cursor() && !back.screen().hide_cursor());
        // A program started within what is kept is laid out as it was: the lines before it under it.
        let mut fresh = Heard::new((5, 20), KEPT);
        fresh.hear(b"$ ls\r\na b\r\n$ vim\x1b[?1049h\x1b[Hfile");
        let laid = again(&fresh.copy(), (5, 40), &fresh.modes());
        assert_eq!(rows(&laid), ["file"]);
        let mut left = laid;
        left.process(b"\x1b[?1049l");
        assert_eq!(rows(&left), ["$ ls", "a b", "$ vim"]);
    }

    #[test]
    fn what_a_shell_asks_the_terminal_is_answered() {
        let mut parser = screen((5, 20), 0);
        parser.process(b"ab\r\nc\x1b[c\x1b[6n\x1b]11;?\x1b\\\x1b[>0q\x1b[5n\x1b[?2004h");
        assert_eq!(parser.callbacks().answers, "\x1b[?62;22c\x1b[2;2R\x1b]11;rgb:0f0f/0f0f/0f0f\x1b\\\x1bP>|Relay\x1b\\\x1b[0n");
    }
}
