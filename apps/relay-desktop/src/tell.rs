//! Being told (docs/V5.md): with no bell, a system notification when a chat needs the person or
//! is done while the window is not in front, and once, in front or not, when a chat's pull request
//! merged and its folder was kept for work the pull request does not hold. While a game is open
//! nothing is said; what was held is said once when the game closes. Pressing a notification
//! brings the window forward on the chat it was about.
//!
//! A chat's newest notification stands for it, and none stands once the person is at the window:
//! a desktop that keeps every notification until it is dismissed (GNOME's tray) would otherwise
//! hold one, and its wait, for each turn that ended while the person was away.
use relay_bus::ops::chat::{ChatPr, ChatView};
use std::future::Future;
use std::pin::Pin;
use std::sync::{Mutex, MutexGuard};
use std::task::{Context, Poll};

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Kind {
    /// The chat asks something only the person can answer.
    Needs,
    /// Its turn is over.
    Done,
    /// Its pull request merged, and its folder was kept: it holds work the pull request does not.
    Left,
}

/// A notification: its title, the line under it, and the chat pressing it opens (none when it
/// is about several).
#[derive(Clone, PartialEq, Debug)]
pub struct Said {
    pub title: String,
    pub body: String,
    pub chat: Option<String>,
}

pub struct Tell {
    /// The window is the one in front: the person sees the chats themselves.
    front: bool,
    /// A game is open.
    playing: bool,
    /// What came up while a game was open, a chat once: its title and its session.
    held: Vec<(Kind, String, String)>,
    /// What the person wants to be told (Settings, "Tell me when").
    pub needs: bool,
    pub done: bool,
    /// Tell during a game too, in place of holding it.
    pub while_playing: bool,
}

/// What a change of a chat is worth saying, from how it was to how it is.
pub fn worth(before: &ChatView, now: &ChatView) -> Option<Kind> {
    if now.asks > before.asks {
        return Some(Kind::Needs);
    }
    let kept = |chat: &ChatView| chat.pr.as_ref().is_some_and(|pr| !left(pr).is_empty());
    if kept(now) && !kept(before) {
        return Some(Kind::Left);
    }
    (before.state == "working" && now.state == "idle" && now.asks == 0).then_some(Kind::Done)
}

/// The most files of what is left named one by one.
const LEFT_NAMED: usize = 8;

/// What a merged chat's folder holds that its pull request does not, a line each: its files, by
/// name, then its commits. Nothing for a pull request not merged, or a folder with nothing left.
pub fn left(pr: &ChatPr) -> Vec<String> {
    if pr.state != "merged" {
        return Vec::new();
    }
    let plural = |n: usize, one: &str| if n == 1 { format!("1 {one}") } else { format!("{n} {one}s") };
    let mut lines = Vec::new();
    if !pr.left.is_empty() {
        lines.push(format!("{} not in the pull request:", plural(pr.left.len(), "file")));
        lines.extend(pr.left.iter().take(LEFT_NAMED).cloned());
        if pr.left.len() > LEFT_NAMED {
            lines.push(format!("and {} more", pr.left.len() - LEFT_NAMED));
        }
    }
    if pr.commits_left > 0 {
        lines.push(format!("{} not in the pull request", plural(pr.commits_left as usize, "commit")));
    }
    lines
}

/// A chat's title, short enough for a notification's first line.
fn short(title: &str) -> String {
    let line = title.lines().next().unwrap_or_default().trim();
    match line.char_indices().nth(60) {
        Some((cut, _)) => format!("{}…", line[..cut].trim_end()),
        None => line.to_string(),
    }
}

fn chats(count: usize) -> String {
    if count == 1 { "1 chat".into() } else { format!("{count} chats") }
}

impl Tell {
    pub fn new() -> Self {
        // In front until the window says otherwise: nothing is said about a window just opened.
        Tell { front: true, playing: false, held: Vec::new(), needs: true, done: true, while_playing: false }
    }

    /// Whether the window is in front, as last told.
    pub fn is_front(&self) -> bool {
        self.front
    }

    /// The window came to the front or left it. What was held, and what was said, is before the
    /// person's eyes now: the notifications still standing are taken back.
    pub fn front(&mut self, front: bool) {
        self.front = front;
        if front {
            self.held.clear();
            standing().withdraw();
        }
    }

