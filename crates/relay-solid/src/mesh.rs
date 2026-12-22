//! A model as triangles, where each of its parts stands.

use crate::file::{File, Texture};
use crate::rig::{Clip, Rig};
use crate::shadow::Shadows;
use crate::{add, cross, dot, mul, shapes, sub, unit, V3};
use relay_bus::design::model::{Mirror, Model, Shape, Solid, MAX_DRAWN};
use relay_bus::design::parse_color;
use std::collections::HashMap;
use std::sync::{Arc, OnceLock};

/// What a part is drawn in when neither it nor its group says.
const PLAIN: [u8; 4] = [0xC9, 0xCD, 0xD3, 255];
/// The most places a model's parts and groups are put at, as [`Model::check`] counts them: what
/// stands past it is left out of a model stored before groups were counted.
const MOST_PLACES: usize = 3 * MAX_DRAWN;

/// A part that was written, and what a piece of the drawing belongs to.
#[derive(Debug, Clone, PartialEq)]
pub struct PartOf {
    /// Its id, else its nearest group's.
    pub id: Option<String>,
    /// What it is: `cylinder`, or the name a `.glb` gives its mesh.
    pub name: String,
}

/// One surface: a part where it stands once. A mirrored leg is two pieces of one part.
pub(crate) struct Piece {
    pub part: u16,
    /// Seen from behind too.
    pub open: bool,
    pub texture: Option<u16>,
}

/// What no clip changes of a mesh: every pose of it holds the one.
#[derive(Default)]
pub(crate) struct Made {
    pub color: Vec<[u8; 4]>,
    /// Where a point is in its texture; empty when no piece has one.
    pub uv: Vec<[f32; 2]>,
    pub corners: Vec<[u32; 3]>,
    /// The piece of each triangle.
    pub piece: Vec<u16>,
    pub pieces: Vec<Piece>,
    pub textures: Vec<Texture>,
    parts: Vec<PartOf>,
    rig: Option<Rig>,
}

pub struct Mesh {
    pub(crate) at: Vec<V3>,
    pub(crate) facing: Vec<[i16; 3]>,
    pub(crate) made: Arc<Made>,
    low: V3,
    high: V3,
    /// The room a view in depth gives it, the same whatever it does: its own, and what its clips
    /// reach.
    pub(crate) room: (V3, V3),
    /// The middle of that, and how far it reaches from there: what a view turns round.
    pub(crate) middle: V3,
    pub(crate) reach: f32,
    /// How far it reaches from its upright axis.
    pub(crate) round: f32,
    shadows: OnceLock<Shadows>,
}

/// A clip that takes a model further than this many times its own reach is not fitted whole.
const FAR: f32 = 2.5;

/// Turned, scaled and moved: three columns and an offset.
#[derive(Clone, Copy)]
pub(crate) struct Place {
    pub x: V3,
    pub y: V3,
    pub z: V3,
    pub by: V3,
}

impl Place {
    pub const HERE: Place = Place { x: [1., 0., 0.], y: [0., 1., 0.], z: [0., 0., 1.], by: [0.; 3] };

    fn moved(by: V3) -> Place {
        Place { by, ..Place::HERE }
    }

    fn scaled([x, y, z]: V3) -> Place {
        Place { x: [x, 0., 0.], y: [0., y, 0.], z: [0., 0., z], by: [0.; 3] }
    }

    /// Degrees about x, then y, then z.
    fn turned(turn: [f64; 3]) -> Place {
        let [(sx, cx), (sy, cy), (sz, cz)] = turn.map(|deg| { let (sin, cos) = deg.to_radians().sin_cos(); (sin as f32, cos as f32) });
        let about_x = Place { y: [0., cx, sx], z: [0., -sx, cx], ..Place::HERE };
        let about_y = Place { x: [cy, 0., -sy], z: [sy, 0., cy], ..Place::HERE };
        let about_z = Place { x: [cz, sz, 0.], y: [-sz, cz, 0.], ..Place::HERE };
        about_z.after(&about_y).after(&about_x)
    }

    /// `self` done to what `first` did.
    pub fn after(&self, first: &Place) -> Place {
        Place { x: self.way(first.x), y: self.way(first.y), z: self.way(first.z), by: self.point(first.by) }
    }

