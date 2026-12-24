//! `ue_model` with a frame of a design: the screen drawn there made a Widget Blueprint, and made again
//! after a change. What the design says, the widget gets: layout as Unreal's own boxes, so other words
//! and other sizes flow; boxes, colours and text as Unreal draws them; a picture only for what it has
//! no words for (an icon, a gradient, a line). What was added in Unreal stays: graph, bindings, parent
//! class, and every widget the design does not name.
//!
//! [`plan`] is the whole translation, and needs no editor. Its widgets are made through
//! `ue_toolset`'s calls, as an agent would make them, in one go.

use super::*;
use relay_bus::design::{parse_color, Items, Justify, Layout, Node, NodeKind, PinX, PinY, Scroll, Shadow, Sizing, TextAlign, TextCase};
use relay_draw::cut::Laid;
use relay_client::design::{color, layout, shapes, Rect};
use std::collections::{BTreeMap, HashMap};

const PY_IMPORT_UI: &str = include_str!("unreal_py/import_ui.py");
/// The height Unreal's interface scale is 1 at.
const SCREEN: f64 = 1080.;
/// Picture px a px of the interface, so that a picture stays sharp at 4K.
const SHARP: f64 = 2.;

/// One widget to be: a class of UMG, what is set on it and on the slot it sits in, and its children.
#[derive(Debug, Clone, Default)]
struct Widget { name: String, class: &'static str, slot: Map<String, Value>, set: Map<String, Value>, children: Vec<Widget> }

/// A picture a widget shows: the layer, whether without what is in it, and what part of the page.
struct Picture { name: String, layer: String, alone: bool, over: Option<Rect> }

#[derive(Default)]
struct Plan { root: Widget, pictures: Vec<Picture>, scale: f64, notes: Vec<String>, buttons: Vec<String>, families: BTreeMap<String, usize> }

/// What a widget is put in, which decides the slot it gets.
enum In<'a> { Canvas(&'a Rect), Row { gap: f64, items: Items }, Column { gap: f64, items: Items }, Wrap }

fn object(value: Value) -> Map<String, Value> { match value { Value::Object(map) => map, _ => Map::new() } }

fn widget(name: String, class: &'static str) -> Widget { Widget { name, class, ..Widget::default() } }

/// `hero-title` as the name of a widget and of the C++ field bound to it: `HeroTitle`.
fn named(node: &Node) -> String {
    let given = regex::Regex::new(r"^[a-z]+(-[0-9a-z]+)?-[0-9a-z]*\d[0-9a-z]*$").unwrap();
    let said = node.name.as_deref().filter(|name| given.is_match(&node.id) && name.chars().any(|c| c.is_ascii_alphabetic())).unwrap_or(&node.id);
    let joined: String = said.split(|c: char| !c.is_ascii_alphanumeric()).filter(|word| !word.is_empty()).map(|word| word[..1].to_ascii_uppercase() + &word[1..]).collect();
    if joined.starts_with(|c: char| c.is_ascii_alphabetic()) { joined } else { format!("W{joined}") }
}

/// A design's colour as Unreal keeps one: linear.
fn linear(hex: &str) -> Value {
    let [r, g, b, a] = parse_color(hex).unwrap_or([0, 0, 0, 255]).map(|c| f64::from(c) / 255.);
    let [r, g, b] = [r, g, b].map(|c| round(if c <= 0.04045 { c / 12.92 } else { ((c + 0.055) / 1.055).powf(2.4) }));
    json!({"R": r, "G": g, "B": b, "A": round(a)})
}

fn round(n: f64) -> f64 { (n * 1e4).round() / 1e4 }

fn slate(hex: &str) -> Value { json!({"SpecifiedColor": linear(hex), "ColorUseRule": "UseColor_Specified"}) }

/// A colour nearer to white, or to black.
fn shade(hex: &str, by: f64) -> String {
    let [r, g, b, a] = parse_color(hex).unwrap_or([0, 0, 0, 255]);
    let [r, g, b] = [r, g, b].map(|c| { let c = f64::from(c); (if by > 0. { c + (255. - c) * by } else { c * (1. + by) }).round() as u8 });
    format!("#{r:02X}{g:02X}{b:02X}{a:02X}")
}

fn seen(hex: &str) -> bool { parse_color(hex).is_some_and(|[.., a]| a > 0) }

struct Maker<'a> { laid: &'a Laid, plan: Plan, taken: std::collections::HashSet<String> }

