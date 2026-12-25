//! The shaders, put together from their parts and made ready when first used.

use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};

macro_rules! part {
    ($name:literal) => {
        include_str!(concat!("wgsl/", $name, ".wgsl"))
    };
}

/// A shader with all its parts.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum Of {
    /// What follows paths: every kind of surface, light and air in it.
    Paths,
    /// What is worked out before and after: the light in the air, which paths bring too, what goes about, and what is
    /// asked of motes and for a relief.
    Before,
    /// What each pixel still wants.
    Tiles,
    /// The cleaning, and what is given back.
    Clean,
}

impl Of {
    fn parts(self) -> &'static [&'static str] {
        match self {
            Of::Paths => &["enable wgpu_ray_query;\n", part!("base"), part!("surface"), part!("grain"), part!("cover"), part!("stuff"), part!("lights"), part!("hair"), part!("air"), part!("far"), part!("glow"), part!("char"), part!("pool"), part!("walk"), part!("paths")],
            Of::Before => &["enable wgpu_ray_query;\n", part!("base"), part!("surface"), part!("grain"), part!("cover"), part!("stuff"), part!("lights"), part!("hair"), part!("air"), part!("far"), part!("glow"), part!("char"), part!("pool"), part!("walk"), part!("paths"), part!("mist"), part!("goes"), part!("asks")],
            Of::Tiles => &["enable wgpu_ray_query;\n", part!("base"), part!("tiles")],
            Of::Clean => &["enable wgpu_ray_query;\n", part!("base"), part!("clean")],
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub(super) enum Pipe {
    Paths,
    Scouts,
    Parted,
    Joined,
    Kept,
    Wanting,
    Telling,
    Resolve,
    Settle,
    Ready,
    Over,
    Spread,
    Graven,
    Apart,
    Near,
    Level,
    Out,
    MistAround,
    MistOn,
    MistEye,
    MistDown,
    MistEven,
    GoesBoxes,
    HairBoxes,
    FarDown,
    Motes,
    Relief,
}

/// What a picture has that others have not: one without is not to pay for it, and has shaders without it.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Default)]
pub(super) struct With {
    pub air: bool,
    pub going: bool,
    pub hair: bool,
    pub sky: bool,
    pub glows: bool,
}

const ALL: [(Pipe, Of, &str); 27] = [
    (Pipe::Paths, Of::Paths, "paths"), (Pipe::Scouts, Of::Paths, "scouting"), (Pipe::Parted, Of::Paths, "parted"), (Pipe::Joined, Of::Paths, "joined"), (Pipe::Kept, Of::Paths, "kept"), (Pipe::Wanting, Of::Tiles, "wanting"), (Pipe::Telling, Of::Tiles, "telling"),
    (Pipe::Resolve, Of::Clean, "resolve"), (Pipe::Settle, Of::Clean, "settle"), (Pipe::Ready, Of::Clean, "ready"), (Pipe::Over, Of::Clean, "over"),
    (Pipe::Spread, Of::Clean, "spread"), (Pipe::Graven, Of::Clean, "graven"), (Pipe::Apart, Of::Clean, "apart_from"), (Pipe::Near, Of::Clean, "near"), (Pipe::Level, Of::Clean, "level"), (Pipe::Out, Of::Clean, "given"),
    (Pipe::MistAround, Of::Before, "mist_around"), (Pipe::MistOn, Of::Before, "mist_on"), (Pipe::MistEye, Of::Before, "mist_eye"), (Pipe::MistDown, Of::Before, "mist_down"), (Pipe::MistEven, Of::Before, "mist_even"), (Pipe::GoesBoxes, Of::Before, "goes_boxes"), (Pipe::HairBoxes, Of::Before, "hair_boxes"), (Pipe::FarDown, Of::Before, "far_down"),
    (Pipe::Motes, Of::Before, "motes"), (Pipe::Relief, Of::Before, "relief"),
];

/// How many kernels there are.
pub(super) const KINDS: usize = ALL.len();

pub(super) fn paces() -> [f64; KINDS] {
    ALL.map(|a| a.0.starts().1)
}

impl Pipe {
    fn of(self) -> (Pipe, Of, &'static str) {
        ALL[self as usize]
    }

    /// How many items a group of it has, and how many it does in a millisecond, before that is known better: of paths, the
    /// steps of them all.
    pub fn starts(self) -> (u32, f64) {
        match self {
            Pipe::MistAround | Pipe::MistOn => (8, 5.),
            Pipe::MistEye => (16, 200.),
            Pipe::Motes => (8, 200.),
            Pipe::FarDown => (64, 1000.),
            Pipe::Paths => (64, 50_000.),
            _ => (64, 2000.),
        }
    }
}

/// Buffers of the film a kernel may use, all of them in one group: the film's own, then the cleaning's.
pub(super) const FILM: u32 = 8;
pub(super) const CLEANS: u32 = 10;

pub(super) struct Pipes {
    device: wgpu::Device,
    pub scene: wgpu::BindGroupLayout,
    pub film: wgpu::BindGroupLayout,
    pub cleans: wgpu::BindGroupLayout,
    paths: wgpu::PipelineLayout,
    clean: wgpu::PipelineLayout,
    made: Mutex<HashMap<(Pipe, With), Arc<wgpu::ComputePipeline>>>,
    keep: Option<Keep>,
}

/// Pipelines as the driver made them, kept from one run of the program to the next: the large ones take it seconds, and
/// the store it has of its own is one for all programs, where a game's push out these.
struct Keep {
    cache: wgpu::PipelineCache,
    file: PathBuf,
    new: AtomicBool,
}

impl Keep {
    fn of(device: &wgpu::Device, card: &wgpu::AdapterInfo) -> Option<Keep> {
        if !device.features().contains(wgpu::Features::PIPELINE_CACHE) {
            return None;
        }
        let mut h = blake3::Hasher::new();
        [Of::Paths, Of::Before, Of::Tiles, Of::Clean].iter().flat_map(|of| of.parts()).for_each(|p| { h.update(p.as_bytes()); });
        let name = format!("{}-{}", wgpu::util::pipeline_cache_key(card)?, &h.finalize().to_hex()[..16]);
        let file = crate::cache::Cache::default_disk()?.join("gpu").join(name);
        let data = std::fs::read(&file).ok().filter(|b| b.len() > 32 && blake3::hash(&b[32..]).as_bytes() == &b[..32]);
        // SAFETY: what is read is what [`Keep::write`] wrote, whole, as its sum says; whose it is wgpu and the driver look.
        let cache = unsafe { device.create_pipeline_cache(&wgpu::PipelineCacheDescriptor { label: None, data: data.as_ref().map(|b| &b[32..]), fallback: true }) };
        Some(Keep { cache, file, new: AtomicBool::new(false) })
    }

    /// Writes them down if there are new ones. That it cannot be written costs the next run its seconds and no more.
    fn write(&self) {
        let Some(data) = self.new.swap(false, Ordering::Relaxed).then(|| self.cache.get_data()).flatten() else { return };
        let Some(dir) = self.file.parent() else { return };
        // Those of older shaders go, but for a few: another build of this may be running beside it.
        let mut old: Vec<_> = std::fs::read_dir(dir).into_iter().flatten().flatten().filter(|e| e.path() != self.file).map(|e| (e.metadata().and_then(|m| m.modified()).ok(), e.path())).collect();
        old.sort();
        for (_, old) in old.iter().rev().skip(3) {
            let _ = std::fs::remove_file(old);
        }
        let _ = crate::service::write_atomic(&self.file, &[blake3::hash(&data).as_bytes().as_slice(), &data].concat());
    }
}

impl Pipes {
    pub fn new(device: &wgpu::Device, card: &wgpu::AdapterInfo) -> Pipes {
        let entry = |binding: u32, ty: wgpu::BindingType| wgpu::BindGroupLayoutEntry { binding, visibility: wgpu::ShaderStages::COMPUTE, ty, count: None };
        let buffer = |read_only: bool| wgpu::BindingType::Buffer { ty: wgpu::BufferBindingType::Storage { read_only }, has_dynamic_offset: false, min_binding_size: None };
        let scene = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("scene"),
            entries: &(0..8).map(|i| entry(i, if i == 1 { wgpu::BindingType::AccelerationStructure { vertex_return: false } } else { buffer(true) })).collect::<Vec<_>>(),
        });
        let some = |label, n: u32| device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor { label: Some(label), entries: &(0..n).map(|i| entry(i, buffer(false))).collect::<Vec<_>>() });
        let (film, cleans) = (some("film", FILM), some("cleans", CLEANS));
        let layout = |second: &wgpu::BindGroupLayout| device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor { label: None, bind_group_layouts: &[Some(&scene), Some(second)], immediate_size: 16 });
        let (paths, clean) = (layout(&film), layout(&cleans));
        Pipes { device: device.clone(), scene, film, cleans, paths, clean, made: Mutex::default(), keep: Keep::of(device, card) }
    }

    /// What asks nothing of the air is the same shader whether there is some or not, and the cleaning asks nothing at all.
    fn alike(pipe: Pipe, with: With) -> With {
        match pipe {
            Pipe::Relief => With { air: false, sky: false, glows: false, ..with },
            Pipe::FarDown => With { going: with.going, ..With::default() },
            // Only an eye sees the sky as finely as its picture is.
            Pipe::MistAround | Pipe::MistOn | Pipe::MistEye | Pipe::Motes => With { sky: false, ..with },
            Pipe::GoesBoxes => With { going: true, ..With::default() },
            Pipe::MistDown => With { air: with.air, ..With::default() },
            _ if matches!(pipe.of().1, Of::Paths | Of::Before) && !matches!(pipe, Pipe::Kept | Pipe::Parted | Pipe::Joined | Pipe::MistEven | Pipe::HairBoxes) => with,
            _ => With::default(),
        }
    }

    pub fn get(&self, pipe: Pipe, with: With) -> Arc<wgpu::ComputePipeline> {
        let with = Pipes::alike(pipe, with);
        self.made.lock().unwrap_or_else(|e| e.into_inner()).entry((pipe, with)).or_insert_with(|| self.make(pipe, with)).clone()
    }

    /// Makes those of these that are not made yet, all at once; how long that took.
    pub fn ready(&self, all: &[Pipe], with: With) -> std::time::Duration {
        let begun = std::time::Instant::now();
        let mut made = self.made.lock().unwrap_or_else(|e| e.into_inner());
        let new: Vec<(Pipe, With)> = all.iter().map(|p| (*p, Pipes::alike(*p, with))).filter(|k| !made.contains_key(k)).collect();
        let new: Vec<_> = std::thread::scope(|s| new.iter().map(|k| (*k, s.spawn(|| self.make(k.0, k.1)))).collect::<Vec<_>>().into_iter().filter_map(|(k, t)| Some((k, t.join().ok()?))).collect());
        if !new.is_empty() {
            super::card::close_at_end();
        }
        made.extend(new);
        begun.elapsed()
    }

    /// Keeps what was made for the next run of the program.
    pub fn keep(&self) {
        if let Some(k) = &self.keep {
            k.write();
        }
    }

    fn make(&self, pipe: Pipe, with: With) -> Arc<wgpu::ComputePipeline> {
        let (_, of, entry) = pipe.of();
        let source = wgpu::ShaderSource::Wgsl(of.parts().concat().into());
        // SAFETY: what is checked otherwise is that no list is read past its end and no loop goes on for ever: the
        // lists are this module's own, every loop counts, and the driver keeps reads within a buffer besides.
        let module = unsafe { self.device.create_shader_module_trusted(wgpu::ShaderModuleDescriptor { label: Some(entry), source }, wgpu::ShaderRuntimeChecks::unchecked()) };
        let constants = [("AIRY", with.air as u32 as f64), ("GOING", with.going as u32 as f64), ("HAIRY", with.hair as u32 as f64), ("WIDE", with.sky as u32 as f64), ("GLOWS", with.glows as u32 as f64)];
        let made = Arc::new(self.device.create_compute_pipeline(&wgpu::ComputePipelineDescriptor {
            label: Some(entry),
            layout: Some(if of == Of::Clean { &self.clean } else { &self.paths }),
            module: &module,
            entry_point: Some(entry),
            compilation_options: wgpu::PipelineCompilationOptions { constants: if matches!(of, Of::Paths | Of::Before) { &constants } else { &[] }, zero_initialize_workgroup_memory: false },
            cache: self.keep.as_ref().map(|k| &k.cache),
        }));
        if let Some(k) = &self.keep {
            k.new.store(true, Ordering::Relaxed);
        }
        made
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn each_is_in_its_place() {
        assert!(ALL.iter().enumerate().all(|(i, a)| a.0 as usize == i));
    }

    /// No card is needed to know that the shaders are sound.
    #[test]
    fn the_shaders_are_sound() {
        use wgpu::naga::{front::wgsl, valid::{Capabilities, ValidationFlags, Validator}};
        for of in [Of::Paths, Of::Before, Of::Tiles, Of::Clean] {
            let source = of.parts().concat();
            let module = wgsl::parse_str(&source).unwrap_or_else(|e| panic!("{of:?}: {}", e.emit_to_string(&source)));
            Validator::new(ValidationFlags::all(), Capabilities::all()).validate(&module).unwrap_or_else(|e| panic!("{of:?}: {}", e.emit_to_string(&source)));
            // A place among the sums is as large as is put aside for it: a vec3u at its end once made it larger, and the last
            // places lay outside the list.
            if let Some((_, t)) = module.types.iter().find(|t| t.1.name.as_deref() == Some("Sum")) {
                let wgpu::naga::TypeInner::Struct { span, .. } = t.inner else { panic!("a sum of many things") };
                assert_eq!(span as u64, super::super::shoot::SUM, "{of:?}");
            };
        }
    }
}