    fn way(&self, v: V3) -> V3 {
        add(add(mul(self.x, v[0]), mul(self.y, v[1])), mul(self.z, v[2]))
    }

    pub fn point(&self, v: V3) -> V3 {
        add(self.way(v), self.by)
    }

    /// What its faces' directions are turned by, and whether it turns them inside out.
    pub fn faces(&self) -> (Place, bool) {
        let turned = dot(self.x, cross(self.y, self.z)) < 0.;
        let by = if turned { -1. } else { 1. };
        (Place { x: mul(cross(self.y, self.z), by), y: mul(cross(self.z, self.x), by), z: mul(cross(self.x, self.y), by), by: [0.; 3] }, turned)
    }
}

pub(crate) fn pack(facing: V3) -> [i16; 3] {
    unit(facing).map(|n| (n * 32767.) as i16)
}

/// The places a part is drawn at: round the upright axis, then across its mirrors.
fn copies(part: &Solid) -> Vec<Place> {
    let around = part.around.unwrap_or(1).max(1);
    let turns = (0..around).map(|i| if i == 0 { Place::HERE } else { Place::turned([0., 360. / f64::from(around) * f64::from(i), 0.]) });
    let sides: &[V3] = match part.mirror {
        None => &[[1., 1., 1.]],
        Some(Mirror::X) => &[[1., 1., 1.], [-1., 1., 1.]],
        Some(Mirror::Z) => &[[1., 1., 1.], [1., 1., -1.]],
        Some(Mirror::Xz) => &[[1., 1., 1.], [-1., 1., 1.], [1., 1., -1.], [-1., 1., -1.]],
    };
    turns.flat_map(|turn| sides.iter().map(move |side| if side == &[1.; 3] { turn } else { Place::scaled(*side).after(&turn) })).collect()
}

/// One solid where it stands, before it is cut into triangles.
struct Stood<'a> {
    solid: &'a Solid,
    places: Vec<Place>,
    color: [u8; 4],
    part: u16,
}

/// `parts` and what their groups hold, at each of `within`; `left` is how many places may still
/// be made.
fn stand<'a>(parts: &'a [Solid], within: &[Place], color: [u8; 4], id: Option<&str>, left: &mut usize, out: &mut Vec<Stood<'a>>, names: &mut Vec<PartOf>) {
    for part in parts {
        let color = part.color.as_deref().and_then(parse_color).unwrap_or(color);
        let id = part.id.as_deref().or(id);
        let at = Place::moved(part.at.unwrap_or_default().map(|n| n as f32));
        let turn = part.turn.filter(|turn| *turn != [0.; 3]).map(Place::turned);
        let stands = match turn {
            None => at,
            Some(turn) if part.shape == Shape::Group => at.after(&turn),
            // A solid turns about its own middle.
            Some(turn) => {
                let middle = middle(part);
                at.after(&Place::moved(middle)).after(&turn).after(&Place::moved(mul(middle, -1.)))
            }
        };
        let copies = copies(part);
        let Some(rest) = left.checked_sub(within.len() * copies.len()) else { continue };
        *left = rest;
        let places: Vec<Place> = within.iter().flat_map(|within| copies.iter().map(move |copy| within.after(copy).after(&stands))).collect();
        if part.shape == Shape::Group {
            stand(&part.parts, &places, color, id, left, out, names);
        } else {
            names.push(PartOf { id: id.map(String::from), name: part.shape.name().into() });
            out.push(Stood { solid: part, places, color, part: (names.len() - 1) as u16 });
        }
    }
}

fn middle(part: &Solid) -> V3 {
    if let Some(size) = part.size {
        return [0., size[1] as f32 / 2., 0.];
    }
    let (mut low, mut high) = ([f64::MAX; 3], [f64::MIN; 3]);
    for p in part.points.iter().flatten() {
        for (k, n) in p.iter().enumerate().take(3) {
            (low[k], high[k]) = (low[k].min(*n), high[k].max(*n));
        }
    }
    let half = |k: usize| if low[k] <= high[k] { ((low[k] + high[k]) / 2.) as f32 } else { 0. };
    match part.shape {
        Shape::Lathe => [0., half(1), 0.],
        Shape::Extrude => [half(0), half(1), 0.],
        _ => [half(0), half(1), half(2)],
    }
}