impl Maker<'_> {
    fn px(&self, n: f64) -> f64 { round(n * self.plan.scale) }

    fn name(&mut self, node: &Node) -> String { let name = named(node); self.fresh(&name) }

    fn fresh(&mut self, name: &str) -> String {
        let mut given = name.to_string();
        let mut n = 2;
        while !self.taken.insert(given.to_lowercase()) { given = format!("{name}{n}"); n += 1; }
        given
    }

    fn rect(&self, id: &str) -> Rect { self.laid.placed.rect(id).unwrap_or_default() }

    fn note(&mut self, node: &Node, what: &str) {
        let line = format!("{}: {what}", node.id);
        if !self.plan.notes.contains(&line) { self.plan.notes.push(line); }
    }

    fn children(&self, node: &Node) -> Vec<Node> {
        self.laid.scene.children(&node.id).iter().filter_map(|id| self.laid.scene.node(id)).filter(|n| !n.is_hidden() && self.laid.placed.rect(&n.id).is_some()).cloned().collect()
    }

    /// The paint of a box as Unreal draws one; `None` when it cannot.
    fn brush(&self, n: &Node, r: &Rect) -> Option<Value> {
        let outline = n.stroke.is_some() || n.stroke_gradient.is_some();
        let even = n.stroke_widths.is_none_or(|sides| sides.iter().all(|side| *side == sides[0]));
        if n.gradient.is_some() || n.stroke_gradient.is_some() || n.dash.is_some() && outline || outline && !even || n.arc.is_some() || n.model.is_some() { return None; }
        if n.kind == NodeKind::Ellipse && (r.w - r.h).abs() > 0.5 { return None; }
        let fill = color::fill_of(n).filter(|fill| seen(fill));
        let radii = if n.kind == NodeKind::Ellipse { [r.w / 2.; 4] } else { shapes::corner_radii(n, r) };
        if fill.is_none() && !outline { return Some(json!({"DrawAs": "NoDrawType"})); }
        let width = if outline { n.stroke_widths.map_or_else(|| shapes::stroke_weight(n, 1.), |sides| sides[0]) } else { 0. };
        Some(json!({
            "DrawAs": "RoundedBox", "TintColor": slate(fill.as_deref().unwrap_or("#00000000")), "ImageSize": {"X": self.px(r.w), "Y": self.px(r.h)},
            "OutlineSettings": {"CornerRadii": {"X": self.px(radii[0]), "Y": self.px(radii[1]), "Z": self.px(radii[2]), "W": self.px(radii[3])},
                "Color": slate(n.stroke.as_deref().unwrap_or("#00000000")), "Width": self.px(width), "RoundingType": "FixedRadius"}
        }))
    }

    /// A brush that shows a picture of the layer.
    fn shown(&mut self, n: &Node, name: &str, alone: bool, over: Option<Rect>, r: &Rect) -> Value {
        self.plan.pictures.push(Picture { name: name.into(), layer: n.id.clone(), alone, over });
        json!({"DrawAs": "Image", "ResourceObject": format!("$picture:{name}"), "ImageSize": {"X": self.px(r.w), "Y": self.px(r.h)}})
    }

    /// What layers have beside their paint: strength, turn, and what is left out.
    fn common(&mut self, n: &Node, set: &mut Map<String, Value>) {
        if let Some(opacity) = n.opacity.filter(|o| *o < 1.) { set.insert("RenderOpacity".into(), json!(round(opacity))); }
        if shapes::rotation(n) != 0. { set.insert("RenderTransform".into(), json!({"Translation": {"X": 0, "Y": 0}, "Scale": {"X": 1, "Y": 1}, "Shear": {"X": 0, "Y": 0}, "Angle": round(shapes::rotation(n))})); }
        if n.motion.is_some() { self.note(n, "its motion is not made: a widget animation is Unreal's (authoring.md)"); }
        if n.backdrop_blur.is_some() { self.note(n, "the blur of what is behind it is left out (a BackgroundBlur widget does it, and costs)"); }
        if n.blend.is_some_and(|blend| blend != relay_bus::design::Blend::Normal) { self.note(n, "its blend is left out: a widget has none without a material"); }
    }

    /// The slot of a widget for `n` in what it sits in; what has to hold its size goes round it.
    fn placed(&mut self, n: &Node, mut made: Widget, at: &In, first: bool, r: Rect) -> Widget {
        let (wide, high) = (layout::w_sizing(n), layout::h_sizing(n));
        match at {
            In::Canvas(parent) => {
                let (x, y) = (r.x - parent.x, r.y - parent.y);
                let hugs = n.kind == NodeKind::Text && wide == Sizing::Hug;
                // Its place as anchors: a share of the parent, and px from there.
                let (ax, left, right) = match n.pin_x.unwrap_or(PinX::Left) {
                    PinX::Left => ([0., 0.], x, r.w), PinX::Right => ([1., 1.], x - parent.w, r.w), PinX::Center => ([0.5, 0.5], x - parent.w / 2., r.w),
                    PinX::LeftRight => ([0., 1.], x, parent.w - x - r.w), PinX::Scale => ([x / parent.w.max(1.), (x + r.w) / parent.w.max(1.)], 0., 0.),
                };
                let (ay, top, bottom) = match n.pin_y.unwrap_or(PinY::Top) {
                    PinY::Top => ([0., 0.], y, r.h), PinY::Bottom => ([1., 1.], y - parent.h, r.h), PinY::Center => ([0.5, 0.5], y - parent.h / 2., r.h),
                    PinY::TopBottom => ([0., 1.], y, parent.h - y - r.h), PinY::Scale => ([y / parent.h.max(1.), (y + r.h) / parent.h.max(1.)], 0., 0.),
                };
                // Words that are as wide as they are keep their pinned edge when they change.
                let (align, left) = match (hugs, n.pin_x) { (true, Some(PinX::Right)) => (1., left + r.w), (true, Some(PinX::Center)) => (0.5, left + r.w / 2.), _ => (0., left) };
                made.slot = object(json!({"LayoutData": {"Offsets": {"Left": self.px(left), "Top": self.px(top), "Right": self.px(right), "Bottom": self.px(bottom)},
                    "Anchors": {"Minimum": {"X": round(ax[0]), "Y": round(ay[0])}, "Maximum": {"X": round(ax[1]), "Y": round(ay[1])}}, "Alignment": {"X": align, "Y": 0}}}));
                if hugs { made.slot.insert("bAutoSize".into(), json!(true)); }
                made
            }
            In::Row { .. } | In::Column { .. } | In::Wrap => {
                let (along, across) = if matches!(at, In::Column { .. }) { (high, wide) } else { (wide, high) };
                let mut size = Map::new();
                let mut hold = |key: &str, n: Option<f64>| if let Some(n) = n { size.insert(format!("bOverride_{key}"), json!(true)); size.insert(key.into(), json!(n)); };
                let text = n.kind == NodeKind::Text;
                if wide == Sizing::Fixed { hold("WidthOverride", Some(self.px(r.w))); }
                if high == Sizing::Fixed && !text { hold("HeightOverride", Some(self.px(r.h))); }
                hold("MinDesiredWidth", n.min_w.map(|n| self.px(n)));
                hold("MaxDesiredWidth", n.max_w.map(|n| self.px(n)));
                hold("MinDesiredHeight", n.min_h.map(|n| self.px(n)));
                hold("MaxDesiredHeight", n.max_h.map(|n| self.px(n)));
                if !size.is_empty() {
                    let name = self.fresh(&format!("{}Size", made.name));
                    made = Widget { name, class: "SizeBox", set: size, children: vec![made], ..Widget::default() };
                }
                let (gap, items, line) = match at { In::Row { gap, items } => (*gap, n.align_self.unwrap_or(*items), "VerticalAlignment"), In::Column { gap, items } => (*gap, n.align_self.unwrap_or(*items), "HorizontalAlignment"), _ => return made };
                let letter = line.chars().next().unwrap_or('V');
                let side = if across == Sizing::Fill || items == Items::Stretch && across != Sizing::Fixed { "Fill" } else {
                    match (items, letter) { (Items::Center, _) => "Center", (Items::End | Items::Baseline, 'V') => "Bottom", (Items::End, _) => "Right", (_, 'V') => "Top", _ => "Left" }
                };
                made.slot.insert(line.into(), json!(format!("{letter}Align_{side}")));
                if along == Sizing::Fill { made.slot.insert("Size".into(), json!({"SizeRule": "Fill", "Value": 1})); }
                if !first && gap != 0. {
                    let (left, top) = if letter == 'V' { (gap, 0.) } else { (0., gap) };
                    made.slot.insert("Padding".into(), json!({"Left": self.px(left), "Top": self.px(top), "Right": 0, "Bottom": 0}));
                }
                made
            }
        }
    }

    fn text(&mut self, n: &Node, name: String, hugs: bool) -> Widget {
        let px = n.font_size.unwrap_or(16.);
        let family = n.font.clone().unwrap_or_else(|| "Geist".into());
        *self.plan.families.entry(family.clone()).or_default() += 1;
        let words = n.text.clone().unwrap_or_default();
        let mut set = object(json!({
            "Text": if n.text_case == Some(TextCase::Title) { relay_client::design::text::shown(n).0 } else { words },
            "ColorAndOpacity": slate(&color::text_color(&self.laid.scene, n)),
            // Unreal counts points at 96 a inch, a design px.
            "Font": {"FontObject": format!("$font:{family}"), "TypefaceFontName": format!("$face:{}:{}:{family}", n.font_weight.unwrap_or(400), n.italic == Some(true)),
                "Size": round(px * self.plan.scale * 0.75), "LetterSpacing": n.letter_spacing.map_or(0, |by| (by / px * 1000.).round() as i64)},
        }));
        match n.text_case { Some(TextCase::Upper) => { set.insert("TextTransformPolicy".into(), json!("ToUpper")); } Some(TextCase::Lower) => { set.insert("TextTransformPolicy".into(), json!("ToLower")); } _ => {} }
        let default = if n.kind == NodeKind::Text { TextAlign::Left } else { TextAlign::Center };
        match n.align.unwrap_or(default) { TextAlign::Left => {} TextAlign::Center => { set.insert("Justification".into(), json!("Center")); } TextAlign::Right => { set.insert("Justification".into(), json!("Right")); } }
        // A line of Unreal's is as high as the font says, about 1.17 of its size.
        let lines = n.line_height.unwrap_or(1.3) / 1.17;
        if (lines - 1.).abs() > 0.01 { set.insert("LineHeightPercentage".into(), json!(round(lines))); }
        if !hugs { set.insert("AutoWrapText".into(), json!(true)); }
        if n.max_lines.is_some() { set.insert("TextOverflowPolicy".into(), json!("Ellipsis")); }
        if let Some(Shadow { x, y, color, .. }) = shapes::effective_shadows(n).first() {
            set.insert("ShadowOffset".into(), json!({"X": self.px(*x), "Y": self.px(*y)}));
            set.insert("ShadowColorAndOpacity".into(), linear(color));
        }
        if n.runs.is_some() { self.note(n, "its parts with a look of their own have the look of the whole: a RichTextBlock shows them"); }
        if n.underline == Some(true) || n.strike == Some(true) { self.note(n, "the line under or through it is left out"); }
        self.common(n, &mut set);
        Widget { name, class: "TextBlock", set, ..Widget::default() }
    }

    /// A box with a label is the box and the words over it.
    fn labelled(&mut self, n: &Node, face: Widget) -> Widget {
        if n.text.as_deref().is_none_or(str::is_empty) { return face; }
        let name = self.fresh(&format!("{}Text", face.name));
        let mut words = self.text(n, name, false);
        words.set.remove("RenderOpacity");
        words.set.remove("RenderTransform");
        words.slot = object(json!({"HorizontalAlignment": "HAlign_Fill", "VerticalAlignment": "VAlign_Center"}));
        let mut face = face;
        face.slot = object(json!({"HorizontalAlignment": "HAlign_Fill", "VerticalAlignment": "VAlign_Fill"}));
        let name = self.fresh(&format!("{}Stack", face.name));
        Widget { name, class: "Overlay", children: vec![face, words], ..Widget::default() }
    }

    fn make(&mut self, n: &Node, at: &In, first: bool) -> Widget {
        let r = self.rect(&n.id);
        let name = self.name(n);
        if n.kind == NodeKind::Text {
            let hugs = self.laid.placed.wrap_width(n, &r).is_none();
            let made = self.text(n, name, hugs);
            return self.placed(n, made, at, first, r);
        }
        if n.kind == NodeKind::Frame { let made = self.frame(n, name, &r); return self.placed(n, made, at, first, r); }
        if n.kind == NodeKind::Group {
            let children = self.children(n);
            let children = children.iter().map(|child| self.make(child, &In::Canvas(&r), true)).collect();
            let mut set = Map::new();
            self.common(n, &mut set);
            return self.placed(n, Widget { name, class: "CanvasPanel", children, set, ..Widget::default() }, at, first, r);
        }
        let boxed = matches!(n.kind, NodeKind::Rect | NodeKind::Ellipse);
        if boxed { if let Some(brush) = self.brush(n, &r) {
            if !shapes::effective_shadows(n).is_empty() { self.note(n, "its shadow is left out"); }
            let mut set = object(json!({"Brush": brush}));
            self.common(n, &mut set);
            let face = Widget { name, class: "Image", set, ..Widget::default() };
            let made = self.labelled(n, face);
            return self.placed(n, made, at, first, r);
        } }
        // A picture: over all it paints where it stands free, over its box where it takes room.
        let free = matches!(at, In::Canvas(_)) && n.pin_x.is_none_or(|pin| pin != PinX::Scale && pin != PinX::LeftRight) && n.pin_y.is_none_or(|pin| pin != PinY::Scale && pin != PinY::TopBottom);
        let area = if free { self.laid.cut(&n.id, true, None, 0.01).ok().map(|cut| cut.area) } else { None };
        let brush = self.shown(n, &name, true, area.or(Some(r)), &area.unwrap_or(r));
        let made = Widget { name, class: "Image", set: object(json!({"Brush": brush})), ..Widget::default() };
        // Strength and turn are in the picture.
        self.placed(n, made, at, first, area.unwrap_or(r))
    }

    fn frame(&mut self, n: &Node, name: String, r: &Rect) -> Widget {
        let inside = self.children(n);
        let words = |n: &Node| format!("{} {}", n.id, n.name.as_deref().unwrap_or("")).to_lowercase();
        let has = |said: &str, any: &[&str]| said.split(|c: char| !c.is_ascii_alphanumeric()).any(|word| any.contains(&word));
        let own = words(n);
        // A bar that fills: a frame called one, with the one box in it that is its level.
        if let [level] = inside.as_slice() {
            if has(&own, &["bar", "meter", "gauge", "progress"]) && has(&words(level), &["fill", "value", "level", "progress"]) {
                if let (Some(back), Some(front)) = (self.brush(n, r), self.brush(level, &self.rect(&level.id))) {
                    let share = (self.rect(&level.id).w / r.w.max(1.)).clamp(0., 1.);
                    let mut set = object(json!({"WidgetStyle": {"BackgroundImage": back, "FillImage": front}, "Percent": round(share), "FillColorAndOpacity": linear("#FFFFFF")}));
                    self.common(n, &mut set);
                    return Widget { name, class: "ProgressBar", set, ..Widget::default() };
                }
            }
        }
        let button = has(&own, &["button", "btn"]);
        let laid = matches!(n.layout, Some(Layout::Row | Layout::Column | Layout::Wrap));
        let (free, flow): (Vec<Node>, Vec<Node>) = inside.into_iter().partition(|child| !laid || child.absolute == Some(true));
        let mut content = None;
        if laid {
            let (gap, items) = (n.gap.unwrap_or(0.), n.items.unwrap_or(Items::Start));
            // The room left goes between them, and at the ends as `justify` has it.
            let ends = match n.justify { Some(Justify::SpaceAround) => 0.5, Some(Justify::SpaceEvenly) => 1., _ => 0. };
            let spread = ends > 0. && !flow.is_empty() || n.justify == Some(Justify::SpaceBetween) && flow.len() > 1;
            let (class, at) = match n.layout {
                Some(Layout::Row) => ("HorizontalBox", In::Row { gap: if spread { 0. } else { gap }, items }),
                Some(Layout::Column) => ("VerticalBox", In::Column { gap: if spread { 0. } else { gap }, items }),
                _ => ("WrapBox", In::Wrap),
            };
            let mut panel = widget(String::new(), class);
            if class == "WrapBox" { panel.set = object(json!({"InnerSlotPadding": {"X": self.px(gap), "Y": self.px(n.row_gap.unwrap_or(gap))}, "bExplicitWrapSize": false})); }
            for i in 0..=flow.len() {
                let share = if i == 0 || i == flow.len() { ends } else { 1. };
                if spread && share > 0. {
                    let mut space = widget(self.fresh(&format!("{name}Space{i}")), "Spacer");
                    space.slot = object(json!({"Size": {"SizeRule": "Fill", "Value": share}}));
                    panel.children.push(space);
                }
                if let Some(child) = flow.get(i) { panel.children.push(self.make(child, &at, i == 0)); }
            }
            content = Some(panel);
        }
        if !free.is_empty() {
            let mut canvas = widget(String::new(), "CanvasPanel");
            for child in &free { canvas.children.push(self.make(child, &In::Canvas(r), true)); }
            content = Some(match content {
                None => canvas,
                Some(mut panel) => {
                    // What keeps its own place lies over what is laid out.
                    let fill = object(json!({"HorizontalAlignment": "HAlign_Fill", "VerticalAlignment": "VAlign_Fill"}));
                    (panel.slot, canvas.slot) = (fill.clone(), fill);
                    panel.slot.insert("Padding".into(), self.padding(n));
                    (panel.name, canvas.name) = (self.fresh(&format!("{name}Box")), self.fresh(&format!("{name}Free")));
                    Widget { class: "Overlay", children: vec![panel, canvas], ..Widget::default() }
                }
            });
        }
        let over = content.as_ref().is_some_and(|content| content.class == "Overlay");
        let brush = match self.brush(n, r) { Some(brush) => brush, None => self.shown(n, &format!("{name}Ground"), true, Some(*r), r) };
        let painted = brush["DrawAs"] != "NoDrawType";
        if !shapes::effective_shadows(n).is_empty() { self.note(n, "its shadow is left out"); }
        let padding = if laid && !over { self.padding(n) } else { json!({"Left": 0, "Top": 0, "Right": 0, "Bottom": 0}) };
        let pads = padding.as_object().is_some_and(|sides| sides.values().any(|side| side.as_f64() != Some(0.)));
        let start = !matches!(n.justify, Some(Justify::Center | Justify::End));
        let grows = |along: fn(&Node) -> Sizing| flow.iter().any(|child| along(child) == Sizing::Fill);
        let place = |wanted: bool, fills: bool, sides: [&str; 2], letter: &str| {
            let side = if !wanted || start || fills || over { "Fill" } else if n.justify == Some(Justify::Center) { "Center" } else { sides[1] };
            format!("{letter}Align_{side}")
        };
        let across = place(n.layout == Some(Layout::Row), grows(layout::w_sizing), ["Left", "Right"], "H");
        let down = place(n.layout == Some(Layout::Column), grows(layout::h_sizing), ["Top", "Bottom"], "V");
        if n.scroll.is_some() {
            if let Some(inner) = content.take() {
                let mut inner = inner;
                if inner.name.is_empty() { inner.name = self.fresh(&format!("{name}Box")); }
                let mut scroll = widget(String::new(), "ScrollBox");
                scroll.set = object(json!({"Orientation": if n.scroll.is_some_and(|scroll: Scroll| scroll.x() && !scroll.y()) { "Orient_Horizontal" } else { "Orient_Vertical" }}));
                scroll.children = vec![inner];
                content = Some(scroll);
            }
        }
        let mut set = Map::new();
        self.common(n, &mut set);
        // Cut to the frame only where something reaches out of it: a clip costs a draw call of its own.
        let reaches = free.iter().chain(&flow).any(|child| { let c = self.rect(&child.id); c.x < r.x - 1. || c.y < r.y - 1. || c.x + c.w > r.x + r.w + 1. || c.y + c.h > r.y + r.h + 1. });
        if reaches && n.clip != Some(false) && n.scroll.is_none() { set.insert("Clipping".into(), json!("ClipToBounds")); }
        let slot = object(json!({"Padding": padding, "HorizontalAlignment": across, "VerticalAlignment": down}));
        if button {
            self.plan.buttons.push(name.clone());
            let states = |by: f64| {
                let mut brush = brush.clone();
                if brush["DrawAs"] == "RoundedBox" { brush["TintColor"] = slate(&shade(&color::fill_of(n).unwrap_or_default(), by)); }
                else { let grey = shade("#C8C8C8", by * 3.); brush["TintColor"] = slate(if by == 0. { "#FFFFFF" } else { &grey }); }
                brush
            };
            let none = json!({"Left": 0, "Top": 0, "Right": 0, "Bottom": 0});
            set.insert("WidgetStyle".into(), json!({"Normal": brush, "Hovered": states(0.12), "Pressed": states(-0.15), "Disabled": brush, "NormalPadding": none, "PressedPadding": none}));
        } else if painted || content.is_none() || !start || pads {
            // Padding and alignment of a Border are its own, and its slot shows them.
            set.insert("Background".into(), brush);
        } else if let Some(mut panel) = content {
            panel.name = name;
            panel.set.extend(set);
            return panel;
        }
        let children = content.map(|mut content| { if content.name.is_empty() { content.name = self.fresh(&format!("{name}Box")); } content.slot = slot; content }).into_iter().collect();
        Widget { name, class: if button { "Button" } else { "Border" }, set, children, ..Widget::default() }
    }

    fn padding(&self, n: &Node) -> Value {
        let sides = n.padding.as_deref().unwrap_or(&[]);
        let [top, right, bottom, left] = match *sides { [all] => [all; 4], [v, h] => [v, h, v, h], [t, h, b] => [t, h, b, h], [t, r, b, l] => [t, r, b, l], _ => [0.; 4] };
        json!({"Left": self.px(left), "Top": self.px(top), "Right": self.px(right), "Bottom": self.px(bottom)})
    }
}

