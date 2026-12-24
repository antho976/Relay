use super::*;
use relay_bus::design::Styles;
use relay_client::design::layout::{place, Measure};
use serde_json::{json, Value};
use std::time::Instant;

struct Page {
    scene: Scene,
    placed: Placed,
    fonts: Fonts,
}

fn page(nodes: Value) -> Page {
    let scene = Scene::new(serde_json::from_value(nodes).unwrap());
    page_of(scene)
}

fn page_of(scene: Scene) -> Page {
    let fonts = Fonts::new(&scene);
    let placed = place(&scene, "page-1", &fonts);
    Page { scene, placed, fonts }
}

fn draw(p: &Page, area: Rect, scale: f64) -> Drawn {
    let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area, scale, assets: Path::new("no-such-assets-dir"), poses: None, at_ms: None };
    let size = ((area.w * scale).round() as u32, (area.h * scale).round() as u32);
    picture(&shot, size).unwrap()
}

/// A pixel as straight (not premultiplied) RGBA.
fn px(d: &Drawn, x: u32, y: u32) -> [u8; 4] {
    let c = d.pixmap.pixel(x, y).unwrap().demultiply();
    [c.red(), c.green(), c.blue(), c.alpha()]
}

fn dark_in(d: &Drawn, r: Rect) -> usize {
    let mut count = 0;
    for y in r.y as u32..(r.bottom() as u32).min(d.pixmap.height()) {
        for x in r.x as u32..(r.right() as u32).min(d.pixmap.width()) {
            let [r, g, b, _] = px(d, x, y);
            if u32::from(r) + u32::from(g) + u32::from(b) < 300 {
                count += 1;
            }
        }
    }
    count
}

#[test]
fn a_filled_frame_is_its_colour_and_a_rounded_corner_shows_the_ground() {
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#102030"},
        {"id": "f", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 100, "h": 100, "fill": "#FF0000", "radius": 30},
    ]));
    let d = draw(&p, Rect::new(0., 0., 100., 100.), 1.);
    assert_eq!(px(&d, 50, 50), [255, 0, 0, 255]);
    assert_eq!(px(&d, 1, 1), [0x10, 0x20, 0x30, 255], "outside the corner is the page's ground");
    assert_eq!((d.pixmap.width(), d.pixmap.height()), (100, 100));
}

#[test]
fn a_frame_clips_what_it_holds_to_its_rounded_corners() {
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "f", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 100, "h": 100, "fill": "#FFFFFF", "radius": 40},
        {"id": "r", "kind": "rect", "parent": "f", "x": 0, "y": 0, "w": 100, "h": 100, "fill": "#0000FF"},
    ]));
    let d = draw(&p, Rect::new(0., 0., 100., 100.), 2.);
    assert_eq!(px(&d, 100, 100), [0, 0, 255, 255]);
    assert_eq!(px(&d, 2, 2), [255, 255, 255, 255]);
}

#[test]
fn words_are_dark_inside_their_box_and_measure_wider_and_taller_as_they_should() {
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "t", "kind": "text", "parent": "page-1", "x": 10, "y": 10, "text": "Sign in", "font_size": 24, "color": "#000000"},
    ]));
    let r = p.placed.rect("t").unwrap();
    assert!(r.w > 40. && r.h > 20., "{r:?}");
    let d = draw(&p, Rect::new(0., 0., 200., 60.), 1.);
    assert!(dark_in(&d, r) > 50, "words drawn in their box");
    assert_eq!(dark_in(&d, Rect::new(0., 45., 200., 15.)), 0, "nothing below it");
    let node = |text: &str| -> relay_bus::design::Node { serde_json::from_value(json!({"id": "n", "kind": "text", "text": text})).unwrap() };
    let (short, long) = (p.fonts.measure(&node("Hi"), None), p.fonts.measure(&node("Hello there, friend"), None));
    assert!(long.0 > short.0 * 3., "{short:?} {long:?}");
    assert_eq!(short.1, 16. * 1.3);
    let wrapped = p.fonts.measure(&node("Hello there, friend"), Some(60.));
    assert!(wrapped.1 > long.1 && wrapped.0 <= 61., "{wrapped:?}");
    assert_eq!(p.fonts.measure(&node(""), None), (2., 16. * 1.3));
    assert!(p.fonts.missing().is_empty());
}

