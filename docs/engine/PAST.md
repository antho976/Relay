# What past chats came to

A closed chat is forgotten (its events leave `chats.db`) and Claude deletes its own logs after 30
days, so how something was solved went with them and the next agent worked it out again. The code
is `crates/relay-chat/src/past.rs` (a turn's digest, from events alone), `relay-core`'s `past.rs`
(the store, the search) and `handlers/past.rs` (the ops). Readings: `docs/perf/PAST-2026-12-21.md`.

## What is kept

A row a turn in `past.db`, beside the store behind its own mutex: what was asked (2,000
characters at most), the agent's report (4,000), what it said on the way (6,000), the files its edits
changed, its commits as git named them, the calls that failed with the line that says why, and the
commands that worked. No model writes any of it. Text goes through `redact` as a chat's does. A turn with
no file, no commit and next to nothing said is not kept, nor a chat on a model of this PC (it
answers about the person's data and does no work).

It is taken in on a thread of low priority:

- when a chat's turn ends (`past::turn_ended`), read from where the last reading stopped;
- before a closed chat is forgotten, its last turn as it stands too;
- 20 s after the engine starts (`past::catch_up`): what was missed, and the Claude sessions that only
  ran in a terminal, from their logs, those closed in the last 30 days among them. A terminal
  session's own turns come in when it closes and at the next start, not as each ends.

At most 10,000 turns a project, newest kept. A removed project's turns wait 60 days for it to be
restored (its id is its own for good), then go. Codex sessions are not read.

## Finding it

`past.search {query, limit?, project_id?}` answers the best five (and up to three of the person's answers, below), `past.get {id}` one whole. The query is
words, never FTS5's own language: small words are left out, a CamelCase name is looked up by its parts
too, other forms of a word match (Porter). Ranked by BM25 with a question and a commit's subject
counting most, and a little by age.

- **An agent** searches its own project's turns, in any role. A turn that read the person's own money
  or training is found only while Your data is on for the project.
- **The person** searches every project's.
- **In a chat** it is `data {of: "past", with: {query}}`, then `with: {id}`: no tool of its own, a
  sentence in `data`'s description. In a shell, `relay past "rows jump when a chat ends"` and `relay past
  --id 812`. Both answer in words (`past::words`), about 100 tokens a turn found.

## What the person chose

An answer to an agent's `ask` was told to the agent that asked and deleted after 30 days. What it says
of the person's taste is kept in `past.db` too (`answer`), when it says something past its moment: a
version or an option chosen, with what it was chosen over; "none of these"; a clip that looked good, or the
notes left on it; a yes or no with words of theirs. A plain yes or no is not kept. It is their own
words, taken in as they answer (`past::answered`) and, at a start, from the answers still held.

`past.answers {project_id}` lists them, `past.search` gives the ones that fit a search, and the person
alone drops one (`past.answer.drop`; the window's project page, "What you chose"). One dropped does not come
back.

## What a chat is handed unasked

With the person's words, an agent is handed what of the project's past bears on them (`past::lead`), as
Relay's own words after theirs, which the chat does not show as said:

- up to three answers that share near two rare words with the message, each told once a chat;
- with a chat's first words, up to two past turns that hold half of what the message is about and
  near two of its rare words, a line each with the number that reads the whole.

Most messages match nothing and cost nothing. A chat on a model of this PC is handed none.

## What agents learned

Claude Code keeps that itself: a memory folder a repository, which every checkout and chat shares, its
index read into each of them. Relay adds no second one. What it cannot know, the answers given through Relay
and the chats that are gone, is what this file is about.
