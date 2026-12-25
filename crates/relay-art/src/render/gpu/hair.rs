//! Hair as strands on the card ([`crate::render::hair`]): the same parts, each in a box of a tree of their own, and beside
//! them what each strand and kind of hair is like and how dense it all lies (`wgsl/hair.wgsl`).

use super::goes::BOX;
use super::load::{Setup, NONE};
use super::pipes::Pipe;
use super::shoot::Run;
use super::store::Store;
use crate::render::hair::Comb;

/// What the shader masks its tree by.
const MASK: u8 = 16;

/// A picture's hair on the card.
pub(super) struct Combed {
    parts: u32,
    key: [u8; 32],
    /// It has a tree already.
    pub grown: bool,
}

/// Puts it there, all but its tree where there is none yet: that is grown once the shaders run ([`Combed::grow`]).
pub(super) fn combed(store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), hair: &Comb, s: &mut Setup) -> Result<Combed, String> {
    use wgpu::{AccelerationStructureFlags as F, AccelerationStructureGeometryFlags as G};
    let (parts, own, kinds, grid) = hair.lists();
    let many = u32::try_from(parts.len()).ok().filter(|n| *n < 1 << 27).ok_or("its hair has more parts than can be counted")?;
    // Strips alone are no parts of it: they are met as any triangle is.
    let (at, key) = if many == 0 { (NONE, [0; 32]) } else { store.list(card.0, card.1, bytemuck::cast_slice(parts))? };
    let mut about = vec![at];
    about.push(if many == 0 { NONE } else { store.list(card.0, card.1, bytemuck::cast_slice(&own))?.0 });
    // Each kind says where its table lies, and all of them lie one after another.
    let mut words: Vec<u32> = Vec::new();
    for (k, table) in &kinds {
        let at = store.list(card.0, card.1, bytemuck::cast_slice(table))?.0;
        words.extend(k[..24].iter().map(|x| x.to_bits()));
        words.extend([at, k[24].to_bits(), k[25].to_bits(), 0]);
    }
    for (i, k) in kinds.iter().enumerate() {
        words[i * 28 + 3] = k.0[3] as u32;
    }
    about.push(store.own(card.0, card.1, &words)?);
    about.push(store.list(card.0, card.1, bytemuck::cast_slice(grid.at))?.0);
    about.push(store.list(card.0, card.1, bytemuck::cast_slice(grid.open))?.0);
    about.extend(grid.n.map(|n| n as u32));
    about.extend(grid.lo.iter().chain([&grid.cell]).map(|x| x.to_bits()));
    s.hair = store.own(card.0, card.1, &about)?;
    if many == 0 { return Ok(Combed { parts: 0, key, grown: true }) }
    let mut h = blake3::Hasher::new_derive_key("relay-art hair");
    h.update(&key);
    let key = *h.finalize().as_bytes();
    let grown = store.grown(&key);
    if !grown {
        let size = wgpu::BlasAABBGeometrySizeDescriptor { primitive_count: many, flags: G::NO_DUPLICATE_ANY_HIT_INVOCATION };
        let device = card.0;
        store.plant(key, many as u64, || device.create_blas(&wgpu::CreateBlasDescriptor { label: None, flags: F::PREFER_FAST_TRACE, update_mode: wgpu::AccelerationStructureUpdateMode::Build }, wgpu::BlasGeometrySizeDescriptors::AABBs { descriptors: vec![size] }))?;
    }
    Ok(Combed { parts: many, key, grown })
}

impl Combed {
    /// It is all strips.
    pub fn none(&self) -> bool { self.parts == 0 }

    /// Its place in the tree over all.
    pub fn instance(&self, store: &Store) -> wgpu::TlasInstance {
        wgpu::TlasInstance::new(&store.trees[&self.key].blas, [1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0.], 0, MASK, 0, wgpu::AccelerationStructureInstanceFlags::empty())
    }

    /// Bytes of the list its boxes are made in: none where it is grown.
    pub fn boxes(&self) -> u64 {
        if self.grown { 0 } else { self.parts as u64 * BOX }
    }

    /// Grows its tree and puts it into the picture's, in the place `at`. `boxes` as in [`super::goes::Going::grow`].
    pub fn grow(&mut self, run: &mut Run, tlas: &mut wgpu::Tlas, at: usize, boxes: &(wgpu::Buffer, wgpu::BindGroup)) -> Result<(), String> {
        const ONCE: u32 = 65_535 * 64;
        let mut enc = run.card.device.create_command_encoder(&Default::default());
        {
            let pipe = run.card.pipes.get(Pipe::HairBoxes, run.with);
            let mut pass = enc.begin_compute_pass(&Default::default());
            pass.set_pipeline(&pipe);
            pass.set_bind_group(0, &run.scene, &[]);
            pass.set_bind_group(1, &boxes.1, &[]);
            for from in (0..self.parts).step_by(ONCE as usize) {
                pass.set_immediates(0, bytemuck::cast_slice(&[self.parts, from, 0, 0]));
                pass.dispatch_workgroups((self.parts - from).min(ONCE).div_ceil(64), 1, 1);
            }
        }
        *tlas.get_mut_single(at).ok_or("its hair has no place among the rest")? = Some(self.instance(&run.card.store));
        let size = wgpu::BlasAABBGeometrySizeDescriptor { primitive_count: self.parts, flags: wgpu::AccelerationStructureGeometryFlags::NO_DUPLICATE_ANY_HIT_INVOCATION };
        let geometry = wgpu::BlasGeometries::AabbGeometries(vec![wgpu::BlasAabbGeometry { size: &size, stride: BOX, aabb_buffer: &boxes.0, primitive_offset: 0 }]);
        enc.build_acceleration_structures(&[wgpu::BlasBuildEntry { blas: &run.card.store.trees[&self.key].blas, geometry }], [&*tlas]);
        run.card.sent(enc)?;
        run.card.well()?;
        self.grown = true;
        Ok(())
    }
}