/// Marks that stand high in their line leave its lower half clear, so the only thing dark
/// there is the "…" a cut text ends in.
#[test]
fn a_text_cut_at_its_last_line_ends_in_an_ellipsis() {
    let marks = "' ".repeat(40);
    let low = |max_lines: Value| {
        let p = page(json!([
            {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
            {"id": "t", "kind": "text", "parent": "page-1", "x": 10, "y": 10, "w": 120, "text": marks, "font_size": 24, "color": "#000000", "max_lines": max_lines},
        ]));
        let r = p.placed.rect("t").unwrap();
        let d = draw(&p, Rect::new(0., 0., 200., 200.), 1.);
        (r.h, dark_in(&d, Rect::new(r.x, r.y + 18., r.w + 10., 12.)))
    };
    let (whole, cut) = (low(Value::Null), low(json!(1)));
    assert!(whole.0 > cut.0 * 2., "it wraps when nothing cuts it: {whole:?} {cut:?}");
    assert_eq!(whole.1, 0, "nothing stands low in a line of marks");
    assert!(cut.1 > 3, "the dots stand low in the one line kept: {cut:?}");
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "t", "kind": "text", "parent": "page-1", "x": 10, "y": 10, "w": 120, "text": "' '", "font_size": 24, "color": "#000000", "max_lines": 1},
    ]));
    let d = draw(&p, Rect::new(0., 0., 200., 60.), 1.);
    assert_eq!(dark_in(&d, Rect::new(10., 28., 130., 12.)), 0, "words that fit are not cut");
}

/// The blank a cut text's last line was wrapped at is not drawn at its start.
#[test]
fn a_cut_texts_last_line_starts_where_the_others_do() {
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "t", "kind": "text", "parent": "page-1", "x": 10, "y": 10, "w": 100, "text": "HHHH HHHH HHHH", "font_size": 24, "line_height": 1.5, "color": "#000000", "max_lines": 2},
    ]));
    let d = draw(&p, Rect::new(0., 0., 200., 100.), 1.);
    let stem = |y: f64| dark_in(&d, Rect::new(10., y, 6., 36.));
    assert!(stem(10.) > 20, "the first line's first stem: {}", stem(10.));
    assert_eq!(stem(10.), stem(46.));
}

/// A mover is drawn where its pose puts it, with what it holds, in the looks the pose gives;
/// a line is drawn as far as its trim.
#[test]
fn a_mover_is_drawn_as_posed_at_the_time_pictured() {
    use relay_client::design::motion::Clocks;
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "card", "kind": "frame", "parent": "page-1", "x": 10, "y": 10, "w": 40, "h": 40, "fill": "#FFFFFF",
            "motion": {"ease": "linear", "keys": [{"at_ms": 0, "dx": 0}, {"at_ms": 1000, "dx": 100}]}},
        {"id": "dot", "kind": "rect", "parent": "card", "x": 10, "y": 10, "w": 20, "h": 20, "fill": "#000000"},
        {"id": "ghost", "kind": "rect", "parent": "page-1", "x": 10, "y": 100, "w": 20, "h": 20, "fill": "#000000",
            "motion": {"keys": [{"at_ms": 0, "opacity": 1, "scale": 1}, {"at_ms": 1000, "opacity": 0, "scale": 2}]}},
        {"id": "rule", "kind": "line", "parent": "page-1", "x": 10, "y": 160, "points": [[0, 0], [100, 0]], "stroke": "#000000", "stroke_width": 4,
            "motion": {"ease": "linear", "keys": [{"at_ms": 0, "trim": 0}, {"at_ms": 1000, "trim": 1}]}},
    ]));
    let clocks = Clocks::new(&p.scene, "page-1");
    let area = Rect::new(0., 0., 200., 200.);
    let at = |time: f64| {
        let mut poses = std::collections::HashMap::new();
        clocks.poses(&p.scene, time, &mut poses);
        let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area, scale: 1., assets: Path::new("no-such-assets-dir"), poses: Some(&poses), at_ms: None };
        picture(&shot, (200, 200)).unwrap()
    };
    let (rest, dot_at_rest, dot_moved) = (draw(&p, area, 1.), Rect::new(20., 20., 20., 20.), Rect::new(120., 20., 20., 20.));
    assert_eq!((dark_in(&rest, dot_at_rest), dark_in(&rest, dot_moved)), (400, 0), "at rest nothing is posed");
    let (start, half, end) = (at(0.), at(500.), at(1000.));
    assert_eq!((dark_in(&start, dot_at_rest), dark_in(&end, dot_at_rest), dark_in(&end, dot_moved)), (400, 0, 400), "the card carries its dot");
    assert_eq!(dark_in(&half, Rect::new(70., 20., 20., 20.)), 400, "halfway there at half its time");
    // The ghost: whole at the start, gone at the end, and grown about its middle on the way.
    let ghost = Rect::new(0., 90., 60., 60.);
    assert_eq!((dark_in(&start, ghost), dark_in(&end, ghost)), (400, 0));
    // The rule: nothing of it at the start, its left half at half its time, all of it at the end.
    let (left, right) = (Rect::new(10., 156., 45., 8.), Rect::new(65., 156., 45., 8.));
    assert_eq!((dark_in(&start, left), dark_in(&start, right)), (0, 0));
    assert!(dark_in(&half, left) > 150 && dark_in(&half, right) == 0, "{} {}", dark_in(&half, left), dark_in(&half, right));
    assert!(dark_in(&end, left) > 150 && dark_in(&end, right) > 150);
}

