//! What an agent asked the person through its `ask` tool (`ask.question`, `ask.pick`,
//! `ask.review`; D171), as a card in its chat: the question, what it is about, the pictures or
//! files to look at, and a key for each answer with what `ask.answer` is sent for it. These asks
//! wait in the engine's own list, apart from the chat's guardrail cards, and v4 was the only
//! window that showed them; a window reads them through [`of`] and answers through [`Choice`].

use serde_json::{json, Value};
use std::collections::HashMap;

/// One question of the agent's, still open.
#[derive(Debug, Clone, PartialEq)]
pub struct Asked {
    pub id: i64,
    /// `question`, `pick` or `review`.
    pub kind: String,
    pub title: String,
    pub detail: Option<String>,
    /// What to look at: each version of a pick, or the file under review, with its words.
    pub files: Vec<Shown>,
    /// The answers it takes, in order.
    pub choices: Vec<Choice>,
}

/// A file an ask shows.
#[derive(Debug, Clone, PartialEq)]
pub struct Shown {
    /// What to open: Relay's own copy of it.
    pub path: String,
    /// A picture of it to draw: the file itself for a picture, its poster for a video, none for
    /// a sound or a video without one.
    pub picture: Option<String>,
    /// Its label, else its file's name.
    pub label: String,
}

/// One answer, as the key that gives it says it.
#[derive(Debug, Clone, PartialEq)]
pub struct Choice {
    pub label: String,
    /// The answer for `ask.answer`, without its `ask_id` and the person's words.
    pub answer: Value,
}

impl Choice {
    /// What `ask.answer` is sent: the answer, the ask, and what the person wrote with it.
    pub fn payload(&self, ask: i64, note: &str) -> Value {
        let mut payload = self.answer.clone();
        payload["ask_id"] = json!(ask);
        if !note.trim().is_empty() {
            payload["note"] = json!(note.trim());
        }
        payload
    }
}

/// Which chats an agent's open questions wait in, whatever chat is in view: the engine counts a
/// chat's asks for a yes (`ChatView::asks`) and not these, so a list of chats adds [`Waiting::of`].
#[derive(Debug, Default, PartialEq)]
pub struct Waiting {
    /// Each open question's chat, by its session's name.
    open: HashMap<i64, String>,
}

impl Waiting {
    /// Every open question of `ask.list {open_only}`'s answer, in place of what was known.
    pub fn read(list: &Value) -> Waiting {
        let open = list["asks"].as_array().into_iter().flatten().filter(|ask| ask["state"] == "open");
        Waiting { open: open.filter_map(|ask| Some((ask["id"].as_i64()?, ask["session"].as_str()?.to_string()))).collect() }
    }

    /// What `ask.changed` says of one question: asked, answered or taken back.
    pub fn told(&mut self, changed: &Value) {
        let Some(id) = changed["ask_id"].as_i64() else { return };
        match changed["session"].as_str().filter(|_| changed["state"] == "open") {
            Some(session) => self.open.insert(id, session.to_string()),
            None => self.open.remove(&id),
        };
    }

    /// How many questions wait in a chat.
    pub fn of(&self, session: &str) -> u32 {
        self.open.values().filter(|asked| *asked == session).count() as u32
    }
}

/// The open asks of `ask.list`'s answer, oldest first, as cards. One the window cannot read is
/// left out, not guessed at.
pub fn of(list: &Value) -> Vec<Asked> {
    let mut asked: Vec<Asked> = list["asks"].as_array().into_iter().flatten().filter(|ask| ask["state"] == "open").filter_map(one).collect();
    asked.sort_by_key(|ask| ask.id);
    asked
}

/// What `ask.answer` is sent for the words alone, with no choice and no yes or no: a question or
/// a review takes that ("neither, do this").
pub fn words(ask: i64, note: &str) -> Value {
    json!({"ask_id": ask, "note": note.trim()})
}

impl Asked {
    /// Whether words with no choice answer it. A pick takes one of its versions, or none of them.
    pub fn words_alone(&self) -> bool {
        self.kind != "pick"
    }
}

fn one(ask: &Value) -> Option<Asked> {
    let id = ask["id"].as_i64()?;
    let kind = ask["kind"].as_str()?.to_string();
    let files: Vec<Shown> = ask["clips"].as_array().into_iter().flatten().filter_map(|clip| {
        let path = clip["path"].as_str()?.to_string();
        let picture = match clip["media"].as_str() {
            Some("picture") => Some(path.clone()),
            Some("video") => clip["poster"].as_str().map(str::to_string),
            _ => None,
        };
        let label = clip["label"].as_str().filter(|label| !label.trim().is_empty()).map(str::to_string)
            .unwrap_or_else(|| path.rsplit('/').next().unwrap_or(&path).to_string());
        Some(Shown { path, picture, label })
    }).collect();
    let options: Vec<String> = ask["options"].as_array().into_iter().flatten().filter_map(|o| o.as_str().map(str::to_string)).collect();
    let choices = match kind.as_str() {
        "question" if options.is_empty() => vec![choice("Yes", json!({"yes": true})), choice("No", json!({"yes": false}))],
        "question" => options.iter().enumerate().map(|(n, option)| choice(option, json!({"choice": n + 1}))).collect(),
        "pick" => files.iter().enumerate().map(|(n, file)| choice(&format!("Pick {}", file.label), json!({"choice": n + 1})))
            .chain([choice("None of these", json!({"yes": false}))]).collect(),
        "review" => vec![choice("Looks good", json!({"yes": true})), choice("Needs changes", json!({"yes": false}))],
        _ => return None,
    };
    Some(Asked {
        id, kind, title: ask["title"].as_str().unwrap_or_default().to_string(),
        detail: ask["detail"].as_str().filter(|d| !d.trim().is_empty()).map(str::to_string),
        files, choices,
    })
}

