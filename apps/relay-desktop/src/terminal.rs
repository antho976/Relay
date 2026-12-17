//! Terminal: the chat's own shell, in the chat's folder. Nothing runs until the tab is first
//! shown. Then the engine starts the person's login shell beside the chat's session
//! (`session.create {provider: "shell", beside}`), and this draws what it prints
//! (`session.attach`) and types into it (`session.input`). A closed panel only stops listening:
//! the shell runs on in the engine, is found again when the tab is next shown, and is closed
//! with the chat. A terminal moves to a window of its own ([`Own`]) and back: the same shell,
//! and while it is there the panel only says so.
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{
    App, Bounds, Context, FocusHandle, Hsla, KeyBinding, KeyDownEvent, Keystroke, MouseButton, MouseDownEvent, MouseMoveEvent, Pixels, Point,
    ScrollEvent, ShapedLine, SharedString, Size, Task, TextRun, UnderlineStyle, Window, canvas, div, fill, outline, point, prelude::*, px, rgb, size,
};
use relay_bus::ops::chat::ChatView;
use serde_json::{Value, json};
use std::collections::HashMap;
use std::sync::{Arc, Mutex};

const CONTEXT: &str = "Terminal";
/// The letters' size and their line's height, as the person's text size has them.
fn size_now() -> Pixels { crate::theme::terminal().0 }
fn line_now() -> Pixels { crate::theme::terminal().1 }
const PAD: Pixels = px(10.);
/// Lines kept above the screen to scroll back to.
const KEPT: usize = 2000;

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
    screen: Arc<Mutex<vt100::Parser<Asked>>>,
    /// Rows and columns the shell was told.
    grid: Cell,
    /// Where the first cell is in the window, and a cell's size: what a click is read against.
    origin: Point<Pixels>,
    cell: Size<Pixels>,
    focus: FocusHandle,
    state: State,
    /// What the pointer selected, from where it went down to where it is.
    picked: Option<(Cell, Cell)>,
    picking: bool,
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

/// The chat's shell, what it prints from here on, and whether it was started just now.
type Started = (String, async_channel::Receiver<Vec<u8>>, bool);

