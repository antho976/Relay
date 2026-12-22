//! `.fbx` files (Blender, Unreal, Mixamo, a motion tool), read by ufbx: read only. What leaves
//! relay-art is `.glb`, which both Unreal and Godot take.

use super::{Look, Morph, Raw, RawClip, RawMesh, RawNode};
use relay_mesh::math::{Xf, V3};
use std::collections::HashMap;

fn xf(m: &ufbx::Matrix) -> Xf {
    Xf([[m.m00, m.m01, m.m02, m.m03], [m.m10, m.m11, m.m12, m.m13], [m.m20, m.m21, m.m22, m.m23]])
}

fn trs(t: &ufbx::Transform) -> Xf {
    let (q, s) = (t.rotation, t.scale);
    let (x, y, z, w) = (q.x, q.y, q.z, q.w);
    let r = [
        [1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)],
        [2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)],
        [2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)],
    ];
    let t = [t.translation.x, t.translation.y, t.translation.z];
    Xf(std::array::from_fn(|i| [r[i][0] * s.x, r[i][1] * s.y, r[i][2] * s.z, t[i]]))
}

fn v3(v: &ufbx::Vec3) -> V3 {
    [v.x as f32, v.y as f32, v.z as f32]
}

/// Most frames a clip is read with: ten minutes at 30.
const MOST_FRAMES: usize = 18_000;

