//! What stands round a body in a clip (`scene()`): the floor, and things that are touched and not
//! passed through. It is in the figure's space, belongs to the clip, and never goes into a file.

use crate::cloth::hit::Wall;
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use std::sync::Arc;

/// One thing: a closed body, or a sheet that has two sides and no inside.
pub struct Thing {
    pub name: String,
    pub mesh: Arc<Mesh>,
    /// A move stands there what it goes on: `scene()` does not have it.
    pub made: bool,
    wall: Wall,
    lo: V3,
    hi: V3,
}

#[derive(Clone, serde::Serialize, serde::Deserialize)]
pub struct Stage {
    /// How high the floor is; none where there is none.
    pub floor: Option<f32>,
    pub things: Vec<Arc<Thing>>,
    /// Those that are carried about (from 1): what is touched there may be gone.
    pub loose: Vec<usize>,
}

impl Default for Stage {
    fn default() -> Stage {
        Stage { floor: Some(0.), things: Vec::new(), loose: Vec::new() }
    }
}

impl PartialEq for Stage {
    fn eq(&self, o: &Stage) -> bool {
        self.floor == o.floor && self.things.len() == o.things.len() && self.things.iter().zip(&o.things).all(|(a, b)| a.name == b.name && a.mesh == b.mesh)
    }
}

impl std::fmt::Debug for Stage {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("Stage").field("floor", &self.floor).field("things", &self.things.iter().map(|t| &t.name).collect::<Vec<_>>()).finish()
    }
}

/// How far a place is from a surface, below zero inside it, and the way out.
#[derive(Clone, Copy, Debug)]
pub struct Off {
    pub far: f32,
    pub out: V3,
    /// 0 for the floor, then the things from 1.
    pub of: usize,
}

/// Written as its name and its mesh; the rest is found on that.
impl serde::Serialize for Thing {
    fn serialize<S: serde::Serializer>(&self, s: S) -> Result<S::Ok, S::Error> { (&self.name, self.made, crate::shelf::Bytes(crate::shelf::packed(&self.mesh))).serialize(s) }
}

impl<'de> serde::Deserialize<'de> for Thing {
    fn deserialize<D: serde::Deserializer<'de>>(d: D) -> Result<Thing, D::Error> {
        let (name, made, b) = <(String, bool, crate::shelf::Bytes)>::deserialize(d)?;
        let none = || serde::de::Error::custom("no mesh");
        let mesh = crate::shelf::unpacked(&b.0).ok_or_else(none)?;
        let (lo, hi) = mesh.bounds().ok_or_else(none)?;
        Ok(Thing { name, wall: Wall::new(&mesh), mesh: Arc::new(mesh), made, lo, hi })
    }
}

impl Thing {
    fn new(name: String, mesh: Mesh, made: bool) -> Option<Arc<Thing>> {
        let (lo, hi) = mesh.bounds()?;
        // Its walls, rays and pictures are all of triangles; a box comes with four corners a face.
        let mesh = mesh.triangulate();
        Some(Arc::new(Thing { name, wall: Wall::new(&mesh), mesh: Arc::new(mesh), made, lo, hi }))
    }

    /// The same thing with each of its points elsewhere; `over`: as a mirror has it, its faces turned over.
    fn moved(&self, to: impl Fn(V3) -> V3, over: bool) -> Option<Arc<Thing>> {
        let mut m = (*self.mesh).clone();
        m.positions = Arc::new(m.positions.iter().map(|p| to(*p)).collect());
        if over { m.flip() }
        Thing::new(self.name.clone(), m, self.made)
    }
}

impl Stage {
    pub fn put(&mut self, name: String, mesh: Mesh) { self.things.extend(Thing::new(name, mesh, false)) }

    /// What a move goes on.
    pub fn make(&mut self, name: String, mesh: Mesh) { self.things.extend(Thing::new(name, mesh, true)) }

    /// All that stands there put elsewhere, the floor aside.
    pub fn moved(&mut self, to: impl Fn(V3) -> V3, over: bool) {
        for t in &mut self.things { if let Some(m) = t.moved(&to, over) { *t = m } }
    }

    /// What a move made and is stood on at `at`, no further than `to` lets a point be: something else begins there.
    pub fn cut(&mut self, at: V3, to: impl Fn(V3) -> V3) {
        for i in 0..self.things.len() {
            if !self.things[i].made || self.under(i + 1, [at[0], at[1], at[2] + 0.05]).is_none_or(|z| (z - at[2]).abs() > 2e-3) { continue }
            if let Some(m) = self.things[i].moved(&to, false) { self.things[i] = m }
        }
    }

    pub fn name(&self, of: usize) -> &str {
        if of == 0 { "the floor" } else { self.things.get(of - 1).map_or("", |t| &t.name) }
    }

    /// How far `p` is from one surface, when it is within `most` of it.
    pub fn from(&self, of: usize, p: V3, most: f32) -> Option<Off> {
        if of == 0 {
            let far = p[2] - self.floor?;
            return (far <= most).then_some(Off { far, out: [0., 0., 1.], of });
        }
        if self.loose.contains(&of) { return None }
        let t = self.things.get(of - 1)?;
        if (0..3).any(|k| p[k] < t.lo[k] - most || p[k] > t.hi[k] + most) {
            return None;
        }
        let (d, _, n) = t.wall.look(p.map(f64::from), most.max(0.5))?;
        (d as f32 <= most).then_some(Off { far: d as f32, out: n.map(|x| x as f32), of })
    }

    /// How high a thing is straight under `p`; none where it is not.
    pub fn under(&self, of: usize, p: V3) -> Option<f32> {
        let t = self.things.get(of.checked_sub(1)?)?;
        if (0..2).any(|k| p[k] < t.lo[k] || p[k] > t.hi[k]) { return None }
        relay_mesh::bvh::Bvh::of(&t.mesh).ray(p, [0., 0., -1.], 100.).map(|h| p[2] - h.t)
    }

    /// The surface `p` is nearest to or deepest in.
    pub fn off(&self, p: V3, most: f32) -> Option<Off> {
        (0..=self.things.len()).filter_map(|k| self.from(k, p, most)).min_by(|a, b| a.far.total_cmp(&b.far))
    }
}
