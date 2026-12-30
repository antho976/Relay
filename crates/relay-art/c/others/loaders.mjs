// node loaders.mjs read <folder of .glb> <three|babylon>    every .glb in it read by that library's own loader, in Node, with no browser: what it says, and what it has of
//                                                            size, triangles, materials with their pictures, bones and clips, held against the file's own numbers
// node loaders.mjs write <folder>                            blender.glb of that folder as three.js' own exporters write it (.glb, .gltf, .obj, .ply, .stl)
// NODE_PATH=<node_modules> with three, @babylonjs/core and @babylonjs/loaders. Pictures are taken as they are, not looked at: no light and no shader is run here. For that
// there is web.mjs, which wants a browser. Ends 1 where something is not as the file has it.
import fs from 'node:fs'; import path from 'node:path'; import { pathToFileURL } from 'node:url';
const [, , what, top, lib] = process.argv, from = (p) => import(pathToFileURL(path.resolve(process.env.NODE_PATH || 'node_modules', p)).href);
const said = []; for (const k of ['warn', 'error']) console[k] = (...a) => said.push(a.map(String).join(' '));

/// Enough of a browser for a loader: a picture is its size.
const sides = (b) => { b = Buffer.from(b); if (b.length < 24) return [0, 0]; return b.readUInt32BE(12) === 0x49484452 ? [b.readUInt32BE(16), b.readUInt32BE(20)] : b.toString('latin1', 1, 7) === 'KTX 20' ? [b.readUInt32LE(20), b.readUInt32LE(24)] : [0, 0]; };
globalThis.self ??= globalThis; globalThis.ProgressEvent ??= class { constructor(t, o) { Object.assign(this, { type: t }, o); } };
globalThis.ImageBitmap ??= class { close() {} };
globalThis.createImageBitmap = async (b) => { const raw = await b.arrayBuffer(), [width, height] = sides(raw); if (!width) throw new Error('a picture that is none'); return Object.assign(new ImageBitmap(), { width, height, bytes: b, raw }); };
globalThis.requestAnimationFrame ??= setImmediate;
globalThis.FileReader ??= class { async readAsArrayBuffer(b) { this.result = await b.arrayBuffer(); this.onloadend?.(); } async readAsDataURL(b) { this.result = `data:${b.type};base64,` + Buffer.from(await b.arrayBuffer()).toString('base64'); this.onloadend?.(); } };

/// The file by its own numbers: its size as it stands (a bent one's as its points lie), triangles, and what each material wears.
function numbers(b) {
  const n = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + n)), lo = [1e30, 1e30, 1e30], hi = [-1e30, -1e30, -1e30]; let tris = 0;
  const mul = (a, c) => Array.from({ length: 16 }, (_, i) => [0, 1, 2, 3].reduce((s, k) => s + a[k * 4 + i % 4] * c[(i >> 2) * 4 + k], 0));
  const local = (x) => { if (x.matrix) return x.matrix; const [a, c, d, w] = x.rotation || [0, 0, 0, 1], [p, q, r] = x.scale || [1, 1, 1], t = x.translation || [0, 0, 0];
    return [(1 - 2 * (c * c + d * d)) * p, 2 * (a * c + d * w) * p, 2 * (a * d - c * w) * p, 0, 2 * (a * c - d * w) * q, (1 - 2 * (a * a + d * d)) * q, 2 * (c * d + a * w) * q, 0, 2 * (a * d + c * w) * r, 2 * (c * d - a * w) * r, (1 - 2 * (a * a + c * c)) * r, 0, ...t, 1]; };
  const worn = new Set(), seen = new Set();
  const walk = (i, up) => { const x = j.nodes[i], m = up ? mul(up, local(x)) : local(x);
    if (x.mesh !== undefined) for (const p of j.meshes[x.mesh].primitives) { const a = j.accessors[p.attributes.POSITION], unit = !a.normalized ? 1 : a.componentType === 5122 ? 1 / 32767 : 1 / 65535; tris += j.accessors[p.indices ?? p.attributes.POSITION].count / 3; worn.add(p.material); seen.add(p.attributes.POSITION);
      const on = x.skin === undefined ? m : [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
      for (let c = 0; c < 8; c++) { const v = [0, 1, 2].map(k => (c >> k & 1 ? a.max : a.min)[k] * unit); for (let k = 0; k < 3; k++) { const w = on[k] * v[0] + on[4 + k] * v[1] + on[8 + k] * v[2] + on[12 + k]; lo[k] = Math.min(lo[k], w); hi[k] = Math.max(hi[k], w); } } }
    (x.children || []).forEach(c => walk(c, m)); };
  j.scenes[j.scene || 0].nodes.forEach(i => walk(i, null));
  const mats = Object.fromEntries((j.materials || []).filter((_, i) => worn.has(i)).map(m => [m.name, [m.pbrMetallicRoughness?.baseColorTexture, m.pbrMetallicRoughness?.metallicRoughnessTexture, m.normalTexture, m.emissiveTexture].map(t => t ? 1 : 0).join('')]));
  return { lo, hi, tris, mats, skinned: !!j.skins?.length, whole: !!j.skins?.length && [...seen].some(i => j.accessors[i].componentType !== 5126), turned: j.nodes.some(x => x.rotation), bones: new Set((j.skins || []).flatMap(s => s.joints)).size, clips: Object.fromEntries((j.animations || []).map(a => [a.name, Math.max(...a.samplers.map(s => j.accessors[s.input].max[0]))])),
    shapes: Math.max(0, ...j.meshes.map(m => m.primitives[0].targets?.length || 0)) };
}

