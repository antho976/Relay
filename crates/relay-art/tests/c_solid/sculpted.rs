//! A sculpting as the C is told it, and the fields it asks the Rust for.
use relay_art::recipe::Sculpt;
use std::ffi::c_void;

pub fn told(_: &Sculpt) -> *const c_void { std::ptr::null() }
pub fn needs() -> *const c_void { std::ptr::null() }
