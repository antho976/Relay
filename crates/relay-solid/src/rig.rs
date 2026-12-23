//! What a `.glb` moves: its bones, the surfaces that hang on them, and its clips. A clip poses
//! the whole model at a time ([`crate::Mesh::posed`]); shapes blended between two are not read,
//! so a face that moves by them stays still.

use crate::mesh::{pack, Place};
use crate::{add, mul, share, sub, threads, V3};

/// Most clips a file is read with, and most numbers they hold together: four for each of 100
/// bones' turns, thirty a second, is over an hour.
pub(crate) const MAX_CLIPS: usize = 64;
pub(crate) const MAX_KEYS: usize = 40_000_000;

pub(crate) type Quat = [f32; 4];

/// A node of the file, after the one it hangs on.
pub(crate) struct Bone {
    pub parent: Option<u16>,
    pub by: V3,
    pub turn: Quat,
    pub size: V3,
    /// Said as a matrix, which no clip moves.
    pub fixed: Option<Place>,
}

#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Moves { By, Turn, Size }

#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Between { Step, Line, Curve }

pub(crate) struct Track {
    pub bone: u16,
    pub moves: Moves,
    pub between: Between,
    /// Seconds, rising.
    pub times: Vec<f32>,
    /// Three or four for each time; three times that for a curve (in, at, out).
    pub values: Vec<f32>,
}

/// One movement of a model: a walk, a lid that opens.
pub struct Clip {
    pub name: String,
    /// Seconds.
    pub length: f32,
    pub(crate) tracks: Vec<Track>,
}

impl Clip {
    /// One that moves nothing.
    pub(crate) fn still() -> Clip {
        Clip { name: String::new(), length: 0., tracks: Vec::new() }
    }
}

pub(crate) struct Skin {
    pub joints: Vec<u16>,
    /// From where the surface was made to where each joint was then.
    pub inverse: Vec<Place>,
}

/// What a run of corners hangs on.
#[derive(Clone, Copy)]
pub(crate) enum Hangs {
    Bone(u16),
    /// The skin, and the first of its corners in `joints`.
    Skin(u16, usize),
}

#[derive(Default)]
pub(crate) struct Rig {
    pub bones: Vec<Bone>,
    pub clips: Vec<Clip>,
    pub skins: Vec<Skin>,
    /// Each run and where the next begins.
    pub runs: Vec<(Hangs, usize)>,
    /// The corners as the file has them, before anything puts them in place.
    pub at: Vec<V3>,
    pub facing: Vec<[i16; 3]>,
    /// Of the corners of skins: the four joints that move each most, and how much.
    pub joints: Vec<[u16; 4]>,
    pub weights: Vec<[f32; 4]>,
}

/// Where everything is at a time of a clip.
pub(crate) struct Posed {
    pub bones: Vec<Place>,
    skins: Vec<Vec<Place>>,
}

fn turned(a: Quat, b: Quat, share: f32) -> Quat {
    let near: f32 = a.iter().zip(b).map(|(a, b)| a * b).sum();
    let (near, b) = if near < 0. { (-near, b.map(|n| -n)) } else { (near, b) };
    let (one, two) = if near > 0.9995 { (1. - share, share) } else {
        let angle = near.acos();
        (((1. - share) * angle).sin() / angle.sin(), (share * angle).sin() / angle.sin())
    };
    whole(std::array::from_fn(|k| a[k] * one + b[k] * two))
}

fn whole(q: Quat) -> Quat {
    let long = q.iter().map(|n| n * n).sum::<f32>().sqrt();
    if long > 1e-12 { q.map(|n| n / long) } else { [0., 0., 0., 1.] }
}

/// Moved, turned and scaled, as a file says a node's place.
pub(crate) fn place(by: V3, [x, y, z, w]: Quat, [sx, sy, sz]: V3) -> Place {
    Place {
        x: [(1. - 2. * (y * y + z * z)) * sx, 2. * (x * y + z * w) * sx, 2. * (x * z - y * w) * sx],
        y: [2. * (x * y - z * w) * sy, (1. - 2. * (x * x + z * z)) * sy, 2. * (y * z + x * w) * sy],
        z: [2. * (x * z + y * w) * sz, 2. * (y * z - x * w) * sz, (1. - 2. * (x * x + y * y)) * sz],
        by,
    }
}

