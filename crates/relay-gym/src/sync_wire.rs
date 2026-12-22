//! The wire of `gym.sync` (apps/avex/docs/RS_SYNC.md, section 2): Avex's store syncing with the
//! server's and the PC's copies, row by row. Pure, behind no feature, so relay-bus can name the op's
//! payload without SQLite. The same JSON shape as relay-money's `Change` and `SyncOut`
//! (docs/MONEY.md, "Sync"), plus `holds`, the answer to a first sync's probe.

use schemars::JsonSchema;
use serde::{Deserialize, Serialize};

/// One row's change. `row` holds the table's columns under their SQL names, references to other
/// rows as uids; empty for a tombstone. `settings` rows travel as `table: "settings"`, the key as
/// `uid` and `row: {"value": …}`.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, JsonSchema)]
#[schemars(rename = "GymChange")]
pub struct Change {
    pub table: String,
    pub uid: String,
    pub updated_at: i64,
    #[serde(default)]
    pub deleted: bool,
    #[serde(default)]
    pub row: serde_json::Map<String, serde_json::Value>,
}

/// What a store holds, for the first sync's question (RS_SYNC.md, "First sync").
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize, JsonSchema)]
#[schemars(rename = "GymHolds")]
pub struct Holds {
    /// Live workouts, open or finished.
    pub sessions: u32,
    /// Live cardio sessions.
    pub cardio: u32,
    /// The latest workout start or cardio date (ms), `None` when it holds neither.
    pub last_at: Option<i64>,
}

impl Holds {
    pub fn is_empty(&self) -> bool {
        self.sessions == 0 && self.cardio == 0
    }
}

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, JsonSchema)]
#[schemars(rename = "GymSyncOut")]
pub struct SyncOut {
    /// Store it and send it back as `since` next time.
    pub cursor: i64,
    /// Store it and send it back as `generation`: it changes when this store is erased, replaced
    /// or imported into, and a device holding an old one must take the store whole.
    pub generation: String,
    /// This store's changes the device has not seen.
    pub changes: Vec<Change>,
    /// This store was replaced by the device's.
    pub replaced: bool,
    /// The device's changes taken, and those older than what is here or not placeable.
    pub applied: usize,
    pub skipped: usize,
    /// Only when the device asked with a `limit`: `changes` is one page and more are left. Ask
    /// again with `since` set to `cursor` (and the same generation), and apply the pages together
    /// once this is false. Left out when false.
    #[serde(default, skip_serializing_if = "std::ops::Not::not")]
    pub more: bool,
    /// Only in the answer to a probe (`since: 0`, no generation, no changes, `limit: 1`, no
    /// replace): what this store holds. Left out otherwise.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub holds: Option<Holds>,
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn the_shape_is_money_s_with_holds_only_when_asked() {
        let out = SyncOut { cursor: 4, generation: "g".into(), changes: vec![], replaced: false, applied: 0, skipped: 0, more: false, holds: None };
        assert_eq!(serde_json::to_value(&out).unwrap(),
            json!({"cursor": 4, "generation": "g", "changes": [], "replaced": false, "applied": 0, "skipped": 0}));
        let probe = SyncOut { more: true, holds: Some(Holds { sessions: 2, cardio: 1, last_at: Some(9) }), ..out };
        assert_eq!(serde_json::to_value(&probe).unwrap()["holds"], json!({"sessions": 2, "cardio": 1, "last_at": 9}));
        let c: Change = serde_json::from_value(json!({"table": "session", "uid": "s1", "updated_at": 5})).unwrap();
        assert!(!c.deleted && c.row.is_empty(), "a tombstone's fields may be left out");
        let back: SyncOut = serde_json::from_value(serde_json::to_value(&probe).unwrap()).unwrap();
        assert_eq!(back, probe);
    }
}
