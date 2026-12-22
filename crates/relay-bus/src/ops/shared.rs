//! `shared.*` — big files every checkout of a project sees (D175): a built map, a trained model, a
//! render others build on. One folder per project, `.relay/shared/` in its main checkout and
//! `$RELAY_SHARED` in every session, where each file says who put it there, when, and from which
//! commit. Agents put files there with `shared.put`, never by writing into it.

use crate::op;
use crate::registry::{OpMeta, Scope};
use crate::types::{Id, Ts};

result!(#[schemars(rename = "SharedFile")] File {
    /// Its path in the shared folder, such as `maps/Area1.umap`.
    pub name: String,
    pub size: u64,
    /// The session that put it there; absent for the person, or a file Relay did not see arrive.
    pub made_by: Option<String>,
    pub made_at: Option<Ts>,
    /// The commit its checkout was at, and the branch.
    pub commit: Option<String>,
    pub branch: Option<String>,
    pub note: Option<String>,
    /// False for a file someone put in the folder by hand: nobody knows its maker.
    pub recorded: bool,
});

payload!(#[schemars(rename = "SharedPutIn")] PutIn {
    pub project_id: Id,
    /// The file to share: absolute, or from your checkout. A copy goes in; yours stays.
    pub path: String,
    /// Its name in the shared folder (default: the file's name); folders with `/`.
    pub name: Option<String>,
    /// What it is and how it was made, in a line.
    pub note: Option<String>,
    /// Replace a file of that name you put there before. Another session's is never replaced.
    pub replace: Option<bool>,
});
op!(Put, "shared.put", PutIn => File,
    OpMeta::mutation(Scope::Project, 8, "Copy a big file into the project's shared folder ($RELAY_SHARED), every checkout sees it, recorded with who, when and from which commit")
        .emits(&["shared.changed"]));

payload!(#[schemars(rename = "SharedListIn")] ListIn { pub project_id: Id });
result!(#[schemars(rename = "SharedListOut")] ListOut {
    /// The folder itself, absolute.
    pub dir: String,
    pub files: Vec<File>,
});
op!(List, "shared.list", ListIn => ListOut,
    OpMeta::query(Scope::Project, 8, "The project's shared files: who put each there, when, and from which commit"));

payload!(#[schemars(rename = "SharedRemoveIn")] RemoveIn { pub project_id: Id, pub name: String });
op!(Remove, "shared.remove", RemoveIn => crate::Empty,
    OpMeta::mutation(Scope::Project, 8, "Remove a shared file: the session that put it there, or the person")
        .emits(&["shared.changed"]));

entries!(Put, List, Remove);
