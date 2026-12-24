//! The shaders, put together from their parts and made ready when first used.

use std::sync::{Arc, OnceLock};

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
    /// What each pixel still wants.
    Tiles,
    /// The cleaning, and what is given back.
    Clean,
}

impl Of {
    fn parts(self) -> &'static [&'static str] {
        match self {
            Of::Paths => &["enable wgpu_ray_query;\n", part!("base"), part!("surface"), part!("stuff"), part!("lights"), part!("air"), part!("pool"), part!("walk"), part!("paths")],
            Of::Tiles => &["enable wgpu_ray_query;\n", part!("base"), part!("tiles")],
            Of::Clean => &["enable wgpu_ray_query;\n", part!("base"), part!("clean")],
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(super) enum Pipe {
    Paths,
    Kept,
    Wanting,
    Telling,
    Resolve,
    Settle,
    Ready,
    Over,
    Spread,
    Near,
    Level,
    Out,
}

const ALL: [(Pipe, Of, &str); 12] = [
    (Pipe::Paths, Of::Paths, "paths"), (Pipe::Kept, Of::Paths, "kept"), (Pipe::Wanting, Of::Tiles, "wanting"), (Pipe::Telling, Of::Tiles, "telling"),
    (Pipe::Resolve, Of::Clean, "resolve"), (Pipe::Settle, Of::Clean, "settle"), (Pipe::Ready, Of::Clean, "ready"), (Pipe::Over, Of::Clean, "over"),
    (Pipe::Spread, Of::Clean, "spread"), (Pipe::Near, Of::Clean, "near"), (Pipe::Level, Of::Clean, "level"), (Pipe::Out, Of::Clean, "given"),
];

/// Buffers of the film a kernel may use, all of them in one group: the film's own, then the cleaning's.
pub(super) const FILM: u32 = 7;
pub(super) const CLEANS: u32 = 10;

pub(super) struct Pipes {
    device: wgpu::Device,
    pub scene: wgpu::BindGroupLayout,
    pub film: wgpu::BindGroupLayout,
    pub cleans: wgpu::BindGroupLayout,
    paths: wgpu::PipelineLayout,
    clean: wgpu::PipelineLayout,
    made: [OnceLock<Arc<wgpu::ComputePipeline>>; ALL.len()],
}

impl Pipes {
    pub fn new(device: &wgpu::Device) -> Pipes {
        let entry = |binding: u32, ty: wgpu::BindingType| wgpu::BindGroupLayoutEntry { binding, visibility: wgpu::ShaderStages::COMPUTE, ty, count: None };
        let buffer = |read_only: bool| wgpu::BindingType::Buffer { ty: wgpu::BufferBindingType::Storage { read_only }, has_dynamic_offset: false, min_binding_size: None };
        let scene = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("scene"),
            entries: &(0..7).map(|i| entry(i, if i == 1 { wgpu::BindingType::AccelerationStructure { vertex_return: false } } else { buffer(true) })).collect::<Vec<_>>(),
        });
        let some = |label, n: u32| device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor { label: Some(label), entries: &(0..n).map(|i| entry(i, buffer(false))).collect::<Vec<_>>() });
        let (film, cleans) = (some("film", FILM), some("cleans", CLEANS));
        let layout = |second: &wgpu::BindGroupLayout| device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor { label: None, bind_group_layouts: &[Some(&scene), Some(second)], immediate_size: 16 });
        let (paths, clean) = (layout(&film), layout(&cleans));
        Pipes { device: device.clone(), scene, film, cleans, paths, clean, made: Default::default() }
    }

    pub fn get(&self, pipe: Pipe) -> Arc<wgpu::ComputePipeline> {
        let i = ALL.iter().position(|a| a.0 == pipe).expect("each is in the list");
        self.made[i].get_or_init(|| {
            let (_, of, entry) = ALL[i];
            let source = wgpu::ShaderSource::Wgsl(of.parts().concat().into());
            // SAFETY: what is checked otherwise is that no list is read past its end and no loop goes on for ever: the
            // lists are this module's own, every loop counts, and the driver keeps reads within a buffer besides.
            let module = unsafe { self.device.create_shader_module_trusted(wgpu::ShaderModuleDescriptor { label: Some(entry), source }, wgpu::ShaderRuntimeChecks::unchecked()) };
            Arc::new(self.device.create_compute_pipeline(&wgpu::ComputePipelineDescriptor {
                label: Some(entry),
                layout: Some(if of == Of::Clean { &self.clean } else { &self.paths }),
                module: &module,
                entry_point: Some(entry),
                compilation_options: wgpu::PipelineCompilationOptions { zero_initialize_workgroup_memory: false, ..Default::default() },
                cache: None,
            }))
        }).clone()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// No card is needed to know that the shaders are sound.
    #[test]
    fn the_shaders_are_sound() {
        use wgpu::naga::{front::wgsl, valid::{Capabilities, ValidationFlags, Validator}};
        for of in [Of::Paths, Of::Tiles, Of::Clean] {
            let source = of.parts().concat();
            let module = wgsl::parse_str(&source).unwrap_or_else(|e| panic!("{of:?}: {}", e.emit_to_string(&source)));
            Validator::new(ValidationFlags::all(), Capabilities::all()).validate(&module).unwrap_or_else(|e| panic!("{of:?}: {}", e.emit_to_string(&source)));
        }
    }
}
