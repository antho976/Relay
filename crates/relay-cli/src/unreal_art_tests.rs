use super::*;

/// One clip: its name, how long it lasts, and how far the hand goes up in it, in metres.
type Move = (&'static str, f32, f32);

/// A .glb as relay-art writes one, small enough to read: a box of `half` metres on four bones, with clips
/// (in the order of the alphabet, as it exports them), a painted material and three pictures.
struct Draw { half: f32, clips: Vec<Move>, picture: u8, bones: Vec<(&'static str, Option<usize>, [f32; 3])>, hulls: usize, slots: Vec<&'static str>, rough: f32, skinned: bool,
    /// Shapes of the face, all moved from nothing to whole in every clip; bones more, one below the other; and a socket.
    faces: Vec<&'static str>, tail: usize, socket: bool,
    /// Its materials as the file has them, each on a box of its own; none for plain ones.
    stuffs: Vec<Value> }

impl Draw {
    fn man(clips: &[Move]) -> Draw {
        let bones = vec![("root", None, [0., 0., 0.]), ("pelvis", Some(0), [0., 0.9, 0.]), ("spine_01", Some(1), [0., 0.3, 0.02]), ("hand_r", Some(2), [-0.5, 0.2, 0.1])];
        Draw { half: 0.3, clips: clips.to_vec(), picture: 90, bones, hulls: 0, slots: vec!["M_Man"], rough: 1., skinned: true, faces: vec![], tail: 0, socket: false, stuffs: vec![] }
    }

    fn door() -> Draw { Draw { half: 0.5, clips: vec![], picture: 0, bones: vec![], hulls: 1, slots: vec!["Oak"], rough: 1., skinned: false, faces: vec![], tail: 0, socket: false, stuffs: vec![] } }

    /// Half as large: a metre high.
    fn small(self) -> Draw { Draw { half: 0.25, ..self } }

    /// A chest painted by relay-art: its material names the picture of its fine tiles where no other tool looks.
    fn chest() -> Draw { Draw { picture: 120, slots: vec!["M_Chest"], stuffs: vec![json!({"name": "M_Chest", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}}, "normalTexture": {"index": 1}, "extras": {"relay_grain": {"texture": 3, "metres": 0.75, "strength": 1.5, "library": 1}}})], ..Draw::door() } }

    /// A lamp of materials that are more than a surface, written as relay-art writes them.
    fn lamp() -> Draw {
        let one = |name: &str, color: [f64; 4], more: Value, own: Value| {
            let mut m = json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": color, "metallicFactor": 0., "roughnessFactor": 0.4}, "extras": {"relay": own}});
            for (key, value) in more.as_object().unwrap() { m[key] = value.clone(); }
            m
        };
        let said = |name: &str, value: Value| json!({"extensions": {name: value}});
        Draw { stuffs: vec![
            one("Veil", [0.86, 0.83, 0.76, 0.38], json!({"alphaMode": "BLEND", "doubleSided": true, "extensions": {"KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": 0.45}}}), json!({"sheer": 0.62})),
            one("Glass", [1.; 4], json!({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_ior": {"ior": 1.33}, "KHR_materials_volume": {"thicknessFactor": 0.01, "attenuationDistance": 1.5, "attenuationColor": [0.55, 0.8, 0.82]}}}), json!({})),
            one("Wax", [0.82, 0.72, 0.52, 1.], json!({}), json!({"soft": 0.014, "under": [0.82, 0.72, 0.52]})),
            one("Lacquer", [0.5, 0., 0., 1.], said("KHR_materials_clearcoat", json!({"clearcoatFactor": 1., "clearcoatRoughnessFactor": 0.03})), json!({})),
            one("Velvet", [0.3, 0., 0.1, 1.], said("KHR_materials_sheen", json!({"sheenColorFactor": [0.6, 0.4, 0.4]})), json!({})),
            one("Leaf", [0.2, 0.4, 0.1, 1.], json!({"alphaMode": "MASK", "alphaCutoff": 0.5, "doubleSided": true}), json!({"soft": 0.001, "under": [0.2, 0.4, 0.1]})),
            one("Ember", [0.03, 0.02, 0.02, 1.], json!({"emissiveFactor": [1., 0.25, 0.], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 6.}}}), json!({})),
            one("Hair", [0.2, 0.1, 0.05, 1.], json!({"alphaMode": "MASK", "alphaCutoff": 0.36, "doubleSided": true}), json!({"hair": {"wet": 0.5, "shine": 1., "rough": 0.5}})),
            one("Crowd", [1.; 4], json!({}), json!({"tint": true})),
        ], slots: vec!["Veil", "Glass", "Wax", "Lacquer", "Velvet", "Leaf", "Ember", "Hair", "Crowd"], ..Draw::door() }
    }

    /// Skin with fur of strips on it.
    fn pup() -> Draw {
        let one = |name: &str, more: Value| { let mut m = json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": [0.4, 0.3, 0.2, 1.], "metallicFactor": 0.}}); for (key, value) in more.as_object().unwrap() { m[key] = value.clone(); } m };
        Draw { slots: vec!["Skin", "Fur"], stuffs: vec![one("Skin", json!({})), one("Fur", json!({"alphaMode": "MASK", "alphaCutoff": 0.36, "doubleSided": true, "extras": {"relay": {"strips": 2048}}}))], ..Draw::door() }
    }

    /// A shoal, whose material says how its fish swim.
    fn shoal() -> Draw {
        let swims = json!({"beat": 3.9, "waves": 1.1, "out": [0.004, 0.003, 0.02], "wing": 0., "long": 0.2, "around": -0.4, "drift": 0.06, "up": true});
        Draw { slots: vec!["Shoal"], hulls: 0, stuffs: vec![json!({"name": "Shoal", "pbrMetallicRoughness": {"metallicFactor": 0., "roughnessFactor": 0.4}, "extras": {"relay": {"marks": true, "swims": swims}}})], ..Draw::door() }
    }

    /// A toy in a drawn look: painted flat for light in steps, with hard pixels, and a line round it.
    fn toy() -> Draw {
        Draw { picture: 90, slots: vec!["M_Toy", "M_Ink"], stuffs: vec![
            json!({"name": "M_Toy", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}}, "normalTexture": {"index": 1}, "extras": {"relay": {"bands": 3, "crisp": true}}}),
            json!({"name": "M_Ink", "pbrMetallicRoughness": {"baseColorFactor": [0.02, 0.02, 0.03, 1.], "metallicFactor": 0., "roughnessFactor": 1.}, "extensions": {"KHR_materials_unlit": {}}, "extras": {"relay": {"ink": true}}}),
        ], ..Draw::door() }
    }

    fn png(&self, role: u8) -> Vec<u8> {
        let picture = image::RgbImage::from_fn(16, 16, |x, y| match role { 0 => image::Rgb([self.picture, (x * 15) as u8, 60]), 1 => image::Rgb([128, 128, 255]), _ => image::Rgb([255, 120 + y as u8, 0]) });
        let mut out = std::io::Cursor::new(Vec::new());
        picture.write_to(&mut out, image::ImageFormat::Png).unwrap();
        out.into_inner()
    }

    fn glb(&self) -> Vec<u8> {
        let (mut bytes, mut views, mut accessors) = (Vec::<u8>::new(), Vec::new(), Vec::new());
        let mut put = |bytes_: &[u8], views: &mut Vec<Value>| { while !bytes.len().is_multiple_of(4) { bytes.push(0); } views.push(json!({"buffer": 0, "byteOffset": bytes.len(), "byteLength": bytes_.len()})); bytes.extend(bytes_); views.len() - 1 };
        let floats = |rows: &[f32]| rows.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>();
        let mut row = |data: &[u8], count: usize, kind: u32, shape: &str, views: &mut Vec<Value>, more: Value| {
            let view = put(data, views);
            let mut of = json!({"bufferView": view, "componentType": kind, "count": count, "type": shape});
            for (key, value) in more.as_object().into_iter().flatten() { of[key] = value.clone(); }
            accessors.push(of);
            accessors.len() - 1
        };
        // A box of six faces, each with corners of its own.
        let faces: [([f32; 3], [f32; 3], [f32; 3]); 6] = [([1., 0., 0.], [0., 1., 0.], [0., 0., 1.]), ([-1., 0., 0.], [0., 0., 1.], [0., 1., 0.]), ([0., 1., 0.], [0., 0., 1.], [1., 0., 0.]), ([0., -1., 0.], [1., 0., 0.], [0., 0., 1.]), ([0., 0., 1.], [1., 0., 0.], [0., 1., 0.]), ([0., 0., -1.], [0., 1., 0.], [1., 0., 0.])];
        let (mut at, mut normal, mut uv, mut corners) = (Vec::new(), Vec::new(), Vec::new(), Vec::<u16>::new());
        for (n, (out, u, v)) in faces.iter().enumerate() {
            for (a, b) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] {
                // It stands on the floor and is twice as high as it is deep.
                let p: Vec<f32> = (0..3).map(|k| (out[k] + a * u[k] + b * v[k]) * self.half * [1., 2., 0.5][k] + [0., 2. * self.half, 0.][k]).collect();
                at.extend(p); normal.extend(out); uv.extend([(a + 1.) / 2., (b + 1.) / 2.]);
            }
            corners.extend([0, 1, 2, 0, 2, 3].map(|c| c + n as u16 * 4));
        }
        let (low, high) = ([-self.half, 0., -self.half / 2.], [self.half, 4. * self.half, self.half / 2.]);
        let shorts: Vec<u8> = corners.iter().flat_map(|c| c.to_le_bytes()).collect();
        let position = row(&floats(&at), 24, 5126, "VEC3", &mut views, json!({"min": low, "max": high}));
        let mut attributes = json!({"POSITION": position, "NORMAL": row(&floats(&normal), 24, 5126, "VEC3", &mut views, json!({})), "TEXCOORD_0": row(&floats(&uv), 24, 5126, "VEC2", &mut views, json!({}))});
        let index = row(&shorts, 36, 5123, "SCALAR", &mut views, json!({}));
        let name = if self.skinned { "SK_Man" } else { "SM_Door" };
        let (mut nodes, mut skins, mut animations) = (vec![json!({"name": name, "mesh": 0})], json!([]), Vec::new());
        let mut roots = vec![0];
        let mut bones: Vec<(String, Option<usize>, [f32; 3])> = self.bones.iter().map(|(name, up, at)| (name.to_string(), *up, *at)).collect();
        for n in 0..self.tail { bones.push((format!("swing_{n:02}"), Some(if n == 0 { 1 } else { bones.len() - 1 }), [0.02, -0.01, 0.])); }
        if self.skinned {
            nodes[0]["skin"] = json!(0);
            roots.push(1);
            let mut stands: Vec<[f32; 3]> = Vec::new();
            for (n, (bone, up, place)) in bones.iter().enumerate() {
                let parent = up.map_or([0.; 3], |up| stands[up]);
                stands.push(std::array::from_fn(|k| parent[k] + place[k]));
                let children: Vec<usize> = bones.iter().enumerate().filter(|(_, of)| of.1 == Some(n)).map(|(child, _)| child + 1).collect();
                nodes.push(json!({"name": bone, "translation": place, "children": children}));
                if children.is_empty() { nodes[n + 1].as_object_mut().unwrap().remove("children"); }
            }
            let binds: Vec<f32> = stands.iter().flat_map(|p| [1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0., -p[0], -p[1], -p[2], 1.]).collect();
            skins = json!([{"joints": (1..=bones.len()).collect::<Vec<_>>(), "skeleton": 1, "inverseBindMatrices": row(&floats(&binds), bones.len(), 5126, "MAT4", &mut views, json!({}))}]);
            attributes["JOINTS_0"] = json!(row(&[1_u8, 2, 0, 0].repeat(24), 24, 5121, "VEC4", &mut views, json!({})));
            attributes["WEIGHTS_0"] = json!(row(&floats(&[0.5, 0.5, 0., 0.].repeat(24)), 24, 5126, "VEC4", &mut views, json!({})));
            let hand = bones.iter().position(|bone| bone.0 == "hand_r").unwrap();
            for (clip, long, up) in &self.clips {
                let frames = (long * 30.).round() as usize;
                let times: Vec<f32> = (0..=frames).map(|f| f as f32 / 30.).collect();
                let places: Vec<f32> = times.iter().flat_map(|t| { let p = bones[hand].2; [p[0], p[1] + up * t / long, p[2]] }).collect();
                let input = row(&floats(&times), times.len(), 5126, "SCALAR", &mut views, json!({"min": [0.], "max": [frames as f32 / 30.]}));
                let output = row(&floats(&places), times.len(), 5126, "VEC3", &mut views, json!({}));
                let mut moves = json!({"name": clip, "channels": [{"sampler": 0, "target": {"node": hand + 1, "path": "translation"}}], "samplers": [{"input": input, "output": output, "interpolation": "LINEAR"}]});
                if !self.faces.is_empty() {
                    moves["extras"] = json!({"events": [{"name": "footstep", "t": 0.4, "bone": "foot_l"}, {"name": "hit", "t": 0.5, "long": 0.1, "bone": "hand_r"}]});
                    let much: Vec<f32> = times.iter().flat_map(|t| vec![t / long; self.faces.len()]).collect();
                    let much = row(&floats(&much), much.len(), 5126, "SCALAR", &mut views, json!({}));
                    moves["samplers"].as_array_mut().unwrap().push(json!({"input": input, "output": much, "interpolation": "LINEAR"}));
                    moves["channels"].as_array_mut().unwrap().push(json!({"sampler": 1, "target": {"node": 0, "path": "weights"}}));
                }
                animations.push(moves);
            }
        }
        // Every shape draws the top half up and out, by half a metre: it is seen in a picture.
        let far: Vec<f32> = at.chunks(3).flat_map(|p| if p[1] > 2. * self.half { [p[0], 0.5, 0.] } else { [0.; 3] }).collect();
        let shapes: Vec<Value> = self.faces.iter().map(|_| json!({"POSITION": row(&floats(&far), 24, 5126, "VEC3", &mut views, json!({"min": [-self.half, 0., 0.], "max": [self.half, 0.5, 0.]}))})).collect();
        // What a cover, a leaf and water read of a point, as relay-art writes it: how worn and dirty, its own number and how it moves.
        if self.stuffs.iter().any(|stuff| stuff["extras"]["relay"]["marks"] == true) {
            attributes["TEXCOORD_1"] = json!(row(&floats(&[0.2, 0.3].repeat(24)), 24, 5126, "VEC2", &mut views, json!({})));
            attributes["TEXCOORD_2"] = json!(row(&floats(&[0.5, 0.4].repeat(24)), 24, 5126, "VEC2", &mut views, json!({})));
        }
        let mut meshes = vec![json!({"name": name, "primitives": [{"attributes": attributes, "indices": index, "material": 0}]})];
        if !self.stuffs.is_empty() { meshes[0]["primitives"] = (0..self.stuffs.len()).map(|slot| json!({"attributes": attributes, "indices": index, "material": slot})).collect(); }
        if !shapes.is_empty() {
            meshes[0]["primitives"][0]["targets"] = json!(shapes);
            meshes[0]["weights"] = json!(vec![0.; shapes.len()]);
            meshes[0]["extras"] = json!({"targetNames": self.faces});
        }
        if self.socket {
            nodes.push(json!({"name": "SOCKET_Grip", "translation": [0.1, 0.2, 0.3]}));
            let at = nodes.len() - 1;
            if self.skinned {
                let hand = nodes.iter().position(|node| node["name"] == "hand_r").unwrap();
                nodes[hand]["children"] = json!([at]);
            } else { nodes[0]["children"] = json!([at]); }
        }
        for hull in 0..self.hulls {
            meshes.push(json!({"name": format!("UCX_{name}_{hull:02}"), "primitives": [{"attributes": {"POSITION": position}, "indices": index}]}));
            nodes.push(json!({"name": format!("UCX_{name}_{hull:02}"), "mesh": hull + 1}));
            roots.push(nodes.len() - 1);
        }
        let mut doc = json!({"asset": {"version": "2.0", "generator": "relay-art"}, "scene": 0, "scenes": [{"nodes": roots}], "nodes": nodes, "meshes": meshes, "materials": self.slots.iter().map(|slot| json!({"name": slot})).collect::<Vec<_>>()});
        if self.skinned {
            doc["skins"] = skins;
            if !animations.is_empty() { doc["animations"] = json!(animations); }
            let pictures: Vec<usize> = (0..3).map(|n| put(&self.png(n), &mut views)).collect();
            doc["images"] = json!(["T_Man_BC", "T_Man_N", "T_Man_ORM"].iter().zip(&pictures).map(|(name, view)| json!({"name": name, "mimeType": "image/png", "bufferView": view})).collect::<Vec<_>>());
            doc["textures"] = json!([{"source": 0}, {"source": 1}, {"source": 2}]);
            doc["materials"][0] = json!({"name": self.slots[0], "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}, "roughnessFactor": self.rough}, "normalTexture": {"index": 1}, "occlusionTexture": {"index": 2}});
        }
        if !self.stuffs.is_empty() { doc["materials"] = json!(self.stuffs); }
        if self.stuffs.iter().any(|one| one["extras"]["relay_grain"].is_object()) {
            let pictures: Vec<usize> = (0..4).map(|n| put(&self.png(n), &mut views)).collect();
            doc["images"] = json!(["T_Chest_BC", "T_Chest_N", "T_Chest_ORM", "T_Chest_Grain"].iter().zip(&pictures).map(|(name, view)| json!({"name": name, "mimeType": "image/png", "bufferView": view})).collect::<Vec<_>>());
            doc["textures"] = json!([{"source": 0}, {"source": 1}, {"source": 2}, {"source": 3}]);
        }
        if self.stuffs.iter().any(|one| one["extras"]["relay"]["crisp"] == true) {
            let pictures: Vec<usize> = (0..3).map(|n| put(&self.png(n), &mut views)).collect();
            doc["images"] = json!(["T_Toy_BC", "T_Toy_N", "T_Toy_ORM"].iter().zip(&pictures).map(|(name, view)| json!({"name": name, "mimeType": "image/png", "bufferView": view})).collect::<Vec<_>>());
            doc["textures"] = json!([{"source": 0}, {"source": 1}, {"source": 2}]);
        }
        doc["bufferViews"] = json!(views);
        doc["accessors"] = json!(accessors);
        while !bytes.len().is_multiple_of(4) { bytes.push(0); }
        doc["buffers"] = json!([{"byteLength": bytes.len()}]);
        let mut text = doc.to_string().into_bytes();
        while !text.len().is_multiple_of(4) { text.push(b' '); }
        let mut out = b"glTF\x02\0\0\0".to_vec();
        out.extend((28 + text.len() as u32 + bytes.len() as u32).to_le_bytes());
        for (kind, chunk) in [(b"JSON", &text), (b"BIN\0", &bytes)] { out.extend((chunk.len() as u32).to_le_bytes()); out.extend(kind); out.extend(chunk); }
        out
    }
}

