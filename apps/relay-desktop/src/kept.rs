//! What Settings' Projects section lists, decided without a window: the folders closed chats
//! left (a worktree no session holds, kept for changes not committed or by choice), the projects
//! removed that a backup can bring back, and what each row says. v4's worktree list and its
//! project menu did this; v5 had no place for it.

use serde_json::Value;

/// A folder of a project's that no chat holds now.
#[derive(Debug, Clone, PartialEq)]
pub struct Kept {
    pub project_id: i64,
    pub path: String,
    pub branch: String,
    /// It holds changes not committed: removing it loses them.
    pub dirty: bool,
    pub disk_mb: Option<f64>,
}

impl Kept {
    /// What its row says under its branch.
    pub fn says(&self, home: Option<&str>) -> String {
        let place = crate::settings::folder(&self.path, home);
        let size = self.disk_mb.filter(|mb| *mb > 0.).map(|mb| format!(", {}", crate::settings::size((mb * 1_000_000.) as u64))).unwrap_or_default();
        if self.dirty { format!("{place}{size}. Holds changes not committed.") } else { format!("{place}{size}") }
    }
}

/// The folders of `worktree.list`'s answer for the project at `root` that no session holds:
/// never the project's own folder, which is the repository itself.
pub fn kept(project_id: i64, root: &str, list: &Value) -> Vec<Kept> {
    let root = root.trim_end_matches('/');
    list["worktrees"].as_array().into_iter().flatten()
        .filter(|wt| wt["session"].is_null())
        .filter_map(|wt| {
            let path = wt["path"].as_str()?.trim_end_matches('/').to_string();
            (path != root).then(|| Kept {
                project_id, path, branch: wt["branch"].as_str().unwrap_or_default().to_string(), dirty: wt["dirty"] == true, disk_mb: wt["disk_mb"].as_f64(),
            })
        })
        .collect()
}

/// A removed project a backup still holds.
#[derive(Debug, Clone, PartialEq)]
pub struct Removed {
    pub project_id: i64,
    pub name: String,
    pub path: String,
    pub backup: String,
    pub when: String,
}

/// `project.removed.list`'s answer, newest first; one the window cannot read is left out.
pub fn removed(list: &Value) -> Vec<Removed> {
    let mut all: Vec<Removed> = list["removed"].as_array().into_iter().flatten().filter_map(|row| Some(Removed {
        project_id: row["project_id"].as_i64()?, name: row["name"].as_str()?.to_string(), path: row["path"].as_str().unwrap_or_default().to_string(),
        backup: row["backup_path"].as_str()?.to_string(), when: row["created_at"].as_str().unwrap_or_default().to_string(),
    })).collect();
    all.sort_by(|a, b| b.when.cmp(&a.when));
    all
}

/// What removing a project takes with it, from `project.remove.preview`: the line the second
/// press reads under "Remove". Its repository and folders stay on the disk either way.
pub fn removing(preview: &Value) -> String {
    let count = |key: &str, one: &str| match preview[key].as_i64().unwrap_or(0) {
        0 => None,
        1 => Some(format!("1 {one}")),
        n => Some(format!("{n} {one}s")),
    };
    let parts: Vec<String> = [count("tasks", "task"), count("notes", "note"), count("modules", "module")].into_iter().flatten().collect();
    let lost = match parts.as_slice() {
        [] => String::new(),
        [one] => format!(" Its {one} go with it, and a backup keeps them."),
        [most @ .., last] => format!(" Its {} and {last} go with it, and a backup keeps them.", most.join(", ")),
    };
    format!("Relay forgets it and closes its chats; the repository and its folders stay on the disk.{lost}")
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_kept_folder_is_one_no_chat_holds_and_not_the_repository() {
        let list = json!({"worktrees": [
            {"path": "/w/app", "branch": "main", "head": "a", "session": null, "dirty": false},
            {"path": "/w/app/.relay/worktrees/spry-walrus/", "branch": "relay/spry-walrus", "head": "b", "session": null, "dirty": true, "disk_mb": 1536.0},
            {"path": "/w/app/.relay/worktrees/calm-otter", "branch": "relay/calm-otter", "head": "c", "session": "calm-otter", "dirty": false},
        ]});
        let kept = kept(3, "/w/app/", &list);
        assert_eq!(kept.len(), 1);
        assert_eq!((kept[0].project_id, kept[0].path.as_str(), kept[0].dirty), (3, "/w/app/.relay/worktrees/spry-walrus", true));
        assert_eq!(kept[0].says(None), "/w/app/.relay/worktrees/spry-walrus, 1.5 GB. Holds changes not committed.");
    }

    #[test]
    fn removed_projects_are_newest_first_and_removing_says_what_goes() {
        let list = json!({"removed": [
            {"project_id": 1, "name": "Old", "path": "/w/old", "backup_path": "/b/1.db", "created_at": "2026-12-01T00:00:00Z", "reason": "removed"},
            {"project_id": 2, "name": "Newer", "path": "/w/new", "backup_path": "/b/2.db", "created_at": "2026-12-20T00:00:00Z", "reason": "removed"},
            {"name": "unreadable"},
        ]});
        assert_eq!(removed(&list).iter().map(|r| r.name.as_str()).collect::<Vec<_>>(), ["Newer", "Old"]);
        assert!(removing(&json!({"tasks": 0, "notes": 0, "modules": 0})).ends_with("stay on the disk."));
        assert!(removing(&json!({"tasks": 3, "notes": 1, "modules": 0})).ends_with("Its 3 tasks and 1 note go with it, and a backup keeps them."));
    }
}
