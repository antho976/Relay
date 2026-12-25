//! The graphics card: found and opened when a picture first needs it, once for as long as the program runs, and its
//! memory given back when nothing was drawn for a while. No window, and nothing of a desktop's.

use super::store::Store;
use std::collections::HashMap;
use std::sync::{Arc, Mutex, MutexGuard};
use std::time::{Duration, Instant};
use wgpu::hal::api::Vulkan;

/// After so long without a picture all that is on the card is let go of.
const QUIET: Duration = Duration::from_secs(20);
/// Of the memory that is free, how much one picture may take with all that is kept for the next: the desktop, a game
/// or an engine has the rest.
const SHARE: f64 = 0.6;
/// How long one short piece of work may take before the card is thought to be lost.
const STUCK: Duration = Duration::from_secs(20);
/// How long the end of the program waits for what the card is at.
const REST: Duration = Duration::from_secs(5);
/// What a picture is told that was still being drawn then.
const ENDS: &str = "the program ends";

/// The one way for work to the card. Shut when the program ends: a shader whose code goes away while it runs is a fault of
/// the whole card, the desktop's part of it too.
struct Way {
    shut: bool,
    to: Option<wgpu::Device>,
}

static WAY: Mutex<Way> = Mutex::new(Way { shut: false, to: None });

fn way() -> MutexGuard<'static, Way> {
    WAY.lock().unwrap_or_else(|e| e.into_inner())
}

/// Sends a piece of work.
pub(super) fn send(queue: &wgpu::Queue, enc: wgpu::CommandEncoder) -> Result<wgpu::SubmissionIndex, String> {
    let work = enc.finish();
    let way = way();
    if way.shut {
        return Err(ENDS.into());
    }
    let sent = queue.submit([work]);
    drop(way);
    sent.ok_or_else(|| "the graphics card took no more work".into())
}

/// Shuts the way to the card, waits for what it is at and lets go of it; how it was left, in a word or two. The first thing
/// at the end of a program, whatever way it ends by itself.
pub(super) fn rest() -> &'static str {
    let to = {
        let mut way = way();
        way.shut = true;
        way.to.take()
    };
    let Some(device) = to else { return "not in use" };
    let idle = !matches!(device.poll(wgpu::PollType::Wait { submission_index: None, timeout: Some(REST) }), Err(wgpu::PollError::Timeout));
    drop(device);
    if !idle {
        return "still at work after 5 s";
    }
    // Whose picture it was at comes to an end where it would send more, but not out of the middle of making a shader.
    for _ in 0..400 {
        let mut s = match SLOT.try_lock() {
            Ok(s) => s,
            Err(std::sync::TryLockError::Poisoned(e)) => e.into_inner(),
            Err(std::sync::TryLockError::WouldBlock) => {
                std::thread::sleep(Duration::from_millis(5));
                continue;
            }
        };
        if let Slot::Open(mut c, _) = std::mem::replace(&mut *s, Slot::None(ENDS.into())) {
            c.free();
        }
        return "let go of";
    }
    "at rest"
}

pub(super) struct Card {
    pub device: wgpu::Device,
    pub queue: wgpu::Queue,
    pub name: String,
    adapter: wgpu::Adapter,
    /// The first thing that went wrong, in its own words.
    fault: Arc<Mutex<Option<String>>>,
    /// What is kept from one picture to the next.
    pub store: Store,
    /// Room each kind of thing is worked out in, as large as it was ever needed.
    rooms: HashMap<&'static str, wgpu::Buffer>,
    pub pipes: super::pipes::Pipes,
    /// What each kernel does in a millisecond, as last seen (of paths, their steps): how much is asked for at once
    /// goes by it.
    pub pace: [f64; super::pipes::KINDS],
    /// How long one step of a path takes, in milliseconds, where they are too few to keep the card busy.
    pub step: f64,
    /// How long pieces of this picture's work hold it.
    pub held: Held,
}

/// What a picture's pieces of work held the card for, and how small the next may be because of it. The driver takes the card
/// away from who holds it for seconds, and until then the desktop stands still.
pub struct Held {
    /// Of the least that is asked for at once elsewhere, how much is here.
    pub least: f64,
    /// How many pieces after one another held it far too long though they were as small as they get.
    slow: u32,
}

impl Held {
    /// Milliseconds from where the next pieces are smaller, below what keeps the card busy too.
    const LONG: f64 = 200.;
    pub const LEAST: f64 = 1. / 64.;
    /// So many of the smallest that took five times as long: the picture is not for the card.
    const SLOW: u32 = 4;