#[test]
fn a_named_colour_is_drawn() {
    let mut styles = Styles::default();
    styles.colors.insert("brand".into(), "#00FF00".into());
    let scene = Scene::new(serde_json::from_value(json!([
        {"id": "page-1", "kind": "page", "fill": "#000000"},
        {"id": "r", "kind": "rect", "parent": "page-1", "x": 0, "y": 0, "w": 50, "h": 50, "fill": "$brand"},
    ])).unwrap()).with_styles(styles);
    let d = draw(&page_of(scene), Rect::new(0., 0., 50., 50.), 1.);
    assert_eq!(px(&d, 25, 25), [0, 255, 0, 255]);
}

#[test]
fn an_icon_strokes_inside_its_box() {
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "i", "kind": "icon", "parent": "page-1", "x": 10, "y": 10, "w": 24, "h": 24, "icon": "check", "stroke": "#000000"},
    ]));
    let d = draw(&p, Rect::new(0., 0., 44., 44.), 2.);
    assert!(dark_in(&d, Rect::new(20., 20., 48., 48.)) > 20);
    assert_eq!(dark_in(&d, Rect::new(0., 0., 88., 16.)), 0);
}

#[test]
fn a_missing_picture_is_a_counted_placeholder_and_odd_input_does_not_panic() {
    let p = page(json!([
        {"id": "page-1", "kind": "page"},
        {"id": "a", "kind": "image", "parent": "page-1", "x": 0, "y": 0, "w": 40, "h": 40, "src": "gone.png"},
        {"id": "b", "kind": "image", "parent": "page-1", "x": 50, "y": 0, "w": 40, "h": 40, "src": "art.svg"},
        {"id": "z", "kind": "rect", "parent": "page-1", "x": 0, "y": 50, "w": 0, "h": 0},
        {"id": "e", "kind": "text", "parent": "page-1", "x": 0, "y": 60, "text": ""},
        {"id": "f", "kind": "text", "parent": "page-1", "x": 0, "y": 80, "text": "odd", "font": "No Such Face"},
    ]));
    assert_eq!(p.fonts.missing(), vec!["No Such Face".to_string()]);
    assert_eq!(draw(&p, Rect::new(0., 0., 100., 100.), 1.).placeholders, 2);
    assert_eq!(draw(&p, Rect::new(0., 0., 0., 0.), f64::NAN).pixmap.width(), 1);
    // A size gone wrong is refused, not asked of the memory (a terabyte, here).
    let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area: Rect::new(0., 0., 100., 100.), scale: 1., assets: Path::new(""), poses: None, at_ms: None };
    assert!(picture(&shot, (1 << 20, 1 << 18)).is_err());
}

