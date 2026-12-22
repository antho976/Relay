//! Groups of chats: work of a kind kept together, named or not. A grouped chat lists under its
//! group in the side list, and the group's chats are tabs over it. The window keeps them, under
//! `v5.groups` in the engine's settings, by the chats' sessions (`spry-walrus`).
use serde::{Deserialize, Serialize};
use serde_json::Value;

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Group {
    pub id: u64,
    /// The person's name for it; none until they give one.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub name: Option<String>,
    /// Its chats' sessions, in the order they joined: the order of its tabs.
    pub chats: Vec<String>,
}

impl Group {
    /// What it is called: its name, else how many chats it holds.
    pub fn label(&self, count: usize) -> String {
        self.name.clone().unwrap_or_else(|| format!("Group of {count}"))
    }
}

/// The groups as stored; what cannot be read is none.
pub fn read(v5: &Value) -> Vec<Group> {
    serde_json::from_value(v5["groups"].clone()).unwrap_or_default()
}

/// The group a chat is in.
pub fn of<'a>(groups: &'a [Group], session: &str) -> Option<&'a Group> {
    groups.iter().find(|group| group.chats.iter().any(|chat| chat == session))
}

/// A group of one is no group: it goes.
fn tidy(groups: &mut Vec<Group>) {
    groups.retain(|group| group.chats.len() >= 2);
}

/// Takes a chat out of its group.
pub fn leave(groups: &mut Vec<Group>, session: &str) {
    for group in groups.iter_mut() {
        group.chats.retain(|chat| chat != session);
    }
    tidy(groups);
}

/// Puts `moved` with `onto`: into `onto`'s group, or a new one of the two (`id`). A chat is in
/// one group at a time, so `moved` leaves its own.
pub fn join(groups: &mut Vec<Group>, onto: &str, moved: &str, id: u64) {
    if onto == moved || of(groups, onto).is_some_and(|group| group.chats.iter().any(|chat| chat == moved)) {
        return;
    }
    for group in groups.iter_mut() {
        group.chats.retain(|chat| chat != moved);
    }
    match groups.iter_mut().find(|group| group.chats.iter().any(|chat| chat == onto)) {
        Some(group) => group.chats.push(moved.to_string()),
        None => groups.push(Group { id, name: None, chats: vec![onto.to_string(), moved.to_string()] }),
    }
    tidy(groups);
}

/// Adds a chat to a group by its id: the chat started from its tabs' `+`.
pub fn add(groups: &mut Vec<Group>, id: u64, session: &str) {
    leave(groups, session);
    if let Some(group) = groups.iter_mut().find(|group| group.id == id) {
        group.chats.push(session.to_string());
    }
}

/// Names a group; an empty name gives it none.
pub fn rename(groups: &mut [Group], id: u64, name: &str) {
    let name = name.split_whitespace().collect::<Vec<_>>().join(" ");
    if let Some(group) = groups.iter_mut().find(|group| group.id == id) {
        group.name = (!name.is_empty()).then_some(name);
    }
}

/// Ungroups a group's chats.
pub fn ungroup(groups: &mut Vec<Group>, id: u64) {
    groups.retain(|group| group.id != id);
}

/// Drops the chats that are closed, and the groups left with fewer than two. Whether anything
/// changed, to store it.
pub fn prune(groups: &mut Vec<Group>, open: &dyn Fn(&str) -> bool) -> bool {
    let before = groups.clone();
    for group in groups.iter_mut() {
        group.chats.retain(|chat| open(chat));
    }
    tidy(groups);
    *groups != before
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn chats(groups: &[Group]) -> Vec<Vec<&str>> {
        groups.iter().map(|group| group.chats.iter().map(String::as_str).collect()).collect()
    }

    #[test]
    fn two_chats_make_a_group_and_a_third_joins_it() {
        let mut groups = Vec::new();
        join(&mut groups, "a", "b", 1);
        join(&mut groups, "b", "c", 2);
        assert_eq!(chats(&groups), [["a", "b", "c"]]);
        assert_eq!(groups[0].label(3), "Group of 3");
        rename(&mut groups, 1, "  Login   rework ");
        assert_eq!(groups[0].label(3), "Login rework");
        rename(&mut groups, 1, " ");
        assert_eq!(groups[0].name, None);
    }

    #[test]
    fn a_chat_is_in_one_group_and_a_group_of_one_goes() {
        let mut groups = Vec::new();
        join(&mut groups, "a", "b", 1);
        join(&mut groups, "c", "d", 2);
        // b moves to c's group: a is left alone, so its group goes.
        join(&mut groups, "c", "b", 3);
        assert_eq!(chats(&groups), [["c", "d", "b"]]);
        join(&mut groups, "c", "b", 4);
        join(&mut groups, "c", "c", 5);
        assert_eq!(chats(&groups), [["c", "d", "b"]]);
        leave(&mut groups, "d");
        assert_eq!(chats(&groups), [["c", "b"]]);
        leave(&mut groups, "b");
        assert!(groups.is_empty());
    }

    #[test]
    fn a_new_chat_joins_by_id_and_closed_chats_drop_out() {
        let mut groups = Vec::new();
        join(&mut groups, "a", "b", 7);
        add(&mut groups, 7, "c");
        add(&mut groups, 99, "d");
        assert_eq!(chats(&groups), [["a", "b", "c"]]);
        assert!(!prune(&mut groups, &|_| true));
        assert!(prune(&mut groups, &|chat| chat != "a"));
        assert_eq!(chats(&groups), [["b", "c"]]);
        assert!(prune(&mut groups, &|chat| chat == "b"));
        assert!(groups.is_empty());
    }

    #[test]
    fn what_is_stored_reads_back_and_what_is_not_is_none() {
        let mut groups = Vec::new();
        join(&mut groups, "a", "b", 1);
        rename(&mut groups, 1, "Login");
        let stored = json!({"groups": serde_json::to_value(&groups).unwrap()});
        assert_eq!(read(&stored), groups);
        assert!(read(&Value::Null).is_empty());
        assert!(read(&json!({"groups": "nonsense"})).is_empty());
        ungroup(&mut groups, 1);
        assert!(groups.is_empty());
    }
}