    pub const NEW: Held = Held { least: 1., slow: 0 };

    /// A piece took so long.
    pub fn took(&mut self, ms: f64) -> Result<(), String> {
        if ms <= Held::LONG {
            self.slow = 0;
            if ms < Held::LONG / 10. {
                self.least = (self.least * 1.25).min(1.);
            }
            return Ok(());
        }
        self.slow = if self.least <= Held::LEAST && ms > Held::LONG * 5. { self.slow + 1 } else { 0 };
        self.least = (self.least / 4.).max(Held::LEAST);
        if self.is_too_long() { Err(format!("even the smallest piece of its work holds the graphics card for {:.1} s", ms / 1e3)) } else { Ok(()) }
    }

    pub fn is_too_long(&self) -> bool {
        self.slow >= Held::SLOW
    }
}

enum Slot {
    /// Nobody has looked yet.
    New,
    /// There is none, or none that can: that does not change while the program runs.
    None(String),
    Open(Box<Card>, Instant),
}

static SLOT: Mutex<Slot> = Mutex::new(Slot::New);

/// The card, for one picture at a time.
pub(super) struct Hold(MutexGuard<'static, Slot>);

impl std::ops::Deref for Hold {
    type Target = Card;
    fn deref(&self) -> &Card {
        match &*self.0 { Slot::Open(c, _) => c, _ => unreachable!("held only when open") }
    }
}

impl std::ops::DerefMut for Hold {
    fn deref_mut(&mut self) -> &mut Card {
        match &mut *self.0 { Slot::Open(c, _) => c, _ => unreachable!("held only when open") }
    }
}

impl Hold {
    /// The card did not do as it should: all of it is let go of, and the next picture opens it anew.
    pub fn lost(mut self) {
        if let Slot::Open(c, _) = &*self.0 {
            c.device.destroy();
        }
        way().to = None;
        // Twice is no accident of another program's any more, and each time the desktop feels it.
        static LOST: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
        *self.0 = if LOST.fetch_add(1, std::sync::atomic::Ordering::Relaxed) == 0 { Slot::New } else { Slot::None("the graphics card was lost twice: it is left alone until the program is started again".into()) };
    }
}

impl Drop for Hold {
    fn drop(&mut self) {
        if let Slot::Open(_, used) = &mut *self.0 {
            *used = Instant::now();
            sweep();
        }
    }
}

/// Whether there is a card to close at the end of the program.
static USED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// Has the card closed before the program ends. The driver goes on with new shaders in threads of its own, and what one of
/// them works with was taken from under it when a program ended soon after: it fell with all its work done.
///
/// What is asked for last is done first at an end, and the driver's compiler asks for things of its own whenever it comes to
/// them, so to ask after all others is no use: [`FIRST`] comes before them all. This one is for an end by another thread than
/// the main one, asked for anew each time shaders were made, which is mostly late enough.
pub(super) fn close_at_end() {
    extern "C" {
        fn atexit(f: extern "C" fn()) -> i32;
    }
    USED.store(true, std::sync::atomic::Ordering::SeqCst);
    #[cfg(all(target_os = "linux", target_env = "gnu"))]
    std::hint::black_box(&FIRST);
    unsafe { atexit(close) };
}

extern "C" fn close() {
    if !USED.load(std::sync::atomic::Ordering::SeqCst) { return }
    // By another thread: what this one had of its own is gone by now.
    let _ = std::panic::catch_unwind(|| std::thread::Builder::new().name("gpu-close".into()).spawn(crate::jobs::wind_up).map(|t| t.join()));
}

/// Asked for by the main thread before `main`, as something of its own that wants to be closed: the C library sees to those of
/// the thread that ends the program before it does anything else of the end (`exit`, "First, call the TLS destructors").
#[cfg(all(target_os = "linux", target_env = "gnu"))]
#[used]
#[link_section = ".init_array"]
static FIRST: extern "C" fn() = {
    use std::ffi::c_void;
    extern "C" {
        fn __cxa_thread_atexit_impl(f: extern "C" fn(*mut c_void), of: *mut c_void, by: *mut c_void) -> i32;
    }
    extern "C" fn closes(_: *mut c_void) {
        close();
    }
    extern "C" fn ask() {
        // SAFETY: `closes` takes nothing. The last says whose code it is, by any place in it, so that it is not unloaded before; without
        // one the library takes whose the last one was, and there was none yet.
        unsafe { __cxa_thread_atexit_impl(closes, std::ptr::null_mut(), closes as *mut c_void) };
    }
    ask
};

/// One thread looks after the card's memory while there is any to look after.
fn sweep() {
    static ON: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
    use std::sync::atomic::Ordering::SeqCst;
    if ON.swap(true, SeqCst) {
        return;
    }
    let made = std::thread::Builder::new().name("gpu-quiet".into()).spawn(|| loop {
        std::thread::sleep(Duration::from_secs(1));
        // Held by a picture: it is not quiet.
        let Ok(mut s) = SLOT.try_lock() else { continue };
        match &mut *s {
            Slot::Open(_, used) if used.elapsed() < QUIET => {}
            Slot::Open(c, _) => {
                c.free();
                ON.store(false, SeqCst);
                return;
            }
            _ => {
                ON.store(false, SeqCst);
                return;
            }
        }
    });
    if made.is_err() {
        ON.store(false, SeqCst);
    }
}

/// Its lock, as soon as no other picture has it: asked for again and again, so that a call that waits here for nobody ends.
fn taken() -> MutexGuard<'static, Slot> {
    use std::sync::TryLockError::{Poisoned, WouldBlock};
    let mut said = None;
    loop {
        match SLOT.try_lock() {
            Ok(s) => return s,
            Err(Poisoned(e)) => return e.into_inner(),
            Err(WouldBlock) => {}
        }
        crate::jobs::go_on();
        said.get_or_insert_with(|| crate::jobs::doing(|| "waits for the graphics card, which draws another picture".into()));
        std::thread::sleep(Duration::from_millis(3));
    }
}