fn login(ground: &str, ink: &str, field: &str) -> Value {
    json!([
        {"id": "page-1", "kind": "page", "fill": ground},
        {"id": "screen", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 390, "h": 844, "fill": ground, "radius": 36,
         "layout": "column", "padding": [64, 24, 24, 24], "gap": 14, "items": "stretch"},
        {"id": "lock", "kind": "icon", "parent": "screen", "w": 32, "h": 32, "icon": "lock", "stroke": ink},
        {"id": "title", "kind": "text", "parent": "screen", "text": "Welcome back", "font_size": 30, "font_weight": 700, "font": "Sora", "color": ink},
        {"id": "sub", "kind": "text", "parent": "screen", "text": "Sign in to keep your plans in step across your phone and desk.", "font_size": 15, "color": "#8A8A8A", "w_sizing": "fill"},
        {"id": "email", "kind": "frame", "parent": "screen", "h": 52, "radius": 12, "fill": field, "stroke": "#C8C8C8", "stroke_width": 1,
         "layout": "row", "padding": [0, 16, 0, 16], "items": "center"},
        {"id": "email-t", "kind": "text", "parent": "email", "text": "you@example.com", "color": "#9A9A9A"},
        {"id": "pass", "kind": "frame", "parent": "screen", "h": 52, "radius": 12, "fill": field, "stroke": "#C8C8C8", "stroke_width": 1,
         "layout": "row", "padding": [0, 16, 0, 16], "items": "center"},
        {"id": "pass-t", "kind": "text", "parent": "pass", "text": "Password", "color": "#9A9A9A"},
        {"id": "go", "kind": "frame", "parent": "screen", "h": 52, "radius": 12, "fill": ink, "layout": "row", "justify": "center", "items": "center"},
        {"id": "go-t", "kind": "text", "parent": "go", "text": "Sign in", "font_weight": 600, "color": ground, "align": "center"},
        {"id": "or", "kind": "frame", "parent": "screen", "h": 20, "fill": "#00000000", "layout": "row", "gap": 12, "items": "center"},
        {"id": "or-a", "kind": "rect", "parent": "or", "h": 1, "w_sizing": "fill", "fill": "#D0D0D0"},
        {"id": "or-t", "kind": "text", "parent": "or", "text": "or", "font_size": 13, "color": "#8A8A8A"},
        {"id": "or-b", "kind": "rect", "parent": "or", "h": 1, "w_sizing": "fill", "fill": "#D0D0D0"},
        {"id": "apple", "kind": "frame", "parent": "screen", "h": 48, "radius": 24, "fill": "#00000000", "stroke": ink, "stroke_width": 1.5, "layout": "row", "justify": "center", "items": "center"},
        {"id": "apple-t", "kind": "text", "parent": "apple", "text": "Continue with Apple", "font_weight": 500, "color": ink},
        {"id": "google", "kind": "frame", "parent": "screen", "h": 48, "radius": 24, "fill": "#00000000", "stroke": ink, "stroke_width": 1.5, "layout": "row", "justify": "center", "items": "center"},
        {"id": "google-t", "kind": "text", "parent": "google", "text": "Continue with Google", "font_weight": 500, "color": ink},
        {"id": "card", "kind": "frame", "parent": "screen", "h": 96, "radius": 16, "fill": field, "shadow": {"x": 0, "y": 6, "blur": 18, "color": "#00000040"},
         "layout": "row", "padding": [16, 16, 16, 16], "gap": 16, "items": "center"},
        {"id": "ring-bg", "kind": "ellipse", "parent": "card", "w": 56, "h": 56, "fill": "#E4E4E4", "arc": {"start": 0, "sweep": 360, "inner": 0.8}},
        {"id": "ring", "kind": "ellipse", "parent": "card", "w": 56, "h": 56, "fill": "#3B82F6", "arc": {"start": 0, "sweep": 250, "inner": 0.8, "cap": "round"}},
        {"id": "card-t", "kind": "text", "parent": "card", "text": "Profile 70% done", "font_size": 15, "font_weight": 600, "color": ink},
        {"id": "grad", "kind": "rect", "parent": "page-1", "x": 24, "y": 760, "w": 160, "h": 40, "radius": 8,
         "gradient": {"kind": "linear", "angle": 90, "stops": [{"at": 0, "color": "#FF5F6D"}, {"at": 0.5, "color": "#FFC371"}, {"at": 1, "color": "#47CF73"}]}},
        {"id": "turned", "kind": "rect", "parent": "page-1", "x": 230, "y": 760, "w": 40, "h": 40, "fill": "#8B5CF6", "rotation": 30, "radius": 6},
        {"id": "arrow", "kind": "line", "parent": "page-1", "x": 290, "y": 780, "w": 70, "h": 1, "points": [[0, 0], [70, 0]], "stroke": ink, "stroke_width": 2, "arrow_end": true},
    ])
}

#[test]
#[ignore]
fn a_login_screen_draws_as_it_should() {
    let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target/relay-draw-shots");
    std::fs::create_dir_all(&dir).unwrap();
    for (name, ground, ink, field) in [("login.png", "#FFFFFF", "#141414", "#FFFFFF"), ("login-dark.png", "#121212", "#F2F2F2", "#1E1E1E")] {
        let started = Instant::now();
        let p = page(login(ground, ink, field));
        let fonts_ms = started.elapsed().as_secs_f64() * 1000.;
        let mut png = Vec::new();
        for round in ["first", "warm"] {
            let t = Instant::now();
            let placed = place(&p.scene, "page-1", &p.fonts);
            let shot = Shot { scene: &p.scene, placed: &placed, fonts: &p.fonts, page: "page-1", area: Rect::new(0., 0., 390., 844.), scale: 2., assets: Path::new("."), poses: None, at_ms: None };
            png = picture(&shot, (780, 1688)).unwrap().png().unwrap();
            println!("{name}: {} nodes, fonts {fonts_ms:.1} ms, {round} layout+paint+png {:.1} ms (dev profile)", p.scene.len(), t.elapsed().as_secs_f64() * 1000.);
        }
        std::fs::write(dir.join(name), png).unwrap();
    }
}

