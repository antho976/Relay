// extern: naga
//! The card's programs as the C has them (c/gpu/spirv): what wgpu 31 with its naga makes of the shaders in src/render/gpu/wgsl, word for word.
//! `c/against.sh spirv` holds the files to the shaders; `WRITE=1 c/against.sh spirv` writes them anew after a shader changed.
//!
//! That these are the words wgpu gives the driver was seen with a libvulkan in between that wrote down each program handed to it (27 Dec 2026).

use naga::back::spv;
use naga::valid::{Capabilities, ValidationFlags, Validator};
use relay_art::render::gpu::pipes::{Of, Pipe, Pipes, With, ALL};
use std::collections::BTreeMap;
use std::fmt::Write;

/// What a program is made with, as wgpu-hal's Vulkan sets it for a card of Vulkan 1.3 or more whose shaders are trusted
/// (`ShaderRuntimeChecks::unchecked`): no bounds are looked at, no loop is counted, no group's memory is cleared beforehand.
fn options() -> spv::Options<'static> {
    use spv::Capability as C;
    let no = naga::proc::BoundsCheckPolicy::Unchecked;
    let mut o = spv::Options::default();
    o.lang_version = (1, 6);
    o.flags = spv::WriterFlags::LABEL_VARYINGS | spv::WriterFlags::FORCE_POINT_SIZE;
    o.capabilities = Some([C::Shader, C::Matrix, C::Sampled1D, C::Image1D, C::ImageQuery, C::DerivativeControl, C::StorageImageExtendedFormats, C::SampledCubeArray, C::SampleRateShading, C::RayQueryKHR, C::DotProductInputAllKHR, C::DotProductInput4x8BitKHR, C::DotProductInput4x8BitPackedKHR, C::DotProductKHR, C::Int8].into_iter().collect());
    o.bounds_check_policies = naga::proc::BoundsCheckPolicies { index: no, buffer: no, image_load: no, binding_array: no };
    o.zero_initialize_workgroup_memory = spv::ZeroInitializeWorkgroupMemoryMode::None;
    o.force_loop_bounding = false;
    o.ray_query_initialization_tracking = false;
    o.emit_int_div_checks = false;
    o.task_dispatch_limits = None;
    o.mesh_shader_primitive_indices_clamp = false;
    for (group, n) in [(0u32, 8u32), (1, 10)] {
        for binding in 0..n {
            o.binding_map.insert(naga::ResourceBinding { group, binding }, spv::BindingInfo { descriptor_set: group, binding, binding_array_size: None, external_texture: false });
        }
    }
    o
}

struct Read(naga::Module, naga::valid::ModuleInfo);

fn read(source: &str) -> Read {
    let module = naga::front::wgsl::parse_str(source).unwrap();
    let info = Validator::new(ValidationFlags::all(), Capabilities::all()).validate(&module).unwrap();
    Read(module, info)
}

fn words(from: &Read, of: Of, entry: &str, with: With, o: &spv::Options) -> Vec<u32> {
    let mut c = naga::back::PipelineConstants::default();
    if matches!(of, Of::Paths | Of::Before) {
        [("AIRY", with.air), ("GOING", with.going), ("HAIRY", with.hair), ("WIDE", with.sky), ("GLOWS", with.glows)].into_iter().for_each(|(k, v)| { c.insert(k.into(), v as u32 as f64); });
    }
    let stage = Some((naga::ShaderStage::Compute, entry));
    // Twice, as wgpu-core and then wgpu-hal do: the second time goes what the first left over, and numbers move.
    let (m, i) = naga::back::pipeline_constants::process_overrides(&from.0, &from.1, stage, &c).unwrap();
    let (m, i) = naga::back::pipeline_constants::process_overrides(&m, &i, stage, &Default::default()).unwrap();
    spv::write_vec(&m, &i, o, Some(&spv::PipelineOptions { shader_stage: naga::ShaderStage::Compute, entry_point: entry.into() })).unwrap()
}

