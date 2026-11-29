//! Leaf perf harness (desktop, headless): drives the real `App` on the real clock against a
//! leaf-server, renders every frame into an offscreen texture and waits for the GPU, and prints
//! one JSON line per run. Not a shot: no fake 60 Hz clock, no sleeps between frames except the
//! frame pacing asked for.
//!
//! cargo run --release --example perf -- JOURNEY [--server URL] [--data DIR] [--id N] [--size WxH]
//!
//! Journeys: cold (App::new → first Home frame with the library → Home settled; `--data` kept =
//! warm disk cache), home-scroll, space-tabs, series, reader (`--id`, `--chapter`, `--speed`
//! px/s, `--secs`), search (`--query`), idle (`--secs`: frames the app asks for at rest).
//! Frame split: app (App::frame), up (glyph+picture uploads), enc (render encode+submit), gpu
//! (until the GPU is done). Times in µs.

use std::path::PathBuf;
use std::sync::Arc;
use std::time::Instant;

use leaf::app::{App, Host, Next, Route};
use leaf::clock::now_ns;
use leaf::gfx::Gfx;
use leaf::images::CoverOf;
use leaf::net::Server;
use leaf::ui::{Phase, Touch};

struct H(PathBuf);
impl Host for H {
    fn data_dir(&self) -> PathBuf {
        self.0.clone()
    }
    fn log(&self, t: &str) {
        if std::env::var_os("PERF_LOG").is_some() {
            eprintln!("leaf: {t}");
        }
    }
}

fn arg(a: &[String], n: &str) -> Option<String> {
    a.iter().position(|x| x == n).and_then(|i| a.get(i + 1)).cloned()
}

fn epoch_ns() -> u128 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos()
}

fn rss_kb(key: &str) -> u64 {
    std::fs::read_to_string("/proc/self/status")
        .ok()
        .and_then(|s| s.lines().find(|l| l.starts_with(key)).and_then(|l| l.split_whitespace().nth(1)?.parse().ok()))
        .unwrap_or(0)
}

fn cpu_us() -> u64 {
    let mut r: libc::rusage = unsafe { std::mem::zeroed() };
    unsafe { libc::getrusage(libc::RUSAGE_SELF, &mut r) };
    (r.ru_utime.tv_sec as u64 * 1_000_000 + r.ru_utime.tv_usec as u64) + (r.ru_stime.tv_sec as u64 * 1_000_000 + r.ru_stime.tv_usec as u64)
}

#[derive(Default, Clone, Copy)]
struct F {
    app: u32,
    up: u32,
    enc: u32,
    gpu: u32,
    up_bytes: u32,
    insts: u32,
}

struct Rig {
    app: App,
    gfx: Gfx,
    view: wgpu::TextureView,
    frames: Vec<F>,
    uploaded: u64,
}

impl Rig {
    fn frame(&mut self) -> Next {
        let t0 = Instant::now();
        let next = self.app.frame(now_ns());
        let t1 = Instant::now();
        let bytes: usize = self.app.canvas.image_uploads.iter().map(|u| u.pixels.len()).sum();
        self.gfx.upload_glyphs(&mut self.app.canvas.uploads);
        self.gfx.upload_images(&mut self.app.canvas.image_uploads);
        let t2 = Instant::now();
        let (g, clear) = (self.app.canvas.globals, self.app.clear_colour());
        let (i, b) = (std::mem::take(&mut self.app.canvas.insts), std::mem::take(&mut self.app.canvas.batches));
        self.gfx.render(&self.view, &g, clear, &i, &b);
        let n = i.len();
        self.app.canvas.insts = i;
        self.app.canvas.batches = b;
        let t3 = Instant::now();
        let _ = self.gfx.device.poll(wgpu::PollType::wait_indefinitely());
        let t4 = Instant::now();
        self.uploaded += bytes as u64;
        let us = |a: Instant, b: Instant| (b - a).as_micros() as u32;
        self.frames.push(F { app: us(t0, t1), up: us(t1, t2), enc: us(t2, t3), gpu: us(t3, t4), up_bytes: bytes as u32, insts: n as u32 });
        next
    }

    fn busy(&mut self) -> bool {
        let a = &mut self.app;
        a.jobs.running() > 0 || a.images.pending() || a.canvas.take_late_pictures()
    }

