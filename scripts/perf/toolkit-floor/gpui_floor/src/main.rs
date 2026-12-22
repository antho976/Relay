//! The least a GPUI chat window costs at rest, the twin of `gtk_floor.c`: a header, 200 wrapped
//! paragraphs in a scrolled column, and a field. `gpui_floor canvas N` instead draws N nodes as a
//! design canvas does (cards, words, outline icons), moved a little every frame, and prints frames a
//! second and the time spent building one. `gpui_floor term` draws a 200 by 50 terminal screen whose every
//! cell changes every frame, ten colours a row. Opens a window, so only ever inside a private virtual
//! compositor (`toolkit-floor.py`).
use gpui::{
    App, Bounds, BorderStyle, Context, PathBuilder, Pixels, SharedString, TextAlign, TextRun, Window, WindowBounds,
    WindowOptions, canvas, div, font, point, prelude::*, px, quad, rgb, size,
};
use gpui_platform::application;
use std::time::{Duration, Instant};

struct Chat;

impl Render for Chat {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        div().size_full().flex().flex_col().bg(rgb(0x0F0F0F)).text_color(rgb(0xEDEDED)).text_size(px(14.))
            .child(div().h(px(40.)).px_3().flex().items_center().child("toolkit floor"))
            .child(
                div().id("messages").flex_1().overflow_y_scroll().px_4().children((0..200).map(|i| {
                    div().w_full().mb_3().child(format!(
                        "{}. The adapter is in and its tests pass. One step needs you before I go on: \
                         the rules file every agent reads is outside the worktree.", i + 1))
                })),
            )
            .child(div().m_2().p_2().rounded(px(8.)).bg(rgb(0x1C1C1C)).text_color(rgb(0x858585)).child("Describe a task or ask a question"))
    }
}

struct Canvas {
    /// 0 is the terminal screen.
    nodes: usize,
    frame: u64,
    since: Instant,
    frames: u32,
    spent: Duration,
}

impl Render for Canvas {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        window.request_animation_frame();
        self.frame += 1;
        self.frames += 1;
        if self.since.elapsed() >= Duration::from_secs(2) {
            let s = self.since.elapsed().as_secs_f64();
            let what = if self.nodes == 0 { "terminal".to_string() } else { format!("{} nodes", self.nodes) };
            println!("{what}  {:.1} frames/s  {:.2} ms to paint one", self.frames as f64 / s,
                self.spent.as_secs_f64() * 1000. / self.frames as f64);
            (self.since, self.frames, self.spent) = (Instant::now(), 0, Duration::ZERO);
        }
        let frame = self.frame as usize;
        let (nodes, shift, me) = (self.nodes, (self.frame % 200) as f32 * 0.25, cx.entity());
        div().size_full().bg(rgb(0x1E1D1B)).child(
            canvas(|_, _, _| {}, move |_, _, window, cx| {
                let t = Instant::now();
                // A third each, as design 55 has them: a card, a line of words, an outline icon.
                if nodes == 0 {
                    for row in 0..50 {
                        let line: String = (0..200).map(|c| (33 + (frame * 7 + row * 31 + c * 13) % 94) as u8 as char).collect();
                        let runs: Vec<TextRun> = (0..10).map(|r| TextRun {
                            len: 20, font: font("Geist Mono"), color: rgb(0x8090A0 + ((row + r) as u32 % 10) * 0x0A0500).into(),
                            background_color: (r == row % 10).then(|| rgb(0x24382C).into()), underline: None, strikethrough: None,
                        }).collect();
                        let shaped = window.text_system().shape_line(line.into(), px(9.), &runs, Some(px(5.4)));
                        let at = point(px(8.), px(8. + row as f32 * 15.));
                        let _ = shaped.paint_background(at, px(15.), TextAlign::Left, None, window, cx);
                        let _ = shaped.paint(at, px(15.), TextAlign::Left, None, window, cx);
                    }
                }
                for i in 0..nodes / 3 {
                    let x = px((i % 40) as f32 * 27. + shift);
                    let y = px((i / 40) as f32 * 24. % 780.);
                    window.paint_quad(quad(Bounds::new(point(x, y), size(px(25.), px(22.))), px(5.), rgb(0x171717), px(1.), rgb(0x3A3A3A), BorderStyle::Solid));
                    let words: SharedString = format!("node {i}").into();
                    let run = TextRun { len: words.len(), font: font("Geist"), color: rgb(0xEDEDED).into(), background_color: None, underline: None, strikethrough: None };
                    let line = window.text_system().shape_line(words, px(6.), &[run], None);
                    let _ = line.paint(point(x + px(2.), y + px(2.)), px(8.), TextAlign::Left, None, window, cx);
                    let mut b = PathBuilder::stroke(px(1.));
                    b.move_to(point(x + px(4.), y + px(14.)));
                    b.line_to(point(x + px(8.), y + px(18.)));
                    b.line_to(point(x + px(14.), y + px(11.)));
                    b.curve_to(point(x + px(20.), y + px(18.)), point(x + px(19.), y + px(10.)));
                    if let Ok(path) = b.build() {
                        window.paint_path(path, rgb(0xD97757));
                    }
                }
                me.update(cx, |c, _| c.spent += t.elapsed());
            })
            .size_full(),
        )
    }
}

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let nodes: Option<usize> = match args.first().map(String::as_str) {
        Some("canvas") => Some(args.get(1).and_then(|n| n.parse().ok()).unwrap_or(3000)),
        Some("term") => Some(0),
        _ => None,
    };
    application().run(move |cx: &mut App| {
        let bounds: Bounds<Pixels> = Bounds::centered(None, size(px(1100.), px(800.)), cx);
        let options = WindowOptions { window_bounds: Some(WindowBounds::Windowed(bounds)), ..Default::default() };
        match nodes {
            Some(nodes) => cx.open_window(options, move |_, cx| cx.new(|_| Canvas { nodes, frame: 0, since: Instant::now(), frames: 0, spent: Duration::ZERO })).detach_and_log_err(cx),
            None => cx.open_window(options, |_, cx| cx.new(|_| Chat)).detach_and_log_err(cx),
        }
    });
}
