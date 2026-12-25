//! What goes about while the lens is open ([`crate::render::scene::Scene::over`]): the same mesh at an odd number of
//! moments, straight on from each to the next. A tree of a card holds still, so each part of the time has one of its own,
//! of boxes, one for each triangle and as large as its way through that part; which triangle is where a ray meets such a
//! box the shader works out for the path's own moment (`wgsl/walk.wgsl`, `met`).

use super::load::{Setup, NONE};
use super::pipes::Pipe;
use super::shoot::Run;
use super::store::Store;
use crate::render::scene::Thing;
use relay_mesh::math::{len, sub, V3};
use relay_mesh::Data;

/// Bytes a box takes in its list, and about how many more in its tree.
pub(super) const BOX: u64 = 32;
const TREE: u64 = 130;
/// Of what the shader reads of a moment, how many numbers there are.
const WORDS: usize = 16;

/// Something that goes about: which of the picture's things it is on the card, and how many triangles it has.
pub(super) struct Goer {
    pub inst: u32,
    pub faces: u32,
    pub seen: bool,
}

/// All of it: what the shader reads of each moment, and the box it all stays in.
pub(super) struct Going {
    pub all: Vec<Goer>,
    pub steps: u32,
    words: Vec<u32>,
    lo: V3,
    hi: V3,
}

/// Whether any point of a thing is ever `least` from where it is in the middle of the time.
pub(super) fn goes(at: &[&Thing], least: f32) -> bool {
    let mid = at[at.len() / 2];
    at.iter().any(|t| {
        let same = std::sync::Arc::ptr_eq(&t.mesh.positions, &mid.mesh.positions);
        if same && t.xf.0 == mid.xf.0 {
            return false;
        }
        t.mesh.positions.iter().zip(mid.mesh.positions.iter()).any(|(a, b)| len(sub(t.xf.point(*a), mid.xf.point(*b))) > least)
    })
}

impl Going {
    pub fn new(moments: usize) -> Going {
        Going { all: Vec::new(), steps: moments as u32 - 1, words: Vec::new(), lo: [f32::MAX; 3], hi: [f32::MIN; 3] }
    }

    /// Puts one more on the card, a thing at each moment; one more than which it is.
    pub fn add(&mut self, store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), at: &[&Thing], goer: Goer) -> Result<u32, String> {
        for t in at {
            let pos = store.held(card.0, card.1, &t.mesh.positions)?.0;
            let ways = match t.mesh.layer("normal").map(|l| &l.data) { Some(Data::V3(v)) => store.held(card.0, card.1, v)?.0, _ => NONE };
            self.words.extend(t.xf.0.iter().take(3).flatten().map(|x| (*x as f32).to_bits()));
            self.words.extend([pos, ways, 0, 0]);
            for p in t.mesh.positions.iter() {
                let q = t.xf.point(*p);
                (0..3).for_each(|k| (self.lo[k], self.hi[k]) = (self.lo[k].min(q[k]), self.hi[k].max(q[k])));
            }
        }
        debug_assert!(self.words.len().is_multiple_of(WORDS));
        self.all.push(goer);
        Ok(self.all.len() as u32)
    }

    /// Says it all to the shader.
    pub fn told(&mut self, store: &mut Store, card: (&wgpu::Device, &wgpu::Queue), s: &mut Setup) -> Result<(), String> {
        if self.all.is_empty() {
            return Ok(());
        }
        let far = (0..3).flat_map(|k| [self.lo[k].abs(), self.hi[k].abs()]).fold(1e-6, f32::max);
        // None of its trees reaches into the next, and no ray that is followed in one leaves its place.
        let more = far * 1e-4;
        (s.goes_lo, s.goes_hi, s.steps) = (self.lo.map(|x| x - more), self.hi.map(|x| x + more), self.steps);
        s.goes_wide = (s.goes_hi[0] - s.goes_lo[0]) * 1.5;
        s.movers = store.own(card.0, card.1, &self.words)?;
        Ok(())
    }

    /// Boxes there are, one for each triangle in each part of the time.
    pub fn boxes(&self) -> u64 {
        self.all.iter().map(|g| g.faces as u64).sum::<u64>() * self.steps as u64
    }

    /// Grows its trees and puts them into the picture's, after the `still` that are there. `boxes`: a list they are made
    /// in, and the group that has it where the shader writes them.
    pub fn grow(&self, run: &mut Run, tlas: &mut wgpu::Tlas, still: usize, s: &Setup, boxes: &(wgpu::Buffer, wgpu::BindGroup)) -> Result<(), String> {
        use wgpu::{AccelerationStructureFlags as F, AccelerationStructureGeometryFlags as G};
        let device = run.card.device.clone();
        let mut enc = device.create_command_encoder(&Default::default());
        let mut trees = Vec::new();
        {
            let pipe = run.card.pipes.get(Pipe::GoesBoxes, run.with);
            let mut pass = enc.begin_compute_pass(&Default::default());
            pass.set_pipeline(&pipe);
            pass.set_bind_group(0, &run.scene, &[]);
            pass.set_bind_group(1, &boxes.1, &[]);
            let mut at = 0u32;
            for (g, k) in self.all.iter().flat_map(|g| (0..self.steps).map(move |k| (g, k))) {
                pass.set_immediates(0, bytemuck::cast_slice(&[g.faces, g.inst, k, at * 2]));
                let groups = g.faces.div_ceil(64);
                pass.dispatch_workgroups(groups.min(65_535), groups.div_ceil(65_535), 1);
                // Or a box may be told of twice, as it happens to come: glass that goes about would take of the light twice.
                let size = wgpu::BlasAABBGeometrySizeDescriptor { primitive_count: g.faces, flags: G::NO_DUPLICATE_ANY_HIT_INVOCATION };
                let blas = device.create_blas(&wgpu::CreateBlasDescriptor { label: None, flags: F::PREFER_FAST_TRACE, update_mode: wgpu::AccelerationStructureUpdateMode::Build }, wgpu::BlasGeometrySizeDescriptors::AABBs { descriptors: vec![size.clone()] });
                let x = s.goes_wide * (k + 1) as f32;
                let slot = tlas.get_mut_single(still + trees.len()).ok_or("more goes about than was counted")?;
                *slot = Some(wgpu::TlasInstance::new(&blas, [1., 0., 0., x, 0., 1., 0., 0., 0., 0., 1., 0.], g.inst, 4 | (g.seen as u8) << 3, 0, wgpu::AccelerationStructureInstanceFlags::empty()));
                trees.push((blas, size, at));
                at += g.faces;
            }
        }
        let entries: Vec<wgpu::BlasBuildEntry> = trees.iter().map(|(blas, size, at)| wgpu::BlasBuildEntry {
            blas, geometry: wgpu::BlasGeometries::AabbGeometries(vec![wgpu::BlasAabbGeometry { size, stride: BOX, aabb_buffer: &boxes.0, primitive_offset: at * BOX as u32 }]),
        }).collect();
        enc.build_acceleration_structures(&entries, [&*tlas]);
        run.card.sent(enc)?;
        run.card.well()
    }

    /// Bytes its trees take, about.
    pub fn bytes(&self) -> u64 {
        self.boxes() * (BOX + TREE)
    }
}