/// A mesh while its parts are put into it.
#[derive(Default)]
struct Build {
    at: Vec<V3>,
    facing: Vec<[i16; 3]>,
    made: Made,
}

impl Build {
    fn place(&mut self, geometry: &shapes::Geometry, place: &Place, color: [u8; 4], part: u16) {
        if self.made.pieces.len() > usize::from(u16::MAX) {
            return;
        }
        let from = self.at.len() as u32;
        let (faces, turned) = place.faces();
        self.at.extend(geometry.at.iter().map(|p| place.point(*p)));
        // A piece placed past what 32 bits hold is left out: one corner of it there made the
        // whole model's middle and reach no number, and nothing of it was drawn.
        if self.at[from as usize..].iter().flatten().any(|n| !n.is_finite()) {
            return self.at.truncate(from as usize);
        }
        self.facing.extend(geometry.facing.iter().map(|n| pack(faces.point(*n))));
        self.made.color.resize(self.at.len(), color);
        self.made.corners.extend(geometry.corners.iter().map(|[a, b, c]| if turned { [from + a, from + c, from + b] } else { [from + a, from + b, from + c] }));
        self.made.piece.resize(self.made.corners.len(), self.made.pieces.len() as u16);
        self.made.pieces.push(Piece { part, open: geometry.open, texture: None });
    }

    /// A read file's triangles, as they are.
    fn take(&mut self, file: File) {
        self.at = file.at;
        self.facing = file.facing;
        self.made.color = file.color;
        self.made.uv = file.uv;
        self.made.corners = file.corners;
        self.made.textures = file.textures;
        self.made.rig = file.rig;
        self.made.piece = Vec::with_capacity(self.made.corners.len());
        for of in file.pieces {
            // Pieces of one name are one part.
            let part = self.made.parts.iter().position(|part| part.name == of.name).unwrap_or_else(|| {
                self.made.parts.push(PartOf { id: None, name: of.name.clone() });
                self.made.parts.len() - 1
            });
            self.made.piece.resize(of.until, self.made.pieces.len() as u16);
            self.made.pieces.push(Piece { part: part as u16, open: of.open, texture: of.texture });
        }
    }
}

impl Mesh {
    /// `model`'s parts, and what is in the file it names once that is read.
    pub fn new(model: &Model, file: Option<File>) -> Mesh {
        let mut mesh = Build::default();
        if let Some(file) = file {
            mesh.take(file);
        }
        let mut stood = Vec::new();
        stand(&model.parts, &[Place::HERE], PLAIN, None, &mut { MOST_PLACES }, &mut stood, &mut mesh.made.parts);
        // How finely a part is cut goes by its size beside the largest, and by how many there are.
        let largest = stood.iter().map(|s| shapes::reach(s.solid)).fold(0f32, f32::max).max(1e-9);
        let drawn: usize = stood.iter().map(|s| s.places.len()).sum();
        let finest = match drawn { 0..200 => 64., 200..800 => 40., _ => 20. };
        let mut made: HashMap<(u16, usize), shapes::Geometry> = HashMap::new();
        for s in &stood {
            let around = ((finest * (shapes::reach(s.solid) / largest).sqrt() / 4.).ceil() as usize * 4).clamp(12, 64);
            let geometry = made.entry((s.part, around)).or_insert_with(|| shapes::solid(s.solid, around));
            for place in &s.places {
                mesh.place(geometry, place, s.color, s.part);
            }
            made.clear();
        }
        if !mesh.made.uv.is_empty() {
            mesh.made.uv.resize(mesh.at.len(), [0.; 2]);
        }
        let nowhere = ([0.; 3], [0.; 3]);
        let mut mesh = Mesh { at: mesh.at, facing: mesh.facing, made: Arc::new(mesh.made), low: [0.; 3], high: [0.; 3], room: nowhere, middle: [0.; 3], reach: 1., round: 1., shadows: OnceLock::new() };
        mesh.measure();
        mesh
    }
    fn measure(&mut self) {
        let grown = |from: (V3, V3), at: &[V3]| at.iter().fold(from, |(low, high), p| (std::array::from_fn(|k| low[k].min(p[k])), std::array::from_fn(|k| high[k].max(p[k]))));
        let none = ([f32::MAX; 3], [f32::MIN; 3]);
        (self.low, self.high) = if self.at.is_empty() { ([0.; 3], [0.; 3]) } else { grown(none, &self.at) };
        let far = |at: &[V3], middle: V3| at.iter().map(|p| { let by = sub(*p, middle); dot(by, by) }).fold(0f32, f32::max).sqrt();
        let round = |at: &[V3], middle: V3| at.iter().map(|p| (p[0] - middle[0]).hypot(p[2] - middle[2])).fold(0f32, f32::max);
        self.room = (self.low, self.high);
        let middle = mul(add(self.low, self.high), 0.5);
        let reach = far(&self.at, middle);
        let clips: Vec<Vec<V3>> = self.made.rig.iter().flat_map(|rig| (0..rig.clips.len()).map(|clip| rig.sampled(clip))).filter(|at| far(at, middle) <= reach * FAR).collect();
        for at in &clips {
            self.room = grown(self.room, at);
        }
        self.middle = mul(add(self.room.0, self.room.1), 0.5);
        let most = |of: &dyn Fn(&[V3], V3) -> f32| clips.iter().map(|at| of(at, self.middle)).fold(of(&self.at, self.middle), f32::max);
        self.reach = most(&far).max(1e-6);
        self.round = most(&round).max(self.reach * 1e-3);
    }