fn bits(w: With) -> u32 {
    w.air as u32 | (w.going as u32) << 1 | (w.hair as u32) << 2 | (w.sky as u32) << 3 | (w.glows as u32) << 4
}

fn bytes(w: &[u32]) -> Vec<u8> {
    w.iter().flat_map(|w| w.to_le_bytes()).collect()
}

/// All files of c/gpu/spirv. A program for a picture with other things in it differs in a few words, mostly numbers of its own that moved:
/// the first of each kind is whole (`<entry>.spv`), and `others.bin` has for each other one the kind, what it is with, what the one is with
/// that it is nearest to, how many words differ, and then each word's place and the word.
fn all() -> BTreeMap<String, Vec<u8>> {
    let (o, mut files, mut others) = (options(), BTreeMap::new(), Vec::new());
    let mut from = String::from("What c/gpu/spirv was made from: naga 31.0.1 as wgpu 31.0.1 asks it (tests/c_spirv.rs). BLAKE3 of the shader with all its parts, its place to begin, how many programs.\n");
    let read: Vec<(Of, String, Read)> = [Of::Paths, Of::Before, Of::Tiles, Of::Clean].into_iter().map(|of| { let s = of.parts().concat(); let r = read(&s); (of, blake3::hash(s.as_bytes()).to_hex().to_string(), r) }).collect();
    for (pipe, of, entry) in ALL {
        let (_, sum, r) = read.iter().find(|r| r.0 == of).unwrap();
        let mut made: Vec<(u32, Vec<u32>)> = Vec::new();
        for k in 0..32u32 {
            let with = Pipes::alike(pipe, With { air: k & 1 > 0, going: k & 2 > 0, hair: k & 4 > 0, sky: k & 8 > 0, glows: k & 16 > 0 });
            let k = bits(with);
            if made.iter().any(|m| m.0 == k) {
                continue;
            }
            let new = words(r, of, entry, with, &o);
            assert!(made.iter().all(|m| m.1.len() == new.len()), "{pipe:?} {k}: another length");
            if let Some((_, near, was)) = made.iter().map(|m| (m.1.iter().zip(&new).filter(|x| x.0 != x.1).count(), m.0, &m.1)).min_by_key(|m| (m.0, m.1)) {
                let differ: Vec<u32> = was.iter().zip(&new).enumerate().filter(|x| x.1 .0 != x.1 .1).flat_map(|x| [x.0 as u32, *x.1 .1]).collect();
                others.extend([pipe as u32, k, near, differ.len() as u32 / 2]);
                others.extend(differ);
            } else {
                files.insert(format!("{entry}.spv"), bytes(&new));
            }
            made.push((k, new));
        }
        writeln!(from, "{sum} {entry} {}", made.len()).unwrap();
    }
    files.insert("others.bin".into(), bytes(&others));
    files.insert("from.txt".into(), from.into_bytes());
    files
}

#[test]
fn the_programs_are_what_the_shaders_make() {
    let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("c/gpu/spirv");
    let all = all();
    if std::env::var_os("WRITE").is_some() {
        std::fs::create_dir_all(&dir).unwrap();
        all.iter().for_each(|(n, b)| std::fs::write(dir.join(n), b).unwrap());
    }
    for (n, b) in &all {
        assert!(std::fs::read(dir.join(n)).is_ok_and(|f| f == *b), "{n} is not what the shader makes now: WRITE=1 c/against.sh spirv");
    }
    assert_eq!(std::fs::read_dir(&dir).unwrap().count(), all.len(), "a file too many");
    println!("{} files, {} bytes, hold {} programs", all.len(), all.values().map(|b| b.len()).sum::<usize>(), String::from_utf8_lossy(&all["from.txt"]).lines().skip(1).map(|l| l.rsplit(' ').next().unwrap().parse::<usize>().unwrap()).sum::<usize>());
}