pub fn read(bytes: &[u8], name: &str) -> Result<super::Figure, String> {
    let opts = ufbx::LoadOpts {
        target_axes: ufbx::CoordinateAxes::right_handed_z_up(),
        target_unit_meters: 1.,
        generate_missing_normals: true,
        load_external_files: false,
        geometry_transform_handling: ufbx::GeometryTransformHandling::HelperNodes,
        inherit_mode_handling: ufbx::InheritModeHandling::HelperNodes,
        ..Default::default()
    };
    let scene = ufbx::load_memory(bytes, opts).map_err(|e| format!("not a .glb and not an .fbx that can be read: {}", e.description))?;
    let mut raw = Raw::default();
    let mut index: HashMap<u32, usize> = HashMap::new();
    for n in scene.nodes.iter() {
        index.insert(n.element.typed_id, raw.nodes.len());
        let parent = n.parent.as_ref().and_then(|p| index.get(&p.element.typed_id).copied());
        raw.nodes.push(RawNode { name: n.element.name.to_string(), parent, world: xf(&n.node_to_world), bind: None, joint: n.bone.is_some() });
    }
    for m in scene.materials.iter() {
        raw.mats.push(m.element.name.to_string());
        let c = &m.pbr.base_color;
        let c = if c.has_value { c.value_vec4 } else { m.fbx.diffuse_color.value_vec4 };
        raw.look.materials.push(serde_json::json!({"name": m.element.name.to_string(), "pbrMetallicRoughness": {"baseColorFactor": [c.x, c.y, c.z, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.7}}));
    }
    if scene.textures.iter().next().is_some() {
        raw.notes.push("the file's pictures are not read, only its materials' colours".into());
    }
    let mut plain = false;
    for node in scene.nodes.iter() {
        let Some(mesh) = node.mesh.as_ref() else { continue };
        let me = index[&node.element.typed_id];
        let mut out = RawMesh { node: me, ..Default::default() };
        let skin = mesh.skin_deformers.iter().next();
        let mut put = xf(&node.geometry_to_world);
        if let Some(s) = skin {
            for c in s.clusters.iter() {
                if let Some(b) = c.bone_node.as_ref() {
                    let b = index[&b.element.typed_id];
                    raw.nodes[b].joint = true;
                    raw.nodes[b].bind.get_or_insert(xf(&c.bind_to_world));
                }
            }
            // The same for every bone of a skin: where the mesh stood when it was made.
            if let Some(c) = s.clusters.iter().find(|c| c.bone_node.is_some()) {
                put = xf(&c.bind_to_world).then_after(&xf(&c.geometry_to_bone));
            }
            out.skin = Some(s.vertices.iter().map(|v| {
                (v.weight_begin..v.weight_begin + v.num_weights).filter_map(|k| {
                    let w = &s.weights[k as usize];
                    s.clusters[w.cluster_index as usize].bone_node.as_ref().map(|b| (index[&b.element.typed_id], w.weight as f32))
                }).collect()
            }).collect());
        }
        out.at = mesh.vertices.iter().map(|p| put.point(v3(p))).collect();
        let turn = put.normal_matrix();
        let mirrored = put.determinant() < 0.;
        // The node's own materials, where the mesh is shared by several nodes.
        let slots: Vec<u32> = node.materials.iter().map(|m| m.element.typed_id).collect();
        let mut idx = vec![0u32; mesh.max_face_triangles * 3];
        for (f, face) in mesh.faces.iter().enumerate() {
            let n = ufbx::triangulate_face(&mut idx, mesh, *face) as usize;
            let slot = mesh.face_material.get(f).and_then(|m| slots.get(*m as usize)).copied();
            plain |= slot.is_none();
            for t in idx[..n * 3].chunks(3) {
                let t = if mirrored { [t[0], t[2], t[1]] } else { [t[0], t[1], t[2]] };
                out.tris.push(t.map(|i| mesh.vertex_indices[i as usize]));
                out.mat.push(slot.unwrap_or(0));
                for i in t {
                    let i = i as usize;
                    let n = if mesh.vertex_normal.exists { v3(&mesh.vertex_normal[i]) } else { [0.; 3] };
                    out.normal.push(relay_mesh::math::unit(std::array::from_fn(|r| (0..3).map(|c| turn[r][c] * n[c] as f64).sum::<f64>() as f32)));
                    out.uv.push(if mesh.vertex_uv.exists { let u = mesh.vertex_uv[i]; [u.x as f32, u.y as f32] } else { [0.; 2] });
                    if mesh.vertex_color.exists {
                        let c = mesh.vertex_color[i];
                        out.color.push([c.x, c.y, c.z, c.w].map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8));
                    }
                }
            }
        }
        let linear = Xf(std::array::from_fn(|r| [put.0[r][0], put.0[r][1], put.0[r][2], 0.]));
        for d in mesh.blend_deformers.iter() {
            for c in d.channels.iter() {
                if let Some(s) = c.target_shape.as_ref() {
                    let moves = s.offset_vertices.iter().zip(s.position_offsets.iter()).map(|(v, d)| (*v, linear.point(v3(d)))).filter(|(_, d)| relay_mesh::math::len(*d) > 1e-7).collect();
                    out.morphs.push(Morph { name: c.element.name.to_string(), moves });
                }
            }
        }
        raw.meshes.push(out);
    }
    if raw.mats.is_empty() || plain {
        if raw.mats.is_empty() {
            raw.look = Look::default();
        }
        if raw.mats.is_empty() {
            raw.mats.push("Default".into());
        }
    }
    let rate = if scene.settings.frames_per_second > 1. { scene.settings.frames_per_second } else { 30. };
    let fps = if (rate - rate.round()).abs() < 0.05 { rate.round().min(60.) } else { 30. };
    for s in scene.anim_stacks.iter() {
        let long = s.time_end - s.time_begin;
        if s.layers.iter().all(|l| l.anim_values.is_empty()) || long <= 0. {
            continue;
        }
        let count = (long * fps).round() as usize + 1;
        if count > MOST_FRAMES {
            raw.notes.push(format!("clip {} is {long:.0} s long and was cut at {} s", s.element.name, MOST_FRAMES as f64 / fps));
        }
        let mut worlds = Vec::with_capacity(count.min(MOST_FRAMES));
        for f in 0..count.min(MOST_FRAMES) {
            let t = s.time_begin + f as f64 / fps;
            let mut w: Vec<Xf> = Vec::with_capacity(raw.nodes.len());
            for (i, n) in scene.nodes.iter().enumerate() {
                let here = trs(&ufbx::evaluate_transform(&s.anim, n, t));
                w.push(match raw.nodes[i].parent {
                    Some(p) => w[p].then_after(&here),
                    None => here,
                });
            }
            worlds.push(w);
        }
        let mut morphs = Vec::new();
        for d in scene.blend_channels.iter() {
            let w: Vec<f32> = (0..worlds.len()).map(|f| (ufbx::evaluate_blend_weight(&s.anim, d, s.time_begin + f as f64 / fps) / 1.) as f32).collect();
            if w.iter().any(|x| x.abs() > 1e-5) {
                morphs.push((d.element.name.to_string(), w));
            }
        }
        // Blender writes `Armature|Walk`.
        let name = s.element.name.to_string();
        let name = name.rsplit('|').next().unwrap_or(&name).to_string();
        raw.clips.push(RawClip { name, fps: fps as f32, worlds, morphs });
    }
    // A clip on its own names the bones it moves and nothing else.
    raw.figure(name)
}