/// The card, waited for while another picture has it; or why there is none.
pub(super) fn hold() -> Result<Hold, String> {
    let mut s = taken();
    if let Slot::New = &*s {
        *s = match Card::open() {
            Ok(c) => Slot::Open(Box::new(c), Instant::now()),
            Err(why) => Slot::None(why),
        };
    }
    match &*s {
        Slot::None(why) => Err(why.clone()),
        _ => Ok(Hold(s)),
    }
}

impl Card {
    fn open() -> Result<Card, String> {
        if std::env::var("RELAY_ART_GPU").is_ok_and(|v| v == "0" || v == "off") {
            return Err("RELAY_ART_GPU says to leave the graphics card alone".into());
        }
        let desc = wgpu::InstanceDescriptor {
            backends: wgpu::Backends::VULKAN,
            flags: if cfg!(debug_assertions) { wgpu::InstanceFlags::from_env_or_default() } else { wgpu::InstanceFlags::empty() },
            // More than is there is refused before it is taken from a game that runs.
            memory_budget_thresholds: wgpu::MemoryBudgetThresholds { for_resource_creation: Some(95), for_device_loss: None },
            ..wgpu::InstanceDescriptor::new_without_display_handle()
        };
        let all = pollster::block_on(wgpu::Instance::new(desc).enumerate_adapters(wgpu::Backends::VULKAN));
        // One that shares the processor's memory and its heat is no help to it; "any" takes a driver that is all
        // processor too, so that the tests hold the shaders where there is no card.
        let any = std::env::var("RELAY_ART_GPU").is_ok_and(|v| v == "any");
        let mut real: Vec<wgpu::Adapter> = all.into_iter().filter(|a| any || a.get_info().device_type == wgpu::DeviceType::DiscreteGpu).collect();
        if real.is_empty() {
            return Err("there is no graphics card".into());
        }
        let needs = wgpu::Features::EXPERIMENTAL_RAY_QUERY | wgpu::Features::IMMEDIATES;
        real.retain(|a| a.features().contains(needs) && a.limits().max_storage_buffers_per_shader_stage >= 16);
        real.sort_by_key(|a| std::cmp::Reverse(memory(a).map_or(0, |m| m.0)));
        let Some(adapter) = real.into_iter().next() else {
            return Err("the graphics card follows no rays by itself (Vulkan's ray query)".into());
        };
        let limits = wgpu::Limits { max_immediate_size: 16, ..adapter.limits() }.using_acceleration_structure_values(adapter.limits());
        let (device, queue) = pollster::block_on(adapter.request_device(&wgpu::DeviceDescriptor {
            label: Some("relay-art"),
            required_features: needs | adapter.features() & (wgpu::Features::PIPELINE_CACHE | wgpu::Features::TIMESTAMP_QUERY),
            required_limits: limits,
            // SAFETY: the ray queries are this crate's own shaders, held to the processor's tracer by its tests.
            experimental_features: unsafe { wgpu::ExperimentalFeatures::enabled() },
            memory_hints: wgpu::MemoryHints::MemoryUsage,
            ..Default::default()
        })).map_err(|e| format!("the graphics card did not open: {e}"))?;
        let fault: Arc<Mutex<Option<String>>> = Arc::default();
        let say = |f: &Arc<Mutex<Option<String>>>| {
            let f = f.clone();
            move |s: String| { f.lock().unwrap_or_else(|e| e.into_inner()).get_or_insert(s); }
        };
        let (error, lost) = (say(&fault), say(&fault));
        device.on_uncaptured_error(Arc::new(move |e: wgpu::Error| error(match e {
            wgpu::Error::OutOfMemory { .. } => "it ran out of memory".into(),
            e => e.to_string(),
        })));
        device.set_device_lost_callback(move |why, s| if why != wgpu::DeviceLostReason::Destroyed { lost(format!("it was lost ({s})")) });
        {
            let mut way = way();
            if way.shut {
                return Err(ENDS.into());
            }
            way.to = Some(device.clone());
        }
        let info = adapter.get_info();
        let pipes = super::pipes::Pipes::new(&device, &info);
        let card = Card { store: Store::new(&device), name: info.name, device, queue, adapter, fault, rooms: HashMap::new(), pipes, pace: super::pipes::paces(), step: 0.03, held: Held::NEW };
        card.well()?;
        Ok(card)
    }