    /// A chat changed in a way worth saying: what to say now, if anything.
    pub fn chat(&mut self, kind: Kind, chat: &ChatView) -> Option<Said> {
        let wanted = match kind {
            Kind::Needs => self.needs,
            Kind::Done | Kind::Left => self.done,
        };
        // A folder kept is said once, and the person at the window is told too: the mark on the
        // chat's row is small, and they asked to be told what was left.
        if (self.front && kind != Kind::Left) || !wanted {
            return None;
        }
        let title = short(&chat.title);
        if self.playing && !self.while_playing {
            // The latest of a chat stands for it: one that asked and then finished is done.
            self.held.retain(|(_, _, held)| held != &chat.session);
            self.held.push((kind, title, chat.session.clone()));
            return None;
        }
        let about = Some(chat.session.clone());
        Some(match kind {
            Kind::Needs => Said { title: format!("{title} needs you"), body: "It waits for your answer.".into(), chat: about },
            Kind::Done => Said { title: format!("{title} is done"), body: chat.preview.clone().unwrap_or_default(), chat: about },
            Kind::Left => Said {
                title: format!("{title} merged, and its folder was kept"),
                body: chat.pr.as_ref().map(|pr| left(pr).join("\n")).unwrap_or_default(),
                chat: about,
            },
        })
    }

    /// A game opened or closed: when it closed, everything held, in one notification.
    pub fn playing(&mut self, playing: bool) -> Option<Said> {
        let was = std::mem::replace(&mut self.playing, playing);
        if playing || !was || self.held.is_empty() {
            return None;
        }
        let held = std::mem::take(&mut self.held);
        let names = |kind: Kind| held.iter().filter(|(held, ..)| *held == kind).map(|(_, title, _)| title.as_str()).collect::<Vec<_>>();
        let (needs, done, left) = (names(Kind::Needs), names(Kind::Done), names(Kind::Left));
        let mut lines = Vec::new();
        if !needs.is_empty() {
            lines.push(format!("{} you: {}", if needs.len() == 1 { "Needs" } else { "Need" }, needs.join(", ")));
        }
        if !done.is_empty() {
            lines.push(format!("Done: {}", done.join(", ")));
        }
        if !left.is_empty() {
            lines.push(format!("Merged, folder kept: {}", left.join(", ")));
        }
        let title = match (needs.len(), done.len()) {
            (0, 0) => format!("{} merged, {} kept", chats(left.len()), if left.len() == 1 { "its folder" } else { "their folders" }),
            (0, done) => format!("{} finished while you played", chats(done)),
            (needs, 0) => format!("{} {} you", chats(needs), if needs == 1 { "needs" } else { "need" }),
            (needs, done) => format!("{} {} you, {} done", chats(needs), if needs == 1 { "needs" } else { "need" }, done),
        };
        // One chat held: pressing the notification opens it.
        let chat = match held.as_slice() {
            [(_, _, session)] => Some(session.clone()),
            _ => None,
        };
        Some(Said { title, body: lines.join("\n"), chat })
    }
}

/// The notifications standing on the desktop, each with the chat it is about and the way to
/// take it back (dropping its sender ends its wait, which closes it).
#[derive(Default)]
struct Standing {
    serial: u64,
    shown: Vec<(u64, Option<String>, async_channel::Sender<()>)>,
}

impl Standing {
    /// A notification about `chat` goes up: the one before it about the same chat is taken back.
    fn stand(&mut self, chat: Option<String>) -> (u64, async_channel::Receiver<()>) {
        if chat.is_some() {
            self.shown.retain(|(_, about, _)| *about != chat);
        }
        self.serial += 1;
        let (back, taken) = async_channel::bounded(1);
        self.shown.push((self.serial, chat, back));
        (self.serial, taken)
    }

    /// It was pressed, closed or taken back.
    fn gone(&mut self, serial: u64) {
        self.shown.retain(|(at, ..)| *at != serial);
    }

    /// Every notification standing is taken back.
    fn withdraw(&mut self) {
        self.shown.clear();
    }
}

static STANDING: Mutex<Standing> = Mutex::new(Standing { serial: 0, shown: Vec::new() });

fn standing() -> MutexGuard<'static, Standing> {
    STANDING.lock().unwrap_or_else(|e| e.into_inner())
}

/// Hands a notification to the desktop: whether it was pressed, once it is pressed, closed, or
/// taken back (the window came to the front, or a newer one about its chat went up). It holds no
/// thread while it waits: every notification's wait is on the bus library's one runtime, which a
/// thread of its own runs while there is any, and polling this costs nothing in between. A
/// desktop with nothing to show notifications has nothing to be told about either: `false`.
pub fn show(said: Said) -> impl Future<Output = bool> + Send + 'static {
    let (serial, taken) = standing().stand(said.chat.clone());
    let stands = Stands(serial);
    Caught(Box::pin(async move {
        let _stands = stands;
        shown(&said, taken).await
    }))
}

/// A notification standing, until this goes: however its wait ends (an answer, a panic caught,
/// the wait dropped), it is no longer.
struct Stands(u64);

impl Drop for Stands {
    fn drop(&mut self) {
        standing().gone(self.0);
    }
}

