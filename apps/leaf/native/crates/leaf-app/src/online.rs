//! Whether the server answers, and what the app says when it stops. Every live answer says so
//! ([`crate::net::Done::reach`]). One that failed is only a doubt: a source that didn't answer, a
//! large answer cut on a weak network and a proxy's error page all look alike, and calling each
//! of them "offline" said offline and back online over and over (2026-12-31). So the server is
//! pinged (`/v1/ping`, a few bytes), and only [`CONFIRM`] pings failing in a row begin a spell out
//! of reach; any answer of the server's ends it.
//! Nothing here asks the platform about the network: the app's own requests already know.
//!
//! Once a spell, a calm sheet says "You're offline" over the page (never over a strip or a book
//! being read: it waits until the reader closes; and not again within [`PROMPT_EVERY_NS`]), with
//! Open downloads (My space › Downloads) and Not now, or only OK when nothing is downloaded. While
//! out of reach the server is pinged after [`PROBE_NS`], less often the longer it lasts, and
//! whenever the app comes back to the front; when it answers, the library is asked again, and
//! "Back online" is said only if the sheet had said offline.

use crate::app::{App, Route};
use crate::cx;
use crate::draw::{Text, WIDTH};
use crate::kit;
use crate::net::Job;
use crate::theme::{self as t, PAD, ty};

/// Out of reach, the server is tried again after this long, then twice that, to [`PROBE_MAX_NS`].
pub const PROBE_NS: u64 = 20_000_000_000;
const PROBE_MAX_NS: u64 = 120_000_000_000;
/// Pings that must fail in a row before the server is called out of reach, and their spacing.
const CONFIRM: u32 = 2;
const CONFIRM_NS: u64 = 3_000_000_000;
/// The sheet shows at most this often, however many times the server is lost.
const PROMPT_EVERY_NS: u64 = 30 * 60_000_000_000;
/// The library that failed while the server answers is asked for again at most this often.
const AGAIN_NS: u64 = 60_000_000_000;

#[derive(Default)]
pub struct State {
    /// Some(true) the server answered, Some(false) it is out of reach (confirmed), None nothing
    /// heard yet.
    pub reach: Option<bool>,
    /// The prompt was due in this spell out of reach (it shows once a spell).
    pub prompted: bool,
    /// The prompt is showing.
    pub open: bool,
    /// The sheet said offline in this spell: "Back online" answers it.
    told: bool,
    /// When the sheet last showed ([`crate::clock::now_ns`]'s clock).
    prompt_ns: Option<u64>,
    /// A ping is out.
    pinging: bool,
    /// Pings that failed in a row.
    missed: u32,
    /// When the next ping goes, while the server is in doubt or out of reach.
    next_ns: Option<u64>,
    /// When the library was last asked again here.
    again_ns: Option<u64>,
    /// No prompt and no tries (tests of other flows, on a server that isn't there).
    pub off: bool,
}

impl State {
    pub fn offline(&self) -> bool {
        self.reach == Some(false)
    }
}

/// A live answer came from the server (`reached`), or it may be out of reach: a ping settles it.
pub fn heard(app: &mut App, reached: bool) {
    let st = &mut app.st.online;
    if reached {
        return answered(app);
    }
    if st.off {
        st.reach = Some(false);
    } else if !st.offline() && !st.pinging && st.next_ns.is_none() {
        st.next_ns = Some(app.now_ns);
    }
}

/// The server at `base` answered a ping, or didn't.
pub fn pinged(app: &mut App, base: &str, ok: bool) {
    let now = app.now_ns;
    let mine = app.server.as_ref().is_some_and(|s| s.base == base);
    let st = &mut app.st.online;
    st.pinging = false;
    if !mine {
        // The server was changed meanwhile: the new one is asked instead.
        st.next_ns = Some(now);
        return;
    }
    if ok {
        answered(app);
        // What failed was one request, not the server: once more, a while apart.
        let due = app.st.online.again_ns.is_none_or(|at| now >= at + AGAIN_NS);
        if due && app.library.error.is_some() && !app.library.loading {
            app.st.online.again_ns = Some(now);
            app.ask(Job::Library);
        }
        return;
    }
    st.missed += 1;
    if st.missed < CONFIRM {
        st.next_ns = Some(now + CONFIRM_NS);
        return;
    }
    st.reach = Some(false);
    st.next_ns = Some(now + (PROBE_NS << (st.missed - CONFIRM).min(3)).min(PROBE_MAX_NS));
}

fn answered(app: &mut App) {
    let now = app.now_ns;
    let st = &mut app.st.online;
    let back = st.offline() && !st.off;
    let told = std::mem::take(&mut st.told);
    st.reach = Some(true);
    st.prompted = false;
    st.open = false;
    st.missed = 0;
    st.next_ns = None;
    if !back {
        return;
    }
    st.again_ns = Some(now);
    if told {
        app.toast("Back online");
    }
    app.images.retry_failed();
    if let Some(r) = &mut app.reader {
        r.retry_counts();
    }
    if !app.library.loading {
        app.ask(Job::Library);
    }
}

