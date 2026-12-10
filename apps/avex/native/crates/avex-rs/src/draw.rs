//! What screens draw with: rounded boxes, soft shadows, arcs, text, icons and pictures, in layout
//! units. A unit is 1/390 of a phone's width (the design canvas's artboards are 390 wide), so a
//! layout written once fits every phone; a wide desktop window keeps phone proportions.
//!
//! Copied from Relay Code (`apps/relay-code/native/crates/relay-code/src/draw.rs`, itself Leaf's and
//! Tally RS's), trimmed for Avex RS's shell: pictures only as covers (progress photos), no rich runs, no text-size setting. Added for Avex: letter spacing
//! ([`Text::track`]), the faces of Avex's type ramp, and stroked paths ([`Canvas::stroke_path`])
//! for sparklines.
//!
//! Everything pushed here becomes one [`Inst`]; nothing touches the GPU until
//! [`crate::gfx::Gfx::render`]. Clip regions split the list into [`Batch`]es.

use std::collections::HashMap;

use crate::gfx::{self, AtlasUpload, Batch, Globals, Inst};
use crate::glyphs;

/// Width of every layout, in units.
pub const WIDTH: f32 = 390.0;

#[derive(Clone, Copy, PartialEq, Debug)]
pub struct Rgba(pub [u8; 4]);

impl Rgba {
    pub const fn hex(rgb: u32) -> Rgba {
        Rgba([(rgb >> 16) as u8, (rgb >> 8) as u8, rgb as u8, 255])
    }
    /// From Android's 0xAARRGGBB.
    pub const fn argb(c: u32) -> Rgba {
        Rgba([(c >> 16) as u8, (c >> 8) as u8, c as u8, (c >> 24) as u8])
    }
    pub const WHITE: Rgba = Rgba::hex(0xFFFFFF);
    pub const CLEAR: Rgba = Rgba([0, 0, 0, 0]);

    /// The same colour at `a` opacity (0 to 1) of what it had.
    pub fn a(self, a: f32) -> Rgba {
        let [r, g, b, alpha] = self.0;
        Rgba([r, g, b, (alpha as f32 * a.clamp(0.0, 1.0)).round() as u8])
    }

    pub fn mix(self, other: Rgba, t: f32) -> Rgba {
        let t = t.clamp(0.0, 1.0);
        let m = |a: u8, b: u8| (a as f32 + (b as f32 - a as f32) * t).round() as u8;
        Rgba([
            m(self.0[0], other.0[0]),
            m(self.0[1], other.0[1]),
            m(self.0[2], other.0[2]),
            m(self.0[3], other.0[3]),
        ])
    }

    pub fn rgb_f32(self) -> [f32; 3] {
        [
            self.0[0] as f32 / 255.0,
            self.0[1] as f32 / 255.0,
            self.0[2] as f32 / 255.0,
        ]
    }
}

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Align {
    Left,
    Center,
    Right,
}

/// The faces, all bundled (`assets/fonts`): Geist 400/500/600/700 (sans), Noto Serif regular and
/// italic, Geist Mono 400/500.
#[derive(Clone, Copy, PartialEq, Eq, Hash, Debug)]
pub enum Weight {
    Regular = 0,
    Medium = 1,
    Semi = 2,
    Bold = 3,
    Serif = 4,
    Mono = 5,
    MonoMedium = 6,
    SerifItalic = 7,
    /// Geist has no italic: the slanted sans of the ramp's "aside" (Kotlin's `bodySmall` italic, the
    /// plan line and notes) is Noto Sans Italic.
    Aside = 8,
}

/// How many faces the canvas holds ([`Weight`]).
pub const FACES: usize = 9;

/// How a run of text is set. Text is placed by the top of its line box (`size` × `line`).
#[derive(Clone, Copy, Debug)]
pub struct Text {
    pub size: f32,
    pub weight: Weight,
    pub color: Rgba,
    pub align: Align,
    /// Line height as a multiple of the size.
    pub line: f32,
    /// Letter spacing, in units, added after every character.
    pub track: f32,
}

impl Text {
    pub fn new(size: f32, color: Rgba) -> Text {
        Text {
            size,
            weight: Weight::Regular,
            color,
            align: Align::Left,
            line: 1.3,
            track: 0.0,
        }
    }
    pub fn track(mut self, t: f32) -> Text {
        self.track = t;
        self
    }
    pub fn medium(mut self) -> Text {
        self.weight = Weight::Medium;
        self
    }
    pub fn semi(mut self) -> Text {
        self.weight = Weight::Semi;
        self
    }
    pub fn face(mut self, w: Weight) -> Text {
        self.weight = w;
        self
    }
    pub fn center(mut self) -> Text {
        self.align = Align::Center;
        self
    }
    pub fn right(mut self) -> Text {
        self.align = Align::Right;
        self
    }
    pub fn color(mut self, c: Rgba) -> Text {
        self.color = c;
        self
    }
    /// The same style at another size (the design's one-off sizes: b-l at 15).
    pub fn size_to(mut self, size: f32) -> Text {
        self.size = size;
        self
    }
    pub fn line(mut self, l: f32) -> Text {
        self.line = l;
        self
    }
    /// Height of one line, in units.
    pub fn lh(&self) -> f32 {
        self.size * self.line
    }
}

#[derive(Clone, Copy)]
struct Glyph {
    uv: [f32; 4],
    w: f32,
    h: f32,
    left: f32,
    /// Distance from the baseline down to the glyph's bottom edge (negative above it).
    bottom: f32,
    advance: f32,
}

#[derive(Clone, Copy)]
struct Picture {
    uv: [f32; 4],
    w: u32,
    h: u32,
    /// The part of the atlas it holds (x, y, w, h): at least the picture, kept whole for the
    /// next picture when this one is evicted.
    slot: [u32; 4],
    /// The last frame that drew it.
    used: u64,
}

/// The picture atlas's room. Pictures go on shelves; when there is no room, the picture drawn
/// longest ago, and not lately, gives up its slot (nearly every picture is the same size, so a
/// slot fits the next one). A picture drawn this frame or the last is never evicted, so the set a
/// page shows stays put however many others come and go.
struct ImageAtlas {
    size: u32,
    /// Next free place: x, y, and the height of the shelf being filled.
    shelf: (u32, u32, u32),
    /// Slots given up by evicted pictures.
    free: Vec<[u32; 4]>,
    pics: HashMap<String, Picture>,
    /// The frame being drawn (counted by [`Canvas::begin`]).
    frame: u64,
}

impl ImageAtlas {
    fn new(size: u32) -> ImageAtlas {
        ImageAtlas { size, shelf: (1, 1, 0), free: Vec::new(), pics: HashMap::new(), frame: 0 }
    }

    fn reset(&mut self) {
        self.shelf = (1, 1, 0);
        self.free.clear();
        self.pics.clear();
    }

    fn shelf_place(&mut self, w: u32, h: u32) -> Option<[u32; 4]> {
        let (mut x, mut y, mut row) = self.shelf;
        if x + w + 1 > self.size {
            x = 1;
            y += row + 1;
            row = 0;
        }
        if x + w + 1 > self.size || y + h + 1 > self.size {
            return None;
        }
        self.shelf = (x + w + 1, y, row.max(h));
        Some([x, y, w, h])
    }