/// Finds the chat's shell or starts one, and asks for what it prints. Off the window's thread.
fn start(link: &Link, chat: &str, project: i64, (rows, cols): Cell) -> Result<Started, Refused> {
    let listed = link.call("session.list", json!({"project_id": project}))?;
    let mut shell = None;
    for session in listed["sessions"].as_array().into_iter().flatten() {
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
    Ok((shell, frames, fresh))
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
            screen: Arc::new(Mutex::new(screen((24, 80), 0))), grid: (0, 0), origin: Point::default(), cell: size(px(7.5), line_now()),
            focus: cx.focus_handle(), state: State::Fresh, picked: None, picking: false, wheel: 0., out, feed: None,
        }
    }

    /// What takes the keyboard to it.
    pub fn handle(&self) -> FocusHandle {
        self.focus.clone()
    }

    /// The drawing says where the grid is and how many cells fit: the shell is told when that
    /// changed, and is started the first time.
    fn fit(&mut self, grid: Cell, origin: Point<Pixels>, cell: Size<Pixels>, cx: &mut Context<Self>) {
        (self.origin, self.cell) = (origin, cell);
        if grid != self.grid {
            self.grid = grid;
            self.picked = None;
            let mut parser = self.screen.lock().unwrap();
            // Made shorter, a terminal keeps the line the cursor is on: what no longer fits goes
            // up into the lines kept above, as a shell expects when it draws its prompt again.
            let ((rows, _), (row, col)) = (parser.screen().size(), parser.screen().cursor_position());
            if row >= grid.0 && !parser.screen().alternate_screen() {
                let up = row + 1 - grid.0;
                parser.process(format!("\x1b[{rows};1H{}\x1b[{};{}H", "\n".repeat(up as usize), row + 1 - up, col + 1).as_bytes());
            }
            parser.screen_mut().set_size(grid.0, grid.1);
            drop(parser);
            if let Some(shell) = &self.shell {
                let _ = self.out.try_send(("session.resize", json!({"session": shell, "cols": grid.1, "rows": grid.0})));
            }
        }
        if matches!(self.state, State::Fresh) {
            self.open(cx);
        }
    }

    fn open(&mut self, cx: &mut Context<Self>) {
        self.state = State::Opening;
        let (link, chat, project, grid) = (self.link.clone(), self.chat.clone(), self.project, self.grid);
        cx.spawn(async move |this, cx| {
            let opened = cx.background_spawn(async move { start(&link, &chat, project, grid) }).await;
            let _ = this.update(cx, |terminal, cx| {
                match opened {
                    Ok((shell, frames, fresh)) => terminal.read(shell, frames, fresh, cx),
                    Err(refused) => terminal.state = State::Refused(refused.words()),
                }
                cx.notify();
            });
        }).detach();
        cx.notify();
    }

    /// What the shell prints goes through the screen's parser off the window's thread; the
    /// window is told at most once for all that arrived since it last drew. What the shell asks
    /// the terminal is answered, except in what a shell found already running printed before
    /// now: that was answered then, and an answer now would be typed at its prompt.
    fn read(&mut self, shell: String, frames: async_channel::Receiver<Vec<u8>>, fresh: bool, cx: &mut Context<Self>) {
        *self.screen.lock().unwrap() = screen(self.grid, KEPT);
        let (screen, out, name) = (self.screen.clone(), self.out.clone(), shell.clone());
        let (tell, told) = async_channel::bounded::<()>(1);
        cx.background_spawn(async move {
            let mut live = fresh;
            while let Ok(bytes) = frames.recv().await {
                let answers = {
                    let mut parser = screen.lock().unwrap();
                    parser.process(&bytes);
                    std::mem::take(&mut parser.callbacks_mut().answers)
                };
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
    }

    /// A session changed: when it is this shell and it no longer runs, say so.
    pub fn told(&mut self, session: &Value, cx: &mut Context<Self>) {
        let ours = self.shell.as_deref().is_some_and(|shell| session["name"] == shell);
        if ours && !matches!(session["state"].as_str(), Some("running" | "idle" | "blocked")) {
            self.leave();
            self.state = State::Ended;
            cx.notify();
        }
    }

    /// Stops listening to the shell, which runs on.
    fn leave(&mut self) {
        if let Some(shell) = self.shell.take() {
            self.link.unstream(&shell);
            let _ = self.out.try_send(("session.detach", json!({"session": shell})));
        }
        self.feed = None;
    }

    /// Sends what was typed, and shows the screen's end again.
    fn send(&mut self, data: &str, paste: bool, cx: &mut Context<Self>) {
        let Some(shell) = &self.shell else { return };
        self.screen.lock().unwrap().screen_mut().set_scrollback(0);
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
                let keypad = self.screen.lock().unwrap().screen().application_cursor();
                match typed(stroke, keypad) {
                    Some(data) => self.send(&data, false, cx),
                    None => return,
                }
            }
        }
        cx.stop_propagation();
    }

    fn paste(&mut self, cx: &mut Context<Self>) {
        if let Some(text) = cx.read_from_clipboard().and_then(|item| item.text()).filter(|text| !text.is_empty()) {
            self.send(&text, true, cx);
        }
    }

    /// Moves the view `lines` towards what was printed earlier (or back, below zero).
    fn scroll(&mut self, lines: i64, cx: &mut Context<Self>) {
        let mut parser = self.screen.lock().unwrap();
        let at = parser.screen().scrollback() as i64 + lines;
        parser.screen_mut().set_scrollback(at.max(0) as usize);
        drop(parser);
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
            let parser = self.screen.lock().unwrap();
            (parser.screen().alternate_screen(), parser.screen().application_cursor())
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
        let text = self.screen.lock().unwrap().screen().contents_between(from.0, from.1, to.0, to.1 + 1);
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
                let parser = screen.lock().unwrap();
                let screen = parser.screen();
                let place = |row: u16, col: u16| origin + point(cell.width * f32::from(col), cell.height * f32::from(row));
                let mut drawn = Drawn::default();
                for run in runs(screen) {
                    if let Some(ground) = run.look.ground {
                        drawn.grounds.push((Bounds::new(place(run.row, run.col), size(cell.width * f32::from(run.cells), cell.height)), rgb(ground).into()));
                    }
                    if !run.text.trim_end().is_empty() || run.look.underline {
                        drawn.words.push((place(run.row, run.col), shape(&run.text, run.look, window)));
                    }
                }
                // What is selected, row by row, over the grounds and under the words.
                if let Some((from, to)) = span {
                    for row in from.0..=to.0.min(rows.saturating_sub(1)) {
                        let (first, last) = (if row == from.0 { from.1 } else { 0 }, if row == to.0 { to.1 } else { cols.saturating_sub(1) });
                        drawn.grounds.push((Bounds::new(place(row, first), size(cell.width * f32::from(last + 1 - first), cell.height)), rgb(PICKED).into()));
                    }
                }
                let (row, col) = screen.cursor_position();
                if !screen.hide_cursor() && screen.scrollback() == 0 && row < rows && col < cols {
                    let under = screen.cell(row, col).filter(|cell| here && cell.has_contents())
                        .map(|cell| shape(cell.contents(), Look { ink: PAGE, ground: None, bold: cell.bold(), italic: cell.italic(), underline: false }, window));
                    let wide = if screen.cell(row, col).is_some_and(|cell| cell.is_wide()) { 2. } else { 1. };
                    drawn.cursor = Some((Bounds::new(place(row, col), size(cell.width * wide, cell.height)), under.filter(|_| here)));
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
            .child(grid)
            .children(says.map(|says| div().absolute().top(PAD).left(PAD).right(PAD).text_size(px(12.5)).text_color(rgb(INK3)).child(says)))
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

    /// What a session became, for the terminals no panel holds: one of them may be its shell's.
    pub fn told(session: &Value, cx: &mut App) {
        let terminals: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for terminal in terminals {
            terminal.update(cx, |terminal, cx| terminal.told(session, cx));
        }
    }
}

/// A key drawn as its icon alone, which says what it does when the pointer rests on it.
pub fn corner(id: &'static str, glyph: &'static str, does: &'static str) -> gpui::Stateful<gpui::Div> {
    div().id(id).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
        .hover(|key| key.bg(rgb(HOVER))).child(icon(glyph, 16, INK3))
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
        gpui_component::window_border().child(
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
    fn what_a_shell_asks_the_terminal_is_answered() {
        let mut parser = screen((5, 20), 0);
        parser.process(b"ab\r\nc\x1b[c\x1b[6n\x1b]11;?\x1b\\\x1b[>0q\x1b[5n\x1b[?2004h");
        assert_eq!(parser.callbacks().answers, "\x1b[?62;22c\x1b[2;2R\x1b]11;rgb:0f0f/0f0f/0f0f\x1b\\\x1bP>|Relay\x1b\\\x1b[0n");
    }
}