/// The widgets of one frame of a design.
fn plan(laid: &Laid, frame: &str) -> Result<Plan> {
    let n = laid.scene.node(frame).cloned().ok_or_else(|| anyhow!("the design has no layer {frame:?}"))?;
    let r = laid.placed.rect(frame).ok_or_else(|| anyhow!("{frame:?} is hidden"))?;
    // A screen is made for the 1080 lines Unreal's interface scale counts from; a part of one is as it is.
    let screen = r.w >= 960. && r.h >= 540.;
    let mut maker = Maker { laid, plan: Plan { scale: if screen { SCREEN / r.w.min(r.h) } else { 1. }, ..Plan::default() }, taken: Default::default() };
    maker.taken.insert("root".into());
    let name = maker.name(&n);
    let mut made = maker.frame(&n, name, &r);
    let root = if screen {
        made.slot = object(json!({"LayoutData": {"Offsets": {"Left": 0, "Top": 0, "Right": 0, "Bottom": 0}, "Anchors": {"Minimum": {"X": 0, "Y": 0}, "Maximum": {"X": 1, "Y": 1}}, "Alignment": {"X": 0, "Y": 0}}}));
        "CanvasPanel"
    } else { "SizeBox" };
    let mut plan = maker.plan;
    let free: Vec<&Node> = laid.scene.children(frame).iter().filter_map(|id| laid.scene.node(id)).filter(|child| !child.is_hidden()).collect();
    if screen && !matches!(n.layout, Some(Layout::Row | Layout::Column | Layout::Wrap)) && free.len() > 1 && free.iter().all(|child| child.pin_x.is_none() && child.pin_y.is_none()) {
        plan.notes.insert(0, "no layer of the screen is pinned, so on a wider or narrower one all of it stays at the top left: pin_x and pin_y in the design say which edge each keeps to".into());
    }
    plan.root = Widget { name: "Root".into(), class: root, children: vec![made], ..Widget::default() };
    if !screen {
        let (hold_w, hold_h) = (layout::w_sizing(&n) != Sizing::Hug, layout::h_sizing(&n) != Sizing::Hug);
        plan.root.set = object(json!({"bOverride_WidthOverride": hold_w, "WidthOverride": round(r.w), "bOverride_HeightOverride": hold_h, "HeightOverride": round(r.h)}));
    }
    Ok(plan)
}