    /// Room for a `w`×`h` picture under `key`, evicting only pictures last drawn before frame
    /// `keep_from`. None when everything that could make room is still being drawn.
    /// As [`Self::place`], in a slot at least `slot` big: pictures of one kind reserve one slot
    /// size, so the slot one gives up always fits the next.
    fn place_in(&mut self, key: &str, w: u32, h: u32, slot: (u32, u32), keep_from: u64) -> Option<[u32; 4]> {
        let (sw, sh) = (slot.0.max(w), slot.1.max(h));
        let fits = |s: &[u32; 4]| s[2] >= sw && s[3] >= sh;
        let slot = if let Some(i) = (0..self.free.len()).filter(|&i| fits(&self.free[i])).min_by_key(|&i| self.free[i][2] * self.free[i][3]) {
            Some(self.free.swap_remove(i))
        } else if let Some(s) = self.shelf_place(sw, sh) {
            Some(s)
        } else if let Some(old) = self
            .pics
            .iter()
            .filter(|(_, p)| p.used < keep_from && fits(&p.slot))
            .min_by_key(|(_, p)| (p.used, p.slot[2] * p.slot[3]))
            .map(|(k, _)| k.clone())
        {
            self.pics.remove(&old).map(|p| p.slot)
        } else if self.pics.values().all(|p| p.used < keep_from) {
            // Nothing on screen, yet no single slot fits (an odd size): start the atlas over.
            self.reset();
            self.shelf_place(sw, sh)
        } else {
            None
        }?;
        let s = self.size as f32;
        let (x, y) = (slot[0], slot[1]);
        let uv = [(x as f32 + 0.5) / s, (y as f32 + 0.5) / s, (x + w) as f32 / s - 0.5 / s, (y + h) as f32 / s - 0.5 / s];
        self.pics.insert(key.to_string(), Picture { uv, w, h, slot, used: self.frame });
        Some([x, y, w, h])
    }
}

/// An RGBA picture at half its width and height, each pixel the average of the four it stands for.
fn half_size(w: u32, h: u32, pixels: &[u8]) -> (u32, u32, Vec<u8>) {
    let (hw, hh) = (w / 2, h / 2);
    let row = (w * 4) as usize;
    let mut out = Vec::with_capacity((hw * hh * 4) as usize);
    for y in 0..hh as usize {
        let top = &pixels[2 * y * row..];
        let bottom = &pixels[(2 * y + 1) * row..];
        for x in 0..hw as usize {
            let i = 8 * x;
            for c in 0..4 {
                let sum = top[i + c] as u32 + top[i + 4 + c] as u32 + bottom[i + c] as u32 + bottom[i + 4 + c] as u32;
                out.push(((sum + 2) / 4) as u8);
            }
        }
    }
    (hw, hh, out)
}

/// A decoded picture waiting for room: its key, size, the slot it reserves, and its pixels.
type Waiting = (String, u32, u32, (u32, u32), Vec<u8>);

/// How many decoded pictures may wait for room in the atlas.
const MAX_WAITING: usize = 6;

/// Past this shelf, the glyph atlas starts over at the next frame's start: a frame's new glyphs
/// fit in the quarter left.
const GLYPHS_START_OVER: u32 = gfx::ATLAS_SIZE * 3 / 4;

/// How something drawn over the page leaves once its page stops drawing it ([`Canvas::region`]).
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Exit {
    /// Off the bottom of the screen, the way it came (a sheet), its scrim fading as it goes.
    Down { scrim: Rgba },
    /// Fading where it stands, sinking a little (a dialog, a menu), its scrim with it.
    Fade { scrim: Rgba },
}

/// What a region drew the last time it was on screen: enough to draw it again, moved, with no
/// page behind it any more.
struct Region {
    name: &'static str,
    exit: Exit,
    insts: Vec<Inst>,
    /// Runs of `insts` with the clip each was drawn under.
    runs: Vec<(Option<[u32; 4]>, u32)>,
    /// Its topmost pixel.
    top: f32,
    /// The frame it was last drawn in, and the glyph atlas it was drawn from.
    frame: u64,
    atlas: u32,
}

/// A sheet leaves in this long, a dialog in [`EXIT_FADE_MS`]: faster than they came in (240 ms).
pub const EXIT_DOWN_MS: u32 = 200;
pub const EXIT_FADE_MS: u32 = 150;