    /// It pictured as if it filled the room from `low` to `high`: many pictures of one thing that
    /// moves are then at one scale and in one place.
    pub fn framed(mut self, low: V3, high: V3) -> Mesh {
        let size = sub(high, low);
        (self.low, self.high, self.room) = (low, high, (low, high));
        self.middle = mul(add(low, high), 0.5);
        self.reach = (dot(size, size).sqrt() / 2.).max(1e-6);
        self.round = (size[0].hypot(size[2]) / 2.).max(self.reach * 1e-3);
        self
    }

    /// The movements its file has.
    pub fn clips(&self) -> &[Clip] {
        self.made.rig.as_ref().map_or(&[], |rig| &rig.clips)
    }

    /// It as `model` has it seen: at a time, in seconds, of the clip that names, which begins
    /// again at its end. As it is when the file has no such clip.
    pub fn seen(self, model: &Model, at: f32) -> Mesh {
        self.pose(model, at).unwrap_or(self)
    }

    /// It as [`Mesh::seen`] has it when `model` names one of its clips, leaving this one as it
    /// is (one kept for many pictures); `None` when it is seen as it is.
    pub fn pose(&self, model: &Model, at: f32) -> Option<Mesh> {
        let clip = model.clip.as_ref().and_then(|name| self.clips().iter().position(|clip| clip.name == *name))?;
        let long = self.clips()[clip].length;
        Some(self.posed(clip, if at > long && long > 0. { at % long } else { at }))
    }

    /// It as it is at a time, in seconds, of one of its clips. Cheap beside reading it: all but
    /// its corners' places is shared with this one.
    pub fn posed(&self, clip: usize, at: f32) -> Mesh {
        let (mut places, mut facing) = (self.at.clone(), self.facing.clone());
        if let Some(rig) = self.made.rig.as_ref().filter(|rig| clip < rig.clips.len()) {
            let (at, faces) = rig.corners(Some(clip), at);
            places[..at.len()].copy_from_slice(&at);
            facing[..faces.len()].copy_from_slice(&faces);
        }
        Mesh { at: places, facing, made: self.made.clone(), low: self.low, high: self.high, room: self.room, middle: self.middle, reach: self.reach, round: self.round, shadows: OnceLock::new() }
    }

    /// Its lowest and highest corner, in the model's own units.
    pub fn bounds(&self) -> (V3, V3) {
        (self.low, self.high)
    }

    /// Width, height and depth.
    pub fn size(&self) -> V3 {
        sub(self.high, self.low)
    }

    pub fn faces(&self) -> usize {
        self.made.corners.len()
    }

    pub fn part(&self, part: u16) -> Option<&PartOf> {
        self.made.parts.get(usize::from(part))
    }

    pub fn parts(&self) -> &[PartOf] {
        &self.made.parts
    }