/// One widget there already: its name, class, and what it is in.
type Had = Vec<(String, String, String)>;

/// The calls that make `root` in the Widget Blueprint at `asset`: anew, or over what is there, where a
/// widget of the same name, class and place is kept, with all that hangs on it.
fn calls(asset: &str, parent: &str, root: &Widget, had: Option<&Had>, mine: &[String]) -> Vec<Value> {
    let subsystem = |tool: &str| format!("WidgetBlueprintEditorSubsystem.{tool}");
    let (folder, name) = asset.rsplit_once('/').unwrap_or(("/Game", asset));
    let mut out = Vec::new();
    let mut wanted = Vec::new();
    fn walk<'a>(widget: &'a Widget, parent: &str, at: usize, out: &mut Vec<(&'a Widget, String, usize)>) {
        out.push((widget, parent.to_string(), at));
        for (n, child) in widget.children.iter().enumerate() { walk(child, &widget.name, n, out); }
    }
    walk(root, "", 0, &mut wanted);
    let there = had.map(Vec::as_slice).unwrap_or_default();
    let mut gone: Vec<&str> = Vec::new();
    if had.is_none() {
        out.push(json!({"tool": subsystem("CreateWidgetBlueprint"), "args": {"folderPath": folder, "assetName": name, "parentClass": parent}, "as": "blueprint"}));
    } else {
        out.push(json!({"tool": subsystem("GetWidgets"), "args": {"widgetBlueprint": asset}, "as": "had"}));
        // What the design no longer has, and what it has as something else or somewhere else: with all
        // that is in it, so nothing inside one is asked for again.
        for (name, class, parent) in there {
            let same = wanted.iter().any(|(widget, now, _)| widget.name == *name && widget.class == class && now == parent);
            let ours = mine.contains(name) || wanted.iter().any(|(widget, ..)| widget.name == *name);
            if gone.contains(&parent.as_str()) { gone.push(name); }
            else if ours && !same { gone.push(name); out.push(json!({"tool": subsystem("RemoveWidget"), "args": {"widgetBlueprint": asset, "widget": format!("$had.{}.widget", there.iter().position(|(had, ..)| had == name).unwrap_or(0))}})); }
        }
    }
    let blueprint = if had.is_none() { json!("$blueprint") } else { json!(asset) };
    let mut of: HashMap<&str, String> = HashMap::new();
    for (n, (widget, parent, at)) in wanted.iter().enumerate() {
        let kept = there.iter().position(|(name, ..)| *name == widget.name && !gone.contains(&name.as_str()));
        let here = match kept {
            Some(at) => format!("$had.{at}"),
            None => {
                let mut args = json!({"widgetBlueprint": blueprint, "widgetClass": format!("/Script/UMG.{}", widget.class), "widgetDisplayName": widget.name});
                if let Some(parent) = of.get(parent.as_str()) { args["parentWidget"] = json!(format!("{parent}.widget")); }
                if had.is_some() { args["childIndex"] = json!(at); }
                out.push(json!({"tool": subsystem("CreateAndAddWidget"), "args": args, "as": format!("w{n}")}));
                format!("$w{n}")
            }
        };
        for (what, set) in [("widget", &widget.set), ("slot", &widget.slot)] {
            if !set.is_empty() { out.push(json!({"tool": "ObjectToolset.SetProperties", "args": {"instance": format!("{here}.{what}"), "values": Value::Object(set.clone()).to_string()}})); }
        }
        of.insert(&widget.name, here);
    }
    out.push(json!({"tool": subsystem("CompileWidgetBlueprint"), "args": {"widgetBlueprint": blueprint}}));
    out
}