    /// Frames at `hz` until quiet for 4 frames or `secs` pass; returns ms taken.
    fn settle(&mut self, secs: f32, hz: f32) -> f64 {
        let t = Instant::now();
        let mut quiet = 0;
        while t.elapsed().as_secs_f32() < secs {
            let f0 = Instant::now();
            self.frame();
            quiet = if self.busy() { 0 } else { quiet + 1 };
            if quiet >= 4 {
                break;
            }
            pace(f0, hz);
        }
        t.elapsed().as_secs_f64() * 1e3
    }

    /// A finger dragged from y0 to y1 (pixels) over `ms`, one move per frame at `hz`.
    fn drag(&mut self, x: f32, y0: f32, y1: f32, ms: f32, hz: f32, id: u64) {
        let steps = ((ms / 1000.0) * hz).max(2.0) as usize;
        self.app.touch(Touch { id, phase: Phase::Down, x, y: y0, t_ns: now_ns() });
        for s in 1..=steps {
            let f0 = Instant::now();
            let y = y0 + (y1 - y0) * s as f32 / steps as f32;
            self.app.touch(Touch { id, phase: Phase::Move, x, y, t_ns: now_ns() });
            self.frame();
            pace(f0, hz);
        }
        self.app.touch(Touch { id, phase: Phase::Up, x, y: y1, t_ns: now_ns() });
    }

    /// Frames at `hz` for `ms` (a fling running out).
    fn run(&mut self, ms: f32, hz: f32) {
        let t = Instant::now();
        while t.elapsed().as_secs_f32() * 1e3 < ms {
            let f0 = Instant::now();
            self.frame();
            pace(f0, hz);
        }
    }
}

fn pace(f0: Instant, hz: f32) {
    let budget = std::time::Duration::from_secs_f32(1.0 / hz);
    if let Some(left) = budget.checked_sub(f0.elapsed()) {
        std::thread::sleep(left);
    }
}

fn pct(v: &mut [u32], q: f64) -> u32 {
    if v.is_empty() {
        return 0;
    }
    v.sort_unstable();
    v[((v.len() - 1) as f64 * q).round() as usize]
}

fn summary(fr: &[F]) -> String {
    let mut tot: Vec<u32> = fr.iter().map(|f| f.app + f.up + f.enc + f.gpu).collect();
    let mut cpu: Vec<u32> = fr.iter().map(|f| f.app + f.up + f.enc).collect();
    let mut app: Vec<u32> = fr.iter().map(|f| f.app).collect();
    let mut up: Vec<u32> = fr.iter().map(|f| f.up).collect();
    let mut gpu: Vec<u32> = fr.iter().map(|f| f.gpu).collect();
    let over8 = tot.iter().filter(|&&t| t > 8_333).count();
    let over16 = tot.iter().filter(|&&t| t > 16_667).count();
    let bytes: u64 = fr.iter().map(|f| f.up_bytes as u64).sum();
    let insts = fr.iter().map(|f| f.insts).max().unwrap_or(0);
    format!(
        "\"frames\":{},\"total_p50\":{},\"total_p95\":{},\"total_p99\":{},\"total_max\":{},\"cpu_p50\":{},\"cpu_p95\":{},\"app_p50\":{},\"app_p95\":{},\"app_max\":{},\"up_p95\":{},\"up_max\":{},\"gpu_p50\":{},\"gpu_p95\":{},\"over_8ms\":{},\"over_16ms\":{},\"upload_mb\":{:.2},\"max_insts\":{}",
        fr.len(),
        pct(&mut tot, 0.5),
        pct(&mut tot, 0.95),
        pct(&mut tot, 0.99),
        pct(&mut tot, 1.0),
        pct(&mut cpu, 0.5),
        pct(&mut cpu, 0.95),
        pct(&mut app, 0.5),
        pct(&mut app, 0.95),
        pct(&mut app, 1.0),
        pct(&mut up, 0.95),
        pct(&mut up, 1.0),
        pct(&mut gpu, 0.5),
        pct(&mut gpu, 0.95),
        over8,
        over16,
        bytes as f64 / 1e6,
        insts
    )
}

