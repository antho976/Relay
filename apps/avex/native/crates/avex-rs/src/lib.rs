//! Avex RS, the gym app in Rust (apps/avex/docs/RS_PLAN.md). Stage 2's first slice: the app runs
//! on the store (`avex.db`, relay-gym's `avex` feature) through one worker thread (`store`), opens
//! on the first-run page (`setup`) until there is a program, then on Train, worked out by `today`.
//! `seed` makes the lived-in demo store; `workout` is the workout screen, `day` its rules.
//! `shell` decides what Android shows and schedules for a workout (the service's notification,
//! the rest's alarm); `backup` brings the Kotlin app's backup in.
//!
//! `app` holds the state and draws a frame; `train`, `setup`, `workout` and `pages` are the pages; `kit` the controls
//! and the layout every page shares; `theme` the look. `draw`, `gfx` and `ui` are the canvas, the
//! GPU and the finger, copied from Relay Code; `desktop` is the desktop front end (a window, and
//! `--shot` with none), `android` the phone's (GameActivity).

pub mod academy;
pub mod anatomy;
pub mod appearance;
pub mod app;
pub mod backup;
pub mod body;
pub mod cardio;
pub mod cardio_log;
pub mod cardio_page;
pub mod chart;
pub mod checkin;
pub mod coach;
pub mod clock;
pub mod day;
pub mod draw;
pub mod figures;
pub mod gear;
pub mod gfx;
pub mod glyphs;
pub mod haptic;
pub mod history;
pub mod kit;
pub mod notify;
pub mod open;
pub mod lift;
pub mod motion;
pub mod photo_view;
pub mod photos;
pub mod plan;
pub mod profile;
pub mod seed;
pub mod session;
pub mod settings;
pub mod setup;
pub mod shell;
pub mod sketch;
pub mod sketches;
pub mod store;
pub mod summary;
pub mod sync;
pub mod sync_net;
pub mod sync_store;
pub mod sync_wire;
pub mod theme;
pub mod today;
pub mod train;
pub mod ui;
pub mod wake;
pub mod watch;
pub mod workout;

#[cfg(test)]
mod flows;
#[cfg(test)]
mod flows_workout;
#[cfg(test)]
mod flows_history;
#[cfg(test)]
mod flows_import;
#[cfg(test)]
mod flows_coach;
#[cfg(test)]
mod flows_cardio;
#[cfg(test)]
mod flows_academy;
#[cfg(test)]
mod flows_profile;
#[cfg(test)]
mod flows_appearance;
#[cfg(test)]
mod flows_health;
#[cfg(test)]
mod flows_sync;

#[cfg(not(target_os = "android"))]
pub mod desktop;

#[cfg(target_os = "android")]
pub mod android;