    /// What it holds in memory, its shadows with it once it was drawn.
    pub fn bytes(&self) -> usize {
        self.at.len() * 22 + self.made.uv.len() * 8 + self.made.corners.len() * 14 + self.made.textures.iter().map(Texture::bytes).sum::<usize>() + self.made.rig.as_ref().map_or(0, Rig::bytes) + self.shadows.get().map_or(0, Shadows::bytes)
    }

    pub(crate) fn shadows(&self) -> &Shadows {
        self.shadows.get_or_init(|| Shadows::new(self))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn mesh(parts: serde_json::Value) -> Mesh {
        Mesh::new(&serde_json::from_value(json!({"parts": parts})).unwrap(), None)
    }

    fn close(a: V3, b: V3) {
        assert!(a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-3), "{a:?} is not {b:?}");
    }

    #[test]
    fn parts_stand_turn_and_repeat_where_they_say() {
        let chair = mesh(json!([{"shape": "box", "id": "seat", "size": [40, 4, 40], "at": [0, 45, 0]}, {"shape": "box", "size": [4, 45, 4], "at": [16, 0, 16], "mirror": "xz"}]));
        assert_eq!(chair.bounds(), ([-20., 0., -20.], [20., 49., 20.]));
        assert_eq!((chair.made.pieces.len(), chair.parts().len()), (5, 2));
        // Turned a quarter about its own middle, a tall box lies down round the same middle.
        close(mesh(json!([{"shape": "box", "size": [2, 10, 2], "turn": [0, 0, 90]}])).bounds().0, [-5., 4., -1.]);
        // A group turns about its own place: what it holds swings round.
        let swung = mesh(json!([{"shape": "group", "turn": [0, 90, 0], "parts": [{"shape": "box", "size": [2, 2, 2], "at": [10, 0, 0]}]}]));
        close(swung.bounds().0, [-1., 0., -11.]);
        let six = mesh(json!([{"shape": "sphere", "size": [2, 2, 2], "at": [10, 0, 0], "around": 6}]));
        assert_eq!(six.made.pieces.len(), 6);
        // A lathe with no points on the axis is open; a name in a group is the group's.
        let cup = mesh(json!([{"shape": "group", "id": "cup", "parts": [{"shape": "lathe", "points": [[3, 0], [4, 9]]}]}]));
        assert!(cup.made.pieces[0].open);
        assert_eq!(cup.part(0).unwrap().id.as_deref(), Some("cup"));
        // A model stored before its groups were counted: empty groups, each 256 times in the
        // last, four deep, would be 256^4 places. What is past the most placed is left out.
        let empty = (0..4).fold(json!([{"shape": "box", "size": [1, 1, 1]}]), |inside, _| json!([{"shape": "group", "around": 64, "mirror": "xz", "parts": inside}]));
        let many = mesh(json!([{"shape": "sphere", "size": [2, 2, 2]}, empty[0]]));
        assert_eq!(many.made.pieces.len(), 1);
    }

    #[test]
    fn a_side_too_small_to_hold_leaves_the_model_drawn() {
        // A sphere stored before sides under a millionth were refused, beside a box: 1e-30 was 0
        // in 32 bits, its depth over its width no number, and so was the whole model's reach.
        let tiny = mesh(json!([{"shape": "sphere", "size": [1e-30, 1, 1]}, {"shape": "box", "size": [1, 1, 1], "at": [3, 0, 0]}]));
        assert!(tiny.reach.is_finite() && tiny.at.iter().flatten().all(|n| n.is_finite()), "{}", tiny.reach);
        close(tiny.size(), [3.5, 1., 1.]);
    }

    #[test]
    fn a_mirrored_part_is_not_inside_out() {
        let two = mesh(json!([{"shape": "extrude", "depth": 2, "points": [[1, 0], [5, 0], [1, 3]], "mirror": "x"}]));
        let room = |piece: u16| two.made.corners.iter().zip(&two.made.piece).filter(|(_, p)| **p == piece).map(|(c, _)| { let [a, b, c] = c.map(|i| two.at[i as usize]); dot(a, cross(b, c)) / 6. }).sum::<f32>();
        assert!((room(0) - 12.).abs() < 1e-3 && (room(1) - 12.).abs() < 1e-3);
    }
}