impl Track {
    pub fn at<const N: usize>(&self, time: f32) -> [f32; N] {
        let (last, curve) = (self.times.len() - 1, self.between == Between::Curve);
        // For a curve each time has what it comes in by, what it is, and what it leaves by.
        let value = |key: usize, which: usize| -> [f32; N] {
            let from = if curve { (key * 3 + which) * N } else { key * N };
            std::array::from_fn(|k| self.values[from + k])
        };
        let next = self.times.partition_point(|t| *t <= time);
        if next == 0 || next > last {
            return value(if next == 0 { 0 } else { last }, 1);
        }
        let (key, long) = (next - 1, self.times[next] - self.times[next - 1]);
        let share = (time - self.times[key]) / long.max(1e-9);
        let (a, b) = (value(key, 1), value(next, 1));
        match self.between {
            Between::Step => a,
            Between::Line if N == 4 => {
                let q = turned([a[0], a[1], a[2], a[3]], [b[0], b[1], b[2], b[3]], share);
                std::array::from_fn(|k| q[k])
            }
            Between::Line => std::array::from_fn(|k| a[k] + (b[k] - a[k]) * share),
            Between::Curve => {
                let (leaves, comes) = (value(key, 2), value(next, 0));
                let (s, s2, s3) = (share, share * share, share * share * share);
                std::array::from_fn(|k| (2. * s3 - 3. * s2 + 1.) * a[k] + (s3 - 2. * s2 + s) * long * leaves[k] + (3. * s2 - 2. * s3) * b[k] + (s3 - s2) * long * comes[k])
            }
        }
    }
}

impl Rig {
    pub fn bytes(&self) -> usize {
        self.at.len() * 18 + self.joints.len() * 24 + self.clips.iter().flat_map(|clip| &clip.tracks).map(|track| (track.times.len() + track.values.len()) * 4).sum::<usize>()
    }

    /// Where every bone is at a time of a clip.
    fn bones(&self, clip: &Clip, time: f32) -> Vec<Place> {
        let mut own: Vec<(V3, Quat, V3)> = self.bones.iter().map(|bone| (bone.by, bone.turn, bone.size)).collect();
        for track in &clip.tracks {
            let (by, turn, size) = &mut own[usize::from(track.bone)];
            match track.moves {
                Moves::By => *by = track.at(time),
                Moves::Turn => *turn = whole(track.at(time)),
                Moves::Size => *size = track.at(time),
            }
        }
        let mut out: Vec<Place> = Vec::with_capacity(own.len());
        for (bone, (by, turn, size)) in self.bones.iter().zip(own) {
            let here = bone.fixed.unwrap_or_else(|| place(by, turn, size));
            out.push(bone.parent.map_or(here, |parent| out[usize::from(parent)].after(&here)));
        }
        out
    }

    pub fn pose(&self, clip: &Clip, time: f32) -> Posed {
        let mut bones = self.bones(clip, time);
        // A figure that walks off is kept where it stands, as a treadmill would: what its first
        // bone went across the floor since the clip began is taken back.
        if let Some(root) = self.skins.iter().find_map(|skin| skin.joints.iter().copied().find(|joint| self.bones[usize::from(*joint)].parent.is_none_or(|up| !skin.joints.contains(&up)))) {
            let root = usize::from(root);
            let went = sub(bones[root].by, self.bones(clip, 0.)[root].by);
            for bone in &mut bones {
                bone.by = sub(bone.by, [went[0], 0., went[2]]);
            }
        }
        let skins = self.skins.iter().map(|skin| skin.joints.iter().zip(&skin.inverse).map(|(joint, inverse)| bones[usize::from(*joint)].after(inverse)).collect()).collect();
        Posed { bones, skins }
    }

    /// What moves corner `i`, of the run it is in.
    pub fn moved(&self, pose: &Posed, hangs: Hangs, start: usize, i: usize) -> Place {
        match hangs {
            Hangs::Bone(bone) => pose.bones[usize::from(bone)],
            Hangs::Skin(skin, first) => {
                let (joints, weights) = (self.joints[first + i - start], self.weights[first + i - start]);
                let mut sum = Place { x: [0.; 3], y: [0.; 3], z: [0.; 3], by: [0.; 3] };
                for (joint, weight) in joints.into_iter().zip(weights) {
                    if weight > 0. {
                        let by = &pose.skins[usize::from(skin)][usize::from(joint)];
                        sum = Place { x: add(sum.x, mul(by.x, weight)), y: add(sum.y, mul(by.y, weight)), z: add(sum.z, mul(by.z, weight)), by: add(sum.by, mul(by.by, weight)) };
                    }
                }
                sum
            }
        }
    }

