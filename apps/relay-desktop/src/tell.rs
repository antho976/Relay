//! Being told (docs/V5.md): with no bell, a system notification when a chat needs the person or
//! is done while the window is not in front. While a game is open nothing is said; what was held
//! is said once when the game closes.
use relay_bus::ops::chat::ChatView;

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Kind {
    /// The chat asks something only the person can answer.
    Needs,
    /// Its turn is over.
    Done,
}

/// A notification: its title and the line under it.
#[derive(Clone, PartialEq, Debug)]
pub struct Said {
    pub title: String,
    pub body: String,
}

pub struct Tell {
    /// The window is the one in front: the person sees the chats themselves.
    front: bool,
    /// A game is open.
    playing: bool,
    /// What came up while a game was open, a chat once.
    held: Vec<(Kind, String)>,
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
    (before.state == "working" && now.state == "idle" && now.asks == 0).then_some(Kind::Done)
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

    /// The window came to the front or left it. What was held is before the person's eyes now.
    pub fn front(&mut self, front: bool) {
        self.front = front;
        if front {
            self.held.clear();
        }
    }

    /// A chat changed in a way worth saying: what to say now, if anything.
    pub fn chat(&mut self, kind: Kind, chat: &ChatView) -> Option<Said> {
        let wanted = match kind {
            Kind::Needs => self.needs,
            Kind::Done => self.done,
        };
        if self.front || !wanted {
            return None;
        }
        let title = short(&chat.title);
        if self.playing && !self.while_playing {
            // The latest of a chat stands for it: one that asked and then finished is done.
            self.held.retain(|(_, held)| held != &title);
            self.held.push((kind, title));
            return None;
        }
        Some(match kind {
            Kind::Needs => Said { title: format!("{title} needs you"), body: "It waits for your answer.".into() },
            Kind::Done => Said { title: format!("{title} is done"), body: chat.preview.clone().unwrap_or_default() },
        })
    }

    /// A game opened or closed: when it closed, everything held, in one notification.
    pub fn playing(&mut self, playing: bool) -> Option<Said> {
        let was = std::mem::replace(&mut self.playing, playing);
        if playing || !was || self.held.is_empty() {
            return None;
        }
        let held = std::mem::take(&mut self.held);
        let names = |kind: Kind| held.iter().filter(|(held, _)| *held == kind).map(|(_, title)| title.as_str()).collect::<Vec<_>>();
        let (needs, done) = (names(Kind::Needs), names(Kind::Done));
        let mut lines = Vec::new();
        if !needs.is_empty() {
            lines.push(format!("{} you: {}", if needs.len() == 1 { "Needs" } else { "Need" }, needs.join(", ")));
        }
        if !done.is_empty() {
            lines.push(format!("Done: {}", done.join(", ")));
        }
        let title = match (needs.len(), done.len()) {
            (0, done) => format!("{} finished while you played", chats(done)),
            (needs, 0) => format!("{} {} you", chats(needs), if needs == 1 { "needs" } else { "need" }),
            (needs, done) => format!("{} {} you, {} done", chats(needs), if needs == 1 { "needs" } else { "need" }, done),
        };
        Some(Said { title, body: lines.join("\n") })
    }
}

/// Hands a notification to the desktop. Blocks on the session bus: never on the window's thread.
pub fn send(said: &Said) {
    // A desktop with nothing to show notifications has nothing to be told about either.
    let _ = notify_rust::Notification::new().appname("Relay").summary(&said.title).body(&said.body).show();
}

#[cfg(test)]
mod tests {
    use super::*;

    fn chat(title: &str, state: &str, asks: u32) -> ChatView {
        serde_json::from_value(serde_json::json!({
            "session": "amber-hare", "session_id": 1, "project_id": 1, "title": title, "state": state, "model": null, "effort": null, "branch": "main",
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
        assert_eq!((said.title.as_str(), said.body.as_str()), ("Fix the list is done", "Both tests pass."));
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
        // Said once.
        tell.playing(true);
        assert_eq!(tell.playing(false), None);
        // A person who came to the window during the game has seen it.
        tell.playing(true);
        tell.chat(Kind::Done, &chat("Fix the list", "idle", 0));
        tell.front(true);
        assert_eq!(tell.playing(false), None);
    }

    #[test]
    fn a_long_title_is_cut_to_a_line() {
        let title = short(&format!("{}\nsecond line", "word ".repeat(30)));
        assert!(title.ends_with('…') && title.chars().count() <= 61, "{title}");
    }
}
