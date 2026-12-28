//! Avex, the person's gym app, in the Threads space (docs/GYM.md).
//!
//! Avex has no internet permission, so its data reaches the PC as the file it already writes:
//! Settings, Export, Training history (`avex_export.json`). [`export::read`] turns that file into a
//! [`model::History`]; the readings Relay draws and a thread's agent asks for are pure functions
//! of it ([`views`]). The PC's copy is read-only: each import replaces it whole, because the file
//! is the phone's whole history. The SQLite copy (`gym.db`) sits behind the `store` feature, so
//! the bus contract does not pull in SQLite.
//!
//! Weights are stored as Avex stores them, in pounds, and shown in the person's unit (Avex's
//! `useKg`), rounded as Avex rounds them on screen.

pub mod export;
pub mod model;
pub mod views;

// Avex RS, stage 1 (apps/avex/docs/RS_PLAN.md): the Kotlin app's rules, ported. None needs `store`.
pub mod e1rm;
pub mod gear;
pub mod library;
pub mod records;
pub mod units;
// The second slice: "Build me a plan".
pub mod generator;
pub mod plans;
pub mod program;
pub mod recovery;
pub mod rng;
pub mod session;
pub mod splits;
pub mod volume;
// The third slice: the warm-up and the rest between sets.
pub mod rest;
pub mod warmup;
// Stage 2d: the coach's one line on the finish sheet (Kotlin `SessionOpinion`).
pub mod opinion;
// Stage 3: the coach's set-by-set rules. `progression` is the Kotlin port; `coach` puts the
// owner's gear on top of it (new).
pub mod coach;
pub mod progression;
// Stage 3, second half: the weekly pass, the block, the outcome watch and today's directive.
pub mod week;
// Stage 4: the watch's wire (the Kotlin `shared/protocol` JSON), pure.
pub mod wire;
// Stage 4: the phone end's pure rules (which lift the wrist is on, what is republished, the buzz).
pub mod watch;
// Stage 5: cardio, the conditioning week and the aerobic base (Kotlin `domain/cardio`, `domain/engine`).
pub mod cardio;
// Stage 6: the Academy's lessons, the course, the ledger's fold and what the coach points to.
pub mod academy;
// Stage 7: Profile's figures (lifetime, streak, consistency, strength, volume, effort, body, photos).
pub mod stats;
// Stage 9: Health Connect's readings (what to ask for, the records as rows) and the reminder.
pub mod health;
pub mod reminder;
// Stage 8: `gym.sync`'s wire (apps/avex/docs/RS_SYNC.md), pure so relay-bus needs no SQLite.
pub mod sync_wire;

#[cfg(feature = "store")]
pub mod store;

// Avex RS's store, `avex.db` (apps/avex/docs/RS_STORE.md).
#[cfg(feature = "avex")]
pub mod avex;