    /// Whether all that was asked of it so far was done.
    pub fn well(&self) -> Result<(), String> {
        match &*self.fault.lock().unwrap_or_else(|e| e.into_inner()) {
            Some(f) => Err(format!("the graphics card: {f}")),
            None => Ok(()),
        }
    }

    /// Bytes this picture may take on the card, with what is kept from those before it.
    pub fn budget(&self) -> u64 {
        let free = memory(&self.adapter).map_or(1 << 30, |(whole, used)| whole.saturating_sub(used));
        ((free + self.bytes()) as f64 * SHARE) as u64
    }

    /// What is held on it now.
    pub fn bytes(&self) -> u64 {
        self.store.bytes() + self.rooms.values().map(|b| b.size()).sum::<u64>()
    }

    /// Lets go of all that lies on it.
    pub fn free(&mut self) {
        self.rooms.clear();
        self.store.empty(&self.device);
        // What was let go of is given back once the card is asked how it is.
        let _ = self.device.poll(wgpu::PollType::wait_indefinitely());
    }

    /// Room for `bytes`, whatever was in it before.
    pub fn room(&mut self, name: &'static str, bytes: u64) -> wgpu::Buffer {
        use wgpu::BufferUsages as U;
        // A list of none is still one the shader could read a first of.
        let bytes = bytes.max(256).next_multiple_of(16);
        // Far too large a one is a large picture's, long done.
        if self.rooms.get(name).is_none_or(|b| b.size() < bytes || b.size() > bytes * 8 + (1 << 24)) {
            self.rooms.remove(name);
            let read = name.starts_with("read");
            let usage = if read { U::MAP_READ | U::COPY_DST } else if name.ends_with("boxes") { U::STORAGE | U::BLAS_INPUT } else { U::STORAGE | U::COPY_SRC | U::COPY_DST };
            let b = self.device.create_buffer(&wgpu::BufferDescriptor { label: Some(name), size: bytes, usage, mapped_at_creation: false });
            self.rooms.insert(name, b);
        }
        self.rooms[name].clone()
    }

    /// Room filled with this.
    pub fn filled(&mut self, name: &'static str, data: &[u8]) -> wgpu::Buffer {
        let b = self.room(name, data.len() as u64);
        if !data.is_empty() {
            self.queue.write_buffer(&b, 0, data);
        }
        b
    }

    /// Sends a piece of work.
    pub fn sent(&self, enc: wgpu::CommandEncoder) -> Result<wgpu::SubmissionIndex, String> {
        send(&self.queue, enc).map_err(|e| self.well().err().unwrap_or(e))
    }

    /// Waits until a piece of work is done.
    pub fn wait(&self, for_: wgpu::SubmissionIndex) -> Result<(), String> {
        let done = self.device.poll(wgpu::PollType::Wait { submission_index: Some(for_), timeout: Some(STUCK) });
        self.well()?;
        done.map(|_| ()).map_err(|e| {
            // Not to be waited for again, nor to be given more: it is as good as lost.
            let why = format!("it did not answer: {e}");
            self.fault.lock().unwrap_or_else(|e| e.into_inner()).get_or_insert(why.clone());
            format!("the graphics card: {why}")
        })
    }