    /// The corners and which way each faces, at a time of a clip; with none, as the file stands.
    pub fn corners(&self, clip: Option<usize>, time: f32) -> (Vec<V3>, Vec<[i16; 3]>) {
        let still = Clip::still();
        let pose = self.pose(clip.map_or(&still, |clip| &self.clips[clip]), time);
        let (mut at, mut facing) = (vec![[0f32; 3]; self.at.len()], vec![[0i16; 3]; self.at.len()]);
        let chunk = self.at.len().div_ceil(threads()).max(2048);
        share(at.chunks_mut(chunk).zip(facing.chunks_mut(chunk)).enumerate().collect(), || (), |_, (part, (at, facing))| {
            let (from, until) = (part * chunk, part * chunk + at.len());
            let mut start = 0;
            for (hangs, end) in &self.runs {
                let bone = match hangs { Hangs::Bone(bone) => Some((pose.bones[usize::from(*bone)], pose.bones[usize::from(*bone)].faces().0)), Hangs::Skin(..) => None };
                for i in start.max(from)..(*end).min(until) {
                    let (by, faces) = bone.unwrap_or_else(|| { let by = self.moved(&pose, *hangs, start, i); (by, by.faces().0) });
                    at[i - from] = by.point(self.at[i]);
                    facing[i - from] = pack(faces.point(self.facing[i].map(f32::from)));
                }
                start = *end;
            }
        });
        (at, facing)
    }

    /// A few of the corners at a few times of a clip: enough to know the room it takes.
    pub fn sampled(&self, clip: usize) -> Vec<V3> {
        const TIMES: usize = 8;
        let clip = &self.clips[clip];
        let step = (self.at.len() / 1500).max(1);
        let mut out = Vec::new();
        for n in 0..TIMES {
            let pose = self.pose(clip, clip.length * n as f32 / (TIMES - 1) as f32);
            let mut start = 0;
            for (hangs, end) in &self.runs {
                out.extend((start..*end).step_by(step).map(|i| self.moved(&pose, *hangs, start, i).point(self.at[i])));
                start = *end;
            }
        }
        out
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use crate::file::tests::two;
    use crate::{read, Mesh};
    use relay_bus::design::model::Model;
    use serde_json::{json, Value};

    /// A `.glb` of `json` over numbers: each accessor's are put in, in turn.
    fn file(mut json: Value, numbers: &[(&str, &[f32])]) -> Vec<u8> {
        let mut bin: Vec<u8> = Vec::new();
        let (mut views, mut says) = (Vec::new(), Vec::new());
        for (kind, held) in numbers {
            let each = match *kind { "SCALAR" | "JOINTS" => 1, "VEC3" => 3, "VEC4" => 4, _ => 16 };
            views.push(json!({"buffer": 0, "byteOffset": bin.len(), "byteLength": held.len() * 4}));
            says.push(json!({"bufferView": says.len(), "componentType": 5126, "count": held.len() / each, "type": kind}));
            held.iter().for_each(|n| bin.extend(n.to_le_bytes()));
        }
        (json["bufferViews"], json["accessors"]) = (json!(views), json!(says));
        let mut text = json.to_string().into_bytes();
        while !text.len().is_multiple_of(4) { text.push(b' '); }
        let mut out = b"glTF".to_vec();
        for n in [2, (28 + text.len() + bin.len()) as u32, text.len() as u32, 0x4E4F_534A] { out.extend(n.to_le_bytes()); }
        out.extend(text);
        for n in [bin.len() as u32, 0x004E_4942] { out.extend(n.to_le_bytes()); }
        out.extend(bin);
        out
    }

    fn near(a: [f32; 3], b: [f32; 3]) {
        assert!(a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-3), "{a:?} is not {b:?}");
    }

    const CARD: &[f32] = &[0., 0., 0., 2., 0., 0., 0., 1., 0.];

    /// A lid on a hinge 1 up, that a quarter turn lifts.
    pub(crate) fn lid(between: &str, turns: &[f32]) -> Vec<u8> {
        file(json!({"asset": {"version": "2.0"}, "scenes": [{"nodes": [0]}], "nodes": [{"translation": [0, 1, 0], "children": [1]}, {"name": "lid", "mesh": 0}],
            "meshes": [{"name": "lid", "primitives": [{"attributes": {"POSITION": 0}}]}],
            "animations": [{"name": "Open", "samplers": [{"input": 1, "output": 2, "interpolation": between}], "channels": [{"sampler": 0, "target": {"node": 1, "path": "rotation"}}]}]}),
            &[("VEC3", CARD), ("SCALAR", &[0., 2.]), ("VEC4", turns)])
    }