/// Two layers of 4 by 4 pixels with their smaller copies, as a `.dds` the engine reads as an array.
fn tiles_of_two() -> Vec<u8> {
    let mut out = b"DDS ".to_vec();
    let mut head = [0_u32; 36];
    (head[0], head[1], head[2], head[3], head[4], head[6]) = (124, 0x2_100F, 4, 4, 16, 3);
    (head[18], head[19], head[20], head[26]) = (32, 4, u32::from_le_bytes(*b"DX10"), 0x40_1008);
    // RGBA8, two dimensions, no cube, two layers.
    (head[31], head[32], head[33], head[34]) = (28, 3, 0, 2);
    head.iter().for_each(|word| out.extend(word.to_le_bytes()));
    out.extend([128_u8, 128, 128, 128].repeat(2 * (16 + 4 + 1)));
    out
}

#[test]
fn a_picture_says_which_fine_tiles_lie_where() {
    // Beside a model: a text in the picture itself, which any other program passes by.
    let mut png = Draw::chest().png(3);
    assert_eq!(grain_words(&png), None);
    let words = b"relay_grain\0{\"metres\":0.5,\"strength\":1.0,\"library\":1}";
    let mut chunk = (words.len() as u32).to_be_bytes().to_vec();
    chunk.extend(b"tEXt"); chunk.extend(words); chunk.extend([0; 4]);
    png.splice(33..33, chunk);
    assert_eq!(grain_words(&png), Some(json!({"metres": 0.5, "strength": 1.0, "library": 1})));
    assert_eq!((grain_words(b"\x89PNG\r\n\x1a\n\xff\xff\xff\xfftEXt"), role("T_Chest_Grain")), (None, Some("grain")));
    // In the model: named in the material's extras, and by no slot a tool knows.
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("SM_Chest.glb");
    std::fs::write(&file, Draw::chest().glb()).unwrap();
    let plan = plan(&[file], "/Game/Chest", &json!({})).unwrap();
    let material = &plan["models"][0]["materials"][0];
    assert_eq!(material["grain"], json!({"picture": "T_Chest_Grain", "metres": 0.75, "strength": 1.5, "library": 1}), "{plan}");
    assert!(plan["models"][0]["pictures"].as_array().unwrap().iter().any(|one| one["name"] == "T_Chest_Grain" && one["role"] == "grain"), "{plan}");
    // Laid by `relay-art fine`: by the second set of UVs; where one stands in for the relief, for plain viewers, the material's own is brought.
    let mut laid = Draw::chest();
    let fine = json!({"texture": 3, "metres": 1.0, "strength": 1.0, "library": 10, "texCoord": 1, "rests": true, "plain": true, "normal": {"index": 1}, "own": [{"texture": 2, "metres": [0.02, 0.03]}]});
    (laid.stuffs[0]["extras"]["relay_grain"], laid.stuffs[0]["normalTexture"]) = (fine, json!({"index": 2, "texCoord": 1}));
    std::fs::write(dir.path().join("SM_Laid.glb"), laid.glb()).unwrap();
    let plan = super::plan(&[dir.path().join("SM_Laid.glb")], "/Game/Laid", &json!({})).unwrap();
    let material = &plan["models"][0]["materials"][0];
    assert_eq!((&material["grain"]["second"], &material["grain"]["rests"], &material["grain"]["own"][0]["metres"]), (&json!(true), &json!(true), &json!([0.02, 0.03])), "{plan}");
    assert!(material["pictures"]["normal"].as_str().is_some_and(|name| name == "T_Chest_N") && material["grain"]["set"].is_null(), "{plan}");
    // And by the third where the model has two of its own.
    laid.stuffs[0]["extras"]["relay_grain"]["texCoord"] = json!(2);
    std::fs::write(dir.path().join("SM_Laid.glb"), laid.glb()).unwrap();
    let plan = super::plan(&[dir.path().join("SM_Laid.glb")], "/Game/Laid", &json!({})).unwrap();
    assert_eq!((&plan["models"][0]["materials"][0]["grain"]["second"], &plan["models"][0]["materials"][0]["grain"]["set"]), (&json!(true), &json!(2)), "{plan}");
}

/// The steps the stand-in and the real editor are both put through: a file, and what `import_art.py` gets for it.
/// Points and triangles, and which material they are of.
type Piece = ((Vec<[f32; 3]>, Vec<u32>), usize);

/// A piece turned round an axis that points ahead: `(how wide, how far ahead)` from one end to the other, in metres, its middle at `x`.
fn turned(profile: &[(f64, f64)], x: f64) -> (Vec<[f32; 3]>, Vec<u32>) {
    let (mut at, mut corners) = (Vec::new(), Vec::new());
    for (r, z) in profile { for n in 0..24 { let a = f64::from(n) / 24. * std::f64::consts::TAU; at.push([(x + r * a.cos()) as f32, (1. + r * a.sin()) as f32, *z as f32]) } }
    for row in 0..profile.len() as u32 - 1 { for n in 0..24 { let (a, b) = (row * 24 + n, row * 24 + (n + 1) % 24); corners.extend([a, a + 24, b, b, a + 24, b + 24]) } }
    (at, corners)
}

/// A part of a ball: from so far off its axis to so far, in degrees.
fn part_of_ball(r: f64, ahead: f64, from: f64, to: f64) -> Vec<(f64, f64)> { (0..=30).map(|n| (from + (to - from) * f64::from(n) / 30.).to_radians()).map(|a| (r * a.sin(), ahead + r * a.cos())).collect() }

