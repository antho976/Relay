//! Tests that point the engine at a provider's files through this process's environment, linked as
//! one executable and run one at a time: each holds [`ENV`] from before it sets a variable until it
//! ends, and sets every one it reads. They were an executable each, another link of the engine
//! (200 MB) for one test.

use std::sync::{Mutex, MutexGuard, PoisonError};

#[path = "transcript.rs"]
mod transcript;
#[path = "usage_source.rs"]
mod usage_source;

static ENV: Mutex<()> = Mutex::new(());

/// The environment is this test's until the guard goes; a test that failed does not keep it.
pub fn alone() -> MutexGuard<'static, ()> {
    ENV.lock().unwrap_or_else(PoisonError::into_inner)
}