/// `perf fonts`: what Canvas::new costs with every face, and with the book faces (Literata)
/// stood in for by a small UI face (a stand-in for loading them only when a book opens).
fn fonts() {
    let f = leaf::app::FONTS;
    let ui_only = [f[0], f[1], f[2], f[3], f[0], f[0], f[0]];
    let time = |faces: [&'static [u8]; leaf::draw::FACES]| {
        let mut v: Vec<f64> = (0..30)
            .map(|_| {
                let t = Instant::now();
                let c = leaf::draw::Canvas::new(faces);
                std::hint::black_box(&c);
                t.elapsed().as_secs_f64() * 1e3
            })
            .collect();
        v.sort_by(|a, b| a.partial_cmp(b).unwrap());
        (v[v.len() / 2], v[(v.len() - 1) * 95 / 100])
    };
    let (a50, a95) = time(f);
    let (b50, b95) = time(ui_only);
    // The first line set in a book's face: what a book's first page pays once faces are parsed
    // lazily (nothing more when they were all parsed at start).
    let mut c = leaf::draw::Canvas::new(f);
    c.begin(1080.0, 2340.0, 0.0, 0.0);
    let t = Instant::now();
    std::hint::black_box(c.measure("Chapter One", leaf::draw::Text::new(18.0, leaf::draw::Rgba::WHITE).face(leaf::draw::Weight::Serif)));
    let serif_ms = t.elapsed().as_secs_f64() * 1e3;
    let t = Instant::now();
    let app = App::new(Arc::new(H(std::env::temp_dir().join(format!("leaf-perf-fonts-{}", std::process::id())))), now_ns());
    let app_ms = t.elapsed().as_secs_f64() * 1e3;
    drop(app);
    println!("{{\"journey\":\"fonts\",\"canvas_all_faces_p50_ms\":{a50:.2},\"canvas_all_faces_p95_ms\":{a95:.2},\"canvas_ui_faces_p50_ms\":{b50:.2},\"canvas_ui_faces_p95_ms\":{b95:.2},\"app_new_ms\":{app_ms:.2},\"first_serif_text_ms\":{serif_ms:.2}}}");
}

