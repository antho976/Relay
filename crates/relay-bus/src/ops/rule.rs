//! `rule.*` — the person's rules (docs/V5.md): instruction text told to every chat's agent,
//! switched on and off as skills are.
//!
//! A rule is a row in Relay's store, not a file an agent could edit: its text reaches an agent
//! in what it is told at its start, written fresh from the rows each time, and a running chat is
//! told once, with the person's next message, when the rules changed. Anyone reads them; only
//! the person changes one.
use crate::registry::{Actors, OpMeta, Scope};
use crate::types::{Id, Ts};
use crate::{op, Empty};

result!(#[schemars(rename = "Rule")] Rule {
    pub id: Id,
    pub name: String,
    pub text: String,
    /// The one project it is for; none is every project.
    pub project_id: Option<Id>,
    pub on: bool,
    pub updated_at: Ts,
});

payload!(#[schemars(rename = "RuleListIn")] ListIn {
    /// Only the rules a chat in this project is told: those of every project and its own.
    pub project_id: Option<Id>,
});
result!(#[schemars(rename = "RuleListOut")] ListOut { pub rules: Vec<Rule> });
op!(List, "rule.list", ListIn => ListOut, OpMeta::query(Scope::Global, 5, "The person's rules, on and off; with project_id, those a chat there is told"));

payload!(#[schemars(rename = "RuleSetIn")] SetIn {
    /// The rule to change; without it a rule is made, which needs `name` and `text`.
    pub id: Option<Id>,
    /// At most 80 characters.
    pub name: Option<String>,
    /// At most 4,000 characters.
    pub text: Option<String>,
    /// The one project it is for; `null` is every project.
    #[serde(default, deserialize_with = "crate::nullable")]
    #[schemars(with = "Option<Id>")]
    pub project_id: Option<Option<Id>>,
    pub on: Option<bool>,
});
op!(Set, "rule.set", SetIn => Rule,
    OpMeta::mutation(Scope::Global, 5, "Make a rule, or change its name, text, project or whether it is on").actors(Actors::UserOnly).emits(&["rule.changed"]));

payload!(#[schemars(rename = "RuleIdIn")] IdIn { pub id: Id });
op!(Delete, "rule.delete", IdIn => Empty,
    OpMeta::mutation(Scope::Global, 5, "Delete a rule").actors(Actors::UserOnly).emits(&["rule.changed"]));

entries!(List, Set, Delete);