#[test]
fn a_frames_model_is_drawn_under_what_it_holds_and_flat_with_its_sizes() {
    let nodes = |model: Value| json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, {"id": "m", "parent": "page-1", "kind": "frame", "x": 10, "y": 10, "w": 200, "h": 200, "fill": "#FFFFFF", "model": model},
        {"id": "tag", "parent": "m", "kind": "rect", "x": 0, "y": 0, "w": 20, "h": 20, "fill": "#00FF00"}]);
    let cube = json!([{"shape": "box", "size": [10, 10, 10], "color": "#FF0000"}]);
    let area = Rect::new(0., 0., 220., 220.);
    let p = page(nodes(json!({"parts": cube, "view": "front"})));
    for scale in [1., 2.] {
        let d = draw(&p, area, scale);
        let at = |x: f64, y: f64| px(&d, (x * scale) as u32, (y * scale) as u32);
        let middle = at(110., 110.);
        assert!(middle[0] > 200 && middle[1] < 40, "{middle:?}");
        assert_eq!((at(15., 15.), at(15., 200.)), ([0, 255, 0, 255], [255, 255, 255, 255]));
        // Its name and sizes are written under it.
        let words = (60..160).flat_map(|x| (190..208).map(move |y| (x, y))).filter(|(x, y)| at(f64::from(*x), f64::from(*y))[0] < 200).count();
        assert!(words > 20, "{words} pixels of words");
    }
    // A part of the page shows the same part of it, and a turned one is drawn turned.
    let part = draw(&p, Rect::new(60., 60., 80., 80.), 1.);
    assert!(px(&part, 50, 50)[0] > 200 && part.placeholders == 0);
    let mut turned = nodes(json!({"parts": cube, "view": "front"}));
    turned[1]["rotation"] = json!(45);
    let d = draw(&page(turned), area, 1.);
    assert!(px(&d, 110, 110)[1] < 40 && px(&d, 45, 45)[1] > 200);
    assert_eq!(draw(&page(nodes(json!({"src": "0123456789abcdef.glb"}))), area, 1.).placeholders, 1);
}

#[test]
fn a_model_in_a_clip_is_seen_at_the_time_pictured() {
    let dir = Path::new(concat!(env!("CARGO_MANIFEST_DIR"), "/../relay-solid/tests"));
    let nodes = |clip: &str| json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, {"id": "m", "parent": "page-1", "kind": "frame", "x": 0, "y": 0, "w": 200, "h": 200, "model": {"src": "lid.glb", "view": "3d", "turn": 0, "tilt": 0, "clip": clip}}]);
    let red = |clip: &str, at_ms: Option<f64>| {
        let p = page(nodes(clip));
        let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area: Rect::new(0., 0., 200., 200.), scale: 1., assets: dir, poses: None, at_ms };
        let d = picture(&shot, (200, 200)).unwrap();
        let all: Vec<(u32, u32)> = (0..200).flat_map(|x| (0..200).map(move |y| (x, y))).filter(|(x, y)| px(&d, *x, *y)[1] < 100).collect();
        let side = |pick: fn(&(u32, u32)) -> u32| all.iter().map(pick).max().unwrap() - all.iter().map(pick).min().unwrap();
        (side(|p| p.0), side(|p| p.1))
    };
    let (lies, stands) = (red("Open", None), red("Open", Some(2000.)));
    assert!(lies.0 > lies.1 && stands.1 > stands.0, "{lies:?} {stands:?}");
    // Past its end it begins again; a clip the file does not have leaves it standing.
    assert_eq!((red("Open", Some(2000.1)), red("None such", Some(2000.))), (lies, lies));
}

/// `nodes` on a white page of 100 × 100, drawn at 1×.
fn drawn(nodes: Value) -> Drawn {
    let mut all = vec![json!({"id": "page-1", "kind": "page", "fill": "#FFFFFF"})];
    for mut node in nodes.as_array().unwrap().clone() {
        if node.get("parent").is_none() {
            node["parent"] = json!("page-1");
        }
        all.push(node);
    }
    draw(&page(Value::Array(all)), Rect::new(0., 0., 100., 100.), 1.)
}

#[test]
fn a_gradient_border_and_a_gradient_line_run_from_one_colour_to_the_other() {
    let run = json!({"kind": "linear", "angle": 90, "stops": [{"at": 0, "color": "#FF0000"}, {"at": 1, "color": "#0000FF"}]});
    let d = drawn(json!([
        {"id": "r", "kind": "rect", "x": 10, "y": 10, "w": 80, "h": 30, "fill": "#FFFFFF", "stroke_gradient": run, "stroke_width": 6},
        {"id": "l", "kind": "line", "x": 10, "y": 60, "points": [[0, 0], [80, 0]], "stroke_gradient": run, "stroke_width": 8},
    ]));
    for y in [25, 60] {
        let (left, right) = (px(&d, 12, y), px(&d, 87, y));
        assert!(left[0] > 200 && left[2] < 60 && right[2] > 200 && right[0] < 60, "{y}: {left:?} {right:?}");
    }
    assert_eq!(px(&d, 50, 25), [255; 4], "the border leaves the middle");
}