fn names(widget: &Widget) -> Vec<String> { std::iter::once(widget.name.clone()).chain(widget.children.iter().flat_map(names)).collect() }

/// `$font:…`, `$face:…` and `$picture:…` in what is set, as the assets they are in this game.
fn settle(widget: &mut Widget, fonts: &Value, pictures: &Value) {
    fn walk(value: &mut Value, fonts: &Value, pictures: &Value) {
        match value {
            Value::Object(map) => map.values_mut().for_each(|value| walk(value, fonts, pictures)),
            Value::Array(list) => list.iter_mut().for_each(|value| walk(value, fonts, pictures)),
            Value::String(text) => {
                if let Some(name) = text.strip_prefix("$picture:") { *value = pictures[name].clone(); }
                else if let Some(family) = text.strip_prefix("$font:") { *value = json!(fonts[family]["path"].as_str().unwrap_or("/Engine/EngineFonts/Roboto.Roboto")); }
                else if let Some((weight, slant, family)) = text.strip_prefix("$face:").and_then(|face| { let mut parts = face.splitn(3, ':'); Some((parts.next()?.parse().ok()?, parts.next()? == "true", parts.next()?)) }) {
                    *value = json!(face(weight, slant, &fonts[family]["faces"]));
                }
            }
            _ => {}
        }
    }
    for set in [&mut widget.set, &mut widget.slot] { set.values_mut().for_each(|value| walk(value, fonts, pictures)); }
    widget.children.iter_mut().for_each(|child| settle(child, fonts, pictures));
}

/// The face of a font nearest to a weight, by what the faces are called.
fn face(weight: u16, slant: bool, faces: &Value) -> String {
    let roboto = json!(["Regular", "Bold", "Italic", "Bold Italic", "Light", "Black"]);
    let faces = faces.as_array().filter(|faces| !faces.is_empty()).or(roboto.as_array()).cloned().unwrap_or_default();
    let heavy = |name: &str| {
        let name = name.to_lowercase().replace([' ', '-', '_'], "");
        [("thin", 100), ("extralight", 200), ("ultralight", 200), ("semibold", 600), ("demibold", 600), ("extrabold", 800), ("ultrabold", 800), ("light", 300), ("medium", 500), ("bold", 700), ("black", 900), ("heavy", 900)]
            .iter().find(|(word, _)| name.contains(word)).map_or(400, |(_, weight)| *weight)
    };
    faces.iter().filter_map(Value::as_str).min_by_key(|name| (name.to_lowercase().contains("italic") != slant, (i32::from(weight) - heavy(name)).abs())).unwrap_or("Regular").to_string()
}

/// How far two pictures of the same screen are apart: the share of it that looks different, and where most.
fn apart(drawn: &[u8], made: &[u8]) -> Option<(f64, String)> {
    let (drawn, made) = (image::load_from_memory(drawn).ok()?, image::load_from_memory(made).ok()?);
    let small = |picture: &image::DynamicImage| picture.resize_exact(320, 180, image::imageops::FilterType::Triangle).to_rgba8();
    let (drawn, made) = (small(&drawn), small(&made));
    let mut parts = [0_u32; 9];
    let mut off = 0_u32;
    for (x, y, a) in drawn.enumerate_pixels() {
        let b = made.get_pixel(x, y);
        // Where the design paints nothing there is nothing to hold it to.
        let most = (0..3).map(|c| (f64::from(a[c]) * f64::from(a[3]) - f64::from(b[c]) * f64::from(b[3])).abs() / 255.).fold(0., f64::max);
        if most > 40. { off += 1; parts[(y / 60).min(2) as usize * 3 + (x / 107).min(2) as usize] += 1; }
    }
    let worst = parts.iter().enumerate().max_by_key(|(_, n)| **n)?.0;
    let place = format!("{} {}", ["top", "middle", "bottom"][worst / 3], ["left", "center", "right"][worst % 3]);
    Some((f64::from(off) / (320. * 180.), place))
}