let read;
if (lib !== 'babylon' || what === 'write') {
  const T = await from('three/build/three.module.js'), { GLTFLoader } = await from('three/examples/jsm/loaders/GLTFLoader.js'), { MeshoptDecoder } = await from('three/examples/jsm/libs/meshopt_decoder.module.js');
  // KTX2 pictures are unpacked by a worker for a graphics card; here they are only counted.
  const ktx = { load: (u, ok) => fetch(u).then(r => r.arrayBuffer()).then(b => { const [width, height] = sides(b); const t = new T.CompressedTexture([], width, height); t.flipY = false; ok(t); }) };
  const open = async (b) => new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).setKTX2Loader(ktx).parseAsync(b.buffer.slice(b.byteOffset, b.byteOffset + b.length), '');
  read = async (b) => {
    const g = await open(b), o = { lo: [1e30, 1e30, 1e30], hi: [-1e30, -1e30, -1e30], tris: 0, mats: {}, bones: 0, shapes: 0, clips: Object.fromEntries(g.animations.map(a => [a.name, a.duration])) }, bones = new Set();
    g.scene.updateWorldMatrix(true, true);
    g.scene.traverse(m => {
      if (!m.isMesh) return;
      const at = m.geometry.attributes.position, i = m.geometry.index, v = new T.Vector3();
      o.tris += (i ? i.count : at.count) / 3; o.shapes = Math.max(o.shapes, m.geometry.morphAttributes.position?.length || 0);
      for (let k = 0; k < (i ? i.count : at.count); k++) { m.getVertexPosition(i ? i.getX(k) : k, v); v.applyMatrix4(m.matrixWorld); v.toArray().forEach((x, a) => { o.lo[a] = Math.min(o.lo[a], x); o.hi[a] = Math.max(o.hi[a], x); }); }
      if (m.isSkinnedMesh) m.skeleton.bones.forEach(x => bones.add(x.uuid));
      const a = m.material; o.mats[a.name] = [a.map, a.roughnessMap, a.normalMap, a.emissiveMap].map(t => t ? 1 : 0).join('');
      for (const t of [a.map, a.roughnessMap, a.normalMap, a.emissiveMap]) if (t && !t.image?.width) throw new Error(`${a.name}: an empty picture`);
    });
    o.bones = bones.size;
    // Each clip run a little way: a track of a bone that is not there is told by the mixer.
    const mixer = new T.AnimationMixer(g.scene); for (const c of g.animations) { mixer.stopAllAction(); mixer.clipAction(c).play(); mixer.update(c.duration / 3); }
    return o;
  };
  if (what === 'write') {
    const [{ GLTFExporter }, { OBJExporter }, { PLYExporter }, { STLExporter }] = await Promise.all(['GLTF', 'OBJ', 'PLY', 'STL'].map(k => from(`three/examples/jsm/exporters/${k}Exporter.js`)));
    const s = (await open(fs.readFileSync(path.join(top, 'blender.glb')))).scene, put = (n, b) => fs.writeFileSync(path.join(top, n), typeof b === 'string' ? b : Buffer.from(b));
    // It draws each picture on a canvas to write it: one that gives the picture back as it came.
    globalThis.OffscreenCanvas = class { constructor(w, h) { this.width = w; this.height = h; } getContext() { return { translate() {}, scale() {}, drawImage: (i) => { this.of = i; this.data = i.raw; } }; } get src() { return 'data:image/png;base64,' + Buffer.from(this.data).toString('base64'); } async convertToBlob() { return this.of.bytes; } };
    s.updateWorldMatrix(true, true);
    const e = new GLTFExporter(), z = s.clone(); z.rotation.x = Math.PI / 2; z.updateWorldMatrix(true, true);      // .ply and .stl z up, as printers and scanners have them
    put('three.glb', await e.parseAsync(s, { binary: true })); put('three.gltf', JSON.stringify(await e.parseAsync(s, { binary: false }))); put('three_bare.obj', new OBJExporter().parse(s));
    const ply = new PLYExporter(), stl = new STLExporter().parse(z, { binary: true }); put('three_bare.ply', ply.parse(z, () => {}, { binary: true, littleEndian: true })); put('three_bare.stl', stl.buffer);
    console.log('three.js', T.REVISION, 'wrote 5 files'); process.exit(0);
  }
} else {
  const { NullEngine } = await from('@babylonjs/core/Engines/nullEngine.js'), { Scene } = await from('@babylonjs/core/scene.js'), { ImportMeshAsync } = await from('@babylonjs/core/Loading/sceneLoader.js'), { Vector3 } = await from('@babylonjs/core/Maths/math.vector.js');
  const { MeshoptCompression } = await from('@babylonjs/core/Meshes/Compression/meshoptCompression.js'), { MeshoptDecoder } = await from('three/examples/jsm/libs/meshopt_decoder.module.js');
  await from('@babylonjs/loaders/glTF/index.js');
  await MeshoptDecoder.ready; MeshoptCompression._Default = { decodeGltfBufferAsync: async (s, n, k, mode, filter) => { const to = new Uint8Array(n * k); MeshoptDecoder.decodeGltfBuffer(to, n, k, s, mode, filter); return to; }, dispose() {} };
  read = async (b) => {
    const engine = new NullEngine(), s = new Scene(engine); s.useRightHandedSystem = true;
    const g = await ImportMeshAsync(new Uint8Array(b), s, { pluginExtension: '.glb' }), o = { lo: [1e30, 1e30, 1e30], hi: [-1e30, -1e30, -1e30], tris: 0, mats: {}, bones: 0, shapes: 0, clips: {} };
    for (const a of g.animationGroups) { o.clips[a.name] = (a.to - a.from) / (a.targetedAnimations[0]?.animation.framePerSecond || 60); a.stop(); }
    for (const m of g.meshes) {
      if (!m.getTotalVertices()) continue;
      o.tris += m.getTotalIndices() / 3; const at = m.getVerticesData('position'), i = m.getIndices(), w = m.skeleton ? null : m.computeWorldMatrix(true);
      for (let k = 0; k < i.length; k++) { let v = new Vector3(at[i[k] * 3], at[i[k] * 3 + 1], at[i[k] * 3 + 2]); if (w) v = Vector3.TransformCoordinates(v, w); [v.x, v.y, v.z].forEach((x, a) => { o.lo[a] = Math.min(o.lo[a], x); o.hi[a] = Math.max(o.hi[a], x); }); }
      o.shapes = Math.max(o.shapes, m.morphTargetManager?.numTargets || 0);
      const a = m.material; if (a) o.mats[a.name] = [a.albedoTexture ?? a.baseTexture, a.metallicTexture, a.bumpTexture, a.emissiveTexture].map(t => t ? 1 : 0).join('');
    }
    for (const k of g.skeletons) o.bones += k.bones.length;
    engine.dispose(); return o;
  };
}
let bad = 0, files = 0;
for (const f of fs.readdirSync(top, { recursive: true }).filter(f => f.endsWith('.glb')).sort()) {
  const b = fs.readFileSync(path.join(top, f)), n = numbers(b), wrong = []; let g; said.length = 0; files++;
  try { g = await read(b); } catch (e) { wrong.push('does not open: ' + String(e.stack).split('\n').slice(0, 2).join(' ')); }
  wrong.push(...new Set(said));
  if (g) {
    const off = Math.max(...[0, 1, 2].flatMap(k => [Math.abs(n.lo[k] - g.lo[k]), Math.abs(n.hi[k] - g.hi[k])]));
    // Points in whole numbers under a skin get their size from its matrices, which `numbers` does not follow: then only that it is no giant once three.js has bent it.
    if (n.whole ? lib === 'three' && g.hi[1] - g.lo[1] > 50 : (!n.turned || n.skinned) && off > 2e-3) wrong.push(`stands off by ${off.toFixed(4)} m: ${g.lo.map(x => x.toFixed(3))} to ${g.hi.map(x => x.toFixed(3))}`);
    if (Math.abs(g.tris - n.tris) > .5) wrong.push(`${g.tris} triangles, not ${n.tris}`);
    if (g.bones !== n.bones) wrong.push(`${g.bones} bones, not ${n.bones}`);
    if (g.shapes !== n.shapes) wrong.push(`${g.shapes} shapes, not ${n.shapes}`);
    for (const k in n.mats) if (g.mats[k] !== n.mats[k]) wrong.push(`${k} wears ${g.mats[k]}, not ${n.mats[k]} (colour, roughness, normal, glow)`);
    for (const k in n.clips) if (!(Math.abs(g.clips[k] - n.clips[k]) < 2e-2)) wrong.push(`clip ${k} is ${g.clips[k]} s, not ${n.clips[k]}`);
  }
  if (wrong.length) { bad++; console.log(f + '\n   ' + wrong.slice(0, 5).map(x => x.slice(0, 300)).join('\n   ')); }
}
console.log(`${lib}: ${files} files, ${bad} wrong`); process.exit(bad ? 1 : 0);
