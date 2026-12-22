//! `design.thumb`: a design's small picture, for a tile of the Library or a card in a chat.
//!
//! The window asked for one in four requests (find the artboard, measure it, read whether it is a
//! model, draw it) and got a new picture each time the page was opened. This draws it once, at the
//! size it is shown, and keeps the file until the design changes: a design seen before costs a row
//! read and a look at the disk. Drawn on the thread that asked, a few at once, never in the queue
//! of `design.render`, where an agent may be waiting.

use super::get::get;
use super::get_design;
use super::render::{render_target, Ask};
use crate::design_render::{args, failed, private_dir};
use crate::engine::{Engine, Unlocked};
use relay_bus::design::NodeKind;
use relay_bus::error::BusError;
use relay_bus::ops::design::{GetIn, RenderPng, Thumb, ThumbIn, ThumbOut, THUMB_MAX, THUMB_MIN};
use std::hash::{Hash, Hasher};
use std::io::Write as _;
use std::path::{Path, PathBuf};
use std::sync::{Condvar, Mutex, PoisonError};
use std::time::UNIX_EPOCH;

/// The newest pictures kept when an engine first uses the folder: some 30 KB each.
const KEPT: usize = 1000;

pub(super) fn register(e: &mut Engine) {
    e.register_unlocked::<Thumb>(thumb);
}

fn thumb(ctx: &mut Unlocked, p: ThumbIn) -> Result<ThumbOut, BusError> {
    if !(THUMB_MIN..=THUMB_MAX).contains(&p.w) || !(THUMB_MIN..=THUMB_MAX).contains(&p.h) {
        return Err(args(format!("w and h: {} by {} is outside {THUMB_MIN} to {THUMB_MAX}", p.w, p.h)));
    }
    let rev = ctx.read(|conn| Ok(get_design(conn, p.design_id)?.rev))?;
    let dir = ctx.engine().store.design_thumbs_dir();
    let of = named(&p);
    if let Some(png) = kept(&dir, &of, rev) {
        return Ok(ThumbOut { rev, png: Some(png) });
    }
    let _turn = Turn::take();
    // Asked for twice at once (a tile and a card), it was drawn while this one waited.
    if let Some(png) = kept(&dir, &of, rev) {
        return Ok(ThumbOut { rev, png: Some(png) });
    }
    let read = |ctx: &mut Unlocked, page: Option<String>, pages_only: bool| {
        get(ctx, GetIn { design_id: p.design_id, page, pages_only: pages_only.then_some(true), nodes: None, since_rev: None, parts: None })
    };
    // The layer asked for, on its page; else the first artboard, on the first page that has one;
    // else the first page as it is.
    let (got, page, node) = match &p.node {
        Some(node) => {
            let ask = Ask { design_id: p.design_id, page: None, nodes: Some(vec![node.clone()]), base_rev: None, since_rev: None };
            let page = ctx.read(|conn| render_target(conn, &ask, None))?.page;
            (read(ctx, Some(page.clone()), false)?, page, Some(node.clone()))
        }
        None => {
            let pages: Vec<String> = read(ctx, None, true)?.nodes.into_iter().map(|page| page.id).collect();
            let mut first = None;
            let mut found = None;
            for page in pages {
                let got = read(ctx, Some(page.clone()), false)?;
                // In the order `design.get` answers: each page's nodes from the bottom up.
                if let Some(frame) = got.nodes.iter().find(|node| node.kind == NodeKind::Frame).map(|node| node.id.clone()) {
                    found = Some((got, page, Some(frame)));
                    break;
                }
                first.get_or_insert((got, page, None));
            }
            found.or(first).ok_or_else(|| BusError::not_found("design.page_not_found", format!("design {} has no pages", p.design_id)))?
        }
    };
    // As it was read, which may be newer than what was looked for.
    let rev = got.design.rev;
    let drawn = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| relay_draw::thumb(got, &page, node.as_deref(), (p.w, p.h))));
    // What the drawing kept (fonts, pictures) is let go once nothing is drawn for a while.
    ctx.engine().renders.drew.notify_one();
    let Some(drawn) = drawn.map_err(|_| failed("the engine's renderer stopped on this design"))?.map_err(failed)? else {
        return Ok(ThumbOut { rev, png: None });
    };
    let path = keep(&dir, &of, rev, &drawn.png)?;
    Ok(ThumbOut { rev, png: Some(RenderPng { path: path.to_string_lossy().into_owned(), w: drawn.w, h: drawn.h }) })
}