#[test]
fn an_icon_and_a_picture_are_mirrored_and_a_picture_has_its_border() {
    let dir = std::env::temp_dir().join(format!("relay-draw-flip-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    image::RgbaImage::from_fn(20, 20, |x, _| image::Rgba(if x < 10 { [255, 0, 0, 255] } else { [0, 0, 255, 255] })).save(dir.join("p.png")).unwrap();
    std::fs::write(dir.join("v.svg"), r##"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2 1"><rect width="1" height="1" fill="#00FF00"/><image width="2" height="1" href="p.png"/></svg>"##).unwrap();
    let p = page(json!([
        {"id": "page-1", "kind": "page", "fill": "#FFFFFF"},
        {"id": "a", "kind": "image", "parent": "page-1", "x": 0, "y": 0, "w": 40, "h": 40, "src": "p.png", "stroke": "#000000", "stroke_width": 4},
        {"id": "b", "kind": "image", "parent": "page-1", "x": 50, "y": 0, "w": 40, "h": 40, "src": "p.png", "flip_x": true},
        {"id": "v", "kind": "image", "parent": "page-1", "x": 0, "y": 50, "w": 40, "h": 20, "src": "v.svg"},
        {"id": "i", "kind": "icon", "parent": "page-1", "x": 50, "y": 50, "w": 40, "h": 40, "icon_path": "M2 12h6", "stroke": "#000000", "flip_x": true},
    ]));
    let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area: Rect::new(0., 0., 100., 100.), scale: 1., assets: &dir, poses: None, at_ms: None };
    let d = picture(&shot, (100, 100)).unwrap();
    std::fs::remove_dir_all(&dir).unwrap();
    assert_eq!((px(&d, 10, 20), px(&d, 30, 20)), ([255, 0, 0, 255], [0, 0, 255, 255]));
    assert_eq!(px(&d, 1, 20), [0, 0, 0, 255], "its border");
    assert_eq!((px(&d, 60, 20), px(&d, 80, 20)), ([0, 0, 255, 255], [255, 0, 0, 255]), "mirrored");
    assert_eq!((px(&d, 10, 60), px(&d, 30, 60), d.placeholders), ([0, 255, 0, 255], [255; 4], 0), "an SVG, without the file it names");
    assert_eq!((dark_in(&d, Rect::new(50., 50., 20., 40.)), dark_in(&d, Rect::new(75., 65., 15., 10.)) > 10), (0, true), "the icon's stroke is on its other side");
}

#[test]
fn a_blur_softens_and_a_blend_mixes_with_what_is_under_it() {
    let d = drawn(json!([
        {"id": "s", "kind": "rect", "x": 20, "y": 20, "w": 20, "h": 20, "fill": "#000000", "blur": 10},
        {"id": "u", "kind": "rect", "x": 50, "y": 50, "w": 30, "h": 30, "fill": "#00FFFF"},
        {"id": "m", "kind": "rect", "x": 60, "y": 60, "w": 30, "h": 30, "fill": "#FFFF00", "blend": "multiply"},
    ]));
    let edge = px(&d, 20, 30)[0];
    assert!((90..165).contains(&edge) && px(&d, 15, 30)[0] < 255 && px(&d, 30, 30)[0] < 40, "half way at its edge: {edge}");
    assert_eq!((px(&d, 70, 70), px(&d, 85, 85), px(&d, 55, 55)), ([0, 255, 0, 255], [255, 255, 0, 255], [0, 255, 255, 255]));
}

#[test]
fn glass_blurs_what_its_parent_drew_before_it_and_nothing_outside_it() {
    let d = drawn(json!([
        {"id": "u", "kind": "rect", "x": 0, "y": 0, "w": 50, "h": 100, "fill": "#000000"},
        {"id": "g", "kind": "frame", "x": 20, "y": 20, "w": 60, "h": 40, "fill": "#FFFFFF00", "backdrop_blur": 16},
    ]));
    assert!((90..165).contains(&px(&d, 50, 40)[0]), "{:?}", px(&d, 50, 40));
    assert_eq!((px(&d, 48, 80)[0], px(&d, 52, 80)[0]), (0, 255), "sharp under it");
}

#[test]
fn an_inner_shadow_darkens_inside_the_edge_and_a_see_through_box_hides_its_own_shadow() {
    let d = drawn(json!([
        {"id": "i", "kind": "rect", "x": 10, "y": 10, "w": 30, "h": 30, "fill": "#FFFFFF", "shadow": {"y": 4, "blur": 4, "color": "#000000", "inset": true}},
        {"id": "o", "kind": "rect", "x": 60, "y": 10, "w": 30, "h": 30, "fill": "#FFFFFF00", "shadow": {"y": 10, "color": "#000000"}},
    ]));
    assert!(px(&d, 25, 11)[0] < 60 && px(&d, 25, 30)[0] > 250 && px(&d, 25, 8)[0] == 255);
    assert_eq!((px(&d, 75, 30)[0], px(&d, 75, 45)[0]), (255, 0));
}

#[test]
fn a_border_on_one_side_keeps_to_the_rounded_corners() {
    let d = drawn(json!([{"id": "r", "kind": "rect", "x": 10, "y": 10, "w": 80, "h": 80, "fill": "#FFFFFF", "radius": 30, "stroke": "#000000", "stroke_widths": [0, 0, 0, 8]}]));
    assert_eq!((px(&d, 12, 50)[0], px(&d, 12, 12)[0], px(&d, 12, 88)[0], px(&d, 88, 50)[0]), (0, 255, 255, 255));
}

#[test]
fn an_icon_and_a_ring_cast_shadows_and_a_faded_frame_fades_as_one() {
    let d = drawn(json!([
        {"id": "i", "kind": "icon", "x": 10, "y": 10, "w": 24, "h": 24, "icon_path": "M2 12h20", "stroke": "#FFFFFF", "shadow": {"y": 8, "color": "#000000"}},
        {"id": "e", "kind": "ellipse", "x": 50, "y": 10, "w": 30, "h": 30, "fill": "#FFFFFF", "arc": {"start": 0, "sweep": 360, "inner": 0.6}, "shadow": {"y": 40, "color": "#000000"}},
        {"id": "f", "kind": "frame", "x": 0, "y": 60, "w": 40, "h": 40, "fill": "#000000", "opacity": 0.5},
        {"id": "k", "kind": "rect", "parent": "f", "x": 10, "y": 10, "w": 20, "h": 20, "fill": "#FFFFFF"},
    ]));
    assert_eq!(px(&d, 22, 30)[0], 0, "under the icon");
    assert_eq!((px(&d, 52, 65)[0], px(&d, 65, 65)[0]), (0, 255), "the ring's, with its hole");
    assert_eq!(px(&d, 20, 80)[0], 255, "white over black, then half of it: no black shows through");
    assert!((120..136).contains(&px(&d, 5, 65)[0]));
}

#[test]
fn a_raised_run_sits_higher_and_a_weight_that_is_not_here_is_said() {
    let top = |rise: f64| {
        let d = drawn(json!([{"id": "t", "kind": "text", "x": 10, "y": 30, "text": "x", "font_size": 20, "color": "#000000", "runs": [{"start": 0, "end": 1, "rise": rise}]}]));
        (0..100).find(|y| dark_in(&d, Rect::new(0., f64::from(*y), 100., 1.)) > 0).unwrap()
    };
    assert_eq!(top(0.) - top(10.), 10);
    let p = page(json!([{"id": "page-1", "kind": "page"}, {"id": "t", "kind": "text", "parent": "page-1", "text": "Light", "font_weight": 300}, {"id": "u", "kind": "text", "parent": "page-1", "text": "Bold", "font_weight": 700}]));
    assert_eq!(p.fonts.short(), ["Geist is not here at weight 300, only at 400, 500, 600 and 700: drawn at 400"]);
}

/// A line's own end is wider than the tip of its head.
#[test]
fn a_thick_line_ends_under_its_arrowhead() {
    let d = drawn(json!([{"id": "l", "kind": "line", "x": 10, "y": 50, "points": [[0, 0], [80, 0]], "stroke": "#000000", "stroke_width": 10, "arrow_end": true}]));
    assert_eq!((dark_in(&d, Rect::new(91., 0., 9., 100.)), px(&d, 87, 45)[0], px(&d, 40, 50)[0]), (0, 255, 0));
}

#[test]
fn a_line_stops_for_its_label_and_each_head_has_its_shape() {
    let line = |more: Value| {
        let mut line = json!({"id": "l", "kind": "line", "parent": "page-1", "x": 10, "y": 30, "points": [[0, 0], [180, 0]], "stroke": "#000000", "stroke_width": 4});
        line.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        draw(&page(json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, line])), Rect::new(0., 0., 200., 60.), 1.)
    };
    let labelled = line(json!({"text": "yes", "color": "#FF0000"}));
    assert_eq!(px(&labelled, 30, 30), [0, 0, 0, 255]);
    let red = (80..120).flat_map(|x| (20..40).map(move |y| (x, y))).filter(|(x, y)| { let [r, g, b, _] = px(&labelled, *x, *y); r > 200 && g < 100 && b < 100 }).count();
    assert!(red > 20, "its words are drawn: {red}");
    assert!((84..116).all(|x| px(&labelled, x, 30)[0] > 200), "no line through them");
    // What is drawn above the line near its end, past the line's own weight.
    let above = |head: &str| {
        let mut own = json!({"arrow_end": true});
        if !head.is_empty() { own["arrow_end_kind"] = json!(head); }
        let d = line(own);
        (dark_in(&d, Rect::new(170., 20., 12., 7.)), dark_in(&d, Rect::new(186., 20., 5., 20.)))
    };
    let (plain, open, circle, diamond, bar) = (above(""), above("open"), above("circle"), above("diamond"), above("bar"));
    assert_eq!(plain, above("triangle"));
    assert!(open.0 > 10 && open.0 < plain.0 + 12 && circle.0 > 0 && diamond.0 > 0 && bar.0 == 0, "{plain:?} {open:?} {circle:?} {diamond:?} {bar:?}");
    assert!(bar.1 > plain.1, "a bar stands across the line's end: {bar:?} {plain:?}");
}