/// A .glb of such pieces, each of the material by its number.
fn of_pieces(name: &str, pieces: &[Piece], materials: &Value) -> Vec<u8> {
    let (mut bytes, mut views, mut accessors, mut parts) = (Vec::<u8>::new(), Vec::new(), Vec::new(), Vec::new());
    for ((at, corners), material) in pieces {
        let end = |low: bool| -> Vec<f32> { (0..3).map(|k| at.iter().map(|p| p[k]).fold(if low { f32::MAX } else { f32::MIN }, |a, b| if low { a.min(b) } else { a.max(b) })).collect() };
        for (data, kind, shape, many) in [(at.iter().flatten().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>(), 5126, "VEC3", at.len()), (corners.iter().flat_map(|c| c.to_le_bytes()).collect(), 5125, "SCALAR", corners.len())] {
            views.push(json!({"buffer": 0, "byteOffset": bytes.len(), "byteLength": data.len()}));
            bytes.extend(data);
            accessors.push(json!({"bufferView": views.len() - 1, "componentType": kind, "count": many, "type": shape}));
        }
        let n = accessors.len();
        (accessors[n - 2]["min"], accessors[n - 2]["max"]) = (json!(end(true)), json!(end(false)));
        parts.push(json!({"attributes": {"POSITION": n - 2}, "indices": n - 1, "material": material}));
    }
    let doc = json!({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": name, "mesh": 0}], "meshes": [{"name": name, "primitives": parts}], "materials": materials, "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": bytes.len()}]});
    let mut text = doc.to_string().into_bytes();
    while !text.len().is_multiple_of(4) { text.push(b' ') }
    let mut out = b"glTF\x02\0\0\0".to_vec();
    out.extend((28 + text.len() as u32 + bytes.len() as u32).to_le_bytes());
    out.extend((text.len() as u32).to_le_bytes()); out.extend(b"JSON"); out.extend(text);
    out.extend((bytes.len() as u32).to_le_bytes()); out.extend(b"BIN\0"); out.extend(bytes);
    out
}

fn plain_stuff(name: &str) -> Value { json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": [0.7, 0.6, 0.5, 1.], "metallicFactor": 0., "roughnessFactor": 0.5}}) }
fn clear_stuff(name: &str) -> Value { json!({"name": name, "pbrMetallicRoughness": {"metallicFactor": 0., "roughnessFactor": 0.02}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_ior": {"ior": 1.376}, "KHR_materials_volume": {"thicknessFactor": 0.003}}}) }

/// Two eyes as a maker might build them: a painted ball with a hollow for the iris, and a clear skin all round that bulges before it.
fn two_eyes(x: f64) -> Vec<Piece> {
    let ball: Vec<_> = [(0., 0.0095), (0.003, 0.0098), (0.0058, 0.0105)].into_iter().chain(part_of_ball(0.012, 0., 28.9, 180.)).collect();
    // A cornea of 7.8 mm whose middle lies 5.6 mm ahead, which a ball of 12.1 mm meets at 28 degrees and a little.
    let skin: Vec<_> = part_of_ball(0.0078, 0.0056, 0., 48.).into_iter().chain(part_of_ball(0.0121, 0., 30., 150.)).collect();
    [-x, x].into_iter().flat_map(|x| [(turned(&ball, x), 0), (turned(&skin, x), 1)]).collect()
}

fn steps(dir: &Path) {
    let steps = |name: &str, folder: &str, files: &[(&str, &Draw)], args: Value| {
        let at = dir.join(name);
        std::fs::create_dir_all(&at).unwrap();
        std::fs::create_dir_all(dir.join(folder)).unwrap();
        // Every step finds its own version of the files here, and puts them where the game's sources lie.
        let put: Vec<(PathBuf, PathBuf)> = files.iter().map(|(file, draw)| {
            let (own, glb) = (at.join(file), dir.join(folder).join(file));
            for path in [&own, &glb] { std::fs::write(path, draw.glb()).unwrap(); }
            (own, glb)
        }).collect();
        let sources: Vec<PathBuf> = put.iter().map(|(_, glb)| glb.clone()).collect();
        let mut plan = plan(&sources, args["into"].as_str().unwrap_or("/Game/Man"), &args).unwrap();
        plan["step"] = json!(put);
        std::fs::write(at.join("plan.json"), plan.to_string()).unwrap();
    };
    let step = |name: &str, folder: &str, file: &str, draw: &Draw, args: Value| steps(name, folder, &[(file, draw)], args);
    let (take, about, hold): (Move, Move, Move) = (("Take", 2., 0.4), ("About", 1., 0.2), ("Hold", 1.5, 0.1));
    step("first", "art", "SK_Man.glb", &Draw::man(&[about, take]), json!({}));
    step("same", "art", "SK_Man.glb", &Draw::man(&[about, take]), json!({}));
    // One clip and one picture are others, and a clip came before the last: each is now at another place in the list.
    let second = Draw { picture: 200, ..Draw::man(&[("About", 1., 0.35), hold, take]) };
    step("second", "art", "SK_Man.glb", &second, json!({}));
    step("without", "art", "SK_Man.glb", &Draw { picture: 200, ..Draw::man(&[hold, take]) }, json!({}));
    step("smoother", "art", "SK_Man.glb", &Draw { rough: 0.5, ..Draw::man(&[about, take]) }, json!({}));
    // Another body whose material is called the same and looks otherwise.
    step("twin", "art", "SK_Twin.glb", &Draw { rough: 0.3, ..Draw::man(&[take]) }, json!({}));
    let mut wrist = Draw::man(&[about, take]);
    wrist.bones.insert(3, ("lowerarm_r", Some(2), [-0.3, 0.1, 0.]));
    wrist.bones[4] = ("hand_r", Some(3), [-0.2, 0.1, 0.1]);
    step("another_skeleton", "art", "SK_Man.glb", &wrist, json!({}));
    let mut finger = Draw::man(&[about, take]);
    finger.bones.push(("finger_r", Some(3), [-0.1, 0., 0.]));
    step("one_more_bone", "art", "SK_Man.glb", &finger, json!({}));
    step("alone", "other", "SK_Man.glb", &Draw::man(&[take]), json!({"into": "/Game/Alone"}));
    step("no_more_alone", "other", "SK_Man.glb", &Draw::man(&[about, take]), json!({"into": "/Game/Alone"}));
    step("door", "art", "SM_Door.glb", &Draw::door(), json!({"into": "/Game/Props"}));
    let gate = Draw { socket: true, ..Draw::door() };
    let far = Draw { hulls: 0, ..Draw::door() };
    steps("gate", "art", &[("SM_Gate.glb", &gate), ("SM_Gate_LOD1.glb", &far), ("SM_Gate_LOD2.glb", &far)], json!({"into": "/Game/Props"}));
    let (gate, far) = (Draw { half: 0.7, socket: true, ..Draw::door() }, Draw { half: 0.7, hulls: 0, ..Draw::door() });
    steps("wider_gate", "art", &[("SM_Gate.glb", &gate), ("SM_Gate_LOD1.glb", &far), ("SM_Gate_LOD2.glb", &far)], json!({"into": "/Game/Props"}));
    step("lamp", "art", "SM_Lamp.glb", &Draw::lamp(), json!({"into": "/Game/Lamp", "nanite": null}));
    let pup = Draw { hulls: 0, ..Draw::pup() };
    let mut parted_pup = Draw { hulls: 0, ..Draw::pup() };
    parted_pup.slots.push("Fur_NoShadow");
    parted_pup.stuffs.push(parted_pup.stuffs[1].clone());
    parted_pup.stuffs[2]["name"] = json!("Fur_NoShadow");
    steps("pup", "art", &[("SM_Pup.glb", &pup), ("SM_Pup_LOD1.glb", &parted_pup), ("SM_Pup_LOD2.glb", &parted_pup)], json!({"into": "/Game/Pup", "nanite": null}));
    step("pup_alone", "other", "SM_Pup.glb", &pup, json!({"into": "/Game/PupAlone", "nanite": null}));
    for name in ["pup", "pup_alone"] {
        // As many triangles as a coat has, without writing them.
        let at = dir.join(name).join("plan.json");
        let mut plan: Value = serde_json::from_slice(&std::fs::read(&at).unwrap()).unwrap();
        plan["models"][0]["triangles"] = json!(60000);
        // And its strips parted, the copies of the files where a call puts them.
        if name == "pup" {
            plan["models"][0]["unthrown"] = json!({"Fur_NoShadow": "Fur"});
            plan["models"][0]["materials"].as_array_mut().unwrap().retain(|one| one["name"] != "Fur_NoShadow");
            let read = dir.join("between/SM_Pup.glb");
            std::fs::create_dir_all(read.parent().unwrap()).unwrap();
            std::fs::write(&read, parted_pup.glb()).unwrap();
            plan["models"][0]["reads"] = json!(read);
        }
        std::fs::write(&at, plan.to_string()).unwrap();
    }
    // Two eyes, whose clear skin mirrors by what lies under it.
    {
        let at = dir.join("eyes");
        std::fs::create_dir_all(&at).unwrap();
        for path in [at.join("SM_Eyes.glb"), dir.join("art/SM_Eyes.glb")] { std::fs::write(path, of_pieces("SM_Eyes", &two_eyes(0.032), &json!([plain_stuff("Ball"), clear_stuff("Skin")]))).unwrap(); }
        let mut plan = plan(&[dir.join("art/SM_Eyes.glb")], "/Game/Eyes", &json!({})).unwrap();
        plan["step"] = json!([[at.join("SM_Eyes.glb"), dir.join("art/SM_Eyes.glb")]]);
        std::fs::write(at.join("plan.json"), plan.to_string()).unwrap();
    }
    // Many fish in one mesh, which their material moves.
    step("shoal", "art", "SM_Shoal.glb", &Draw::shoal(), json!({"into": "/Game/Sea"}));
    let mut other = Draw::lamp();
    let glass = other.stuffs[1].clone();
    (other.stuffs[1]["extensions"], other.stuffs[0]["extensions"], other.stuffs[0]["alphaMode"]) = (json!({}), glass["extensions"].clone(), json!("OPAQUE"));
    step("other_lamp", "art", "SM_Lamp.glb", &other, json!({"into": "/Game/Lamp"}));
    step("toy", "art", "SM_Toy.glb", &Draw::toy(), json!({"into": "/Game/Toy"}));
    // Models of one folder whose materials and pictures are called the same: a hero and a hag of other skins, a troll and an ogre who
    // wear the hero's, the hero painted anew, both of the kit painted anew together, and the hag anew.
    {
        let own = |picture: u8, rough: f32| Draw { picture, slots: vec!["Skin"], rough, ..Draw::man(&[]) };
        let skins = |name: &str, files: &[(&str, &Draw)]| steps(name, "skins", files, json!({"into": "/Game/Skins"}));
        skins("skin_hero", &[("SK_Hero.glb", &own(90, 1.))]);
        skins("skin_hag", &[("SK_Hag.glb", &own(200, 1.))]);
        skins("skin_new_hag", &[("SK_Hag.glb", &own(220, 1.))]);
        skins("skin_kit", &[("SK_Ogre.glb", &own(90, 1.)), ("SK_Troll.glb", &own(90, 1.))]);
        skins("skin_new_hero", &[("SK_Hero.glb", &own(30, 1.))]);
        skins("skin_new_kit", &[("SK_Ogre.glb", &own(140, 0.4)), ("SK_Troll.glb", &own(140, 0.4))]);
        skins("skin_both", &[("SK_Hag.glb", &own(200, 1.)), ("SK_Hero.glb", &own(90, 1.))]);
    }
    // A painted thing with relay-art's fine tiles, and the tiles as `relay-art grain` leaves them.
    {
        let mut jar = Draw::chest();
        jar.slots = vec!["M_Jar"];
        jar.stuffs = vec![json!({"name": "M_Jar", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1., "transmissionTexture": {"index": 2}}}, "extras": {"relay_grain": {"metres": 0.4, "strength": 1.0, "library": 1, "texture": 3}}})];
        step("jar", "jars", "SM_Jar.glb", &jar, json!({"into": "/Game/Jar"}));
        step("chest", "chests", "SM_Chest.glb", &Draw::chest(), json!({"into": "/Game/Chest"}));
        let at = dir.join("chest").join("plan.json");
        let mut plan: Value = serde_json::from_slice(&std::fs::read(&at).unwrap()).unwrap();
        plan["grain"] = json!({"library": 1, "side": 512, "lost": 0.006, "file": dir.join("T_ArtGrain.dds"), "none": dir.join("T_ArtGrain_None.png"), "tiles": [{"number": 1, "name": "oak", "metres": [0.11, 0.05]}, {"number": 2, "name": "rust", "metres": [0.045, 0.045]}]});
        std::fs::write(&at, plan.to_string()).unwrap();
    }
    std::fs::write(dir.join("T_ArtGrain.dds"), tiles_of_two()).unwrap();
    std::fs::write(dir.join("T_ArtGrain_None.png"), Draw::chest().png(3)).unwrap();
    // A body in a robe: shapes its clips move, and the bones of cloth that swings.
    let robe = Draw { faces: vec!["blink", "fold_01"], tail: 60, socket: true, ..Draw::man(&[about, take]) };
    steps("robe", "art", &[("SK_Robe.glb", &robe), ("SK_Robe_LOD1.glb", &Draw { clips: vec![], ..Draw { faces: vec!["blink", "fold_01"], tail: 60, socket: true, ..Draw::man(&[]) } })], json!({"into": "/Game/Robe"}));
    let robe = Draw { faces: vec!["blink", "fold_01", "fold_02"], tail: 60, socket: true, half: 0.32, ..Draw::man(&[about, take]) };
    steps("other_robe", "art", &[("SK_Robe.glb", &robe), ("SK_Robe_LOD1.glb", &robe)], json!({"into": "/Game/Robe"}));
    step("wider_door", "art", "SM_Door.glb", &Draw { half: 0.6, ..Draw::door() }, json!({"into": "/Game/Props"}));
    // A figure whose manifest has its body as bodies: a box, a capsule that leans, a hinge that bends one way and stands
    // all but straight up, as the last joint of a wolf's tail does.
    let doll = |name: &str, kg: f64, bodies: &[usize]| {
        let all = [
            json!({"bone": "pelvis", "shape": "box", "at": [0.0, 0.02, 0.05], "half": [0.15, 0.1, 0.12], "mass_kg": 20.0}),
            json!({"bone": "spine_01", "shape": "capsule", "from": [0.0, 0.01, 0.1], "to": [0.0, 0.06, 0.4], "radius": 0.11, "mass_kg": kg}),
            json!({"bone": "hand_r", "shape": "capsule", "from": [0.0, 0.0, 0.0], "to": [-0.1, 0.05, -0.1], "radius": 0.05, "mass_kg": 1.0}),
        ];
        let joints = [
            json!({"bone": "spine_01", "on": "pelvis", "frame": [0.0, 0.0, 0.0, 1.0], "bend": [-15.0, 40.0], "side": [-22.0, 22.0], "twist": [-28.0, 28.0]}),
            // Nearly straight up in Unreal, as the last of a level tail: where the engine's angles lose a turn that is not of unit length.
            json!({"bone": "hand_r", "on": "spine_01", "frame": [0.99999, 0.0, 0.0, -0.00516], "bend": [-3.0, 145.0], "side": [-3.0, 3.0], "twist": [-10.0, 10.0]}),
        ];
        std::fs::create_dir_all(dir.join("dolls")).unwrap();
        let said = json!({"bodies": bodies.iter().map(|n| &all[*n]).collect::<Vec<_>>(), "constraints": bodies.iter().filter(|n| **n > 0).map(|n| &joints[n - 1]).collect::<Vec<_>>(), "pass": if bodies.len() > 2 { json!([["pelvis", "hand_r"]]) } else { json!([]) }});
        std::fs::write(dir.join("dolls/manifest.json"), json!({"figures": [{"figure": "SK_Doll", "file": "SK_Doll.glb", "ragdoll": said}]}).to_string()).unwrap();
        step(name, "dolls", "SK_Doll.glb", &Draw::man(&[take]), json!({"into": "/Game/Doll"}));
    };
    doll("heavier_doll", 25., &[0, 1, 2]);
    doll("armless_doll", 25., &[0, 1]);
    doll("doll", 18., &[0, 1, 2]);
    // Land as world.terrain(name=) writes it: a slope with a step in it, and two masks.
    let field = |name: &str, high: f64, by: u32| {
        std::fs::create_dir_all(dir.join("fields")).unwrap();
        std::fs::create_dir_all(dir.join(name)).unwrap();
        let heights = image::ImageBuffer::from_fn(64, 64, |x, y| image::Luma([(x * 700 + y * by + if x > 40 { 9000 } else { 0 }) as u16]));
        let mask = |step: u32| image::GrayImage::from_fn(64, 64, |x, y| image::Luma([(x * step + y * 2) as u8]));
        let files = [("Field_Height.png", image::DynamicImage::from(heights)), ("Field_Rock.png", mask(1).into()), ("Field_Flow.png", mask(2).into())];
        for (file, picture) in &files { for at in ["fields", name] { picture.save(dir.join(at).join(file)).unwrap(); } }
        let land = json!({"landscape": "Field", "file": "Field_Height.png", "masks": {"Rock": "Field_Rock.png", "Flow": "Field_Flow.png"}, "res": 64, "size_m": 63.0, "height_m": high,
            "unreal": {"scale": [100.0, 100.0, high / 512. * 100.], "location": [-3150.0, -3150.0, high * 50.]}});
        std::fs::write(dir.join("fields/manifest.json"), json!({"landscapes": [land]}).to_string()).unwrap();
        step(name, "fields", "SM_Field.glb", &Draw::door(), json!({"into": "/Game/Field", "landscape": true}));
        let at = dir.join(name).join("plan.json");
        let mut plan: Value = serde_json::from_slice(&std::fs::read(&at).unwrap()).unwrap();
        for (file, _) in &files { plan["step"].as_array_mut().unwrap().push(json!([dir.join(name).join(file), dir.join("fields").join(file)])); }
        std::fs::write(&at, plan.to_string()).unwrap();
    };
    vale(dir, "vale", true);
    vale(dir, "barer_vale", false);
    wall(dir);
    vale(dir, "vale", true);
    field("other_field", 30., 100);
    field("field", 20., 150);
}

/// A place as `world.place()` writes one: a rock with its cover, a pool with falls into it, a fern in copies, and a sky.
/// Without `whole` the pool is gone from it, and a fern.
fn vale(dir: &Path, name: &str, whole: bool) {
    let (at, folder) = (dir.join(name), dir.join("vales"));
    for path in [&at, &folder] { std::fs::create_dir_all(path).unwrap(); }
    let one = |name: &str, color: [f64; 4], more: Value, own: Value| {
        let mut m = json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": color, "metallicFactor": 0., "roughnessFactor": 0.6}, "extras": {"relay": own}});
        for (key, value) in more.as_object().unwrap() { m[key] = value.clone(); }
        m
    };
    let drawn = |stuffs: Vec<Value>, slots: Vec<&'static str>| Draw { stuffs, slots, ..Draw::door() };
    let through = |much: f64| json!({"doubleSided": true, "extensions": {"KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": much}}});
    let pool = json!({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_volume": {"thicknessFactor": 0.05}}});
    let mut falls = through(0.45);
    falls["alphaMode"] = json!("BLEND");
    let mut files: Vec<(String, Vec<u8>)> = vec![
        ("SM_Rock.glb".into(), drawn(vec![one("Rock", [0.2, 0.2, 0.1, 1.], json!({}), json!({"marks": true}))], vec!["Rock"]).glb()),
        ("SM_Fern.glb".into(), drawn(vec![one("Fern", [0.1, 0.2, 0.05, 1.], through(0.4), json!({"marks": true, "through": 0.4, "other": [0.3, 0.5, 0.1]}))], vec!["Fern"]).small().glb()),
        ("SM_Pool.glb".into(), drawn(vec![one("Pool", [1.; 4], pool, json!({"marks": true})), one("Falls", [0.9, 0.9, 0.9, 0.6], falls, json!({"marks": true, "sheer": 0.4}))], vec!["Pool", "Falls"]).glb()),
    ];
    for (picture, role) in [("T_Crag_BC", 0), ("T_Crag_N", 1), ("T_Crag_ORM", 2), ("T_Moss_BC", 0), ("T_Moss_N", 1), ("T_Moss_ORM", 2), ("T_Foam_BC", 0), ("T_Ripples_N", 1), ("T_Falls_BC", 0), ("T_Falls_N", 1)] {
        files.push((format!("{picture}.png"), Draw::door().png(role)));
    }
    files.push(("T_Vale_Sky.exr".into(), b"a sky".to_vec()));
    let copies: Vec<u8> = (0..if whole { 3 } else { 2 }).flat_map(|n| [n as f32 * 100., 0., 0., 0., 0., 0., 1., 1. + n as f32 * 0.1, 1. - n as f32 * 0.1, 1. + n as f32 * 0.025]).flat_map(f32::to_le_bytes).collect();
    let coat = |tile: &str, metres: f64| json!({"tile": tile, "metres": metres, "up": [0.5, 0.76], "share": 0.6, "patch": 5., "ragged": 0.5, "low": 0.25, "mean": [0.1, 0.13, 0.02, 0.9]});
    let mut placed = vec![json!({"asset": "SM_Rock", "unreal": {"location": [500., -300., 20.], "quat": [0., 0., 0.6, 0.8]}})];
    if whole { placed.push(json!({"asset": "SM_Pool", "unreal": {"location": [0., 0., 0.], "quat": [0., 0., 0., 1.]}})); }
    let manifest = json!({"recipe": "vale.star", "placed": placed,
        "covers": [{"name": "Rock", "coats": [coat("T_Crag", 3.2), coat("T_Moss", 1.3)], "bands": 0.2, "band": 6., "streaks": 0.5, "stain": [0.07, 0.06, 0.05], "uneven": 0.6, "wear": 0.4, "dirt": 0.6, "seed": 7}],
        "waters": [{"name": "Pool", "falls": false, "color": [0.5, 0.76, 0.7], "clear": 1.8, "murk": 0.1, "ripple": 1., "foam": 1., "speed": 1.6, "ripples": "T_Ripples", "white": "T_Foam", "metres": [4., 2.5]},
            {"name": "Falls", "falls": true, "color": [0.9, 0.9, 0.9], "clear": 1., "murk": 0.5, "ripple": 1., "foam": 1., "speed": 6., "ripples": "T_Ripples", "white": "T_Falls", "metres": [4., 5.]}],
        "scenes": [{"scene": "Vale", "land": "SM_Land", "eye": {"location": [-600., 5500., 930.], "look": [500., -2000., 930.], "fov": 65.}, "copies": [{"asset": "SM_Fern", "file": "Vale_SM_Fern.copies", "n": copies.len() / 40}],
            "mist": [{"location": [0., 100., 20.], "radius": 540., "much": 1.7}],
            "sky": {"sun": {"way": [-0.7, 0.3, -0.5], "lux": [5., 4., 3.], "angle": 0.6, "disc": [200., 175., 140.]}, "file": "T_Vale_Sky.exr", "key": "a",
                "fog": {"height": -190., "density": 0.006, "falloff": 0.01, "light": [0.3, 0.4, 0.4], "sunward": [1., 0.9, 0.8], "narrow": 10., "rays": 0.7, "mist": {"density": 0.08, "falloff": 0.47, "offset": 0.}}}}]});
    files.push(("Vale_SM_Fern.copies".into(), copies));
    for (file, bytes) in &files { for folder in [&at, &folder] { std::fs::write(folder.join(file), bytes).unwrap(); } }
    std::fs::write(folder.join("manifest.json"), manifest.to_string()).unwrap();
    let sources: Vec<PathBuf> = files.iter().filter(|(file, _)| !file.ends_with(".copies")).map(|(file, _)| folder.join(file)).collect();
    let mut told = plan(&sources, "/Game/Vale", &json!({"place": true})).unwrap();
    assert!(told["pictures"].as_array().unwrap().iter().any(|one| one["role"] == "sky") && !plan(&sources, "/Game/Vale", &json!({})).unwrap()["pictures"].to_string().contains("Sky"), "a sky's picture is only for a place");
    told["step"] = files.iter().map(|(file, _)| json!([at.join(file), folder.join(file)])).collect();
    std::fs::write(at.join("plan.json"), told.to_string()).unwrap();
}

/// A wall with a sheet of marks on it, as relay-art writes a level that only puts things: no land, no sky, no copies.
fn wall(dir: &Path) {
    let (at, folder) = (dir.join("wall"), dir.join("walls"));
    for path in [&at, &folder] { std::fs::create_dir_all(path).unwrap(); }
    let blood = Draw { hulls: 0, slots: vec!["Marks_Blood"], stuffs: vec![json!({"name": "Marks_Blood"})], ..Draw::door() };
    let files = [("SM_Wall.glb", Draw::door().glb()), ("SM_Wall_Marks_Blood.glb", blood.glb()), ("T_Blood_BC.png", Draw::door().png(0)), ("T_Blood_N.png", Draw::door().png(1)), ("T_Blood_ORM.png", Draw::door().png(2))];
    let stands = |asset: &str| json!({"asset": asset, "unreal": {"location": [0., 0., 0.], "quat": [0., 0., 0., 1.]}});
    let manifest = json!({"recipe": "wall.star", "placed": [stands("SM_Wall"), stands("SM_Wall_Marks_Blood")], "scenes": [{"scene": "Wall"}],
        "textures": {"T_Blood": {"files": ["T_Blood_BC.png", "T_Blood_N.png", "T_Blood_ORM.png"], "material": "T_Blood", "marks": {"kind": "blood", "size": [0.8, 0.8], "cells": [[0., 0., 0.5, 1.], [0.5, 0., 1., 1.]]}}}});
    for (file, bytes) in &files { for folder in [&at, &folder] { std::fs::write(folder.join(file), bytes).unwrap(); } }
    std::fs::write(folder.join("manifest.json"), manifest.to_string()).unwrap();
    let sources: Vec<PathBuf> = files.iter().map(|(file, _)| folder.join(file)).collect();
    let mut told = plan(&sources, "/Game/Wall", &json!({"place": true})).unwrap();
    assert_eq!((&told["marks"][0]["name"], &told["marks"][0]["cells"]), (&json!("Marks_Blood"), &json!([[0., 0., 0.5, 1.], [0.5, 0., 0.5, 1.]])));
    told["step"] = files.iter().map(|(file, _)| json!([at.join(file), folder.join(file)])).collect();
    std::fs::write(at.join("plan.json"), told.to_string()).unwrap();
}

/// Somebody in boots and gloves who walks, runs, creeps and stands: what relay-art itself makes of them.
const SHOD: &str = r#"f = Figure("SK_Shod")
f.human(masc=.8, tris=12000)
f.shoes("combat", "Leather")
f.gloves("fitted", "Leather")
f.done()
f.clip("Walk", loop=True).walk(1.4)
f.clip("Run", loop=True).walk(4)
f.clip("Creep", loop=True).walk(1, crouch=.25)
f.clip("Idle", loop=True).idle(4)
"#;

/// Somebody whose shoes stand their feet up.
const HEELS: &str = r#"f = Figure("SK_Heels")
f.human(masc=0, tris=12000)
f.shoes("pump", "RedLeather")
f.done()
f.clip("Walk", loop=True).walk(1.2)
"#;

/// A valley: small, and as steep as they come.
const VALE: &str = r#"a = Asset("SM_Vale")
a.add(world.terrain(400, 80, "mountains", seed=SEED, res=253, tris=4000, name="Vale"), "Land")
a.done(ao=0, collide="none")
"#;

/// The steps only a real editor is put through, with files of relay-art's own. False without one to run.
fn real_steps(dir: &Path) -> bool {
    let at = dir.join("real");
    std::fs::create_dir_all(&at).unwrap();
    let vale = |seed: &str| VALE.replace("SEED", seed);
    for (name, recipe, args) in [("shod", SHOD.to_string(), json!({})), ("heels", HEELS.to_string(), json!({})), ("vale", vale("3"), json!({"landscape": true})), ("other_vale", vale("4").replace("80", "60"), json!({"landscape": true}))] {
        std::fs::write(at.join(format!("{name}.star")), recipe).unwrap();
        let words = ["--local", "--root", &at.display().to_string(), "export", &format!("{name}.star"), name].map(str::to_string);
        let Ok(output) = crate::art_command(&words).output() else { return false };
        assert!(output.status.success(), "{}{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
        let mut plan = plan(&written(&at.join(name), &[], false).unwrap(), "/Game/Real", &args).unwrap();
        plan["step"] = json!([]);
        std::fs::create_dir_all(dir.join(name)).unwrap();
        std::fs::write(dir.join(name).join("plan.json"), plan.to_string()).unwrap();
    }
    // A tile laid on a model of somebody's own, by the second set of UVs.
    std::fs::write(at.join("SM_Plain.glb"), Draw::chest().glb()).unwrap();
    let words = ["--local", "--root", &at.display().to_string(), "fine", "SM_Plain.glb", "SM_Laid.glb", "lay=cordura"].map(str::to_string);
    if !crate::art_command(&words).output().is_ok_and(|done| done.status.success() && at.join("SM_Laid.glb").exists()) { eprintln!("this relay-art lays no tiles on a model: that is not tried"); return true }
    let mut plan = plan(&[at.join("SM_Laid.glb")], "/Game/Laid", &json!({})).unwrap();
    plan["step"] = json!([]);
    // The tiles themselves, as `ue_model` has relay-art write them.
    let tiles = at.join("tiles");
    std::fs::create_dir_all(&tiles).unwrap();
    let words = ["--root", &tiles.display().to_string(), "--local", "grain", "."].map(str::to_string);
    assert!(crate::art_command(&words).output().unwrap().status.success());
    plan["grain"] = serde_json::from_slice(&std::fs::read(tiles.join("grain.json")).unwrap()).unwrap();
    for key in ["file", "none"] { plan["grain"][key] = json!(tiles.join(plan["grain"][key].as_str().unwrap())); }
    std::fs::create_dir_all(dir.join("laid")).unwrap();
    std::fs::write(dir.join("laid").join("plan.json"), plan.to_string()).unwrap();
    true
}

#[test]
fn a_file_says_what_the_game_has_to_have_of_it() {
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("SK_Man.glb");
    std::fs::write(&file, Draw::man(&[("Take", 2., 0.4), ("Out", 1., 0.2)]).glb()).unwrap();
    let said = facts(&file, &[]).unwrap();
    // Metres with Y up become centimetres with Z up; the box is 0.6 wide, 1.2 high and 0.3 deep.
    assert_eq!((&said["size_cm"], &said["low_cm"]), (&json!([60., 30., 120.]), &json!([-30., -15., 0.])));
    assert_eq!((&said["kind"], &said["triangles"], &said["slots"]), (&json!("skeletal"), &json!(12), &json!(["M_Man"])));
    assert_eq!(said["bones"], json!([["root", null], ["pelvis", "root"], ["spine_01", "pelvis"], ["hand_r", "spine_01"]]));
    let clip = &said["clips"][0];
    assert_eq!((&clip["asset"], &clip["engine"], &clip["seconds"]), (&json!("A_Man_Take"), &json!("SK_ManTake"), &json!(2.)));
    let hand: Vec<&Value> = clip["poses"].as_array().unwrap().iter().map(|pose| &pose["at"][3]).collect();
    assert_eq!(hand, [&json!([-50., 12., 140.]), &json!([-50., 12., 160.]), &json!([-50., 12., 180.])]);
    let roles: Vec<_> = said["pictures"].as_array().unwrap().iter().map(|one| (one["name"].as_str().unwrap(), one["role"].as_str().unwrap(), one["part"].is_string())).collect();
    assert_eq!(roles, [("T_Man_BC", "color", true), ("T_Man_N", "normal", true), ("T_Man_ORM", "orm", true)]);
    assert_eq!((&said["materials"][0]["bare"], &said["materials"][0]["dark"]), (&json!(false), &json!(true)));

    std::fs::write(&file, Draw { faces: vec!["blink", "fold_01"], tail: 60, socket: true, ..Draw::man(&[("Take", 2., 0.4)]) }.glb()).unwrap();
    let robe = facts(&file, &[]).unwrap();
    assert_eq!((&robe["morphs"], &robe["sockets"], robe["bones"].as_array().unwrap().len()), (&json!(["blink", "fold_01"]), &json!(["Grip"]), 64));
    assert_eq!(robe["clips"][0]["faces"], json!([["blink", 2., 1.], ["fold_01", 2., 1.]]));

    // A clip and a picture that change leave every other part what it was; so does their place in the file.
    std::fs::write(&file, Draw { picture: 7, ..Draw::man(&[("Hold", 1., 0.), ("Out", 1., 0.2), ("Take", 2., 0.5)]) }.glb()).unwrap();
    let again = facts(&file, &[]).unwrap();
    let part = |said: &Value, list: &str, name: &str| said[list].as_array().unwrap().iter().find(|one| one["name"] == name).unwrap()["part"].clone();
    assert_eq!((&said["part"], part(&said, "clips", "Out"), part(&said, "pictures", "T_Man_N")), (&again["part"], part(&again, "clips", "Out"), part(&again, "pictures", "T_Man_N")));
    assert!(part(&said, "clips", "Take") != part(&again, "clips", "Take") && part(&said, "pictures", "T_Man_BC") != part(&again, "pictures", "T_Man_BC"));
    // A plain material says nothing special, so that what is in a game already is not touched for it.
    assert!(said["materials"][0].get("special").is_none());
    std::fs::write(dir.path().join("SM_Shoal.glb"), Draw::shoal().glb()).unwrap();
    let shoal = &facts(&dir.path().join("SM_Shoal.glb"), &[]).unwrap()["materials"][0]["special"];
    assert_eq!((&shoal["kind"], &shoal["Beat"], &shoal["Tail"], &shoal["Around"], &shoal["Upright"]), (&json!("Shoal"), &json!(3.9), &json!(0.02), &json!(-0.4), &json!(1.)));
    std::fs::write(dir.path().join("SM_Lamp.glb"), Draw::lamp().glb()).unwrap();
    let lamp = facts(&dir.path().join("SM_Lamp.glb"), &[]).unwrap();
    let ways: Vec<_> = lamp["materials"].as_array().unwrap().iter().map(|m| m["special"]["kind"].as_str().unwrap_or("")).collect();
    assert_eq!((ways, &lamp["materials"][6]["glows"]), (vec!["Sheer", "Glass", "Skin", "Coat", "Cloth", "Leaf", "", "Hair", ""], &json!([6., 1.5, 0.])));
    // A crowd shares one picture, and its points say what colour it is on each of them.
    let dyed: Vec<_> = lamp["materials"].as_array().unwrap().iter().map(|m| m["dyed"] == true).collect();
    assert_eq!(dyed, [false, false, false, false, false, false, false, false, true]);
    // Skin that shares its set with clothes says which fine tile it is; wax is soft all over.
    assert_eq!(lamp["materials"][2]["special"]["SkinTile"], json!(0.));
    let own = json!({"extras": {"relay": {"soft": 0.004, "soft_on": 40, "under": [0.5, 0.3, 0.2]}}, "pbrMetallicRoughness": {}});
    let body = special(&own, || None, || 0.).unwrap();
    assert_eq!((&body["kind"], &body["SkinTile"], &body["scatter_cm"]), (&json!("Skin"), &json!(40.), &json!(0.4)));
    // A beast's coat has a graph of its own, one for its layers and its strips, and a person's hair keeps its own.
    let mut wolf = Draw::lamp();
    let hair = wolf.stuffs.iter().position(|m| m["name"] == "Hair").unwrap();
    wolf.stuffs[hair]["extras"]["relay"]["hair"]["coat"] = json!(true);
    std::fs::write(dir.path().join("SM_Wolf.glb"), wolf.glb()).unwrap();
    let coat = &facts(&dir.path().join("SM_Wolf.glb"), &[]).unwrap()["materials"][7]["special"];
    assert_eq!((&coat["kind"], &coat["Strips"], &coat["Cut"], &lamp["materials"][7]["special"]["kind"]), (&json!("Fur"), &json!(1.), &json!(0.36), &json!("Hair")));
    assert_eq!(coat["Dyed"], Value::Null);
    let own = special(&json!({"extras": {"relay": {"hair": {"coat": true}, "tint": true}}, "alphaMode": "MASK", "alphaCutoff": 0.36, "pbrMetallicRoughness": {}}), || None, || 0.).unwrap();
    assert_eq!((&own["kind"], &own["Strips"], &own["Dyed"]), (&json!("Fur"), &json!(1.), &json!(1.)));
    // Strips by a maker's own numbers have their colours in their pictures: fur as it is meant, each thrown by itself.
    let strips = special(&json!({"extras": {"relay": {"strips": 4096}}, "alphaMode": "MASK", "alphaCutoff": 0.36, "pbrMetallicRoughness": {}}), || None, || 0.).unwrap();
    assert_eq!((&strips["kind"], &strips["Strips"], &strips["Side"], &strips["Dyed"], &strips["Uneven"], &strips["Bright"], &strips["Loose"]), (&json!("Fur"), &json!(1.), &json!(4096.), &json!(1.), &json!(0.), &json!(0.73), &json!(0.95)));
    let pelt = special(&json!({"extras": {"relay": {"fur": {"layers": 12}}}, "alphaMode": "MASK", "alphaCutoff": 0.5, "pbrMetallicRoughness": {}}), || None, || 0.).unwrap();
    assert_eq!((&pelt["kind"], &pelt["Strips"], &pelt["Cut"]), (&json!("Fur"), &json!(0.), &json!(0.5)));
    // How deep a glass is comes from what is made of it: a box of 1 by 0.5 by 2 m lies between a pane and a ball, its
    // tint as deep. One that says no thickness is a sheet, and bends nothing.
    let glass = |more: Value| {
        let mut pane = Draw { slots: vec!["Glass"; Draw::door().slots.len()], ..Draw::lamp() };
        for (key, value) in more.as_object().unwrap() { pane.stuffs[1]["extensions"]["KHR_materials_volume"][key] = value.clone(); }
        std::fs::write(dir.path().join("SM_Pane.glb"), pane.glb()).unwrap();
        let said = facts(&dir.path().join("SM_Pane.glb"), &[]).unwrap();
        said["materials"].as_array().unwrap().iter().find(|m| m["name"] == "Glass").unwrap()["special"].clone()
    };
    let (deep, sheet) = (glass(json!({})), glass(json!({"thicknessFactor": 0.})));
    // Sheets that are not closed hold nothing, however far apart they stand, as the panes of a house do: each is as thick as it says.
    let mut panes = Draw { slots: vec!["Glass"], stuffs: vec![Draw::lamp().stuffs[1].clone()], ..Draw::door() }.glb();
    let count = b"\"count\":36";
    while let Some(at) = panes.windows(count.len()).position(|w| w == count) { panes[at + 8..at + 10].copy_from_slice(b"12") }
    std::fs::write(dir.path().join("SM_Panes.glb"), panes).unwrap();
    let panes = facts(&dir.path().join("SM_Panes.glb"), &[]).unwrap();
    let panes = &panes["materials"][0]["special"];
    assert_eq!((&panes["Thick"], &panes["Round"]), (&json!(1.), &json!(0.)));
    // A wall bent round is no ball; clear window glass is green along its edge and never quite clean, and water is neither.
    let wall = json!({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_volume": {"thicknessFactor": 0.01}}, "pbrMetallicRoughness": {}});
    let wall = special(&wall, || Some((0.25, 0.11)), || 0.).unwrap();
    assert_eq!((&wall["Round"], &wall["Edge"], &wall["Dust"]), (&json!(0.), &json!([0.5, 0.7, 0.62]), &json!(0.02)));
    assert_eq!((&deep["Edge"], &deep["Dust"]), (&json!([1., 1., 1.]), &json!(0.)));
    // An eye's clear front: as deep as it says and no ball, whatever its mesh measures, and no dust on it.
    let front = json!({"name": "CorneaCat", "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_ior": {"ior": 1.336}, "KHR_materials_volume": {"thicknessFactor": 0.0036}}, "pbrMetallicRoughness": {}});
    let front = special(&front, || Some((2.4, 0.95)), || 0.).unwrap();
    assert_eq!((&front["Thick"], &front["Round"], &front["Dust"], &front["IOR"]), (&json!(0.36), &json!(0.), &json!(0.), &json!(1.336)));
    // Rubber that is seen through: a thin sheet that bends nothing, a quarter of it its own colour, and no dust of window glass on it.
    let rubber = json!({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 0.75}}, "extras": {"relay": {}}, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}});
    let rubber = special(&rubber, || None, || 0.).unwrap();
    assert_eq!((&rubber["kind"], &rubber["Transmission"], &rubber["Thick"], &rubber["Dust"], &rubber["Tint"]), (&json!("Glass"), &json!(0.75), &json!(0.), &json!(0.), &json!([1., 1., 1.])));
    let near = |value: &Value, want: f64| assert!((value.as_f64().unwrap() - want).abs() < 0.01 * want.abs().max(1.), "{value} is not {want}");
    near(&deep["Thick"], 68.05);
    near(&deep["Round"], 0.691);
    near(&deep["Tint"][0], 0.55f64.powf(0.6805 / 1.5));
    assert_eq!((&sheet["Thick"], &sheet["Round"], &sheet["Tint"]), (&json!(0.), &json!(0.), &json!([1., 1., 1.])));
    assert_eq!((&lamp["materials"][0]["special"]["Front"], &lamp["materials"][5]["special"]["Front"], &lamp["materials"][4]["special"]["Sheen"]), (&json!(0.6625), &json!(1.), &json!([0.6, 0.4, 0.4])));
    std::fs::write(&file, Draw { half: 0.31, ..Draw::man(&[]) }.glb()).unwrap();
    assert_ne!(facts(&file, &[]).unwrap()["part"], said["part"]);

    std::fs::write(dir.path().join("SM_Door.glb"), Draw::door().glb()).unwrap();
    let door = facts(&dir.path().join("SM_Door.glb"), &[]).unwrap();
    assert_eq!((&door["kind"], &door["hulls"], &door["size_cm"], &door["materials"][0]["bare"]), (&json!("static"), &json!(1), &json!([100., 50., 200.]), &json!(true)));
}

#[test]
fn files_are_sorted_and_what_cannot_come_is_said() {
    let dir = tempfile::tempdir().unwrap();
    let put = |name: &str, bytes: &[u8]| { let path = dir.path().join(name); std::fs::write(&path, bytes).unwrap(); path };
    let door = Draw::door().glb();
    let files = [put("SM_Door.glb", &door), put("SM_Door_LOD1.glb", &door), put("SM_Alone_LOD1.glb", &door), put("T_Oak_N.png", &Draw::man(&[]).png(1))];
    let (models, pictures) = sort(&files).unwrap();
    assert_eq!(models.iter().map(|(file, lods)| (file.file_name().unwrap().to_str().unwrap(), lods.len())).collect::<Vec<_>>(), [("SM_Alone_LOD1.glb", 0), ("SM_Door.glb", 1)]);
    assert_eq!(pictures.len(), 1);
    assert_eq!([0, 2, 3].map(|n| with_sparser(&files[n]).len()), [2, 1, 1]); // one named alone brings its own
    let why = |files: &[PathBuf]| plan(files, "/Game/A", &json!({})).unwrap_err().to_string();
    assert!(why(&[put("a.fbx", b"")]).contains("art_convert"));
    assert!(why(&[put("SM_Half.glb", &door[..door.len() / 2])]).contains("not all there"));
    assert!(why(&[]).contains("nothing to bring"));
    assert!(why(&files[..2]).contains("SM_Door_LOD1.glb holds collision pieces"));
    assert_eq!(["T_A_BC", "T_A_N", "T_A_ORM", "T_A_Rough", "T_Moss", "Moss"].map(role), [Some("color"), Some("normal"), Some("orm"), Some("linear"), None, None]);

    // A folder of a recipe's is read by its manifest, not by what lies in it.
    put("manifest.json", json!({"recipe": "a.star", "assets": [{"asset": "SM_Door", "file": "SM_Door.glb", "lods": [{"file": "SM_Door_LOD1.glb"}]}, {"asset": "SM_B", "file": "SM_B.glb"}], "textures": {"T_Oak": {"files": ["T_Oak_N.png"], "material": "T_Oak"}}}).to_string().as_bytes());
    assert_eq!(written(dir.path(), &[], false).unwrap().len(), 4);
    assert_eq!(written(dir.path(), &["SM_Door".into()], false).unwrap().len(), 2);

    // Heights and masks lie among the pictures of a folder and are no textures; what they hold is said, to hold the game's against.
    let steps_at = dir.path().join("steps");
    steps(&steps_at);
    let own = steps_at.join("fields");
    let land = plan(&[own.join("SM_Field.glb"), own.join("Field_Height.png"), own.join("Field_Rock.png")], "/Game/A", &json!({})).unwrap();
    assert_eq!((land["pictures"].as_array().unwrap().len(), &land["lands"][0]["points"], &land["lands"][0]["name"], &land["landscape"]), (0, &json!(64), &json!("Field"), &Value::Null));
    let raw: Vec<u8> = (0..64u32).flat_map(|y| (0..64u32).flat_map(move |x| ((x * 700 + y * 150 + if x > 40 { 9000 } else { 0 }) as u16).to_le_bytes())).collect();
    assert!(plan(&[own.join("Field_Height.png")], "/Game/A", &json!({})).unwrap()["models"].as_array().is_some_and(Vec::is_empty));
    assert_eq!(land["lands"][0]["raw"], md5::Md5::new_with_prefix(raw).finalize().iter().map(|byte| format!("{byte:02x}")).collect::<String>());
    // Nor are an effect's: those that are of all effects do not bring the others.
    let own = dir.path().join("glows");
    std::fs::create_dir(&own).unwrap();
    for name in ["Flow", "Wisps", "Skin"] { std::fs::write(own.join(format!("T_FX_{name}.png")), Draw::man(&[]).png(1)).unwrap(); }
    let made = |name: &str, kind: &str, of: &[&str]| json!({"effect": name, "kind": kind, "size_m": 0.24, "pictures": of.iter().map(|one| (one.to_string(), json!(format!("T_FX_{one}.png")))).collect::<serde_json::Map<_, _>>()});
    std::fs::write(own.join("manifest.json"), json!({"effects": [made("Orb", "orb", &["Skin", "Wisps", "Flow"]), made("Flame", "aura", &["Wisps", "Flow"])]}).to_string()).unwrap();
    let all = written(&own, &[], false).unwrap();
    assert_eq!(all.len(), 3);
    let two = plan(&all, "/Game/A", &json!({})).unwrap();
    assert_eq!((two["pictures"].as_array().unwrap().len(), two["effects"].as_array().unwrap().len()), (0, 2));
    let one = plan(&written(&own, &["Orb".into()], false).unwrap(), "/Game/A", &json!({"assets": ["Orb"]})).unwrap();
    assert_eq!((one["effects"].as_array().unwrap().len(), &one["effects"][0]["effect"], &one["effects"][0]["pictures"]["Skin"]), (1, &json!("Orb"), &json!(own.join("T_FX_Skin.png"))));
    // One that has no picture at all comes when it is asked for, or all are, and not with a picture that lies beside it.
    std::fs::write(own.join("manifest.json"), json!({"effects": [made("Orb", "orb", &["Skin"]), made("Snow", "snow", &[])]}).to_string()).unwrap();
    let names = |files: &[PathBuf], args: Value| plan(files, "/Game/A", &args).unwrap()["effects"].as_array().unwrap().iter().map(|one| one["effect"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    assert_eq!(names(&written(&own, &[], false).unwrap(), json!({})), ["Orb", "Snow"]);
    assert_eq!(names(&written(&own, &["Snow".into()], false).unwrap(), json!({"assets": ["Snow"]})), ["Snow"]);
    assert_eq!(names(&[own.join("T_FX_Skin.png")], json!({})), ["Orb"]);
    // A figure's ragdoll comes from the manifest beside its file, and a file alone has none.
    let doll = steps_at.join("dolls/SK_Doll.glb");
    assert_eq!(facts(&doll, &[]).unwrap()["ragdoll"]["constraints"][1]["on"], "spine_01");
    std::fs::remove_file(steps_at.join("dolls/manifest.json")).unwrap();
    assert!(facts(&doll, &[]).unwrap()["ragdoll"].is_null());
}

/// Clips, pictures and the rest, imported again into a stand-in for the editor that finds the parts of a
/// file as Interchange does: by place or by name.
#[test]
fn a_file_comes_in_whole_and_again_without_losing_what_holds_it() {
    let dir = tempfile::tempdir().unwrap();
    steps(dir.path());
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_art.py");
    let Ok(output) = Command::new("python3").arg("-B").arg(&runner).arg(dir.path()).output() else { eprintln!("python3 not found; skipping"); return };
    assert!(output.status.success(), "{}{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
    // The HLSL those materials were given is HLSL.
    let output = Command::new("python3").arg("-B").arg(runner.with_file_name("hlsl.py")).arg(dir.path().join("hlsl")).output().unwrap();
    assert!(output.status.success(), "{}{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
}

/// What is worn on a body of the game, against a stand-in for the editor's GeometryScript.
#[test]
fn an_outfit_goes_on_its_wearer_and_hides_what_it_covers() {
    let dir = tempfile::tempdir().unwrap();
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_worn.py");
    let done = std::process::Command::new("python3").arg("-B").arg(runner).arg(dir.path()).output().unwrap();
    assert!(done.status.success(), "{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
    // The picture of what is hidden goes with its file, named or not, and is no texture.
    let (file, hides) = (dir.path().join("SK_Coat.glb"), dir.path().join("SK_Coat_Hides.png"));
    std::fs::write(&file, Draw::man(&[]).glb()).unwrap();
    assert_eq!(facts(&file, &[]).unwrap()["hides"], json!(hides));
    let (models, pictures) = sort(&[file.clone(), hides.clone()]).unwrap();
    assert!(models.len() == 1 && pictures.is_empty());
    std::fs::remove_file(&hides).unwrap();
    assert!(facts(&file, &[]).unwrap()["hides"].is_null());
}

/// What swings, against a stand-in for the editor's Dataflow graphs, and what of it is read beside the file.
#[test]
fn what_is_loose_swings_by_the_coarse_mesh_beside_its_file() {
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_swing.py");
    let done = std::process::Command::new("python3").arg("-B").arg(runner).output().unwrap();
    assert!(done.status.success(), "{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
    let dir = tempfile::tempdir().unwrap();
    let [file, coarse, list] = ["SK_Coat.glb", "SK_Coat_Swing.glb", "SK_Coat_Swing.json"].map(|name| dir.path().join(name));
    std::fs::write(&file, Draw::man(&[]).glb()).unwrap();
    assert!(facts(&file, &[]).unwrap()["swing"].is_null());
    std::fs::write(&list, json!({"file": "SK_Coat_Swing.glb", "pieces": []}).to_string()).unwrap();
    assert!(format!("{:#}", facts(&file, &[]).unwrap_err()).contains("export it again"), "the list without its mesh");
    std::fs::write(&coarse, Draw::man(&[]).glb()).unwrap();
    let said = facts(&file, &[]).unwrap()["swing"].clone();
    assert_eq!(said["file"], json!(coarse));
    // How stiff it is stands in the list alone.
    std::fs::write(&list, json!({"file": "SK_Coat_Swing.glb", "pieces": [], "most_cm": 9}).to_string()).unwrap();
    assert_ne!(facts(&file, &[]).unwrap()["swing"]["md5"], said["md5"]);
    let (models, pictures) = sort(&[coarse.clone(), file.clone(), list]).unwrap();
    assert!(models.len() == 1 && models[0].0 == file && pictures.is_empty());
    assert_eq!(sort(&[coarse]).unwrap().0.len(), 1, "without its figure it is a model like any other");
}

/// Hair by the strand, against a stand-in for the editor's Groom.
#[test]
fn hair_comes_by_the_strand_and_its_strips_only_from_afar() {
    let dir = tempfile::tempdir().unwrap();
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_groom.py");
    let done = std::process::Command::new("python3").arg("-B").arg(runner).arg(dir.path()).output().unwrap();
    assert!(done.status.success(), "{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
    // What it is told comes from the manifest beside the figure, and half a file is no hair.
    let (file, hair) = (dir.path().join("SK_Ada.glb"), dir.path().join("SK_Ada_Groom.abc"));
    std::fs::write(&file, Draw::man(&[]).glb()).unwrap();
    assert!(facts(&file, &[]).unwrap()["strands"].is_null(), "no manifest, no strands");
    std::fs::write(dir.path().join("manifest.json"), json!({"figures": [{"figure": "SK_Ada", "file": "SK_Ada.glb", "strands": {"file": "SK_Ada_Groom.abc", "strands": 3, "groups": [{}]}}]}).to_string()).unwrap();
    assert!(format!("{:#}", facts(&file, &[]).unwrap_err()).contains("export it again"));
    std::fs::write(&hair, b"Ogawa\x00\x00\x01").unwrap();
    assert!(format!("{:#}", facts(&file, &[]).unwrap_err()).contains("not written to its end"));
    std::fs::write(&hair, b"Ogawa\xff\x00\x01").unwrap();
    let said = facts(&file, &[]).unwrap();
    assert!(said["strands"]["md5"].as_str().unwrap().len() == 32 && said["strands"]["file"] == json!(hair) && said["strands"]["strands"] == 3, "{said}");
    // Of a file that a maker's own code wrote a list beside it says it, and both may be named with it.
    std::fs::remove_file(dir.path().join("manifest.json")).unwrap();
    let list = dir.path().join("SK_Ada_Groom.json");
    std::fs::write(&list, json!({"file": "SK_Ada_Groom.abc", "strands": 5, "strips": ["Fur"], "groups": [{}]}).to_string()).unwrap();
    let said = facts(&file, &[]).unwrap();
    assert!(said["strands"]["strands"] == 5 && said["strands"]["strips"] == json!(["Fur"]) && said["strands"]["file"] == json!(hair), "{said}");
    assert_eq!(sort(&[file.clone(), hair, list]).unwrap().0.len(), 1);
}

/// The strips of a still thing's hair are a mesh of their own in its file and one asset with it in the game; any other second mesh asks for a file.
#[test]
fn the_strips_of_hair_are_a_second_mesh_of_one_asset() {
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("SM_Pup.glb");
    let whole = Draw::door().glb();
    let long = u32::from_le_bytes(whole[12..16].try_into().unwrap()) as usize;
    let two = |extras: Value| {
        let mut doc: Value = serde_json::from_slice(&whole[20..20 + long]).unwrap();
        let mut mesh = doc["meshes"][0].clone();
        mesh["name"] = json!("SM_Pup_Strips");
        doc["meshes"].as_array_mut().unwrap().push(mesh);
        let (mesh, node) = (doc["meshes"].as_array().unwrap().len() - 1, doc["nodes"].as_array().unwrap().len());
        doc["nodes"].as_array_mut().unwrap().push(json!({"name": "SM_Pup_Strips", "mesh": mesh, "extras": extras}));
        doc["scenes"][0]["nodes"].as_array_mut().unwrap().push(json!(node));
        let mut text = doc.to_string().into_bytes();
        while !text.len().is_multiple_of(4) { text.push(b' ') }
        let rest = &whole[20 + long..];
        let mut out = whole[..8].to_vec();
        out.extend(((20 + text.len() + rest.len()) as u32).to_le_bytes());
        out.extend((text.len() as u32).to_le_bytes());
        out.extend(&whole[16..20]);
        out.extend(&text);
        out.extend(rest);
        std::fs::write(&file, out).unwrap();
        facts(&file, &[])
    };
    assert!(format!("{:#}", two(json!({})).unwrap_err()).contains("give each a file of its own, or where they are parts of one thing that move, a bone each"));
    let said = two(json!({"relay": {"strips": true}})).unwrap();
    assert!(said["one"] == true && said["kind"] == "static", "{said}");
}

/// What stands for others far away: its own materials, and the last LOD of what it stands for.
#[test]
fn what_stands_far_away_turns_to_the_eye_and_is_the_last_lod() {
    let dir = tempfile::tempdir().unwrap();
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_far.py");
    for (tool, on) in [(runner.clone(), dir.path().to_path_buf()), (runner.with_file_name("hlsl.py"), dir.path().join("hlsl"))] {
        let done = std::process::Command::new("python3").arg("-B").arg(tool).arg(on).output().unwrap();
        assert!(done.status.success(), "{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
    }
    // What its material is told is in the manifest beside it, and what a picture stands for does without Nanite.
    let one = |name: &'static str| json!({"name": name, "pbrMetallicRoughness": {"baseColorFactor": [1., 1., 1., 1.]}, "alphaMode": "MASK", "doubleSided": true});
    for (file, stuff) in [("SM_Oak", "Bark"), ("SM_Oak_Far", "M_Oak_Far"), ("SM_Man_Far", "M_Man_Far"), ("SM_Street_Far", "M_Street_Far")] {
        std::fs::write(dir.path().join(format!("{file}.glb")), Draw { stuffs: vec![one(stuff)], slots: vec![stuff], ..Draw::door() }.glb()).unwrap();
    }
    let sheet = json!({"mid": [-0.1, 0.03, 4.51], "reach": 6.8654, "views": 12, "wide": 12, "cell": [0.08203125, 0.08203125]});
    let with = |more: Value| { let mut out = sheet.clone(); for (key, value) in more.as_object().unwrap() { out[key] = value.clone(); } out };
    let saves = json!({"tris": [95416, 2], "draws": [2, 1], "outline": 0.97, "color": 0.93});
    std::fs::write(dir.path().join("manifest.json"), json!({"recipe": "far.star", "textures": {}, "assets": [{"asset": "SM_Oak", "file": "SM_Oak.glb"},
        {"asset": "SM_Oak_Far", "file": "SM_Oak_Far.glb", "far": with(json!({"is": "impostor", "of": ["SM_Oak"], "material": "M_Oak_Far", "metres": 76.4, "through": 0.34, "all": false, "saves": saves}))},
        {"asset": "SM_Man_Far", "file": "SM_Man_Far.glb", "far": with(json!({"is": "turning", "of": ["SK_Man"], "material": "M_Man_Far", "metres": 32.2, "views": 16, "wide": 18, "cell": [0.05, 0.09], "high": 0.97, "tilt": 8., "frames": 12, "seconds": 1.03333, "saves": saves}))},
        {"asset": "SM_Street_Far", "file": "SM_Street_Far.glb", "far": {"is": "whole", "of": [{"asset": "SM_Oak", "at": [0, 0, 0]}], "material": "M_Street_Far", "metres": 77.2, "glow": 3., "saves": saves}}]}).to_string()).unwrap();
    let told = plan(&written(dir.path(), &[], false).unwrap(), "/Game/A", &json!({})).unwrap();
    let models = told["models"].as_array().unwrap();
    let of = |name: &str| models.iter().find(|one| one["name"] == name).unwrap();
    let (oak, tree, man, street) = (of("SM_Oak"), of("SM_Oak_Far"), of("SM_Man_Far"), of("SM_Street_Far"));
    assert!(oak["far"].is_null() && oak["stood_for"] == true && oak["materials"][0]["special"].is_null() && street["stood_for"].is_null());
    let (tree, man) = (&tree["materials"][0]["special"], &man["materials"][0]["special"]);
    assert_eq!((&tree["kind"], &tree["Reach"], &tree["Cell"], &tree["AllRound"], &tree["Through"], &tree["Shine"], &tree["Mid"]), (&json!("Far"), &json!(6.8654), &json!(0.082031), &json!(0.), &json!(0.34), &json!(0.109), &json!([-0.1, 0.03, 4.51])));
    assert_eq!((&man["kind"], &man["Views"], &man["Frames"], &man["Wide"], &man["CellHigh"], &man["Seconds"], &man["Tilt"], &man["Shine"]), (&json!("Turn"), &json!(16.), &json!(12.), &json!(18.), &json!(0.09), &json!(1.03333), &json!(0.139626), &json!(0.5)));
    // Many things as one mesh wear a material like any other, with the dark and the light of their picture.
    let whole = &street["materials"][0];
    assert_eq!((&whole["special"], &whole["dark"], &whole["glows"], &street["far"]["metres"]), (&Value::Null, &json!(true), &json!([3., 3., 3.]), &json!(77.2)));
}

/// Effects made with the editor's Niagara tools, against a stand-in that answers as those do.
#[test]
fn effects_become_systems_and_what_was_changed_stays() {
    let dir = tempfile::tempdir().unwrap();
    let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/run_fx.py");
    let done = std::process::Command::new("python3").arg("-B").arg(runner).arg(dir.path()).output().unwrap();
    assert!(done.status.success(), "{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
}

/// The same in a real editor, in a project of its own (`unreal_py/tests/real_import.py`):
/// `RELAY_UE_ENGINE=/path/to/UE_5.9.0 cargo test -p relay-cli --bin relay what_a_real_editor -- --ignored --nocapture`
/// It draws without a window and takes a turn on the machine like any editor: start it with
/// `relay turn --memory 6 --gpu 3 --expect 15m -- …`. `RELAY_UE_SCRATCH` keeps the project.
#[test]
#[ignore]
fn what_a_real_editor_makes_of_it() {
    let engine = PathBuf::from(std::env::var("RELAY_UE_ENGINE").expect("RELAY_UE_ENGINE names the engine's folder"));
    let own = tempfile::Builder::new().prefix("art-import").tempdir_in(Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target")).unwrap();
    let root = std::env::var_os("RELAY_UE_SCRATCH").map_or_else(|| own.path().to_path_buf(), PathBuf::from).canonicalize().unwrap();
    assert!(!root.join("Content").exists(), "{} holds a project already; this writes over what it finds", root.display());
    let uproject = root.join("ArtImport.uproject");
    let plugins = ["PythonScriptPlugin", "EditorScriptingUtilities", "SequencerScripting", "Interchange", "InterchangeEditor", "GeometryScripting"].map(|name| json!({"Name": name, "Enabled": true}));
    std::fs::write(&uproject, json!({"FileVersion": 3, "Plugins": plugins}).to_string()).unwrap();
    std::fs::create_dir_all(root.join("Content")).unwrap();
    let steps_at = root.join("Steps");
    steps(&steps_at);
    // `RELAY_ART_ONLY=skins`: the models of one folder alone, a minute or two.
    if std::env::var_os("RELAY_ART_ONLY").is_none() && !real_steps(&steps_at) { eprintln!("no relay-art on the PATH: figures and land of its own are not tried"); }
    let python = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py");
    let mut command = Command::new(crate::unreal_process::editor_binary(&engine));
    command.arg(&uproject).arg(format!("-ExecutePythonScript={}", python.join("tests/real_import.py").display())).args(["-Unattended", "-NoSplash", "-NoSound", "-stdout"]).args(crate::unreal_process::NO_REPORTS);
    command.args(["-UseFixedTimeStep", "-FPS=60"]); // a fall is the same fall on a busy machine
    crate::unreal_process::no_window(&mut command);
    command.env("RELAY_ART_STEPS", &steps_at).env("RELAY_ART_PY", &python);
    let ended = relay_core::proc::output_of_tree(&mut command, Duration::from_secs(3600)).unwrap();
    let said = std::fs::read_to_string(steps_at.join("result.json")).unwrap_or_else(|_| panic!("the editor wrote nothing (ended: {}); see {}/Saved/Logs", ended.is_some(), root.display()));
    println!("{said}");
    let said: Value = serde_json::from_str(&said).unwrap();
    assert!(said["done"] == true && said["failed"].as_array().is_some_and(Vec::is_empty), "{:#}", said["failed"]);
}

/// An export of a figure's with a coat, in a real editor and drawn there without a window: `RELAY_UE_ART` is its folder, `RELAY_UE_CAMS` a file with
/// cameras as relay-art has them, and `RELAY_UE_SCRATCH` an empty folder that keeps the project, the pictures and `Steps/result.json`:
/// `RELAY_UE_ENGINE=/path/to/UE_5.9.0 cargo test -p relay-cli --bin relay what_a_real_editor_shows_of_a_coat -- --ignored --nocapture`
#[test]
#[ignore]
fn what_a_real_editor_shows_of_a_coat() {
    let told = |name: &str| PathBuf::from(std::env::var(name).unwrap_or_else(|_| panic!("{name} is not said"))).canonicalize().unwrap();
    let (engine, art, cams, root) = (told("RELAY_UE_ENGINE"), told("RELAY_UE_ART"), told("RELAY_UE_CAMS"), told("RELAY_UE_SCRATCH"));
    assert!(!root.join("Content").exists(), "{} holds a project already; this writes over what it finds", root.display());
    let uproject = root.join("ArtCoat.uproject");
    let plugins = ["PythonScriptPlugin", "EditorScriptingUtilities", "SequencerScripting", "Interchange", "InterchangeEditor", "GeometryScripting", "HairStrands", "AlembicHairImporter"].map(|name| json!({"Name": name, "Enabled": true}));
    std::fs::write(&uproject, json!({"FileVersion": 3, "Plugins": plugins}).to_string()).unwrap();
    let steps_at = root.join("Steps");
    for made in [&root.join("Content"), &root.join("Config"), &steps_at] { std::fs::create_dir_all(made).unwrap(); }
    // Hair by the strand is bound to skin the graphics card has at hand.
    std::fs::write(root.join("Config/DefaultEngine.ini"), "[/Script/Engine.RendererSettings]\nr.GPUSkin.Support16BitBoneIndex=True\nr.SkinCache.CompileShaders=True\nr.GPUSkin.UnlimitedBoneInfluences=True\n").unwrap();
    let mut plan = plan(&written(&art, &[], false).unwrap(), "/Game/Coat", &json!({})).unwrap();
    parted(&mut plan, &root.join("Parted")).unwrap();
    std::fs::write(steps_at.join("plan.json"), plan.to_string()).unwrap();
    let python = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py");
    let mut command = Command::new(crate::unreal_process::editor_binary(&engine));
    command.arg(&uproject).arg(format!("-ExecutePythonScript={}", python.join("tests/real_coat.py").display())).args(["-Unattended", "-NoSplash", "-NoSound", "-stdout"]).args(crate::unreal_process::NO_REPORTS);
    crate::unreal_process::no_window(&mut command);
    command.env("RELAY_ART_STEPS", &steps_at).env("RELAY_ART_PY", &python).env("RELAY_ART_CAMS", &cams);
    let ended = relay_core::proc::output_of_tree(&mut command, Duration::from_secs(3000)).unwrap();
    let said = std::fs::read_to_string(steps_at.join("result.json")).unwrap_or_else(|_| panic!("the editor wrote nothing (ended: {}); see {}/Saved/Logs", ended.is_some(), root.display()));
    println!("{said}");
    let said: Value = serde_json::from_str(&said).unwrap();
    assert!(said["done"] == true && said["failed"].is_null() && said["import"]["ok"] == true, "{said:#}");
}

/// A clear skin before a painted ball is an eye, whatever it is called, and what it is like is measured; any other glass stays glass.
#[test]
fn an_eye_is_known_by_its_shape_and_other_glass_stays_glass() {
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("SM_Seen.glb");
    let said = |pieces: &[Piece], stuffs: Value| -> Vec<Value> {
        std::fs::write(&file, of_pieces("SM_Seen", pieces, &stuffs)).unwrap();
        facts(&file, &[]).unwrap()["materials"].as_array().unwrap().iter().map(|m| m["special"].clone()).collect()
    };
    let near = |value: &Value, want: [f64; 4], off: f64| for (k, want) in want.iter().enumerate() { assert!((value[k].as_f64().unwrap() - want).abs() < off, "{value} is not {want}") };
    let both = || json!([plain_stuff("Marble_02"), clear_stuff("Marble_01")]);
    let eyes = said(&two_eyes(0.032), both());
    assert_eq!((&eyes[0]["kind"], &eyes[1]["kind"], &eyes[0]["IOR"]), (&json!("Eye"), &json!("Cornea"), &json!(1.376)));
    // In cm and the engine's axes: across, ahead, up.
    let (left, right) = if eyes[0]["Ball1"][0].as_f64() < Some(0.) { ("1", "2") } else { ("2", "1") };
    for (side, x) in [(left, -3.2), (right, 3.2)] {
        near(&eyes[0][format!("Ball{side}")], [x, 0., 100., 1.21], 0.02);
        near(&eyes[0][format!("Dome{side}")], [x, 0.56, 100., 0.78], 0.02);
        near(&eyes[0][format!("Ahead{side}")], [0., 1., 0., 0.875], 0.06);
    }
    assert!((0.4..1.5).contains(&eyes[1]["Backed"].as_f64().unwrap()) && (eyes[0]["Specular"].as_f64().unwrap() - 0.313).abs() < 0.001, "{eyes:?}");
    // One eye alone, turned to nowhere special; and a clear cap that lies before the iris alone, over a white and an iris of their own.
    let one: Vec<_> = two_eyes(0.).into_iter().take(2).collect();
    assert_eq!(said(&one, both())[0]["kind"], "Eye");
    let caps: Vec<_> = [-0.032, 0.032].into_iter().flat_map(|x| [(turned(&part_of_ball(0.012, 0., 28.9, 180.), x), 0), (turned(&[(0., 0.0095), (0.0058, 0.0105)], x), 1), (turned(&part_of_ball(0.0078, 0.0056, 0., 50.), x), 2)]).collect();
    // A sunk iris whose sharp rim stands out of the clear ball by a twentieth, under the lid; by a fifth it is no eye.
    let sunk = |rim: f64| -> Vec<Piece> {
        let iris: Vec<_> = [(0., 0.0055), (0.005, 0.0058), (rim * 0.0101, rim * 0.0065)].into_iter().chain(part_of_ball(0.0118, 0., 60., 110.)).collect();
        [-0.032, 0.032].into_iter().flat_map(|x| [(turned(&iris, x), 0), (turned(&part_of_ball(0.012, 0., 0., 80.), x), 1)]).collect()
    };
    assert_eq!(said(&sunk(1.05), both()).iter().map(|of| of["kind"].clone()).collect::<Vec<_>>(), ["Eye", "Cornea"]);
    assert_eq!(said(&sunk(1.2), both())[1]["kind"], "Glass");
    let apart = said(&caps, json!([plain_stuff("White"), plain_stuff("Iris"), clear_stuff("Glass")]));
    assert_eq!(apart.iter().map(|of| of["kind"].as_str().unwrap()).collect::<Vec<_>>(), ["Eye", "Eye", "Cornea"]);
    near(&apart[1]["Dome1"], [apart[1]["Dome1"][0].as_f64().unwrap(), 0.56, 100., 0.78], 0.01);
    assert!(apart[1]["Covers"].as_f64() > Some(0.6));
    // Goggles before two eyes, a globe with a hut in it, a watch glass on its watch, a bottle, tinted glass over a ball, and a ball with a body of the same material.
    let goggles: Vec<_> = [-0.035, 0.035].into_iter().flat_map(|x| [(turned(&part_of_ball(0.012, -0.03, 0., 180.), x), 0), (turned(&part_of_ball(0.06, -0.04, 0., 24.), x), 1)]).collect();
    let globe = [(turned(&[(0., 0.02), (0.012, 0.), (0.01, -0.02), (0., -0.03)], 0.), 0), (turned(&part_of_ball(0.04, 0., 0., 150.), 0.), 1)];
    let watch = [(turned(&[(0., 0.), (0.018, 0.), (0.02, -0.002), (0.02, -0.01), (0., -0.01)], 0.), 0), (turned(&part_of_ball(0.05, -0.048, 0., 22.), 0.), 1)];
    let bottle = [(turned(&[(0., 0.), (0.01, 0.), (0.01, -0.03), (0., -0.03)], 0.), 0), (turned(&[(0.011, 0.01), (0.013, -0.03), (0.034, -0.06), (0.034, -0.2), (0., -0.2)], 0.), 1)];
    let mut body = two_eyes(0.032);
    body.push((turned(&[(0., -0.1), (0.1, -0.2), (0., -0.3)], 0.), 0));
    for (what, pieces) in [("goggles", &goggles[..]), ("a globe", &globe), ("a watch", &watch), ("a bottle", &bottle), ("a body", &body)] {
        let of = said(pieces, both());
        assert_eq!((&of[0], &of[1]["kind"]), (&Value::Null, &json!("Glass")), "{what}");
    }
    let mut green = both();
    green[1]["extensions"]["KHR_materials_volume"] = json!({"thicknessFactor": 0.02, "attenuationDistance": 0.005, "attenuationColor": [0.1, 0.9, 0.2]});
    assert_eq!(said(&two_eyes(0.032), green)[1]["kind"], "Glass");
}

#[test]
fn a_socket_stands_as_its_file_has_it() {
    let turned = [0.5, 0.1, 0.7, 0.5];
    let nodes = vec![json!({"name": "SM_X", "mesh": 0, "children": [1, 2]}), json!({"name": "SOCKET_A"}), json!({"name": "SOCKET_B", "rotation": turned, "scale": [1.0, 2.0, 3.0]}),
        json!({"name": "Leaning", "rotation": turned, "children": [4]}), json!({"name": "SOCKET_C"}), json!({"name": "SOCKET_D"})];
    assert_eq!(socket_stands(&nodes, 1), Some(json!({"turn": [-0.0, -0.0, -0.0, 1.0], "scale": [1.0, 1.0, 1.0]})));
    assert_eq!(socket_stands(&nodes, 2), Some(json!({"turn": [-0.5, -0.7, -0.1, 0.5], "scale": [1.0, 3.0, 2.0]})));
    assert_eq!(socket_stands(&nodes, 4), None, "below what is itself turned the engine's own word stays");
    assert!(socket_stands(&nodes, 5).is_some(), "one that hangs on nothing");
}

/// Cards of light are drawn unlit and by their own opacity; the same seen through with no light of its own, or a cloth that glows, stays a film.
#[test]
fn light_that_stands_in_the_air_is_no_film() {
    let kind = |material: Value| special(&material, || None, || 0.).unwrap()["kind"].clone();
    let flame = json!({"name": "Flame", "alphaMode": "BLEND", "emissiveFactor": [1, 1, 1], "pbrMetallicRoughness": {}});
    assert_eq!(kind(flame.clone()), "Glow");
    let (mut dark, mut cloth) = (flame.clone(), flame);
    dark["emissiveFactor"] = json!([0, 0, 0]);
    cloth["extensions"] = json!({"KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": 0.4}});
    assert_eq!((kind(dark), kind(cloth)), (json!("Sheer"), json!("Sheer")));
}

/// A coat of so many strips, each of four triangles in a list of its own, and a skin under it.
fn coat(strips: usize) -> Vec<u8> {
    let corners: Vec<u8> = (0..strips * 6).flat_map(|n| [(n / 6) as f32 * 0.01, (n % 6 / 2) as f32 * 0.02, (n % 2) as f32 * 0.005]).flat_map(f32::to_le_bytes).collect();
    let order: Vec<u8> = (0..strips as u32).flat_map(|n| [0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4].map(|k| n * 6 + k)).flat_map(u32::to_le_bytes).collect();
    let doc = json!({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "SM_Coat", "mesh": 0}],
        "meshes": [{"name": "SM_Coat", "primitives": [{"attributes": {"POSITION": 0}, "indices": 2, "material": 0}, {"attributes": {"POSITION": 0}, "indices": 1, "material": 1}]}],
        "materials": [{"name": "Skin"}, {"name": "Fur", "alphaMode": "MASK", "extras": {"relay": {"strips": 2048}}}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": strips * 6, "type": "VEC3", "min": [0, 0, 0], "max": [strips, 1, 1]}, {"bufferView": 1, "componentType": 5125, "count": strips * 12, "type": "SCALAR"}, {"bufferView": 1, "componentType": 5125, "count": 3, "type": "SCALAR"}],
        "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": corners.len()}, {"buffer": 0, "byteOffset": corners.len(), "byteLength": order.len()}], "buffers": [{"byteLength": corners.len() + order.len()}]});
    Glb { doc, bytes: [corners, order].concat() }.whole()
}

/// A third of a great coat's strips throws its shadow, each strip whole, and what the maker wrote stays as it was.
#[test]
fn a_third_of_a_coats_strips_throws_its_shadow() {
    let dir = tempfile::tempdir().unwrap();
    let (file, lod, few) = (dir.path().join("SM_Coat.glb"), dir.path().join("SM_Coat_LOD1.glb"), dir.path().join("SM_Few.glb"));
    for (at, strips) in [(&file, 12_000), (&lod, 900), (&few, 900)] { std::fs::write(at, coat(strips)).unwrap(); }
    let mut plan = plan(&[file.clone(), lod.clone(), few], "/Game/Coat", &json!({})).unwrap();
    let of = |plan: &Value, name: &str| plan["models"].as_array().unwrap().iter().find(|one| one["name"] == name).unwrap().clone();
    let few = of(&plan, "SM_Few");
    assert_eq!((&few["unthrown"], &few["materials"][1]["special"]["Through"], &few["materials"][1]["special"]["Bright"]), (&json!({}), &Value::Null, &json!(0.73)));
    let said = of(&plan, "SM_Coat");
    assert_eq!((&said["unthrown"], &said["slots"], said["materials"].as_array().unwrap().len()), (&json!({"Fur_NoShadow": "Fur"}), &json!(["Skin", "Fur", "Fur_NoShadow"]), 2));
    assert_eq!(said["triangles"], json!(48_001));
    // Light comes through a deep coat in its own colour, and a part of its shine has that too.
    let fur = &said["materials"][1]["special"];
    assert_eq!((&fur["Through"], &fur["Inner"], &fur["Casts"], &fur["Bright"]), (&json!(0.25), &json!(0.1), &json!(1.), &json!(0.69)));
    parted(&mut plan, &dir.path().join("between")).unwrap();
    assert!(of(&plan, "SM_Few")["reads"].is_null());
    let said = of(&plan, "SM_Coat");
    assert_eq!(said["file"], json!(file));
    assert_eq!(std::fs::read(&file).unwrap(), coat(12_000));
    for (read, strips) in [(&said["reads"], 12_000), (&said["lods"][0], 900)] {
        let glb = Glb::read(&std::fs::read(read.as_str().unwrap()).unwrap()).unwrap();
        let worn = |at: usize| glb.of(at, &[[[1., 0., 0., 0.], [0., 1., 0., 0.], [0., 0., 1., 0.], [0., 0., 0., 1.]]]).unwrap().1;
        let (throws, rest) = (worn(1), worn(2));
        assert_eq!((throws.len() + rest.len(), glb.list("materials")[2]["name"].as_str()), (strips * 12, Some("Fur_NoShadow")));
        let share = throws.len() as f64 / (strips * 12) as f64;
        assert!((share - 1. / 3.).abs() < 0.04, "{share}");
        let own = |faces: &[usize]| faces.iter().map(|n| n / 6).collect::<HashSet<_>>();
        assert!(own(&throws).is_disjoint(&own(&rest)), "a strip is in both");
    }
}