async fn shown(said: &Said, taken: async_channel::Receiver<()>) -> bool {
    let mut notification = notify_rust::Notification::new();
    // "default" is what a desktop calls when the notification itself is pressed.
    notification.appname("Relay").summary(&said.title).body(&said.body).action("default", "Open");
    let Ok(shown) = notification.show_async().await else { return false };
    let answered = async {
        let mut pressed = false;
        shown.wait_for_action_async(|response| pressed = matches!(response, notify_rust::NotificationResponse::Default)).await;
        Some(pressed)
    };
    let taken = async {
        let _ = taken.recv().await;
        None
    };
    match first(answered, taken).await {
        Some(pressed) => pressed,
        None => {
            shown.close_async().await;
            false
        }
    }
}

/// The answer of whichever of two futures is ready first.
async fn first<T>(a: impl Future<Output = T>, b: impl Future<Output = T>) -> T {
    let (mut a, mut b) = (std::pin::pin!(a), std::pin::pin!(b));
    std::future::poll_fn(move |cx| match a.as_mut().poll(cx) {
        Poll::Ready(out) => Poll::Ready(out),
        Poll::Pending => b.as_mut().poll(cx),
    }).await
}

/// A notification whose bus panics is one nobody pressed: the bus library unwraps what a broken
/// bus answers, and a panic in an executor's task takes the executor's thread with it.
struct Caught(Pin<Box<dyn Future<Output = bool> + Send>>);

impl Future for Caught {
    type Output = bool;
    fn poll(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<bool> {
        std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| self.0.as_mut().poll(cx))).unwrap_or(Poll::Ready(false))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn chat(title: &str, state: &str, asks: u32) -> ChatView {
        let session = if title == "Fix the list" { "amber-hare".to_string() } else { title.split(' ').next().unwrap_or_default().to_lowercase() };
        serde_json::from_value(serde_json::json!({
            "session": session, "session_id": 1, "project_id": 1, "title": title, "state": state, "model": null, "effort": null, "branch": "main",
            "worktree": "/w", "last_seq": 3, "preview": "Both tests pass.", "asks": asks, "updated_at": "2026-12-16T10:00:00Z", "started_at": "2026-12-16T09:00:00Z",
        })).unwrap()
    }

    #[test]
    fn an_ask_and_the_end_of_a_turn_are_worth_saying() {
        assert_eq!(worth(&chat("a", "working", 0), &chat("a", "working", 1)), Some(Kind::Needs));
        assert_eq!(worth(&chat("a", "working", 0), &chat("a", "idle", 0)), Some(Kind::Done));
        // An answer, a turn that starts, a chat put to sleep: nothing to say.
        assert_eq!(worth(&chat("a", "working", 1), &chat("a", "working", 0)), None);
        assert_eq!(worth(&chat("a", "idle", 0), &chat("a", "working", 0)), None);
        assert_eq!(worth(&chat("a", "idle", 0), &chat("a", "asleep", 0)), None);
    }

    #[test]
    fn nothing_is_said_to_a_person_looking_at_the_window_or_who_asked_not_to_be_told() {
        let mut tell = Tell::new();
        assert_eq!(tell.chat(Kind::Done, &chat("Fix the list", "idle", 0)), None);
        tell.front(false);
        let said = tell.chat(Kind::Done, &chat("Fix the list", "idle", 0)).unwrap();
        assert_eq!((said.title.as_str(), said.body.as_str(), said.chat.as_deref()), ("Fix the list is done", "Both tests pass.", Some("amber-hare")));
        assert_eq!(tell.chat(Kind::Needs, &chat("Fix the list", "working", 1)).unwrap().title, "Fix the list needs you");
        tell.done = false;
        assert_eq!(tell.chat(Kind::Done, &chat("Fix the list", "idle", 0)), None);
    }

    #[test]
    fn what_comes_up_during_a_game_is_said_once_after_it() {
        let mut tell = Tell::new();
        tell.front(false);
        assert_eq!(tell.playing(true), None);
        assert_eq!(tell.chat(Kind::Needs, &chat("Fix the list", "working", 1)), None);
        assert_eq!(tell.chat(Kind::Done, &chat("Fix the list", "idle", 0)), None);
        assert_eq!(tell.chat(Kind::Needs, &chat("Draw the page", "working", 1)), None);
        assert_eq!(tell.chat(Kind::Needs, &chat("Cut the clip", "working", 1)), None);
        let said = tell.playing(false).unwrap();
        assert_eq!(said.title, "2 chats need you, 1 done");
        assert_eq!(said.body, "Need you: Draw the page, Cut the clip\nDone: Fix the list");
        assert_eq!(said.chat, None, "about three chats, so it opens none of them");
        // One chat alone is the one its notification opens.
        tell.playing(true);
        tell.chat(Kind::Done, &chat("Fix the list", "idle", 0));
        assert_eq!(tell.playing(false).unwrap().chat.as_deref(), Some("amber-hare"));
        // Said once.
        tell.playing(true);
        assert_eq!(tell.playing(false), None);
        // A folder kept, alone.
        tell.playing(true);
        let mut kept = chat("Fix the list", "asleep", 0);
        merged(&mut kept, &["notes.md"], 0);
        tell.chat(Kind::Left, &kept);
        let said = tell.playing(false).unwrap();
        assert_eq!((said.title.as_str(), said.body.as_str()), ("1 chat merged, its folder kept", "Merged, folder kept: Fix the list"));
        // A person who came to the window during the game has seen it.
        tell.playing(true);
        tell.chat(Kind::Done, &chat("Fix the list", "idle", 0));
        tell.front(true);
        assert_eq!(tell.playing(false), None);
    }