fn main() {
    let start_epoch = epoch_ns();
    let a: Vec<String> = std::env::args().collect();
    if a.get(1).map(String::as_str) == Some("fonts") {
        return fonts();
    }
    let journey = a.get(1).cloned().unwrap_or_else(|| "cold".into());
    let (w, h) = arg(&a, "--size").and_then(|s| s.split_once('x').and_then(|(x, y)| Some((x.parse().ok()?, y.parse().ok()?)))).unwrap_or((720u32, 1600u32));
    let hz: f32 = arg(&a, "--hz").and_then(|v| v.parse().ok()).unwrap_or(120.0);
    let kept = arg(&a, "--data").map(PathBuf::from);
    let dir = kept.clone().unwrap_or_else(|| std::env::current_dir().unwrap().join(format!(".perf-data-{}", std::process::id())));
    let id: i64 = arg(&a, "--id").and_then(|v| v.parse().ok()).unwrap_or(2);
    let base = arg(&a, "--server").unwrap_or_else(|| "http://127.0.0.1:4580".into());

    let t_gfx = Instant::now();
    let gfx = Gfx::headless().expect("gpu");
    let gfx_ms = t_gfx.elapsed().as_secs_f64() * 1e3;
    let tex = gfx.device.create_texture(&wgpu::TextureDescriptor {
        label: Some("perf"),
        size: wgpu::Extent3d { width: w, height: h, depth_or_array_layers: 1 },
        mip_level_count: 1,
        sample_count: 1,
        dimension: wgpu::TextureDimension::D2,
        format: gfx.format,
        usage: wgpu::TextureUsages::RENDER_ATTACHMENT,
        view_formats: &[],
    });
    let view = tex.create_view(&wgpu::TextureViewDescriptor::default());
    let t_app = Instant::now();
    let mut app = App::new(Arc::new(H(dir.clone())), now_ns());
    let app_new_ms = t_app.elapsed().as_secs_f64() * 1e3;
    app.canvas.set_images_size(gfx.images_size());
    app.resize(w as f32, h as f32, w as f32 * 0.085, w as f32 * 0.04);
    let server = Server { base: leaf::logic::normalize_server(&base).expect("server"), token: arg(&a, "--token"), alt: None };
    app.set_server(server);
    app.reset_to(Route::Home);
    let mut rig = Rig { app, gfx, view, frames: Vec::new(), uploaded: 0 };
    let cpu0 = cpu_us();
    let wall0 = Instant::now();
    let out = match journey.as_str() {
        "cold" => {
            // First frame drawn, first frame with the library, Home settled.
            let t = Instant::now();
            let mut first = None;
            let mut lib = None;
            let mut settled = None;
            let (mut fits, mut hero_up) = (None, None);
            let mut quiet = 0;
            while t.elapsed().as_secs_f32() < 30.0 {
                let f0 = Instant::now();
                rig.frame();
                let ms = t.elapsed().as_secs_f64() * 1e3;
                first.get_or_insert(ms);
                if lib.is_none() && rig.app.library.data.as_ref().is_some_and(|l| !l.is_empty()) {
                    lib = Some(ms);
                }
                // The spotlight's choice is final once a cover is known to fill it sharp; its
                // picture is up once a spotlight picture is in the atlas.
                let ids: Vec<i64> = rig.app.library.data.as_ref().map(|l| l.iter().map(|s| s.id).collect()).unwrap_or_default();
                if fits.is_none() && ids.iter().any(|&i| rig.app.images.hero_fits(CoverOf::Series(i)) == Some(true)) {
                    fits = Some(ms);
                }
                if hero_up.is_none() && ids.iter().any(|&i| rig.app.canvas.has_image(&CoverOf::Series(i).hero_key())) {
                    hero_up = Some(ms);
                }
                quiet = if rig.busy() { 0 } else { quiet + 1 };
                if quiet >= 4 && lib.is_some() {
                    settled = Some(ms);
                    break;
                }
                pace(f0, hz);
            }
            let since_exec = (epoch_ns() - start_epoch) as f64 / 1e6;
            format!(
                "\"gfx_init_ms\":{gfx_ms:.1},\"app_new_ms\":{app_new_ms:.1},\"first_frame_ms\":{:.1},\"library_frame_ms\":{:.1},\"settled_ms\":{:.1},\"main_to_settled_ms\":{since_exec:.1},\"start_epoch_ns\":{start_epoch},\"spot_fits_known_ms\":{:.1},\"spot_picture_ms\":{:.1}",
                first.unwrap_or(-1.0),
                lib.unwrap_or(-1.0),
                settled.unwrap_or(-1.0),
                fits.unwrap_or(-1.0),
                hero_up.unwrap_or(-1.0)
            )
        }
        "home-scroll" => {
            rig.settle(30.0, hz);
            rig.frames.clear();
            let x = w as f32 * 0.5;
            for i in 0..5 {
                rig.drag(x, h as f32 * 0.8, h as f32 * 0.2, 250.0, hz, 10 + i * 2);
                rig.run(600.0, hz);
                rig.drag(x, h as f32 * 0.2, h as f32 * 0.8, 250.0, hz, 11 + i * 2);
                rig.run(600.0, hz);
            }
            String::new()
        }
        // Down a long list in 6 quick drags (each lets a fling run out), then back up.
        "list-scroll" => {
            let page = arg(&a, "--page").unwrap_or_else(|| "home".into());
            if page != "home" {
                rig.app.st.space.tab = if page == "following" { leaf::space::FOLLOWING } else { leaf::space::UPDATES };
                rig.app.reset_to(Route::Space);
            }
            let open_ms = rig.settle(30.0, hz);
            let x = w as f32 * 0.5;
            // `--passes N`: the same scroll N times in one process; only the last is measured
            // (a list scrolled again while the app stays open, as on a phone).
            let passes: u64 = arg(&a, "--passes").and_then(|v| v.parse().ok()).unwrap_or(1).max(1);
            let mut c0 = 0;
            let mut up0 = 0;
            for pass in 0..passes {
                rig.frames.clear();
                (c0, up0) = (cpu_us(), rig.uploaded);
                for i in 0..6 {
                    rig.drag(x, h as f32 * 0.85, h as f32 * 0.15, 120.0, hz, 10 + i + 100 * pass);
                    rig.run(400.0, hz);
                }
                for i in 0..6 {
                    rig.drag(x, h as f32 * 0.15, h as f32 * 0.85, 120.0, hz, 30 + i + 100 * pass);
                    rig.run(400.0, hz);
                }
            }
            rig.uploaded -= up0;
            let n = rig.app.library.data.as_ref().map(|l| l.len()).unwrap_or(0);
            format!("\"page\":\"{page}\",\"series\":{n},\"passes\":{passes},\"open_settle_ms\":{open_ms:.1},\"scroll_cpu_ms\":{:.1}", (cpu_us() - c0) as f64 / 1e3)
        }
        "space-tabs" => {
            rig.settle(30.0, hz);
            let mut times = Vec::new();
            for round in 0..3 {
                for tab in [leaf::space::UPDATES, leaf::space::RECENT, leaf::space::FOLLOWING, leaf::space::DOWNLOADS] {
                    rig.app.st.space.tab = tab;
                    if round == 0 && tab == leaf::space::UPDATES {
                        rig.app.reset_to(Route::Space);
                    }
                    let n0 = rig.frames.len();
                    let ms = rig.settle(10.0, hz);
                    let first = rig.frames.get(n0).map(|f| f.app + f.up + f.enc + f.gpu).unwrap_or(0);
                    times.push(format!("[{tab},{ms:.1},{first}]"));
                }
            }
            format!("\"tab_settle_ms_first_frame_us\":[{}]", times.join(","))
        }
        "series" => {
            rig.settle(30.0, hz);
            let mut times = Vec::new();
            for sid in [1i64, 2, 1, 2, 1, 2] {
                rig.app.push(Route::Series(sid));
                let t = Instant::now();
                let mut loaded = None;
                let mut quiet = 0;
                let n0 = rig.frames.len();
                while t.elapsed().as_secs_f32() < 15.0 {
                    let f0 = Instant::now();
                    rig.frame();
                    if loaded.is_none() && rig.app.series.get(&sid).and_then(|l| l.data.as_ref()).is_some() {
                        loaded = Some(t.elapsed().as_secs_f64() * 1e3);
                    }
                    quiet = if rig.busy() { 0 } else { quiet + 1 };
                    if quiet >= 4 && loaded.is_some() {
                        break;
                    }
                    pace(f0, hz);
                }
                let first = rig.frames.get(n0).map(|f| f.app + f.up + f.enc + f.gpu).unwrap_or(0);
                times.push(format!("[{sid},{:.1},{:.1},{first}]", loaded.unwrap_or(-1.0), t.elapsed().as_secs_f64() * 1e3));
                // Scroll its chapters once.
                rig.drag(w as f32 * 0.5, h as f32 * 0.85, h as f32 * 0.15, 200.0, hz, 50);
                rig.run(500.0, hz);
                rig.app.reset_to(Route::Home);
                rig.settle(5.0, hz);
            }
            format!("\"open_loaded_ms_settled_ms_first_frame_us\":[{}]", times.join(","))
        }
        "reader" => {
            rig.settle(30.0, hz);
            let t = Instant::now();
            rig.app.push(Route::Series(id));
            while rig.app.series.get(&id).and_then(|l| l.data.as_ref()).is_none() && t.elapsed().as_secs_f32() < 15.0 {
                rig.frame();
                std::thread::sleep(std::time::Duration::from_millis(5));
            }
            let d = rig.app.series.get(&id).and_then(|l| l.data.clone()).expect("series");
            let number: f64 = arg(&a, "--chapter").and_then(|v| v.parse().ok()).unwrap_or(1.0);
            let index = d.chapters.iter().position(|c| c.number == number).expect("chapter");
            rig.frames.clear();
            let t_open = Instant::now();
            rig.app.open_chapter(&d, index, 0);
            // First page on screen.
            let mut first_page = None;
            while t_open.elapsed().as_secs_f32() < 20.0 {
                let f0 = Instant::now();
                rig.frame();
                if let Some(r) = &rig.app.reader
                    && let Some(p) = r.place_now()
                    && rig.app.images.page(p.chapter, p.page).is_some()
                {
                    first_page = Some(t_open.elapsed().as_secs_f64() * 1e3);
                    break;
                }
                pace(f0, hz);
            }
            let open_frames = rig.frames.len();
            // Scroll the strip with a finger at `speed` px/s, one drag after another.
            let speed: f32 = arg(&a, "--speed").and_then(|v| v.parse().ok()).unwrap_or(2000.0);
            let secs: f32 = arg(&a, "--secs").and_then(|v| v.parse().ok()).unwrap_or(30.0);
            let t_s = Instant::now();
            let mut blank = 0u32;
            let mut seen = 0u32;
            let mut peak_rss = 0;
            let x = w as f32 * 0.5;
            let (top, bot) = (h as f32 * 0.25, h as f32 * 0.75);
            let mut fid = 100;
            while t_s.elapsed().as_secs_f32() < secs {
                let ms = (bot - top) / speed * 1000.0;
                let steps = ((ms / 1000.0) * hz).max(2.0) as usize;
                rig.app.touch(Touch { id: fid, phase: Phase::Down, x, y: bot, t_ns: now_ns() });
                for s in 1..=steps {
                    let f0 = Instant::now();
                    let y = bot + (top - bot) * s as f32 / steps as f32;
                    rig.app.touch(Touch { id: fid, phase: Phase::Move, x, y, t_ns: now_ns() });
                    rig.frame();
                    seen += 1;
                    if let Some(r) = &rig.app.reader
                        && let Some(p) = r.place_now()
                        && rig.app.images.page(p.chapter, p.page).is_none()
                        && !rig.app.images.skipped(p.chapter, p.page)
                    {
                        blank += 1;
                    }
                    pace(f0, hz);
                }
                // Lift and put the finger back without a fling: a hold of one frame.
                rig.app.touch(Touch { id: fid, phase: Phase::Up, x, y: top, t_ns: now_ns() + 200_000_000 });
                fid += 1;
                peak_rss = peak_rss.max(rss_kb("VmRSS:"));
            }
            let scroll_frames: Vec<F> = rig.frames[open_frames..].to_vec();
            let place = rig.app.reader.as_ref().and_then(|r| r.place_now()).map(|p| format!("[{},{}]", p.chapter, p.page)).unwrap_or_default();
            format!(
                "\"first_page_ms\":{:.1},\"scroll\":{{{}}},\"blank_frames\":{blank},\"scroll_frames_seen\":{seen},\"peak_rss_mb\":{:.0},\"place\":\"{place}\"",
                first_page.unwrap_or(-1.0),
                summary(&scroll_frames),
                peak_rss as f64 / 1024.0
            )
        }
        "search" => {
            rig.settle(30.0, hz);
            rig.app.reset_to(Route::Search);
            rig.frame();
            rig.app.focus.id = Some("search");
            rig.frames.clear();
            let q = arg(&a, "--query").unwrap_or_else(|| "junk king".into());
            for ch in q.chars() {
                rig.app.type_text(&ch.to_string());
                rig.run(150.0, hz);
            }
            let t = Instant::now();
            rig.settle(20.0, hz);
            format!("\"after_typing_settle_ms\":{:.1}", t.elapsed().as_secs_f64() * 1e3)
        }
        "idle" => {
            rig.settle(30.0, hz);
            rig.frames.clear();
            let secs: f32 = arg(&a, "--secs").and_then(|v| v.parse().ok()).unwrap_or(30.0);
            let c0 = cpu_us();
            let t = Instant::now();
            let mut wakeups = 0u32;
            // The desktop loop's rule: Now → next frame at once (paced to hz), At(t) → sleep till t,
            // OnInput → sleep (no input comes, so till the end; a wake from a worker is not seen here).
            while t.elapsed().as_secs_f32() < secs {
                let f0 = Instant::now();
                let next = rig.frame();
                wakeups += 1;
                match next {
                    Next::Now => pace(f0, hz),
                    Next::At(at) => {
                        let now = now_ns();
                        let wait = at.saturating_sub(now).min(((secs - t.elapsed().as_secs_f32()).max(0.0) * 1e9) as u64);
                        std::thread::sleep(std::time::Duration::from_nanos(wait).max(std::time::Duration::from_secs_f32(1.0 / hz)));
                    }
                    Next::OnInput => std::thread::sleep(std::time::Duration::from_millis(100)),
                }
            }
            let cpu = cpu_us() - c0;
            format!("\"frames_drawn\":{wakeups},\"secs\":{secs},\"process_cpu_ms\":{:.1}", cpu as f64 / 1e3)
        }
        other => panic!("unknown journey {other}"),
    };
    let cpu = cpu_us() - cpu0;
    let wall = wall0.elapsed().as_secs_f64() * 1e3;
    let fr = summary(&rig.frames);
    println!(
        "{{\"journey\":\"{journey}\",\"size\":\"{w}x{h}\",\"hz\":{hz},{}{}\"wall_ms\":{wall:.1},\"cpu_ms\":{:.1},\"vmhwm_mb\":{:.0},\"vmrss_mb\":{:.0},\"uploaded_mb\":{:.1},{fr}}}",
        out,
        if out.is_empty() { "" } else { "," },
        cpu as f64 / 1e3,
        rss_kb("VmHWM:") as f64 / 1024.0,
        rss_kb("VmRSS:") as f64 / 1024.0,
        rig.uploaded as f64 / 1e6
    );
    if kept.is_none() {
        let _ = std::fs::remove_dir_all(&dir);
    }
}