    /// Bytes read back, from where each part begins and how long it is.
    pub fn read(&mut self, name: &'static str, parts: &[(&wgpu::Buffer, u64, u64)]) -> Result<Vec<u8>, String> {
        let whole: u64 = parts.iter().map(|p| p.2).sum();
        let to = self.room(name, whole);
        let mut enc = self.device.create_command_encoder(&Default::default());
        let mut at = 0;
        for (b, from, n) in parts {
            enc.copy_buffer_to_buffer(b, *from, &to, at, *n);
            at += n;
        }
        let ok = Arc::new(Mutex::new(false));
        let said = ok.clone();
        let sent = self.sent(enc)?;
        to.slice(..whole).map_async(wgpu::MapMode::Read, move |r| *said.lock().unwrap_or_else(|e| e.into_inner()) = r.is_ok());
        self.wait(sent)?;
        if !*ok.lock().unwrap_or_else(|e| e.into_inner()) {
            return Err("the graphics card did not give back what it found".into());
        }
        let got = to.slice(..whole).get_mapped_range().map(|m| m.to_vec()).map_err(|e| format!("the graphics card did not give back what it found: {e}"));
        to.unmap();
        got
    }
}

/// How much of its own memory the driver lets this program have, and how much it has: other programs' share is
/// already off the first.
fn memory(adapter: &wgpu::Adapter) -> Option<(u64, u64)> {
    use ash::vk;
    // SAFETY: only asked what it has.
    let a = unsafe { adapter.as_hal::<Vulkan>() }?;
    let mut now = vk::PhysicalDeviceMemoryBudgetPropertiesEXT::default();
    let mut all = vk::PhysicalDeviceMemoryProperties2::default().push_next(&mut now);
    // SAFETY: Vulkan 1.1, which ray queries need, and structures it knows; without the budget's extension they stay nought.
    unsafe { a.shared_instance().raw_instance().get_physical_device_memory_properties2(a.raw_physical_device(), &mut all) };
    let heaps = all.memory_properties;
    let own = (0..heaps.memory_heap_count as usize).filter(|i| heaps.memory_heaps[*i].flags.contains(vk::MemoryHeapFlags::DEVICE_LOCAL)).max_by_key(|i| heaps.memory_heaps[*i].size)?;
    match now.heap_budget[own] {
        0 => Some((heaps.memory_heaps[own].size / 2, 0)),
        b => Some((b, now.heap_usage[own])),
    }
}

#[cfg(test)]
mod tests {
    use super::Held;

    /// The driver's compiler asks for things to be done at the end from threads of its own, whenever it comes to them: the card
    /// is closed before any of that, though it was asked for first.
    #[test]
    fn the_card_is_closed_before_whatever_else_the_end_of_a_program_does() {
        extern "C" {
            fn atexit(f: extern "C" fn()) -> i32;
        }
        extern "C" fn later() {
            println!("the card was {}", if crate::jobs::over() { "closed" } else { "open" });
        }
        const ME: &str = "render::gpu::card::tests::the_card_is_closed_before_whatever_else_the_end_of_a_program_does";
        if std::env::var_os("RELAY_ART_ENDS").is_some() {
            super::close_at_end();
            unsafe { atexit(later) };
            return;
        }
        let ends = std::process::Command::new(std::env::current_exe().unwrap()).args(["--exact", ME, "--nocapture"]).env("RELAY_ART_ENDS", "1").output().unwrap();
        let said = String::from_utf8_lossy(&ends.stdout);
        assert!(ends.status.success() && said.contains("the card was closed"), "{said}");
    }

    #[test]
    fn a_piece_that_holds_the_card_makes_the_next_smaller_and_one_that_ever_does_ends_it() {
        let mut h = Held::NEW;
        // One that waited behind a game's picture, and then goes on as before.
        assert!(h.took(5.).is_ok() && h.took(400.).is_ok());
        assert_eq!(h.least, 0.25);
        (0..10).for_each(|_| assert!(h.took(5.).is_ok()));
        assert_eq!(h.least, 1.);
        // Work of which each part takes seconds.
        let many = (0..20).take_while(|_| h.took(3000.).is_ok()).count();
        assert!((4..=7).contains(&many) && h.is_too_long(), "{many}");
        // One that is slow, but not so slow as to freeze the desktop.
        let mut h = Held::NEW;
        assert!((0..50).all(|_| h.took(600.).is_ok()));
    }
}