    #[test]
    fn a_part_moves_by_its_clip_and_everything_else_is_shared() {
        let half = std::f32::consts::FRAC_1_SQRT_2;
        let still = Mesh::new(&Model::default(), Some(read(&lid("LINEAR", &[0., 0., 0., 1., 0., 0., half, half]), &two).unwrap()));
        assert_eq!((still.clips().len(), still.clips()[0].name.as_str(), still.clips()[0].length), (1, "Open", 2.));
        near(still.at[1], [2., 1., 0.]);
        // A quarter turn about z in two seconds: 45 degrees after one, and it holds its end.
        let side = std::f32::consts::SQRT_2;
        near(still.posed(0, 1.).at[1], [side, 1. + side, 0.]);
        for (time, up) in [(0., 1.), (2., 3.), (9., 3.)] {
            assert!((still.posed(0, time).at[1][1] - up).abs() < 1e-3, "{time}");
        }
        let open = still.posed(0, 2.);
        assert!(std::sync::Arc::ptr_eq(&still.made, &open.made));
        // It is seen in the same room whatever it does, one that holds it open; its sizes are
        // those it has shut.
        assert_eq!((open.middle, open.reach, open.size()), (still.middle, still.reach, still.size()));
        assert!(still.room.1[1] > 2.99 && still.size()[1] < 1.01);
        // Held from key to key, and a curve that comes and goes level.
        let step = Mesh::new(&Model::default(), Some(read(&lid("STEP", &[0., 0., 0., 1., 0., 0., half, half]), &two).unwrap()));
        near(step.posed(0, 1.9).at[1], [2., 1., 0.]);
        let none = [0.; 4];
        let curve: Vec<f32> = [none, [0., 0., 0., 1.], none, none, [0., 0., half, half], none].concat();
        let curve = Mesh::new(&Model::default(), Some(read(&lid("CUBICSPLINE", &curve), &two).unwrap()));
        near(curve.posed(0, 1.).at[1], [side, 1. + side, 0.]);
        assert!(curve.posed(0, 0.2).at[1][1] < still.posed(0, 0.2).at[1][1]);
        assert!(read(&lid("LINEAR", &[0., 0., 0., 1.]), &two).is_err(), "a turn short");
    }

    /// Two bones one above the other, and a card whose second corner the upper one moves.
    pub(crate) fn figure(joint: f32) -> Vec<u8> {
        let up = [1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0., 0., -1., 0., 1.];
        let here = [1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1.];
        file(json!({"asset": {"version": "2.0"}, "scenes": [{"nodes": [0, 1]}],
            // Where the mesh's own node stands means nothing to a skin.
            "nodes": [{"mesh": 0, "skin": 0, "translation": [50, 0, 0]}, {"children": [2]}, {"translation": [0, 1, 0]}],
            "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "JOINTS_0": 1, "WEIGHTS_0": 2}}]}], "skins": [{"joints": [1, 2], "inverseBindMatrices": 3}],
            "animations": [{"name": "Walk", "samplers": [{"input": 4, "output": 5}, {"input": 4, "output": 6}],
                "channels": [{"sampler": 0, "target": {"node": 1, "path": "translation"}}, {"sampler": 1, "target": {"node": 2, "path": "translation"}}]}]}),
            &[("VEC3", CARD), ("VEC4", &[0., 0., 0., 0., joint, 0., 0., 0., 0., 1., 0., 0.]), ("VEC4", &[1., 0., 0., 0., 1., 0., 0., 0., 0.5, 0.5, 0., 0.]),
                ("MAT4", &[here, up].concat()), ("SCALAR", &[0., 1.]), ("VEC3", &[0., 0., 0., 9., 3., 0.]), ("VEC3", &[0., 1., 0., 0., 1., 4.])])
    }

    #[test]
    fn a_skin_follows_its_bones_and_a_figure_that_walks_off_stays() {
        let still = Mesh::new(&Model::default(), Some(read(&figure(1.), &two).unwrap()));
        near(still.at[1], [2., 0., 0.]);
        let walked = still.posed(0, 1.);
        // Its first bone went 9 across and 3 up: up it goes, across it is kept. The corner of
        // the upper bone goes with that one's 4 as well, the shared one half of it.
        near(walked.at[0], [0., 3., 0.]);
        near(walked.at[1], [2., 3., 4.]);
        near(walked.at[2], [0., 4., 2.]);
        assert!(read(&figure(7.), &two).is_err(), "a joint it does not have");
    }
}