fn choice(label: &str, answer: Value) -> Choice {
    Choice { label: label.to_string(), answer }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn list(asks: Value) -> Vec<Asked> {
        of(&json!({"asks": asks}))
    }

    #[test]
    fn open_questions_are_counted_by_chat_as_they_come_and_go() {
        let mut waiting = Waiting::read(&json!({"asks": [
            {"id": 1, "session": "oak", "state": "open"}, {"id": 2, "session": "oak", "state": "open"}, {"id": 3, "session": "fir", "state": "answered"}]}));
        assert_eq!((waiting.of("oak"), waiting.of("fir")), (2, 0));
        waiting.told(&json!({"ask_id": 4, "session": "fir", "state": "open"}));
        waiting.told(&json!({"ask_id": 4, "session": "fir", "state": "open"}));
        waiting.told(&json!({"ask_id": 1, "session": "oak", "state": "withdrawn"}));
        // One never heard of.
        waiting.told(&json!({"ask_id": 9, "session": "oak", "state": "answered"}));
        assert_eq!((waiting.of("oak"), waiting.of("fir"), waiting.of("elm")), (1, 1, 0));
    }

    #[test]
    fn a_question_is_yes_or_no_or_its_options() {
        let asked = list(json!([
            {"id": 4, "kind": "question", "title": "Which bed?", "options": ["Oak", "Pine"], "state": "open"},
            {"id": 3, "kind": "question", "title": "Ship it?", "detail": "", "state": "open"},
            {"id": 5, "kind": "question", "title": "Gone", "state": "answered"},
        ]));
        assert_eq!(asked.iter().map(|a| a.id).collect::<Vec<_>>(), [3, 4], "open ones, oldest first");
        assert_eq!(asked[0].detail, None);
        assert_eq!(asked[0].choices.iter().map(|c| c.label.as_str()).collect::<Vec<_>>(), ["Yes", "No"]);
        assert_eq!(asked[0].choices[1].payload(3, ""), json!({"ask_id": 3, "yes": false}));
        assert_eq!(asked[1].choices[1].payload(4, "  the darker one  "), json!({"ask_id": 4, "choice": 2, "note": "the darker one"}));
    }

    #[test]
    fn a_pick_shows_each_version_and_takes_one_or_none() {
        let asked = list(json!([{"id": 9, "kind": "pick", "title": "Which chair?", "state": "open", "clips": [
            {"path": "/r/asks/9/a.png", "source": "out/a.png", "label": "Tall back", "media": "picture"},
            {"path": "/r/asks/9/b.mp4", "source": "out/b.mp4", "label": null, "media": "video", "poster": "/r/asks/9/b.jpg"},
            {"path": "/r/asks/9/c.wav", "source": "out/c.wav", "media": "sound"},
        ]}]));
        let pick = &asked[0];
        assert_eq!(pick.files.iter().map(|f| (f.label.as_str(), f.picture.as_deref())).collect::<Vec<_>>(),
            [("Tall back", Some("/r/asks/9/a.png")), ("b.mp4", Some("/r/asks/9/b.jpg")), ("c.wav", None)]);
        assert_eq!(pick.choices.iter().map(|c| c.label.as_str()).collect::<Vec<_>>(), ["Pick Tall back", "Pick b.mp4", "Pick c.wav", "None of these"]);
        assert_eq!(pick.choices[1].payload(9, ""), json!({"ask_id": 9, "choice": 2}));
        assert_eq!(pick.choices[3].payload(9, ""), json!({"ask_id": 9, "yes": false}));
    }

    #[test]
    fn words_alone_answer_a_question_and_a_review_and_not_a_pick() {
        let asked = list(json!([
            {"id": 2, "kind": "pick", "title": "Which chair?", "state": "open", "clips": [
                {"path": "/r/a.png", "media": "picture"}, {"path": "/r/b.png", "media": "picture"}]},
            {"id": 5, "kind": "question", "title": "Ship it?", "state": "open"},
            {"id": 7, "kind": "review", "title": "Pace?", "state": "open", "clips": [{"path": "/r/c.mp4", "media": "video"}]},
        ]));
        assert_eq!(asked.iter().map(|ask| (ask.id, ask.words_alone())).collect::<Vec<_>>(), [(2, false), (5, true), (7, true)]);
        assert_eq!(words(5, "  neither, do this "), json!({"ask_id": 5, "note": "neither, do this"}));
    }

    #[test]
    fn a_review_is_good_or_needs_changes_and_an_unknown_kind_is_left_out() {
        let asked = list(json!([
            {"id": 1, "kind": "review", "title": "Is the pace right?", "state": "open", "clips": [{"path": "/r/a.mp4", "media": "video"}]},
            {"id": 2, "kind": "sketch", "title": "?", "state": "open"},
        ]));
        assert_eq!(asked.len(), 1);
        assert_eq!(asked[0].files[0].picture, None, "a video with no poster has no picture");
        assert_eq!(asked[0].choices[1].payload(1, "slower at the end"), json!({"ask_id": 1, "yes": false, "note": "slower at the end"}));
    }
}
