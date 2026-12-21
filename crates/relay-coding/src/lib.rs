//! What makes coding cheaper for the agents that work in Relay (`docs/CODING.md`): a build's or a
//! test run's long log as its errors ([`log`]).
//!
//! Nothing here talks to the engine, keeps an index or leaves a process behind: an answer is made
//! when it is asked for, from the files as they are.

pub mod builds;
pub mod change;
pub mod find;
pub mod learned;
pub mod log;
pub mod program;
pub mod reach;
pub mod source;
pub mod trace;