    /// A chat's newest notification stands for it, and the person at the window takes all back.
    #[test]
    fn a_chats_newest_notification_stands_for_it_and_none_once_the_person_is_back() {
        let mut standing = Standing::default();
        let (first, first_taken) = standing.stand(Some("amber-hare".into()));
        let (_, other) = standing.stand(Some("calm-otter".into()));
        let (_, several) = standing.stand(None);
        let (newer, newer_taken) = standing.stand(Some("amber-hare".into()));
        assert!(first != newer && first_taken.is_closed() && !newer_taken.is_closed() && !other.is_closed() && !several.is_closed());
        standing.gone(newer);
        assert!(newer_taken.is_closed() && standing.shown.len() == 2);
        standing.withdraw();
        assert!(other.is_closed() && several.is_closed() && standing.shown.is_empty());
    }

    /// A wait that panics is caught, and its notification stands no more all the same.
    #[test]
    fn a_notification_whose_wait_panics_stands_no_more() {
        let (serial, _taken) = standing().stand(None);
        let (stands, broken) = (Stands(serial), || -> bool { panic!("a broken bus") });
        let mut caught = Caught(Box::pin(async move {
            let _stands = stands;
            broken()
        }));
        let polled = Pin::new(&mut caught).poll(&mut Context::from_waker(std::task::Waker::noop()));
        assert_eq!(polled, Poll::Ready(false));
        assert!(!standing().shown.iter().any(|(at, ..)| *at == serial));
    }

    fn merged(chat: &mut ChatView, left: &[&str], commits: u32) {
        chat.pr = Some(ChatPr {
            state: "merged".into(), number: Some(38), url: None, title: None, draft: false,
            left: left.iter().map(|path| path.to_string()).collect(), commits_left: commits,
        });
    }

    #[test]
    fn a_merged_chats_folder_kept_for_work_left_is_said_once_even_to_the_person_at_the_window() {
        let before = chat("Fix the list", "asleep", 0);
        let mut clean = before.clone();
        merged(&mut clean, &[], 0);
        assert_eq!(worth(&before, &clean), None, "merged with nothing left: its folder goes, nothing to say");
        let mut kept = before.clone();
        merged(&mut kept, &["notes.md", "timings.txt"], 1);
        assert_eq!(worth(&before, &kept), Some(Kind::Left));
        assert_eq!(worth(&clean, &kept), Some(Kind::Left));
        let mut more = kept.clone();
        merged(&mut more, &["notes.md", "timings.txt", "plan.md"], 1);
        assert_eq!(worth(&kept, &more), None, "said once");
        let mut tell = Tell::new();
        let said = tell.chat(Kind::Left, &kept).unwrap();
        assert_eq!(said.title, "Fix the list merged, and its folder was kept");
        assert_eq!(said.body, "2 files not in the pull request:\nnotes.md\ntimings.txt\n1 commit not in the pull request");
        tell.done = false;
        assert_eq!(tell.chat(Kind::Left, &kept), None);
    }

    #[test]
    fn what_is_left_names_its_first_files_and_counts_the_rest() {
        let mut chat = chat("a", "asleep", 0);
        let many: Vec<String> = (0..10).map(|n| format!("f{n}.md")).collect();
        merged(&mut chat, &many.iter().map(String::as_str).collect::<Vec<_>>(), 0);
        let lines = left(chat.pr.as_ref().unwrap());
        assert_eq!(lines.len(), 1 + LEFT_NAMED + 1);
        assert_eq!((lines[0].as_str(), lines.last().unwrap().as_str()), ("10 files not in the pull request:", "and 2 more"));
        let mut open = chat.pr.clone().unwrap();
        open.state = "open".into();
        assert!(left(&open).is_empty(), "only a merged one's folder is kept for what is left");
    }

    #[test]
    fn a_long_title_is_cut_to_a_line() {
        let title = short(&format!("{}\nsecond line", "word ".repeat(30)));
        assert!(title.ends_with('…') && title.chars().count() <= 61, "{title}");
    }
}