/// In doubt or out of reach: ping the server, `now` or once it is due.
pub fn probe(app: &mut App, now: bool) {
    let st = &mut app.st.online;
    let Some(due) = st.next_ns else { return };
    if st.off || st.pinging || app.server.is_none() {
        return;
    }
    if now || app.now_ns >= due {
        st.pinging = true;
        st.next_ns = None;
        app.ask(Job::Ping);
    } else {
        app.wake_at(due);
    }
}

/// The prompt may show over this page: not over a strip or a book being read, nor Settings'
/// server page.
pub fn shows_over(route: &Route) -> bool {
    !matches!(route, Route::Reader | Route::Book | Route::Connect)
}

/// The prompt shows over `route` this frame: opened the first time a spell out of reach finds a
/// page it may show over (once the downloads on this phone are known).
pub fn shows(app: &mut App, route: &Route) -> bool {
    let st = &app.st.online;
    if !st.off && st.offline() && !st.prompted && app.server.is_some() && shows_over(route) && app.saver.scanned() {
        let now = app.now_ns;
        let st = &mut app.st.online;
        st.prompted = true;
        if st.prompt_ns.is_none_or(|at| now >= at + PROMPT_EVERY_NS) {
            st.open = true;
            st.told = true;
            st.prompt_ns = Some(now);
        }
    }
    app.st.online.open && shows_over(route)
}

/// The words under the title: what still opens.
pub fn line(chapters: usize, books: bool) -> String {
    match (chapters, books) {
        (0, true) => "Nothing is downloaded on this phone yet. Your books still open.".into(),
        (0, false) => "Nothing is downloaded on this phone yet.".into(),
        (n, _) => format!("Your downloads still open: {} on this phone.", crate::logic::chapters_words(n)),
    }
}

/// The sheet, over the page (which takes no tap while it shows: [`App::frame`] holds it).
pub fn draw(app: &mut App) {
    let chapters: usize = app.saver.groups().iter().map(|g| g.chapters).sum();
    let words = line(chapters, !app.shelf.books.is_empty());
    let mut cx = cx!(app);
    let x = PAD + 4.0;
    let w = WIDTH - 2.0 * x;
    let icon = 30.0;
    let tt = Text::new(ty::SECTION, t::INK).semi();
    let lt = Text::new(ty::UI, t::INK2).line(1.4);
    let lh = cx.c.para_h(&words, w, lt, 4);
    let (top, outside) = kit::sheet(&mut cx, 30.0 + icon + 14.0 + tt.lh() + 8.0 + lh + 22.0 + 48.0 + 18.0);
    let mut y = top + 30.0;
    cx.c.icon("cloud-off", x + icon / 2.0, y + icon / 2.0, icon, t::INK2);
    y += icon + 14.0;
    cx.c.text_fit("You're offline", x, y, w, tt);
    y += tt.lh() + 8.0;
    cx.c.para(&words, x, y, w, lt, 4);
    y += lh + 22.0;
    let mut close = outside;
    let mut go = false;
    if chapters > 0 {
        let bw = (w - 10.0) / 2.0;
        close |= kit::plain(&mut cx, x, y, bw, 48.0, "Not now", None);
        go = kit::primary(&mut cx, x + bw + 10.0, y, bw, 48.0, "Open downloads", None);
    } else {
        close |= kit::primary(&mut cx, x, y, w, 48.0, "OK", None);
    }
    // Every tap is the sheet's: none falls through to the page.
    cx.ui.tap = None;
    if go {
        app.st.online.open = false;
        app.st.space.tab = crate::space::DOWNLOADS;
        app.st.space.select = None;
        app.reset_to(Route::Space);
    } else if close {
        app.st.online.open = false;
    }
}

/// Tests: the server lost for certain, as after the pings failed.
#[cfg(test)]
pub fn lose(app: &mut App) {
    let base = app.server.as_ref().expect("a server").base.clone();
    for _ in 0..CONFIRM {
        pinged(app, &base, false);
    }
}

/// Tests: the sheet may show again, as after [`PROMPT_EVERY_NS`].
#[cfg(test)]
pub fn forget_prompt(app: &mut App) {
    app.st.online.prompt_ns = None;
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_line_says_what_still_opens() {
        assert_eq!(line(12, false), "Your downloads still open: 12 chapters on this phone.");
        assert_eq!(line(1, true), "Your downloads still open: 1 chapter on this phone.");
        assert_eq!(line(0, true), "Nothing is downloaded on this phone yet. Your books still open.");
        assert_eq!(line(0, false), "Nothing is downloaded on this phone yet.");
    }
}
