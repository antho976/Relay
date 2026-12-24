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
        *self.0 = Slot::New;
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

/// Has the card closed before the program ends. The driver goes on with new shaders in threads of its own, and what one of
/// them works with was taken from under it when a program ended soon after: it fell with all its work done. Asked for anew
/// each time shaders were made, for what is asked for last is done first: the driver loads its compiler only when it needs
/// one, and that would end before a card closed for shaders made earlier.
pub(super) fn close_at_end() {
    extern "C" {
        fn atexit(f: extern "C" fn()) -> i32;
    }
    extern "C" fn close() {
        // By another thread: what this one had of its own is gone by now.
        let _ = std::panic::catch_unwind(|| std::thread::Builder::new().name("gpu-close".into()).spawn(|| {
            // A picture that is still being drawn is not waited for long.
            for _ in 0..100 {
                if let Ok(mut s) = SLOT.try_lock() {
                    if let Slot::Open(mut c, _) = std::mem::replace(&mut *s, Slot::None("the program ends".into())) {
                        c.free();
                    }
                    return;
                }
                std::thread::sleep(Duration::from_millis(10));
            }
        }).map(|t| t.join()));
    }
    unsafe { atexit(close) };
}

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
            required_features: needs | adapter.features() & wgpu::Features::PIPELINE_CACHE,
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
        let info = adapter.get_info();
        let pipes = super::pipes::Pipes::new(&device, &info);
        let card = Card { store: Store::new(&device), name: info.name, device, queue, adapter, fault, rooms: HashMap::new(), pipes, pace: super::pipes::paces(), step: 0.03 };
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
        self.queue.submit([enc.finish()]).ok_or_else(|| self.well().err().unwrap_or_else(|| "the graphics card took no more work".into()))
    }

    /// Waits until a piece of work is done.
    pub fn wait(&self, for_: wgpu::SubmissionIndex) -> Result<(), String> {
        let done = self.device.poll(wgpu::PollType::Wait { submission_index: Some(for_), timeout: Some(STUCK) });
        self.well()?;
        done.map(|_| ()).map_err(|e| format!("the graphics card did not answer: {e}"))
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