#[test]
fn letters_take_an_outline_and_a_gradient() {
    let words = |more: Value| {
        let mut text = json!({"id": "t", "kind": "text", "parent": "page-1", "x": 10, "y": 5, "text": "HHHH", "font_size": 60, "font_weight": 800, "color": "#000000"});
        text.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let p = page(json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, text]));
        (draw(&p, Rect::new(0., 0., 220., 90.), 1.), p.placed.rect("t").unwrap())
    };
    let count = |d: &Drawn, is: &dyn Fn([u8; 4]) -> bool| (0..220).flat_map(|x| (0..90).map(move |y| (x, y))).filter(|(x, y)| is(px(d, *x, *y))).count();
    let (plain, was) = words(json!({}));
    let solid = count(&plain, &|c| c == [0, 0, 0, 255]);
    let (outlined, now) = words(json!({"stroke": "#FF0000", "stroke_width": 3}));
    assert_eq!(was, now, "an outline moves nothing");
    assert!(count(&outlined, &|c| c == [0, 0, 0, 255]) + 400 > solid && count(&outlined, &|c| c == [255, 0, 0, 255]) > 300, "round the letters, not over them");
    let (hollow, _) = words(json!({"stroke": "#FF0000", "stroke_width": 3, "color": "#00000000"}));
    assert_eq!(count(&hollow, &|c| c == [0, 0, 0, 255]), 0);
    let (shaded, _) = words(json!({"gradient": {"angle": 90, "stops": [{"at": 0, "color": "#FF0000"}, {"at": 1, "color": "#0000FF"}]}}));
    let near = |d: &Drawn, from: u32, is: &dyn Fn([u8; 4]) -> bool| (from..from + 30).flat_map(|x| (0..90).map(move |y| (x, y))).filter(|(x, y)| is(px(d, *x, *y))).count();
    assert!(near(&shaded, 10, &|[r, _, b, _]| r > 200 && b < 80) > 50 && near(&shaded, was.right() as u32 - 30, &|[r, _, b, _]| b > 200 && r < 80) > 50);
}