pub(super) fn make(project: &Project, link: &str, design: i64, node: &str, args: &Value, known: &mut Value) -> Result<Value> {
    let first = relay("design.get", json!({"design_id": design, "nodes": [node]}))?;
    let first: GetOut = serde_json::from_value(first).context("reading the design")?;
    let parent = first.nodes.iter().find(|found| found.id == node).and_then(|found| found.parent.clone()).ok_or_else(|| anyhow!("{link} is no frame"))?;
    // The page it is on, with all of it: what a text's colour is by itself depends on what it stands on.
    let (page, whole) = match relay("design.get", json!({"design_id": design, "page": parent})) {
        Ok(got) => (parent, got),
        Err(_) => {
            let got = relay("design.get", json!({"design_id": design}))?;
            let mut at = parent;
            while let Some(up) = got["nodes"].as_array().into_iter().flatten().find(|found| found["id"] == json!(at)).and_then(|found| found["parent"].as_str()) { at = up.to_string(); }
            (at, got)
        }
    };
    let laid = Laid::new(serde_json::from_value(whole).context("reading the design")?, &page);
    let mut plan = plan(&laid, node)?;

    let last = |field: &str| args[field].as_str().map(String::from).or_else(|| known[field].as_str().map(String::from));
    let into = last("into").ok_or_else(|| anyhow!("into is needed the first time: the folder in the game, such as /Game/UI"))?;
    let into = into.trim_end_matches('/').to_string();
    let frame = laid.scene.node(node).cloned().unwrap_or_else(|| Node::new(NodeKind::Frame));
    let name = last("name").unwrap_or_else(|| format!("WBP_{}", named(&frame)));
    let class = last("parent").unwrap_or_else(|| "/Script/UMG.UserWidget".into());
    let plain = |text: &str| !text.is_empty() && text.chars().all(|c| c.is_ascii_alphanumeric() || matches!(c, '_' | '-'));
    anyhow::ensure!(plain(&name) && into.strip_prefix('/').is_some_and(|rest| rest.split('/').all(plain)), "{into}/{name} is no place for an asset; into is written /Game/UI");
    let asset = format!("{into}/{name}");
    let file = into.strip_prefix("/Game").map(|under| project.root.join(format!("Content{under}/{name}.uasset")));
    crate::mcp::plugin_gate("ue_model", None, &file.iter().map(PathBuf::as_path).collect::<Vec<_>>())?;

    let between = Between::new(project)?;
    let (mut pictures, mut alike) = (Vec::new(), HashMap::new());
    for picture in &plan.pictures {
        let cut = laid.cut(&picture.layer, picture.alone, picture.over, SHARP * plan.scale).map_err(|why| anyhow!("a picture of {}: {why}", picture.layer))?;
        let path: &mut PathBuf = alike.entry(cut.png).or_insert_with(|| between.0.join(format!("T_{}_{}.png", name.trim_start_matches("WBP_"), picture.name)));
        pictures.push(json!({"name": picture.name, "file": path}));
    }
    for (png, path) in &alike { std::fs::write(path, png)?; }
    let ask = |action: &str, more: Value| {
        let mut ask = json!({"action": action, "asset": asset, "from": link, "replace": args["replace"], "class": class});
        ask.as_object_mut().unwrap().extend(object(more));
        python_json(&script(PY_IMPORT_UI, &ask), Duration::from_secs(600))
    };
    let looked = ask("look", json!({"families": plan.families.keys().collect::<Vec<_>>(), "pictures": pictures, "textures": format!("{into}/Textures")}))?;
    settle(&mut plan.root, &looked["fonts"], &looked["pictures"]);
    let had: Option<Had> = looked["widgets"].as_array().map(|had| had.iter().map(|one| { let of = |n: usize| one[n].as_str().unwrap_or_default().to_string(); (of(0), of(1), of(2)) }).collect());
    let mine: Vec<String> = looked["mine"].as_array().into_iter().flatten().filter_map(|one| Some(one.as_str()?.to_string())).collect();
    let all = calls(&asset, &class, &plan.root, had.as_ref(), &mine);
    let ran = toolset(project, &json!({"calls": all, "timeout_s": 600}))?;
    if let Some(wrong) = ran["results"].as_array().into_iter().flatten().enumerate().find_map(|(n, one)| Some(format!("{} ({}): {}", one["tool"].as_str()?, all.get(n).map_or(String::new(), |call| call["args"].to_string().chars().take(300).collect()), one["error"].as_str()?))) {
        bail!("{asset} is half made and was not saved: {wrong}");
    }
    let shown = capture_dir(project)?.join("widget.png");
    let styles: Vec<Value> = laid.scene.styles().styles.iter().filter(|(_, style)| style.font_size.is_some() || style.font.is_some()).map(|(name, style)| {
        let mut n = Node::new(NodeKind::Text);
        (n.font, n.font_size, n.font_weight, n.italic, n.color, n.letter_spacing) = (style.font.clone(), style.font_size, style.font_weight, style.italic, style.color.clone(), style.letter_spacing);
        let mut maker = Maker { laid: &laid, plan: Plan { scale: plan.scale, ..Plan::default() }, taken: Default::default() };
        let mut made = maker.text(&laid.scene.styles().resolve(&n), String::new(), true);
        settle(&mut made, &looked["fonts"], &Value::Null);
        json!({"Name": name, "TextStyle": {"Font": made.set["Font"], "ColorAndOpacity": made.set["ColorAndOpacity"]}})
    }).collect();
    let done = ask("finish", json!({"mine": names(&plan.root), "picture": shown, "styles": styles, "table": format!("{into}/DT_{}Text", name.trim_start_matches("WBP_"))}))?;
    known["into"] = json!(into);
    known["name"] = json!(name);
    known["parent"] = json!(class);

    let missing: Vec<&String> = plan.families.keys().filter(|family| looked["fonts"][family.as_str()]["path"].is_null()).collect();
    if !missing.is_empty() { plan.notes.push(format!("the game has no font {missing:?}, so its words are in Roboto: import the .ttf as a Font asset of that name and make it again")); }
    let mut told = json!({"asset": asset, "again": had.is_some(), "widgets": names(&plan.root).len(), "pictures": plan.pictures.len(), "saved": done["saved"], "link": link});
    if plan.scale != 1. { told["scale"] = json!(format!("drawn for {:.0} lines, made for {SCREEN:.0}: every size is {:.2} of the drawing's", SCREEN / plan.scale, plan.scale)); }
    if let (Ok(drawn), Ok(made)) = (laid.cut(node, false, laid.placed.rect(node), 1.), std::fs::read(&shown)) {
        // A part of a screen is pictured on a page of its own size, which the drawing does not have.
        let same_shape = image::load_from_memory(&made).is_ok_and(|made| (f64::from(made.width()) / f64::from(made.height().max(1)) - drawn.area.w / drawn.area.h.max(1.)).abs() < 0.05);
        if !same_shape { told["_images"] = json!([{"label": "as Unreal draws it", "path": shown}]); }
        else if let Some((share, place)) = apart(&drawn.png, &made) {
            told["differs"] = json!(format!("{:.0} % of the picture{}", share * 100., if share > 0.01 { format!(", most at the {place}") } else { String::new() }));
            // Alike, nobody has to look; else the picture is what says why.
            if share > 0.05 { told["_images"] = json!([{"label": "as Unreal draws it", "path": shown}]); }
        }
        told["picture"] = json!(shown);
    }
    for (key, value) in [("buttons", json!(plan.buttons)), ("notes", json!(plan.notes)), ("text_styles", done["table"].clone()), ("compiler", done["errors"].clone())] {
        if !value.is_null() && value != json!([]) { told[key] = value; }
    }
    Ok(told)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn laid(nodes: Value) -> Laid {
        let mut all = vec![json!({"id": "page", "kind": "page"})];
        all.extend(nodes.as_array().unwrap().iter().cloned());
        let got: GetOut = serde_json::from_value(json!({
            "design": {"id": 1, "project_id": 1, "title": "T", "rev": 1, "pages": 1, "nodes": all.len(), "created_by": "user", "created_at": "2026-12-21T00:00:00Z", "updated_at": "2026-12-21T00:00:00Z", "updated_by": "user"},
            "assets_dir": "/nowhere", "colors": {"ink": "#FFFFFF"}, "nodes": all})).unwrap();
        Laid::new(got, "page")
    }

    fn find<'a>(widget: &'a Widget, name: &str) -> &'a Widget {
        fn look<'a>(widget: &'a Widget, name: &str) -> Option<&'a Widget> { if widget.name == name { Some(widget) } else { widget.children.iter().find_map(|child| look(child, name)) } }
        look(widget, name).unwrap_or_else(|| panic!("no {name} in {:?}", names(widget)))
    }

    /// A title screen as one is drawn: a column of buttons, a mark in a corner, a bar.
    fn title() -> Laid {
        laid(json!([
            {"id": "title", "parent": "page", "kind": "frame", "w": 1280, "h": 720, "fill": "#101418"},
            {"id": "menu", "parent": "title", "kind": "frame", "x": 80, "y": 300, "w": 300, "h": 200, "fill": "#00000000", "layout": "column", "gap": 12, "items": "stretch", "h_sizing": "hug", "pin_y": "bottom"},
            {"id": "play-button", "parent": "menu", "kind": "frame", "h": 56, "w_sizing": "fill", "fill": "#C8102E", "radius": 8, "layout": "row", "justify": "center", "items": "center", "padding": [0, 16]},
            {"id": "play-label", "parent": "play-button", "kind": "text", "text": "Play", "font_size": 24, "font_weight": 700, "color": "$ink"},
            {"id": "quit-button", "parent": "menu", "kind": "frame", "h": 56, "w_sizing": "fill", "fill": "#00000000", "stroke": "#FFFFFF80", "layout": "row", "justify": "center", "items": "center"},
            {"id": "quit-label", "parent": "quit-button", "kind": "text", "text": "Quit", "font_size": 24, "color": "$ink"},
            {"id": "mark", "parent": "title", "kind": "icon", "icon": "home", "x": 1200, "y": 32, "w": 48, "h": 48, "stroke": "#FFFFFF", "pin_x": "right"},
            {"id": "health-bar", "parent": "title", "kind": "frame", "x": 40, "y": 40, "w": 400, "h": 24, "fill": "#FFFFFF33", "radius": 4},
            {"id": "health-fill", "parent": "health-bar", "kind": "rect", "w": 300, "h": 24, "fill": "#C8102E"},
            {"id": "glow", "parent": "title", "kind": "ellipse", "x": 500, "y": 100, "w": 200, "h": 100, "gradient": {"kind": "radial", "stops": [{"at": 0, "color": "#FFFFFF"}, {"at": 1, "color": "#FFFFFF00"}]}},
            {"id": "old", "parent": "title", "kind": "rect", "w": 10, "h": 10, "hidden": true}
        ]))
    }

    #[test]
    fn a_drawn_screen_becomes_unreals_own_widgets() {
        let laid = title();
        let plan = plan(&laid, "title").unwrap();
        assert_eq!((plan.root.class, plan.scale), ("CanvasPanel", 1.5));
        let screen = find(&plan.root, "Title");
        assert_eq!((screen.class, screen.slot["LayoutData"]["Anchors"]["Maximum"]["X"].as_f64()), ("Border", Some(1.)));
        // Flows, and keeps to the edge it was pinned to.
        let menu = find(&plan.root, "Menu");
        assert_eq!((menu.class, &menu.slot["LayoutData"]["Anchors"]["Minimum"]["Y"], &menu.slot["LayoutData"]["Offsets"]["Top"]), ("VerticalBox", &json!(1.), &json!(-630.)));
        assert_eq!((menu.children[0].name.as_str(), menu.children[0].class, &menu.children[0].set["HeightOverride"]), ("PlayButtonSize", "SizeBox", &json!(84.)));
        assert_eq!((&menu.children[0].slot["HorizontalAlignment"], &menu.children[1].slot["Padding"]["Top"]), (&json!("HAlign_Fill"), &json!(18.)));
        let play = find(&plan.root, "PlayButton");
        assert_eq!((play.class, &play.set["WidgetStyle"]["Normal"]["OutlineSettings"]["CornerRadii"]["X"]), ("Button", &json!(12.)));
        assert_ne!(play.set["WidgetStyle"]["Hovered"]["TintColor"], play.set["WidgetStyle"]["Normal"]["TintColor"]);
        assert_eq!((&play.children[0].slot["HorizontalAlignment"], &play.children[0].slot["Padding"]["Left"]), (&json!("HAlign_Center"), &json!(24.)));
        let label = find(&plan.root, "PlayLabel");
        assert_eq!((label.class, &label.set["Text"], &label.set["Font"]["Size"], &label.set["ColorAndOpacity"]["SpecifiedColor"]["R"]), ("TextBlock", &json!("Play"), &json!(27.), &json!(1.)));
        assert_eq!(plan.buttons, ["PlayButton", "QuitButton"]);
        let health = find(&plan.root, "HealthBar");
        assert_eq!((health.class, &health.set["Percent"], health.children.len()), ("ProgressBar", &json!(0.75), 0));
        // Only what Unreal has no words for is a picture, and it stands where it is seen.
        assert_eq!(plan.pictures.iter().map(|picture| picture.layer.as_str()).collect::<Vec<_>>(), ["mark", "glow"]);
        let mark = find(&plan.root, "Mark");
        assert_eq!((mark.class, &mark.slot["LayoutData"]["Anchors"]["Minimum"]["X"]), ("Image", &json!(1.)));
        assert!(plan.notes.is_empty(), "{:?}", plan.notes);
        assert!(!names(&plan.root).contains(&"Old".to_string()));
    }

    #[test]
    fn a_rows_room_goes_where_justify_puts_it() {
        let row = |justify: &str| {
            let laid = laid(json!([
                {"id": "bar", "parent": "page", "kind": "frame", "w": 600, "h": 40, "layout": "row", "justify": justify},
                {"id": "a", "parent": "bar", "kind": "text", "text": "A", "align_self": "end"},
                {"id": "b", "parent": "bar", "kind": "text", "text": "B"}
            ]));
            let plan = plan(&laid, "bar").unwrap();
            fn holds(widget: &Widget) -> Option<&Widget> { if widget.class == "HorizontalBox" { Some(widget) } else { widget.children.iter().find_map(holds) } }
            let line = holds(&plan.root).unwrap();
            assert_eq!(line.children.iter().find(|w| w.name == "A").unwrap().slot["VerticalAlignment"], json!("VAlign_Bottom"));
            line.children.iter().map(|w| if w.class == "Spacer" { w.slot["Size"]["Value"].as_f64().unwrap() } else { 0. }).collect::<Vec<_>>()
        };
        assert_eq!((row("space_between"), row("space_around"), row("space_evenly")), (vec![0., 1., 0.], vec![0.5, 0., 1., 0., 0.5], vec![1., 0., 1., 0., 1.]));
    }

    #[test]
    fn what_is_left_out_is_said() {
        let laid = laid(json!([
            {"id": "hud", "parent": "page", "kind": "frame", "w": 1920, "h": 1080, "fill": "#00000000"},
            {"id": "a", "parent": "hud", "kind": "rect", "w": 100, "h": 40, "shadow": {"y": 4, "blur": 8, "color": "#000000"}, "text": "Ammo"},
            {"id": "b", "parent": "hud", "kind": "text", "x": 300, "text": "12 of 30", "runs": [{"start": 0, "end": 2, "font_size": 40}]},
        ]));
        let plan = plan(&laid, "hud").unwrap();
        assert!(plan.notes[0].contains("no layer of the screen is pinned"));
        assert!(plan.notes.iter().any(|note| note.starts_with("a: its shadow")) && plan.notes.iter().any(|note| note.starts_with("b: its parts")), "{:?}", plan.notes);
        let stack = find(&plan.root, "AStack");
        assert_eq!((stack.class, stack.children[0].class, stack.children[1].name.as_str()), ("Overlay", "Image", "AText"));
        // A frame nobody sees is only where its layers are.
        assert_eq!((find(&plan.root, "Hud").class, plan.scale), ("CanvasPanel", 1.));
    }

    #[test]
    fn a_second_time_keeps_what_was_made_and_what_was_added() {
        let plan = plan(&title(), "title").unwrap();
        let fresh = calls("/Game/UI/WBP_Title", "/Script/UMG.UserWidget", &plan.root, None, &[]);
        assert_eq!((&fresh[0]["tool"], &fresh[0]["args"]["folderPath"]), (&json!("WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint"), &json!("/Game/UI")));
        // Every name used was given by an earlier call.
        let mut given = std::collections::HashSet::new();
        for call in &fresh {
            for word in call["args"].as_object().unwrap().values().filter_map(Value::as_str).filter_map(|text| text.strip_prefix('$')) { assert!(given.contains(word.split('.').next().unwrap()), "{call}"); }
            if let Some(name) = call["as"].as_str() { given.insert(name.to_string()); }
        }
        let created = |calls: &[Value]| calls.iter().filter(|call| call["tool"].as_str().unwrap().ends_with("CreateAndAddWidget")).map(|call| call["args"]["widgetDisplayName"].as_str().unwrap().to_string()).collect::<Vec<_>>();
        assert_eq!(created(&fresh), names(&plan.root));

        fn walk(widget: &Widget, parent: &str, out: &mut Had) { out.push((widget.name.clone(), widget.class.into(), parent.into())); for child in &widget.children { walk(child, &widget.name, out); } }
        let mut had = Vec::new();
        walk(&plan.root, "", &mut had);
        let mine = names(&plan.root);
        // Somebody added one, the design lost one, and one is another kind now.
        had.push(("Credits".into(), "TextBlock".into(), "Menu".into()));
        had.push(("Gone".into(), "Border".into(), "Menu".into()));
        had.push(("GoneText".into(), "TextBlock".into(), "Gone".into()));
        had.iter_mut().find(|(name, ..)| name == "HealthBar").unwrap().1 = "Border".into();
        let again = calls("/Game/UI/WBP_Title", "", &plan.root, Some(&had), &[mine, vec!["Gone".into(), "GoneText".into()]].concat());
        assert_eq!(created(&again), ["HealthBar"]);
        let removed: Vec<usize> = again.iter().filter(|call| call["tool"].as_str().unwrap().ends_with("RemoveWidget")).map(|call| call["args"]["widget"].as_str().unwrap().split('.').nth(1).unwrap().parse().unwrap()).collect();
        assert_eq!(removed.iter().map(|at| had[*at].0.as_str()).collect::<Vec<_>>(), ["HealthBar", "Gone"], "Credits is somebody's");
    }

    #[test]
    fn fonts_faces_names_and_pictures_are_the_games() {
        let mut one = widget("A".into(), "TextBlock");
        one.set = object(json!({"Font": {"FontObject": "$font:Geist", "TypefaceFontName": "$face:600:false:Geist"}, "Brush": {"ResourceObject": "$picture:Mark"}}));
        let mut other = one.clone();
        settle(&mut one, &json!({}), &json!({"Mark": "/Game/UI/T.T"}));
        assert_eq!((&one.set["Font"]["FontObject"], &one.set["Font"]["TypefaceFontName"], &one.set["Brush"]["ResourceObject"]), (&json!("/Engine/EngineFonts/Roboto.Roboto"), &json!("Bold"), &json!("/Game/UI/T.T")));
        settle(&mut other, &json!({"Geist": {"path": "/Game/UI/F_Geist.F_Geist", "faces": ["Regular", "Semi Bold", "Bold"]}}), &Value::Null);
        assert_eq!((&other.set["Font"]["FontObject"], &other.set["Font"]["TypefaceFontName"]), (&json!("/Game/UI/F_Geist.F_Geist"), &json!("Semi Bold")));
        let called = |id: &str, name: Option<&str>| { let mut n = Node::new(NodeKind::Frame); (n.id, n.name) = (id.into(), name.map(Into::into)); named(&n) };
        assert_eq!((called("play-button", Some("Big one")), called("frame-12", Some("Play button")), called("3d", None)), ("PlayButton".into(), "PlayButton".into(), "W3d".into()));
    }

    /// What a screen would cost an agent that made it by hand: `cargo test -p relay-cli what_a_screen -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn what_a_screen_costs() {
        let mut nodes = vec![json!({"id": "settings", "parent": "page", "kind": "frame", "w": 1920, "h": 1080, "fill": "#101418"}),
            json!({"id": "list", "parent": "settings", "kind": "frame", "x": 200, "y": 160, "w": 900, "h": 800, "fill": "#00000000", "layout": "column", "gap": 12, "items": "stretch"})];
        for n in 0..12 {
            nodes.push(json!({"id": format!("row-{n}-button"), "parent": "list", "kind": "frame", "h": 56, "w_sizing": "fill", "fill": "#FFFFFF14", "radius": 8, "layout": "row", "justify": "space_between", "items": "center", "padding": [0, 24]}));
            nodes.push(json!({"id": format!("row-{n}-label"), "parent": format!("row-{n}-button"), "kind": "text", "text": "Subtitle size", "font_size": 26, "color": "#FFFFFF"}));
            nodes.push(json!({"id": format!("row-{n}-value"), "parent": format!("row-{n}-button"), "kind": "text", "text": "Large", "font_size": 26, "color": "#C8CDD2"}));
            nodes.push(json!({"id": format!("row-{n}-more"), "parent": format!("row-{n}-button"), "kind": "icon", "icon": "chevron-right", "w": 24, "h": 24, "stroke": "#FFFFFF"}));
        }
        let layers = nodes.len();
        let started = std::time::Instant::now();
        let laid = laid(json!(nodes));
        let plan = plan(&laid, "settings").unwrap();
        for picture in &plan.pictures { laid.cut(&picture.layer, picture.alone, picture.over, SHARP).unwrap(); }
        let calls = calls("/Game/UI/WBP_Settings", "/Script/UMG.UserWidget", &plan.root, None, &[]);
        println!("{layers} layers, {} widgets, {} pictures, {} calls of {} bytes, {:.1} ms", names(&plan.root).len(), plan.pictures.len(), calls.len(), json!(calls).to_string().len(), started.elapsed().as_secs_f64() * 1000.);
    }

    #[test]
    fn two_pictures_are_compared_where_the_design_paints() {
        let picture = |left: [u8; 4], right: [u8; 4]| {
            let mut out = image::RgbaImage::from_pixel(320, 180, image::Rgba(left));
            for y in 0..60 { for x in 240..320 { out.put_pixel(x, y, image::Rgba(right)); } }
            let mut bytes = std::io::Cursor::new(Vec::new());
            image::DynamicImage::ImageRgba8(out).write_to(&mut bytes, image::ImageFormat::Png).unwrap();
            bytes.into_inner()
        };
        let red = picture([200, 0, 0, 255], [200, 0, 0, 255]);
        assert_eq!(apart(&red, &red).unwrap().0, 0.);
        let (share, place) = apart(&red, &picture([200, 0, 0, 255], [0, 0, 200, 255])).unwrap();
        assert!((share - 0.083).abs() < 0.01 && place == "top right", "{share} {place}");
    }
}