pub struct Canvas {
    pub insts: Vec<Inst>,
    pub batches: Vec<Batch>,
    pub uploads: Vec<AtlasUpload>,
    /// Pictures for the GPU's image atlas (progress photos).
    pub image_uploads: Vec<AtlasUpload>,
    images: ImageAtlas,
    /// Decoded pictures with no room yet: placed at the end of a frame that leaves some.
    image_waiting: Vec<Waiting>,
    /// The glyph atlas started over mid-frame, or a waiting picture was placed: draw another.
    late: bool,
    fonts: [fontdue::Font; FACES],
    glyphs: HashMap<(u8, u16, u16), Glyph>,
    icons: HashMap<(&'static str, u16, u16), Glyph>,
    /// Stroked paths (sparklines), by their key and size in pixels.
    paths: HashMap<(String, u16, u16), Glyph>,
    shelf_x: u32,
    shelf_y: u32,
    shelf_h: u32,
    clips: Vec<[f32; 4]>,
    /// Regions open now (their name, how they leave, where they began), and what each drew the
    /// last time it showed ([`Self::region`]).
    open: Vec<(&'static str, Exit, usize)>,
    regions: Vec<Region>,
    frame_no: u64,
    /// Counts the glyph atlas starting over: a region drawn from an older one is not replayed.
    atlas_gen: u32,
    /// Target size in pixels.
    pub px_w: f32,
    pub px_h: f32,
    /// Pixels per unit.
    pub u: f32,
    /// The most pixels per unit: a phone's look for this screen's density, so a tablet or a
    /// window keeps a phone-sized column, centred, rather than scaling it up (D9). Unbounded
    /// when the density is unknown.
    pub max_u: f32,
    /// Layout height in units (the width is always [`WIDTH`]).
    pub h: f32,
    /// Space at the top and bottom that the system draws over (status bar, gesture bar), in units.
    pub inset_top: f32,
    pub inset_bottom: f32,
    /// Added to every y drawn, in units: a scrolled region sets it.
    pub dy: f32,
    /// Multiplies every alpha. Screens fade by setting it.
    pub fade: f32,
    pub globals: Globals,
}

impl Canvas {
    pub fn new(fonts: [&[u8]; FACES]) -> Canvas {
        let load = |bytes: &[u8]| {
            fontdue::Font::from_bytes(
                bytes,
                fontdue::FontSettings {
                    scale: 48.0,
                    ..Default::default()
                },
            )
            .expect("the bundled font is valid")
        };
        Canvas {
            insts: Vec::with_capacity(4096),
            batches: Vec::with_capacity(16),
            uploads: Vec::new(),
            image_uploads: Vec::new(),
            images: ImageAtlas::new(gfx::IMAGES_SIZE),
            image_waiting: Vec::new(),
            late: false,
            fonts: fonts.map(load),
            glyphs: HashMap::with_capacity(512),
            icons: HashMap::with_capacity(64),
            paths: HashMap::new(),
            shelf_x: 1,
            shelf_y: 1,
            shelf_h: 0,
            clips: Vec::new(),
            open: Vec::new(),
            regions: Vec::new(),
            frame_no: 0,
            atlas_gen: 0,
            px_w: 1.0,
            px_h: 1.0,
            u: 1.0,
            max_u: f32::INFINITY,
            h: 844.0,
            inset_top: 0.0,
            inset_bottom: 0.0,
            dy: 0.0,
            fade: 1.0,
            globals: Globals {
                screen: [1.0, 1.0],
                _pad: [0.0; 2],
            },
        }
    }

    /// Start a frame for a target of this many pixels. Insets are in pixels.
    pub fn begin(&mut self, px_w: f32, px_h: f32, inset_top: f32, inset_bottom: f32) {
        self.insts.clear();
        self.batches.clear();
        self.batches.push(Batch {
            start: 0,
            end: 0,
            clip: None,
        });
        self.clips.clear();
        self.open.clear();
        self.frame_no += 1;
        self.px_w = px_w;
        self.px_h = px_h;
        self.u = (px_w / WIDTH).min(px_h / 700.0).min(self.max_u).max(0.1);
        self.h = px_h / self.u;
        self.inset_top = inset_top / self.u;
        self.inset_bottom = inset_bottom / self.u;
        self.dy = 0.0;
        self.fade = 1.0;
        self.globals.screen = [px_w, px_h];
        // A glyph atlas filling up starts over here, between frames, rather than in the middle of
        // one: there, what the frame had already queued would point at slots being reused.
        if self.shelf_y > GLYPHS_START_OVER {
            self.reset_glyphs();
        }
    }

    /// Forget every glyph and icon in the atlas; they are rasterised again as they are asked for.
    fn reset_glyphs(&mut self) {
        self.glyphs.clear();
        self.icons.clear();
        self.paths.clear();
        self.atlas_gen = self.atlas_gen.wrapping_add(1);
        (self.shelf_x, self.shelf_y, self.shelf_h) = (1, 1, 0);
    }

    // Pictures

    /// Put a picture (RGBA, row by row) in the atlas under `key`. False when there is no room
    /// yet: it waits, and takes the slot of a picture no longer drawn at the end of a frame
    /// ([`Self::take_late_pictures`] then says so). Pictures drawn this frame or the last are
    /// never evicted for it.
    pub fn add_image(&mut self, key: &str, w: u32, h: u32, pixels: Vec<u8>) -> bool {
        self.add_image_slot(key, w, h, (w, h), pixels)
    }

    /// [`Self::add_image`] in a slot at least `slot` big (pixels, at full size): a reader's page
    /// tiles all reserve one tile's room, covers one cover's.
    pub fn add_image_slot(&mut self, key: &str, w: u32, h: u32, slot: (u32, u32), pixels: Vec<u8>) -> bool {
        if self.images.pics.contains_key(key) {
            return true;
        }
        let (sw, sh) = (slot.0.max(w), slot.1.max(h));
        if w == 0 || h == 0 || sw + 2 > self.images.size || sh + 2 > self.images.size || pixels.len() != (w * h * 4) as usize {
            return false;
        }
        // An atlas smaller than the full one (a GPU that stops at 2048) holds only four
        // full-size pictures, fewer than Goals shows at once: there each is kept at half size,
        // so four times as many fit. They are drawn at the same size on screen (by their place
        // in the atlas, not their pixels), only a little softer.
        let half = self.images.size < gfx::IMAGES_SIZE && w >= 2 && h >= 2;
        let (w, h, pixels) = if half { half_size(w, h, &pixels) } else { (w, h, pixels) };
        let slot = if half { (sw / 2, sh / 2) } else { (sw, sh) };
        let keep_from = self.images.frame.saturating_sub(1);
        if let Some([x, y, w, h]) = self.images.place_in(key, w, h, slot, keep_from) {
            self.image_waiting.retain(|(k, ..)| k != key);
            self.image_uploads.push(AtlasUpload { x, y, w, h, pixels });
            return true;
        }
        self.image_waiting.retain(|(k, ..)| k != key);
        if self.image_waiting.len() >= MAX_WAITING {
            self.image_waiting.remove(0);
        }
        self.image_waiting.push((key.to_string(), w, h, slot, pixels));
        false
    }

    pub fn has_image(&self, key: &str) -> bool {
        self.images.pics.contains_key(key)
    }

    /// Decoded and waiting for room in the atlas (asking for it again would decode it again).
    pub fn image_waiting(&self, key: &str) -> bool {
        self.image_waiting.iter().any(|(k, ..)| k == key)
    }

    /// The GPU's picture atlas is `size` pixels a side (smaller than [`gfx::IMAGES_SIZE`] on
    /// some phones): pictures are placed in that much room from now on. Set once the GPU is up,
    /// before the first frame; a change empties the atlas, and pictures come back as they are
    /// asked for.
    pub fn set_images_size(&mut self, size: u32) {
        if size != self.images.size {
            let frame = self.images.frame;
            self.images = ImageAtlas::new(size);
            self.images.frame = frame;
            self.image_waiting.clear();
            self.image_uploads.clear();
        }
    }

    /// Empty the picture atlas; pictures are added again as they are asked for.
    pub fn clear_images(&mut self) {
        self.images.reset();
        self.image_waiting.clear();
    }

    /// A picture about to be drawn: its place, marked as drawn this frame.
    fn picture(&mut self, key: &str) -> Option<Picture> {
        let frame = self.images.frame;
        let p = self.images.pics.get_mut(key)?;
        p.used = frame;
        Some(*p)
    }

    /// Draw the picture `key` cropped to fill a rounded rectangle, as `ContentScale.Crop` does.
    #[allow(clippy::too_many_arguments)]
    pub fn image_cover(&mut self, key: &str, x: f32, y: f32, w: f32, h: f32, radius: f32, tint: Rgba) -> bool {
        self.image_cover_at(key, x, y, w, h, radius, tint, (0.5, 0.5))
    }

    /// As [`Canvas::image_cover`], keeping the part of the picture at `focus` (0 to 1 across and
    /// down) when it is cropped: (0.5, 0.1) keeps the top, where a studio picture's object sits.
    #[allow(clippy::too_many_arguments)]
    pub fn image_cover_at(&mut self, key: &str, x: f32, y: f32, w: f32, h: f32, radius: f32, tint: Rgba, focus: (f32, f32)) -> bool {
        let Some(p) = self.picture(key) else { return false };
        let [u0, v0, u1, v1] = p.uv;
        let (iw, ih) = (p.w as f32, p.h as f32);
        let (box_a, img_a) = (w / h.max(0.01), iw / ih);
        let (mut a, mut b, mut c, mut d) = (u0, v0, u1, v1);
        if img_a > box_a {
            // Wider than the box: keep the middle across.
            let keep = (u1 - u0) * box_a / img_a;
            a = u0 + (u1 - u0 - keep) * focus.0.clamp(0.0, 1.0);
            c = a + keep;
        } else {
            let keep = (v1 - v0) * img_a / box_a;
            b = v0 + (v1 - v0 - keep) * focus.1.clamp(0.0, 1.0);
            d = b + keep;
        }
        let u = self.u;
        let col = self.col(tint);
        self.insts.push(Inst {
            rect: [self.x0() + x * u, (y + self.dy) * u, w * u, h * u],
            uv: [a, b, c, d],
            c0: col,
            c1: col,
            p: [radius * u, 0.0, 0.0, gfx::KIND_IMAGE],
            e: [0.0; 4],
        });
        true
    }

    /// Close the last batch. Call once the frame is drawn.
    pub fn finish(&mut self) {
        let n = self.insts.len() as u32;
        if let Some(b) = self.batches.last_mut() {
            b.end = n;
        }
        self.images.frame += 1;
        // Pictures waiting for room take the slots of pictures this frame did not draw.
        if !self.image_waiting.is_empty() {
            let frame = self.images.frame;
            for (key, w, h, slot, pixels) in std::mem::take(&mut self.image_waiting) {
                match self.images.place_in(&key, w, h, slot, frame) {
                    Some([x, y, w, h]) => {
                        self.image_uploads.push(AtlasUpload { x, y, w, h, pixels });
                        self.late = true;
                    }
                    None => self.image_waiting.push((key, w, h, slot, pixels)),
                }
            }
        }
    }

    /// True once after the glyph atlas had to start over in the middle of a frame (text queued
    /// before it would show garbled): the host should draw another frame.
    pub fn take_late(&mut self) -> bool {
        std::mem::take(&mut self.late)
    }

    /// Left edge of the layout column, in pixels: centred when the target is wider.
    fn x0(&self) -> f32 {
        ((self.px_w - WIDTH * self.u) * 0.5).max(0.0)
    }

    /// Where the drawing stands, for [`Self::move_since`]: what is drawn after it can be moved.
    pub fn mark(&self) -> usize {
        self.insts.len()
    }

    /// Moves everything drawn since `mark` by (`dx`, `dy`) units, scales it by `scale` about
    /// `pivot` (content units, as drawn) and multiplies its alpha by `alpha`: how motion reaches
    /// what is already drawn (a key under a finger, a page coming in, a row landing). Clips
    /// opened since the mark move with it; they are not scaled.
    pub fn move_since(&mut self, mark: usize, dx: f32, dy: f32, scale: f32, pivot: (f32, f32), alpha: f32) {
        if mark >= self.insts.len() || (dx == 0.0 && dy == 0.0 && scale == 1.0 && alpha >= 1.0) {
            return;
        }
        let u = self.u;
        let (px, py) = (self.x0() + pivot.0 * u, (pivot.1 + self.dy) * u);
        let (mx, my) = (dx * u, dy * u);
        let a = alpha.clamp(0.0, 1.0);
        for i in &mut self.insts[mark..] {
            if scale != 1.0 {
                i.rect[0] = px + (i.rect[0] - px) * scale;
                i.rect[1] = py + (i.rect[1] - py) * scale;
                i.rect[2] *= scale;
                i.rect[3] *= scale;
                i.p[0] *= scale;
                i.p[1] *= scale;
                i.p[2] *= scale;
            }
            i.rect[0] += mx;
            i.rect[1] += my;
            if a < 1.0 {
                i.c0[3] = (i.c0[3] as f32 * a).round() as u8;
                i.c1[3] = (i.c1[3] as f32 * a).round() as u8;
            }
        }
        if mx != 0.0 || my != 0.0 {
            for b in self.batches.iter_mut().filter(|b| b.start as usize >= mark) {
                if let Some(c) = &mut b.clip {
                    let (x, y) = (c[0] as f32 + mx, c[1] as f32 + my);
                    // A clip pushed past the top or left edge loses what is off screen.
                    c[2] = (c[2] as f32 + x.min(0.0)).max(0.0) as u32;
                    c[3] = (c[3] as f32 + y.min(0.0)).max(0.0) as u32;
                    c[0] = x.max(0.0).round() as u32;
                    c[1] = y.max(0.0).round() as u32;
                }
            }
        }
    }

    // Regions: what leaves with an animation of its own

    /// What is drawn from here to [`Self::region_end`] is the region `name` (a sheet, a dialog):
    /// the frame after its page stops drawing it, [`Self::exits`] draws it once more on its way
    /// out, so a page closes one by simply not drawing it, whatever closed it. One of a name
    /// shows at a time. Draw its scrim before this and name it in `exit`.
    pub fn region(&mut self, name: &'static str, exit: Exit) {
        self.open.retain(|o| o.0 != name);
        self.open.push((name, exit, self.insts.len()));
    }

    /// The region `name` is drawn. One left open ends where [`Self::exits`] is called.
    pub fn region_end(&mut self, name: &'static str) {
        let Some(at) = self.open.iter().position(|o| o.0 == name) else { return };
        let (_, exit, mark) = self.open.remove(at);
        let mark = mark.min(self.insts.len());
        let n = self.insts.len() as u32;
        let slot = match self.regions.iter().position(|r| r.name == name) {
            Some(i) => i,
            None => {
                self.regions.push(Region { name, exit, insts: Vec::new(), runs: Vec::new(), top: 0.0, frame: 0, atlas: 0 });
                self.regions.len() - 1
            }
        };
        let r = &mut self.regions[slot];
        r.exit = exit;
        r.frame = self.frame_no;
        r.atlas = self.atlas_gen;
        r.insts.clear();
        r.insts.extend_from_slice(&self.insts[mark..]);
        r.runs.clear();
        let last = self.batches.len().saturating_sub(1);
        for (k, b) in self.batches.iter().enumerate() {
            // The batch being filled has no end yet.
            let end = if k == last { n } else { b.end };
            let (from, to) = (b.start.max(mark as u32), end);
            if to > from {
                r.runs.push((b.clip, to - from));
            }
        }
        r.top = r.insts.iter().map(|i| i.rect[1]).fold(f32::MAX, f32::min).clamp(0.0, self.px_h);
    }

    /// Call once the page and what it holds are drawn, before what the app draws over every page.
    /// Each region that was on screen and is not this frame is drawn on its way out, `t(name, ms)`
    /// saying how far through its exit it is (0 to 1; 1 at once when nothing eases). True while
    /// one is still leaving.
    pub fn exits(&mut self, mut t: impl FnMut(&'static str, u32) -> f32) -> bool {
        while let Some(name) = self.open.last().map(|o| o.0) {
            self.region_end(name);
        }
        let (frame, atlas) = (self.frame_no, self.atlas_gen);
        let mut gone = std::mem::take(&mut self.regions);
        gone.retain(|r| {
            if r.frame == frame {
                return true;
            }
            let ms = match r.exit {
                Exit::Down { .. } => EXIT_DOWN_MS,
                Exit::Fade { .. } => EXIT_FADE_MS,
            };
            let at = t(r.name, ms);
            if at >= 1.0 || r.atlas != atlas {
                return false;
            }
            let e = ease_out(at);
            let (dy, alpha, scrim) = match r.exit {
                Exit::Down { scrim } => (e * (self.px_h - r.top), 1.0, scrim),
                Exit::Fade { scrim } => (e * 8.0 * self.u, 1.0 - e, scrim),
            };
            self.replay(r, dy, alpha, scrim.a(1.0 - e));
            true
        });
        let leaving = gone.iter().any(|r| r.frame != frame);
        self.regions = gone;
        leaving
    }

    /// Draws `r` again, `dy` pixels lower at `alpha`, over its scrim.
    fn replay(&mut self, r: &Region, dy: f32, alpha: f32, scrim: Rgba) {
        let (dy0, fade) = (std::mem::replace(&mut self.dy, 0.0), std::mem::replace(&mut self.fade, 1.0));
        if scrim.0[3] > 0 {
            self.rect(-1000.0, -1000.0, 3000.0, 3000.0 + self.h, 0.0, scrim);
        }
        (self.dy, self.fade) = (dy0, fade);
        let a = alpha.clamp(0.0, 1.0);
        let mut from = 0usize;
        for (clip, count) in &r.runs {
            let n = self.insts.len() as u32;
            if let Some(b) = self.batches.last_mut() {
                b.end = n;
            }
            let clip = clip.map(|c| {
                let y = c[1] as f32 + dy;
                [c[0], y.max(0.0).round() as u32, c[2], (c[3] as f32 + y.min(0.0)).max(0.0) as u32]
            });
            self.batches.push(Batch { start: n, end: n, clip });
            let to = (from + *count as usize).min(r.insts.len());
            for i in &r.insts[from..to] {
                let mut i = *i;
                i.rect[1] += dy;
                if a < 1.0 {
                    i.c0[3] = (i.c0[3] as f32 * a).round() as u8;
                    i.c1[3] = (i.c1[3] as f32 * a).round() as u8;
                }
                self.insts.push(i);
            }
            from = to;
        }
        // Back to the clip in force.
        self.new_batch();
    }

    /// Scales by `scale`, about its middle, everything drawn so far that lies inside `r` (screen
    /// units): a control dipping under a finger, found by where it is rather than by when it was
    /// drawn, since any page may have drawn it.
    pub fn scale_within(&mut self, r: [f32; 4], scale: f32) {
        if scale == 1.0 {
            return;
        }
        let u = self.u;
        let (x0, y0) = (self.x0() + r[0] * u - 1.0, r[1] * u - 1.0);
        let (x1, y1) = (x0 + r[2] * u + 2.0, y0 + r[3] * u + 2.0);
        let (px, py) = ((x0 + x1) / 2.0, (y0 + y1) / 2.0);
        for i in &mut self.insts {
            let [x, y, w, h] = i.rect;
            if x >= x0 && y >= y0 && x + w <= x1 && y + h <= y1 {
                i.rect = [px + (x - px) * scale, py + (y - py) * scale, w * scale, h * scale];
                i.p[0] *= scale;
                i.p[1] *= scale;
                i.p[2] *= scale;
            }
        }
    }

    /// Draw only inside this rectangle (units, not moved by `dy`) until [`Self::pop_clip`].
    pub fn push_clip(&mut self, x: f32, y: f32, w: f32, h: f32) {
        let u = self.u;
        let mut r = [self.x0() + x * u, y * u, w * u, h * u];
        if let Some(p) = self.clips.last() {
            let (x0, y0) = (r[0].max(p[0]), r[1].max(p[1]));
            let (x1, y1) = (
                (r[0] + r[2]).min(p[0] + p[2]),
                (r[1] + r[3]).min(p[1] + p[3]),
            );
            r = [x0, y0, (x1 - x0).max(0.0), (y1 - y0).max(0.0)];
        }
        self.clips.push(r);
        self.new_batch();
    }

    pub fn pop_clip(&mut self) {
        self.clips.pop();
        self.new_batch();
    }

    /// What is drawn from here can be clipped once it is drawn, when its height is known
    /// ([`Self::clip_since`]): something opening in place.
    pub fn group(&mut self) -> usize {
        self.new_batch();
        self.batches.len() - 1
    }

    /// Shows only what lies inside this rectangle (units; `y` is content, moved by `dy`) of
    /// everything drawn since `group`. What is drawn after is not clipped by it.
    pub fn clip_since(&mut self, group: usize, x: f32, y: f32, w: f32, h: f32) {
        let u = self.u;
        let (x0, y0) = ((self.x0() + x * u).max(0.0), ((y + self.dy) * u).max(0.0));
        let (x1, y1) = ((self.x0() + (x + w) * u).max(x0), ((y + self.dy + h) * u).max(y0));
        for b in self.batches.iter_mut().skip(group) {
            let (mut a, mut c) = ([x0, y0], [x1, y1]);
            if let Some(k) = b.clip {
                a = [a[0].max(k[0] as f32), a[1].max(k[1] as f32)];
                c = [c[0].min((k[0] + k[2]) as f32), c[1].min((k[1] + k[3]) as f32)];
            }
            b.clip = Some([a[0].floor() as u32, a[1].floor() as u32, (c[0] - a[0].floor()).ceil().max(0.0) as u32, (c[1] - a[1].floor()).ceil().max(0.0) as u32]);
        }
        self.new_batch();
    }

    fn new_batch(&mut self) {
        let n = self.insts.len() as u32;
        if let Some(b) = self.batches.last_mut() {
            b.end = n;
        }
        let clip = self.clips.last().map(|r| {
            let x = r[0].max(0.0).floor() as u32;
            let y = r[1].max(0.0).floor() as u32;
            [
                x,
                y,
                (r[2] + r[0] - x as f32).ceil().max(0.0) as u32,
                (r[3] + r[1] - y as f32).ceil().max(0.0) as u32,
            ]
        });
        self.batches.push(Batch {
            start: n,
            end: n,
            clip,
        });
    }

    fn col(&self, c: Rgba) -> [u8; 4] {
        if self.fade >= 1.0 {
            c.0
        } else {
            c.a(self.fade).0
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn push(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        c0: Rgba,
        c1: Rgba,
        p: [f32; 4],
        e: [f32; 4],
    ) {
        let u = self.u;
        let ox = self.x0();
        let kind = p[3] as u32 & 15;
        let plain = kind == 0 && p[0] == 0.0 && p[1] == 0.0 && p[2] == 0.0;
        self.insts.push(Inst {
            rect: [ox + x * u, (y + self.dy) * u, w * u, h * u],
            uv: [0.0; 4],
            c0: self.col(c0),
            c1: self.col(c1),
            p: [
                p[0] * u,
                p[1] * u,
                p[2] * u,
                p[3] + if plain { gfx::FLAG_PLAIN } else { 0.0 },
            ],
            e,
        });
    }

    pub fn rect(&mut self, x: f32, y: f32, w: f32, h: f32, radius: f32, c: Rgba) {
        self.push(
            x,
            y,
            w,
            h,
            c,
            c,
            [radius, 0.0, 0.0, gfx::KIND_BOX],
            [0.0; 4],
        );
    }

    /// Filled, shading from `top` to `bottom`.
    #[allow(clippy::too_many_arguments)]
    pub fn rect_grad(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        radius: f32,
        top: Rgba,
        bottom: Rgba,
    ) {
        self.push(
            x,
            y,
            w,
            h,
            top,
            bottom,
            [radius, 0.0, 0.0, gfx::KIND_BOX],
            [0.0; 4],
        );
    }

    /// Filled, shading from `left` to `right`.
    #[allow(clippy::too_many_arguments)]
    pub fn rect_hgrad(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        radius: f32,
        left: Rgba,
        right: Rgba,
    ) {
        self.push(
            x,
            y,
            w,
            h,
            left,
            right,
            [radius, 0.0, 0.0, gfx::KIND_BOX + gfx::FLAG_HGRAD],
            [0.0; 4],
        );
    }

    #[allow(clippy::too_many_arguments)]
    pub fn outline(
        &mut self,
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        radius: f32,
        thickness: f32,
        c: Rgba,
    ) {
        self.push(
            x,
            y,
            w,
            h,
            c,
            c,
            [radius, thickness, 0.0, gfx::KIND_BOX],
            [0.0; 4],
        );
    }

    /// A soft shadow under a rounded rectangle, reaching `blur` units past it. Draw it first.
    #[allow(clippy::too_many_arguments)]
    pub fn shadow(&mut self, x: f32, y: f32, w: f32, h: f32, radius: f32, blur: f32, c: Rgba) {
        self.push(
            x,
            y,
            w,
            h,
            c,
            c,
            [radius, 0.0, blur, gfx::KIND_BOX],
            [0.0; 4],
        );
    }

    pub fn circle(&mut self, cx: f32, cy: f32, r: f32, c: Rgba) {
        self.rect(cx - r, cy - r, r * 2.0, r * 2.0, r, c);
    }

    /// A stroke along a circle from `from` to `to`, as fractions of a turn clockwise from the top.
    #[allow(clippy::too_many_arguments)]
    pub fn arc(
        &mut self,
        cx: f32,
        cy: f32,
        r: f32,
        thickness: f32,
        from: f32,
        to: f32,
        c: Rgba,
        butt: bool,
    ) {
        let tau = std::f32::consts::TAU;
        let flags = gfx::KIND_ARC + if butt { gfx::FLAG_BUTT } else { 0.0 };
        self.push(
            cx - r,
            cy - r,
            r * 2.0,
            r * 2.0,
            c,
            c,
            [0.0, thickness, 0.0, flags],
            [0.0, from * tau, to * tau, 0.0],
        );
    }

    // Text

    fn atlas_put(&mut self, w: u32, h: u32, pixels: Vec<u8>) -> [f32; 4] {
        if w == 0 || h == 0 {
            return [0.0; 4];
        }
        if self.shelf_x + w + 1 > gfx::ATLAS_SIZE {
            self.shelf_x = 1;
            self.shelf_y += self.shelf_h + 1;
            self.shelf_h = 0;
        }
        if self.shelf_y + h + 1 > gfx::ATLAS_SIZE {
            // Full within one frame (rare: `begin` starts over early): start over. What this frame
            // queued before now points at reused slots, so one more frame draws it all again.
            self.reset_glyphs();
            self.late = true;
        }
        let (x, y) = (self.shelf_x, self.shelf_y);
        self.shelf_x += w + 1;
        self.shelf_h = self.shelf_h.max(h);
        self.uploads.push(AtlasUpload { x, y, w, h, pixels });
        let s = gfx::ATLAS_SIZE as f32;
        [
            x as f32 / s,
            y as f32 / s,
            (x + w) as f32 / s,
            (y + h) as f32 / s,
        ]
    }

    fn glyph(&mut self, font: usize, index: u16, px: u16) -> Glyph {
        if let Some(g) = self.glyphs.get(&(font as u8, index, px)) {
            return *g;
        }
        let (metrics, pixels) = self.fonts[font].rasterize_indexed(index, px as f32);
        let (w, h) = (metrics.width as u32, metrics.height as u32);
        let uv = self.atlas_put(w, h, pixels);
        let g = Glyph {
            uv,
            w: w as f32,
            h: h as f32,
            left: metrics.xmin as f32,
            bottom: metrics.ymin as f32,
            advance: metrics.advance_width,
        };
        self.glyphs.insert((font as u8, index, px), g);
        g
    }

    fn px_size(&self, size: f32) -> u16 {
        (size * self.u).round().clamp(4.0, 400.0) as u16
    }

    /// Width of `s` set in `style`, in units. Letter spacing follows every character but the
    /// last, so a tracked label's right edge is its last letter's.
    pub fn measure(&mut self, s: &str, style: Text) -> f32 {
        let font = &self.fonts[style.weight as usize];
        let px = self.px_size(style.size) as f32;
        let track_px = style.track * self.u;
        let mut width = 0f32;
        let mut prev: Option<u16> = None;
        for ch in s.chars() {
            let index = font.lookup_glyph_index(ch);
            // A character the faces don't have is left out, not boxed.
            if index == 0 {
                continue;
            }
            if let Some(p) = prev {
                width += font.horizontal_kern_indexed(p, index, px).unwrap_or(0.0) + track_px;
            }
            width += font.metrics_indexed(index, px).advance_width;
            prev = Some(index);
        }
        width / self.u
    }

    /// Draw one line of `s` with its line box's top at `top`, from `x` (or centred on it, or
    /// ending at it). Returns the width drawn, in units.
    pub fn text(&mut self, s: &str, x: f32, top: f32, style: Text) -> f32 {
        let width = self.measure(s, style);
        let font = style.weight as usize;
        let px = self.px_size(style.size);
        let u = self.u;
        let track_px = style.track * u;
        let start = match style.align {
            Align::Left => x,
            Align::Center => x - width * 0.5,
            Align::Right => x - width,
        };
        let (asc, desc) = self.fonts[font]
            .horizontal_line_metrics(px as f32)
            .map(|m| (m.ascent, m.descent))
            .unwrap_or((px as f32 * 0.9, -(px as f32) * 0.25));
        let line_px = style.lh() * u;
        let baseline = ((top + self.dy) * u + (line_px - (asc - desc)) * 0.5 + asc).round();
        let mut pen = (self.x0() + start * u).round();
        // Words in the accent take its readable tint (theme::text_colour) on a dark accent.
        let colour = self.col(crate::theme::text_colour(style.color));
        let mut prev: Option<u16> = None;
        for ch in s.chars() {
            let index = self.fonts[font].lookup_glyph_index(ch);
            if index == 0 {
                continue;
            }
            if let Some(p) = prev {
                pen += self.fonts[font]
                    .horizontal_kern_indexed(p, index, px as f32)
                    .unwrap_or(0.0)
                    + track_px;
            }
            let g = self.glyph(font, index, px);
            if g.w > 0.0 {
                self.insts.push(Inst {
                    rect: [pen + g.left, baseline - (g.bottom + g.h), g.w, g.h],
                    uv: g.uv,
                    c0: colour,
                    c1: colour,
                    p: [0.0, 0.0, 0.0, gfx::KIND_GLYPH],
                    e: [0.0; 4],
                });
            }
            pen += g.advance;
            prev = Some(index);
        }
        width
    }

    /// Where [`Canvas::text`] puts the baseline, from the line box's top (units).
    pub fn baseline(&self, style: Text) -> f32 {
        let px = self.px_size(style.size) as f32;
        let (asc, desc) = self.fonts[style.weight as usize]
            .horizontal_line_metrics(px)
            .map(|m| (m.ascent, m.descent))
            .unwrap_or((px * 0.9, -px * 0.25));
        (style.lh() * self.u - (asc - desc)) * 0.5 / self.u + asc / self.u
    }

    /// The faces draw every character of `c` (Geist has no CJK, for one).
    pub fn can_show(&self, c: char) -> bool {
        c.is_whitespace() || self.fonts[0].lookup_glyph_index(c) != 0
    }

    /// `s` cut to fit `max_w`, with an ellipsis when it had to be cut.
    pub fn fit(&mut self, s: &str, max_w: f32, style: Text) -> String {
        if self.measure(s, style) <= max_w {
            return s.to_string();
        }
        let chars: Vec<char> = s.chars().collect();
        let (mut lo, mut hi) = (0usize, chars.len());
        while lo < hi {
            let mid = (lo + hi).div_ceil(2);
            let cand: String = chars[..mid]
                .iter()
                .collect::<String>()
                .trim_end()
                .to_string()
                + "…";
            if self.measure(&cand, style) <= max_w {
                lo = mid
            } else {
                hi = mid - 1
            }
        }
        chars[..lo]
            .iter()
            .collect::<String>()
            .trim_end()
            .to_string()
            + "…"
    }

    /// One line, cut with an ellipsis to `max_w`. Returns the width drawn.
    pub fn text_fit(&mut self, s: &str, x: f32, top: f32, max_w: f32, style: Text) -> f32 {
        let line = self.fit(s, max_w, style);
        self.text(&line, x, top, style)
    }

    /// `s` broken into lines no wider than `max_w`, at most `max_lines` (the last one cut).
    pub fn wrap(&mut self, s: &str, max_w: f32, style: Text, max_lines: usize) -> Vec<String> {
        let mut lines: Vec<String> = Vec::new();
        // A line break in the words is a line break on screen; an empty line stays empty.
        for hard in s.split('\n') {
            // A line's indent is kept (code), on its first row.
            let body = hard.trim_start_matches(' ');
            let mut line = " ".repeat(hard.len() - body.len());
            for (k, word) in body.split(' ').enumerate() {
                let cand = if k == 0 || line.is_empty() {
                    format!("{line}{word}")
                } else {
                    format!("{line} {word}")
                };
                if k == 0 || line.is_empty() || self.measure(&cand, style) <= max_w {
                    line = cand;
                } else {
                    lines.push(std::mem::take(&mut line));
                    line = word.to_string();
                }
                // A word wider than the box (a path, a test's name, a link) breaks by characters
                // rather than running out of it.
                while self.measure(&line, style) > max_w && line.chars().count() > 1 {
                    let mut end = line.char_indices().nth(1).map_or(line.len(), |(i, _)| i);
                    for (i, c) in line.char_indices().skip(1) {
                        if self.measure(&line[..i + c.len_utf8()], style) > max_w {
                            break;
                        }
                        end = i + c.len_utf8();
                    }
                    let rest = line.split_off(end);
                    lines.push(std::mem::replace(&mut line, rest));
                }
            }
            lines.push(line);
        }
        while lines.last().is_some_and(|l| l.trim().is_empty()) && lines.len() > 1 {
            lines.pop();
        }
        if lines.len() > max_lines.max(1) {
            let rest = lines[max_lines - 1..].join(" ");
            lines.truncate(max_lines - 1);
            let last = self.fit(&rest, max_w, style);
            lines.push(last);
        }
        lines
    }

    /// A wrapped paragraph from `top`. Returns its height.
    pub fn para(
        &mut self,
        s: &str,
        x: f32,
        top: f32,
        max_w: f32,
        style: Text,
        max_lines: usize,
    ) -> f32 {
        let lines = self.wrap(s, max_w, style, max_lines);
        let ax = match style.align {
            Align::Left => x,
            Align::Center => x + max_w * 0.5,
            Align::Right => x + max_w,
        };
        for (i, l) in lines.iter().enumerate() {
            self.text(l, ax, top + i as f32 * style.lh(), style);
        }
        lines.len() as f32 * style.lh()
    }

    /// Height a paragraph would take, without drawing it.
    pub fn para_h(&mut self, s: &str, max_w: f32, style: Text, max_lines: usize) -> f32 {
        self.wrap(s, max_w, style, max_lines).len() as f32 * style.lh()
    }

    // Icons

    /// One of Avex's glyphs (`glyphs.rs`), `size` units square, centred on (`cx`, `cy`), stroked
    /// [`ICON_STROKE`] units wide at any size.
    pub fn icon(&mut self, name: &'static str, cx: f32, cy: f32, size: f32, c: Rgba) {
        self.icon_stroked(name, cx, cy, size, c, ICON_STROKE);
    }

    /// [`Canvas::icon`] with its line `stroke` units wide (the tab that is on: 2).
    #[allow(clippy::too_many_arguments)]
    pub fn icon_stroked(
        &mut self,
        name: &'static str,
        cx: f32,
        cy: f32,
        size: f32,
        c: Rgba,
        stroke: f32,
    ) {
        let px = self.px_size(size);
        let sk = (stroke * 100.0).round() as u16;
        let g = match self.icons.get(&(name, px, sk)) {
            Some(g) => *g,
            None => {
                let pixels = raster_icon(name, px as u32, size, stroke);
                let uv = self.atlas_put(px as u32, px as u32, pixels);
                let g = Glyph {
                    uv,
                    w: px as f32,
                    h: px as f32,
                    left: 0.0,
                    bottom: 0.0,
                    advance: 0.0,
                };
                self.icons.insert((name, px, sk), g);
                g
            }
        };
        let u = self.u;
        let x = (self.x0() + (cx - size * 0.5) * u).round();
        let y = ((cy - size * 0.5 + self.dy) * u).round();
        let colour = self.col(c);
        self.insts.push(Inst {
            rect: [x, y, g.w, g.h],
            uv: g.uv,
            c0: colour,
            c1: colour,
            p: [0.0, 0.0, 0.0, gfx::KIND_GLYPH],
            e: [0.0; 4],
        });
    }

    /// A polyline through `points` (each 0..1 across and down the box), stroked `width` units wide
    /// with round ends, in the box `x, y, w, h`: a sparkline. Rasterised once per `key` and size,
    /// so a key names one set of points.
    #[allow(clippy::too_many_arguments)]
    pub fn stroke_path(
        &mut self,
        key: &str,
        points: &[(f32, f32)],
        x: f32,
        y: f32,
        w: f32,
        h: f32,
        width: f32,
        c: Rgba,
    ) {
        if points.len() < 2 {
            return;
        }
        let u = self.u;
        // Room for the stroke's round ends past the box.
        let pad = width;
        let (pw, ph) = (
            ((w + 2.0 * pad) * u).ceil() as u16,
            ((h + 2.0 * pad) * u).ceil() as u16,
        );
        let k = (key.to_string(), pw, ph);
        let g = match self.paths.get(&k) {
            Some(g) => *g,
            None => {
                let pts: Vec<(f32, f32)> = points
                    .iter()
                    .map(|(px, py)| ((pad + px * w) * u, (pad + py * h) * u))
                    .collect();
                let pixels = raster_polyline(&pts, pw as u32, ph as u32, width * u);
                let uv = self.atlas_put(pw as u32, ph as u32, pixels);
                let g = Glyph {
                    uv,
                    w: pw as f32,
                    h: ph as f32,
                    left: 0.0,
                    bottom: 0.0,
                    advance: 0.0,
                };
                self.paths.insert(k, g);
                g
            }
        };
        let gx = (self.x0() + (x - pad) * u).round();
        let gy = ((y - pad + self.dy) * u).round();
        let colour = self.col(c);
        self.insts.push(Inst {
            rect: [gx, gy, g.w, g.h],
            uv: g.uv,
            c0: colour,
            c1: colour,
            p: [0.0, 0.0, 0.0, gfx::KIND_GLYPH],
            e: [0.0; 4],
        });
    }

    /// SVG path data (`paths`, filled non-zero, or stroked `stroke` units wide) placed so the path
    /// point (`ox`, 0) lands at (`x`, `y`) and one path unit is `scale` units: the body map's
    /// figures. Rasterised once per `key` and pixel scale, cut to what the paths cover.
    #[allow(clippy::too_many_arguments)]
    pub fn fill_paths(
        &mut self,
        key: &str,
        paths: &[&str],
        ox: f32,
        scale: f32,
        x: f32,
        y: f32,
        stroke: Option<f32>,
        c: Rgba,
    ) {
        let u = self.u;
        let k = scale * u;
        let gx0 = (self.x0() + x * u).round();
        let gy0 = ((y + self.dy) * u).round();
        let id = (
            format!("{key}:{}", stroke.map_or(0, |s| (s * 100.0) as u32)),
            (k * 10_000.0).round().clamp(0.0, 65_535.0) as u16,
            1,
        );
        let g = match self.paths.get(&id) {
            Some(g) => *g,
            None => {
                use zeno::{Fill, Join, Mask, Stroke, Transform};
                let cmds: Vec<zeno::Command> = paths.iter().flat_map(|d| path_commands(d)).collect();
                let t = Transform::translation(-ox, 0.0).then_scale(k, k);
                let mut m = Mask::new(&cmds);
                m.transform(Some(t));
                match stroke {
                    Some(s) => {
                        let mut st = Stroke::new(s * u);
                        st.join(Join::Round);
                        m.style(st);
                    }
                    None => {
                        m.style(Fill::NonZero);
                    }
                }
                let (pixels, at) = m.render();
                let uv = self.atlas_put(at.width, at.height, pixels);
                let g = Glyph {
                    uv,
                    w: at.width as f32,
                    h: at.height as f32,
                    left: at.left as f32,
                    bottom: at.top as f32,
                    advance: 0.0,
                };
                self.paths.insert(id, g);
                g
            }
        };
        if g.w == 0.0 || g.h == 0.0 {
            return;
        }
        let colour = self.col(c);
        self.insts.push(Inst {
            rect: [gx0 + g.left, gy0 + g.bottom, g.w, g.h],
            uv: g.uv,
            c0: colour,
            c1: colour,
            p: [0.0, 0.0, 0.0, gfx::KIND_GLYPH],
            e: [0.0; 4],
        });
    }

    /// A path in its own coordinates (`cmds`), drawn with one of its units `scale` units wide and
    /// its origin at (`x`, `y`): filled, or stroked `Ink::width` units wide with round or butt ends
    /// and an optional dash (in units on screen). Coloured `top` at the top of what it covers to
    /// `bottom` at its foot (the shader's glyph gradient), so a wash fades as Kotlin's brush did.
    /// Rasterised once per `key` and pixel scale: a key names one path and one style.
    #[allow(clippy::too_many_arguments)]
    pub fn path(&mut self, key: &str, cmds: &[zeno::Command], x: f32, y: f32, scale: f32, ink: PathInk, top: Rgba, bottom: Rgba) {
        let u = self.u;
        let k = scale * u;
        let gx0 = (self.x0() + x * u).round();
        let gy0 = ((y + self.dy) * u).round();
        let id = (format!("p:{key}"), (k * 1000.0).round().clamp(0.0, 65_535.0) as u16, 2);
        let g = match self.paths.get(&id) {
            Some(g) => *g,
            None => {
                use zeno::{Cap, Command as C, Fill, Join, Mask, Stroke, Vector};
                // Scaled to pixels here, so the stroke and its dashes are pixels too.
                let v = |p: &Vector| Vector::new(p.x * k, p.y * k);
                let px: Vec<C> = cmds
                    .iter()
                    .map(|c| match c {
                        C::MoveTo(p) => C::MoveTo(v(p)),
                        C::LineTo(p) => C::LineTo(v(p)),
                        C::QuadTo(a, p) => C::QuadTo(v(a), v(p)),
                        C::CurveTo(a, b, p) => C::CurveTo(v(a), v(b), v(p)),
                        C::Close => C::Close,
                    })
                    .collect();
                let mut m = Mask::new(&px);
                let dashes;
                match ink {
                    PathInk::Fill => {
                        m.style(Fill::NonZero);
                    }
                    PathInk::Stroke { width, dash, round } => {
                        let mut st = Stroke::new(width * u);
                        st.join(Join::Round).cap(if round { Cap::Round } else { Cap::Butt });
                        if let Some((on, off)) = dash {
                            dashes = [on * u, off * u];
                            st.dash(&dashes, 0.0);
                        }
                        m.style(st);
                    }
                }
                let (pixels, at) = m.render();
                let uv = self.atlas_put(at.width, at.height, pixels);
                let g = Glyph {
                    uv,
                    w: at.width as f32,
                    h: at.height as f32,
                    left: at.left as f32,
                    bottom: at.top as f32,
                    advance: 0.0,
                };
                self.paths.insert(id, g);
                g
            }
        };
        if g.w == 0.0 || g.h == 0.0 {
            return;
        }
        let (c0, c1) = (self.col(top), self.col(bottom));
        self.insts.push(Inst {
            rect: [gx0 + g.left, gy0 + g.bottom, g.w, g.h],
            uv: g.uv,
            c0,
            c1,
            p: [0.0, 0.0, 0.0, gfx::KIND_GLYPH],
            e: [0.0; 4],
        });
    }

    /// A dashed line from (`x0`, `y0`) to (`x1`, `y1`): dashes `on` units long with `off` between,
    /// `width` thick (squares along the line, as Compose's dash path effect on a straight segment).
    #[allow(clippy::too_many_arguments)]
    pub fn dashed(&mut self, x0: f32, y0: f32, x1: f32, y1: f32, on: f32, off: f32, width: f32, c: Rgba) {
        let (dx, dy) = (x1 - x0, y1 - y0);
        let len = (dx * dx + dy * dy).sqrt();
        if len <= 0.0 {
            return;
        }
        let (ux, uy) = (dx / len, dy / len);
        let mut s = 0.0;
        while s < len {
            let e = (s + on).min(len);
            // A dash as a run of small dots, so a slanted line stays a line.
            let mut p = s;
            while p <= e {
                self.rect(x0 + ux * p - width / 2.0, y0 + uy * p - width / 2.0, width, width, width / 2.0, c);
                p += (width * 0.5).max(0.5);
            }
            s += on + off;
        }
    }
}

/// How [`Canvas::path`] inks a path.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum PathInk {
    Fill,
    /// `width` and the dash's `(on, off)` in units on screen.
    Stroke { width: f32, dash: Option<(f32, f32)>, round: bool },
}

/// Icons' line width, in units, whatever their size (the tab bar's 22-unit icons: 1.75 on the
/// 24-unit grid, scaled).
pub const ICON_STROKE: f32 = 1.75;

/// SVG path data as zeno commands, arcs turned into curves. zeno parses path strings itself, but
/// stops early on some compact arcs.
fn path_commands(d: &str) -> Vec<zeno::Command> {
    use svgtypes::SimplePathSegment as S;
    use zeno::{Command as C, Vector};
    let v = |x: f64, y: f64| Vector::new(x as f32, y as f32);
    svgtypes::SimplifyingPathParser::from(d)
        .filter_map(Result::ok)
        .map(|s| match s {
            S::MoveTo { x, y } => C::MoveTo(v(x, y)),
            S::LineTo { x, y } => C::LineTo(v(x, y)),
            S::CurveTo {
                x1,
                y1,
                x2,
                y2,
                x,
                y,
            } => C::CurveTo(v(x1, y1), v(x2, y2), v(x, y)),
            S::Quadratic { x1, y1, x, y } => C::QuadTo(v(x1, y1), v(x, y)),
            S::ClosePath => C::Close,
        })
        .collect()
}

/// A glyph as an alpha mask `px` pixels square. Glyphs are drawn on a [`glyphs::GRID`]-unit grid.
fn raster_icon(name: &str, px: u32, size_units: f32, stroke: f32) -> Vec<u8> {
    use zeno::{Cap, Fill, Join, Mask, Stroke, Transform};
    let g = glyphs::get(name);
    let n = (px * px) as usize;
    let mut out = vec![0u8; n];
    let s = px as f32 / glyphs::GRID;
    // `stroke` units on screen, in grid units.
    let stroke_units = stroke * glyphs::GRID / size_units.max(1.0);
    for shape in g.shapes {
        let t = Transform::scale(s, s);
        for (enabled, fill) in [(shape.fill, true), (shape.stroke, false)] {
            if !enabled {
                continue;
            }
            let mut buf = vec![0u8; n];
            let cmds = path_commands(shape.d);
            let mut m = Mask::new(&cmds);
            m.size(px, px).transform(Some(t));
            if fill {
                m.style(Fill::NonZero);
            } else {
                let mut st = Stroke::new(stroke_units);
                st.cap(Cap::Round).join(Join::Round);
                m.style(st);
            }
            m.render_into(&mut buf, None);
            for (o, b) in out.iter_mut().zip(buf) {
                *o = (*o).max(b);
            }
        }
    }
    out
}

/// A polyline (pixels) stroked `width` pixels wide into a `w`×`h` alpha mask.
fn raster_polyline(points: &[(f32, f32)], w: u32, h: u32, width: f32) -> Vec<u8> {
    use zeno::{Cap, Command as C, Join, Mask, Stroke, Vector};
    let mut cmds = Vec::with_capacity(points.len());
    for (i, (x, y)) in points.iter().enumerate() {
        let v = Vector::new(*x, *y);
        cmds.push(if i == 0 { C::MoveTo(v) } else { C::LineTo(v) });
    }
    let mut buf = vec![0u8; (w * h) as usize];
    let mut st = Stroke::new(width);
    st.cap(Cap::Round).join(Join::Round);
    Mask::new(&cmds)
        .size(w, h)
        .style(st)
        .render_into(&mut buf, None);
    buf
}

/// Ease-out: fast start, gentle landing. `t` in 0..1.
pub fn ease_out(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0);
    1.0 - (1.0 - t).powi(3)
}

#[cfg(test)]
mod tests {
    use super::{Canvas, GLYPHS_START_OVER, Rgba, Text};
    use crate::gfx::ATLAS_SIZE;

    #[test]
    fn a_word_wider_than_the_box_breaks_by_characters() {
        let mut c = Canvas::new(crate::app::FONTS);
        let st = Text::new(12.0, Rgba::WHITE).face(super::Weight::Mono);
        let word = "data::tests::a_failed_send_is_tapped_to_go_again_from_where_it_stopped";
        let lines = c.wrap(&format!("test {word} ... FAILED"), 200.0, st, 50);
        assert!(lines.len() > 2, "{lines:?}");
        assert!(
            lines.iter().all(|l| c.measure(l, st) <= 200.0),
            "every line fits: {lines:?}"
        );
        assert_eq!(
            lines.concat().replace(' ', ""),
            format!("test{word}...FAILED"),
            "no character lost"
        );
    }

    #[test]
    fn tracking_widens_by_one_step_between_each_pair() {
        let mut c = Canvas::new(crate::app::FONTS);
        c.begin(780.0, 1736.0, 0.0, 0.0);
        let st = Text::new(13.0, Rgba::WHITE).face(super::Weight::Mono);
        let plain = c.measure("TODAY", st);
        let tracked = c.measure("TODAY", st.track(1.5));
        assert!(
            (tracked - plain - 4.0 * 1.5).abs() < 0.01,
            "{plain} {tracked}"
        );
    }

    #[test]
    fn a_filling_glyph_atlas_starts_over_between_frames() {
        let mut c = Canvas::new(crate::app::FONTS);
        c.begin(1080.0, 2340.0, 0.0, 0.0);
        c.text("Avex", 0.0, 0.0, Text::new(16.0, Rgba::WHITE));
        assert!(!c.glyphs.is_empty());
        c.shelf_y = GLYPHS_START_OVER + 1;
        c.begin(1080.0, 2340.0, 0.0, 0.0);
        assert!(c.glyphs.is_empty(), "started over at the frame's start");
        assert_eq!(c.shelf_y, 1);
        assert!(!c.take_late(), "nothing drawn garbled, so no frame more");
    }

    #[test]
    fn a_glyph_atlas_full_mid_frame_asks_for_another_frame() {
        let mut c = Canvas::new(crate::app::FONTS);
        c.begin(1080.0, 2340.0, 0.0, 0.0);
        c.shelf_y = ATLAS_SIZE - 4;
        c.text("Avex", 0.0, 0.0, Text::new(16.0, Rgba::WHITE));
        assert!(c.shelf_y < 100, "started over");
        assert!(c.take_late(), "text queued before it is drawn again");
    }

    #[test]
    fn every_glyph_has_ink() {
        for name in crate::glyphs::NAMES {
            let px = super::raster_icon(name, 44, 22.0, super::ICON_STROKE);
            let ink = px.iter().filter(|&&b| b > 0).count();
            assert!(ink > 40, "{name}: {ink}");
        }
    }

    #[test]
    fn a_sparkline_is_rasterised_once_per_key() {
        let mut c = Canvas::new(crate::app::FONTS);
        c.begin(780.0, 1736.0, 0.0, 0.0);
        let pts = [(0.0, 1.0), (0.5, 0.2), (1.0, 0.6)];
        c.stroke_path("a", &pts, 10.0, 10.0, 120.0, 24.0, 1.5, Rgba::WHITE);
        let n = c.uploads.len();
        c.stroke_path("a", &pts, 10.0, 10.0, 120.0, 24.0, 1.5, Rgba::WHITE);
        assert_eq!(c.uploads.len(), n);
        assert!(c.uploads.last().unwrap().pixels.iter().any(|&b| b > 200));
    }
}