#[test]
fn a_border_lies_where_it_is_told_and_nothing_else_moves() {
    for (kind, more) in [("rect", json!({})), ("ellipse", json!({})), ("polygon", json!({"sides": 4})), ("line", json!({"closed": true, "points": [[0, 0], [60, 0], [60, 60], [0, 60]]}))] {
        let shape = |align: Option<&str>| {
            let mut node = json!({"id": "s", "kind": kind, "parent": "page-1", "x": 20, "y": 20, "w": 60, "h": 60, "fill": "#00FF00", "stroke": "#000000", "stroke_width": 8});
            node.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
            if let Some(align) = align { node["stroke_align"] = json!(align); }
            draw(&page(json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, node])), Rect::new(0., 0., 100., 100.), 1.)
        };
        // Down the middle of its left side: in the edge, and out of it.
        let across = |d: &Drawn| [22, 18, 14].map(|x| px(d, x, 50) == [0, 0, 0, 255]);
        assert_eq!(shape(None).pixmap.data(), shape(Some("inside")).pixmap.data(), "{kind}");
        assert_eq!(across(&shape(None)), [true, false, false], "{kind}");
        assert_eq!(across(&shape(Some("outside"))), [false, true, true], "{kind}");
        assert_eq!(across(&shape(Some("center"))), [true, true, false], "{kind}");
    }
}

#[test]
fn a_picture_shows_the_part_and_the_tones_it_is_told() {
    let dir = std::env::temp_dir().join(format!("relay-draw-looks-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    // Twice as tall as its box is: red above blue.
    let pic = image::RgbaImage::from_fn(40, 80, |_, y| image::Rgba(if y < 40 { [255, 0, 0, 255] } else { [0, 0, 255, 255] }));
    pic.save(dir.join("0123456789abcdef0123.png")).unwrap();
    let shown = |more: Value| {
        let mut node = json!({"id": "i", "kind": "image", "parent": "page-1", "x": 0, "y": 0, "w": 40, "h": 40, "src": "0123456789abcdef0123.png"});
        node.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let p = page(json!([{"id": "page-1", "kind": "page", "fill": "#FFFFFF"}, node]));
        let shot = Shot { scene: &p.scene, placed: &p.placed, fonts: &p.fonts, page: "page-1", area: Rect::new(0., 0., 40., 40.), scale: 1., assets: &dir, poses: None, at_ms: None };
        let d = picture(&shot, (40, 40)).unwrap();
        [px(&d, 20, 5), px(&d, 20, 35)]
    };
    let (red, blue) = ([255, 0, 0, 255], [0, 0, 255, 255]);
    assert_eq!(shown(json!({})), [red, blue]);
    assert_eq!(shown(json!({"position": [0.5, 0]})), [red, red]);
    assert_eq!(shown(json!({"position": [0.5, 1]})), [blue, blue]);
    assert_eq!(shown(json!({"adjust": {"grayscale": 1}})), [[54, 54, 54, 255], [18, 18, 18, 255]]);
    assert_eq!(shown(json!({"adjust": {"brightness": 0.5}})), [[128, 0, 0, 255], [0, 0, 128, 255]]);
    std::fs::remove_dir_all(&dir).unwrap();
}