/// What a picture is of, whatever the design's rev: the start of its file's name.
fn named(p: &ThumbIn) -> String {
    let mut hash = std::collections::hash_map::DefaultHasher::new();
    p.node.hash(&mut hash);
    format!("{}-{}x{}-{:016x}-", p.design_id, p.w, p.h, hash.finish())
}

/// The picture kept of `of` at `rev`, with its size read from its head.
fn kept(dir: &Path, of: &str, rev: i64) -> Option<RenderPng> {
    ready(dir);
    let path = dir.join(format!("{of}{rev}.png"));
    let mut head = [0; 24];
    std::io::Read::read_exact(&mut std::fs::File::open(&path).ok()?, &mut head).ok()?;
    let side = |at: usize| u32::from_be_bytes([head[at], head[at + 1], head[at + 2], head[at + 3]]);
    (&head[..8] == b"\x89PNG\r\n\x1a\n").then(|| RenderPng { path: path.to_string_lossy().into_owned(), w: side(16), h: side(20) })
}

/// Writes a picture, private to this user, in place of the ones of the revs before.
fn keep(dir: &Path, of: &str, rev: i64, png: &[u8]) -> Result<PathBuf, BusError> {
    private_dir(dir)?;
    let writing = |e: std::io::Error| failed(format!("writing the picture: {e}"));
    let path = dir.join(format!("{of}{rev}.png"));
    let mut file = tempfile::NamedTempFile::new_in(dir).map_err(writing)?;
    file.write_all(png).map_err(writing)?;
    file.persist(&path).map_err(|e| writing(e.error))?;
    for old in pictures(dir) {
        let before = old.file_name().and_then(|name| name.to_str()).and_then(|name| name.strip_prefix(of)?.strip_suffix(".png")?.parse::<i64>().ok());
        if before.is_some_and(|before| before < rev) {
            let _ = std::fs::remove_file(old);
        }
    }
    Ok(path)
}

fn pictures(dir: &Path) -> Vec<PathBuf> {
    std::fs::read_dir(dir).into_iter().flatten().flatten().map(|entry| entry.path()).filter(|path| path.extension().is_some_and(|ext| ext == "png")).collect()
}

/// The folder looked over once by each engine: pictures another build of Relay drew go, since
/// this one may draw them otherwise, and so do all but the newest [`KEPT`].
fn ready(dir: &Path) {
    static READY: Mutex<Vec<PathBuf>> = Mutex::new(Vec::new());
    let mut ready = READY.lock().unwrap_or_else(PoisonError::into_inner);
    if ready.iter().any(|done| done == dir) {
        return;
    }
    ready.push(dir.to_path_buf());
    if private_dir(dir).is_err() {
        return;
    }
    let build = std::env::current_exe().and_then(std::fs::metadata).and_then(|exe| Ok((exe.len(), exe.modified()?)))
        .map(|(len, at)| format!("{len} {}", at.duration_since(UNIX_EPOCH).map_or(0, |at| at.as_nanos()))).unwrap_or_default();
    let by = dir.join("drawn-by");
    let mut held = pictures(dir);
    if std::fs::read_to_string(&by).ok().as_deref() != Some(build.as_str()) {
        held.drain(..).for_each(|path| drop(std::fs::remove_file(path)));
        let _ = std::fs::write(&by, build);
    }
    held.sort_by_cached_key(|path| std::cmp::Reverse(std::fs::metadata(path).and_then(|meta| meta.modified()).ok()));
    held.iter().skip(KEPT).for_each(|path| drop(std::fs::remove_file(path)));
}

/// A place among the pictures being drawn: half the machine's threads at most, four of them.
struct Turn;

static TURNS: (Mutex<usize>, Condvar) = (Mutex::new(0), Condvar::new());

impl Turn {
    fn take() -> Turn {
        let most = std::thread::available_parallelism().map_or(1, |n| n.get() / 2).clamp(1, 4);
        let taken = TURNS.0.lock().unwrap_or_else(PoisonError::into_inner);
        *TURNS.1.wait_while(taken, |taken| *taken >= most).unwrap_or_else(PoisonError::into_inner) += 1;
        Turn
    }
}

impl Drop for Turn {
    fn drop(&mut self) {
        *TURNS.0.lock().unwrap_or_else(PoisonError::into_inner) -= 1;
        TURNS.1.notify_one();
    }
}
