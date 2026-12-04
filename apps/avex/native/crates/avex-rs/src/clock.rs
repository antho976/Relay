//! The app's clocks. [`now_ns`] is the frame clock: monotonic nanoseconds since the app started,
//! for holds, presses and animation. Tests pin it per thread ([`pin`]), so a hold or a long press
//! is timed by the frames they pass in, never the real clock.
//!
//! [`boot_ms`] is the rest's clock: the boot clock (`CLOCK_BOOTTIME`), Android's
//! `SystemClock.elapsedRealtime()`, which keeps counting while the phone sleeps. `Instant` (and so
//! the frame clock) is `CLOCK_MONOTONIC`, which stops in deep sleep: a rest timed on it would end
//! late by however long the phone slept. The Java shell schedules the rest's alarm on the same
//! number (`ELAPSED_REALTIME_WAKEUP`), so the two sides never convert.

use std::cell::Cell;
use std::sync::OnceLock;
use std::time::Instant;

static START: OnceLock<Instant> = OnceLock::new();

thread_local! {
    static PINNED: Cell<Option<u64>> = const { Cell::new(None) };
}

pub fn now_ns() -> u64 {
    if let Some(t) = PINNED.with(Cell::get) {
        return t;
    }
    START.get_or_init(Instant::now).elapsed().as_nanos() as u64
}

/// Tests and shots: this thread's clock reads `ns` until pinned again.
pub fn pin(ns: u64) {
    PINNED.with(|p| p.set(Some(ns)));
}

/// The boot clock in milliseconds: time since boot, sleep included.
#[cfg(all(any(target_os = "linux", target_os = "android"), target_pointer_width = "64"))]
pub fn boot_ms() -> i64 {
    /// `CLOCK_BOOTTIME` on Linux and Android.
    const CLOCK_BOOTTIME: i32 = 7;
    // `struct timespec` on the 64-bit targets built (arm64, x86_64): two 64-bit fields.
    #[repr(C)]
    struct Timespec {
        sec: i64,
        nsec: i64,
    }
    unsafe extern "C" {
        fn clock_gettime(clock: i32, tp: *mut Timespec) -> i32;
    }
    let mut t = Timespec { sec: 0, nsec: 0 };
    // Cannot fail for a clock the kernel has had since 2.6.39; on a failure the frame clock stands in.
    if unsafe { clock_gettime(CLOCK_BOOTTIME, &mut t) } != 0 {
        return (now_ns() / 1_000_000) as i64;
    }
    t.sec * 1000 + t.nsec / 1_000_000
}

/// Elsewhere (no such clock, or a 32-bit `timespec` this does not declare): the frame clock.
#[cfg(not(all(any(target_os = "linux", target_os = "android"), target_pointer_width = "64")))]
pub fn boot_ms() -> i64 {
    (now_ns() / 1_000_000) as i64
}

