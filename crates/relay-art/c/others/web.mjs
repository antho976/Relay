// node web.mjs look <folder of .glb> <three|babylon> [pictures' folder]     every .glb in it opened by that library in a headless browser: what it says, and a picture of each
// node web.mjs write <folder>                                               the hut of foreign.py as three.js' own exporters write it (three.glb, three.gltf, three.obj, three.ply, three.stl)
// It wants, from npm in a folder of NODE_PATH's: three, @babylonjs/core, @babylonjs/loaders, playwright-core, and CHROME=<a Chromium>. Ends 1 where a file does not
// open, where the library warns, or where a model's size there is not what its own numbers say.
import fs from 'node:fs'; import http from 'node:http'; import path from 'node:path'; import { createRequire } from 'node:module';
const need = createRequire(path.join(process.env.NODE_PATH || '.', 'x.js')), [, , what, top, lib, to] = process.argv;
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.glb': 'model/gltf-binary', '.wasm': 'application/wasm', '.png': 'image/png' };
const modules = path.resolve(process.env.NODE_PATH || '.');

const THREE = `
import * as T from 'three'; import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'; import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { MeshoptDecoder } from 'three/addons/libs/meshopt_decoder.module.js'; import { KTX2Loader } from 'three/addons/loaders/KTX2Loader.js';
const r = new T.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true }); r.setSize(512, 512); r.toneMapping = T.NeutralToneMapping; document.body.append(r.domElement);
const env = new T.PMREMGenerator(r).fromScene(new RoomEnvironment(), .04).texture, k = new KTX2Loader().setTranscoderPath('/m/three/examples/jsm/libs/basis/').detectSupport(r);
const loader = new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).setKTX2Loader(k);
window.open_ = async (url) => {
  const g = await loader.loadAsync(url), s = new T.Scene(); s.background = new T.Color('#8a8f96'); s.environment = env; s.add(g.scene);
  const sun = new T.DirectionalLight(0xffffff, 2); sun.position.set(-2, 4, 3); s.add(sun);
  const clips = g.animations.map(a => [a.name, a.duration]);
  g.scene.updateWorldMatrix(true, true);
  const b = new T.Box3().setFromObject(g.scene, true), mid = b.getCenter(new T.Vector3()), size = b.getSize(new T.Vector3()), c = new T.PerspectiveCamera(30, 1, .001, 1e4), far = size.length() * 1.15 / Math.tan(Math.PI / 12) / 2 + size.length() / 4;
  c.position.copy(mid).add(new T.Vector3(.55, .35, 1).normalize().multiplyScalar(far)); c.lookAt(mid); r.render(s, c);
  let tris = 0; g.scene.traverse(o => { if (o.isMesh) tris += (o.geometry.index ? o.geometry.index.count : o.geometry.attributes.position.count) / 3; });
  return { lo: b.min.toArray(), hi: b.max.toArray(), tris, clips };
};
window.ready = true;`;
const BABYLON = `
import { Engine } from '@babylonjs/core/Engines/engine.js'; import { Scene } from '@babylonjs/core/scene.js'; import { ArcRotateCamera } from '@babylonjs/core/Cameras/arcRotateCamera.js'; import { HemisphericLight } from '@babylonjs/core/Lights/hemisphericLight.js';
import { DirectionalLight } from '@babylonjs/core/Lights/directionalLight.js'; import { Vector3 } from '@babylonjs/core/Maths/math.vector.js'; import { SceneLoader } from '@babylonjs/core/Loading/sceneLoader.js'; import '@babylonjs/loaders/glTF/index.js';
const canvas = document.createElement('canvas'); canvas.width = canvas.height = 512; document.body.append(canvas);
const engine = new Engine(canvas, true, { preserveDrawingBuffer: true });
window.open_ = async (url) => {
  const s = new Scene(engine); s.useRightHandedSystem = true;
  const g = await SceneLoader.ImportMeshAsync('', url.replace(/[^/]*$/, ''), url.replace(/.*\\//, ''), s); g.animationGroups.forEach(a => a.stop());
  const { min, max } = s.getWorldExtends(m => m.getTotalVertices() > 0), mid = min.add(max).scale(.5), long = max.subtract(min).length();
  const c = new ArcRotateCamera('c', 1.07, 1.24, long * 2.1, mid, s); c.minZ = long / 100; new HemisphericLight('h', new Vector3(0, 1, 0), s).intensity = 1.2; new DirectionalLight('d', new Vector3(2, -4, -3), s).intensity = 2;
  await s.whenReadyAsync(); s.render();
  let tris = 0; g.meshes.forEach(m => { tris += m.getTotalIndices() / 3; });
  return { lo: min.asArray(), hi: max.asArray(), tris, clips: g.animationGroups.map(a => [a.name, a.to - a.from]) };
};
window.ready = true;`;
const WRITE = `
import * as T from 'three'; import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'; import { GLTFExporter } from 'three/addons/exporters/GLTFExporter.js'; import { OBJExporter } from 'three/addons/exporters/OBJExporter.js';
import { PLYExporter } from 'three/addons/exporters/PLYExporter.js'; import { STLExporter } from 'three/addons/exporters/STLExporter.js';
const code = (b) => { const a = new Uint8Array(b); let s = ''; for (let i = 0; i < a.length; i++) s += String.fromCharCode(a[i]); return btoa(s); }, text = (t) => code(new TextEncoder().encode(t));
window.open_ = async (url) => {
  const s = (await new GLTFLoader().loadAsync(url)).scene; s.updateWorldMatrix(true, true);
  const e = new GLTFExporter(), z = s.clone(); z.rotation.x = Math.PI / 2; z.updateWorldMatrix(true, true);      // .ply and .stl z up, as printers and scanners have them
  return { 'three.glb': code(await e.parseAsync(s, { binary: true })), 'three.gltf': text(JSON.stringify(await e.parseAsync(s, { binary: false }))), 'three_bare.obj': text(new OBJExporter().parse(s)),
    'three_bare.ply': code(new PLYExporter().parse(z, () => {}, { binary: true, littleEndian: true })), 'three_bare.stl': code(new STLExporter().parse(z, { binary: true }).buffer) };
};
window.ready = true;`;

/// Its size by its own numbers, as it stands, y up: only what no skin bends, for a bent one is as large as its pose.
function numbers(file) {
  const b = fs.readFileSync(file), n = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + n)), lo = [1e30, 1e30, 1e30], hi = [-1e30, -1e30, -1e30];
  const mul = (a, c) => Array.from({ length: 16 }, (_, i) => [0, 1, 2, 3].reduce((s, k) => s + a[k * 4 + i % 4] * c[(i >> 2) * 4 + k], 0));
  const local = (x) => { if (x.matrix) return x.matrix; const [a, c, d, w] = x.rotation || [0, 0, 0, 1], [p, q, r] = x.scale || [1, 1, 1], t = x.translation || [0, 0, 0];
    return [(1 - 2 * (c * c + d * d)) * p, 2 * (a * c + d * w) * p, 2 * (a * d - c * w) * p, 0, 2 * (a * c - d * w) * q, (1 - 2 * (a * a + d * d)) * q, 2 * (c * d + a * w) * q, 0, 2 * (a * d + c * w) * r, 2 * (c * d - a * w) * r, (1 - 2 * (a * a + c * c)) * r, 0, ...t, 1]; };
  let skinned = false;
  const walk = (i, up) => { const x = j.nodes[i], m = up ? mul(up, local(x)) : local(x); skinned ||= x.skin !== undefined;
    if (x.mesh !== undefined) for (const p of j.meshes[x.mesh].primitives) { const a = j.accessors[p.attributes.POSITION]; if (!a.min) continue;
      for (let c = 0; c < 8; c++) { const v = [0, 1, 2].map(k => (c >> k & 1 ? a.max : a.min)[k]); for (let k = 0; k < 3; k++) { const w = m[k] * v[0] + m[4 + k] * v[1] + m[8 + k] * v[2] + m[12 + k]; lo[k] = Math.min(lo[k], w); hi[k] = Math.max(hi[k], w); } } }
    (x.children || []).forEach(c => walk(c, m)); };
  (j.scenes ? j.scenes[j.scene || 0].nodes : j.nodes.map((_, i) => i)).forEach(i => walk(i, null));
  return { lo, hi, skinned, turned: j.nodes.some(x => x.rotation) };
}

const code = what === 'write' ? WRITE : lib === 'babylon' ? BABYLON : THREE;
const html = `<!doctype html><body style="margin:0"><script type="importmap">{"imports":{"three":"/m/three/build/three.module.js","three/addons/":"/m/three/examples/jsm/","@babylonjs/core/":"/m/@babylonjs/core/","@babylonjs/loaders/":"/m/@babylonjs/loaders/"}}</script><script type="module">${code}</script>`;
const server = http.createServer((q, a) => {
  const u = decodeURIComponent(q.url.split('?')[0]);
  if (u === '/') { a.writeHead(200, { 'content-type': 'text/html' }); a.end(html); return; }
  let f = u.startsWith('/m/') ? path.join(modules, u.slice(3)) : u.startsWith('/f/') ? path.join(path.resolve(top), u.slice(3)) : null;
  if (f && u.startsWith('/m/') && !path.extname(f)) f += '.js';
  if (!f || !fs.existsSync(f)) { a.writeHead(404); a.end(); return; }
  a.writeHead(200, { 'content-type': TYPES[path.extname(f)] || 'application/octet-stream' }); fs.createReadStream(f).pipe(a);
}).listen(0, '127.0.0.1');
await new Promise(ok => server.on('listening', ok));
const { chromium } = need('playwright-core');
const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined, args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
let bad = 0, files = 0;
try {
  const page = await browser.newPage({ viewport: { width: 512, height: 512 } }), said = [];
  page.on('console', m => { if (['warning', 'error'].includes(m.type()) && !/GPU stall|swiftshader|GL Driver Message/i.test(m.text())) said.push(m.text()); });
  page.on('pageerror', e => said.push(String(e)));
  await page.goto(`http://127.0.0.1:${server.address().port}/`);
  await page.waitForFunction('window.ready', null, { timeout: 60000 }).catch(() => { throw new Error('the page does not start: ' + said.join('; ')); });
  if (what === 'write') {
    const out = await page.evaluate(() => window.open_('/f/blender.glb'));
    for (const k in out) fs.writeFileSync(path.join(top, k), Buffer.from(out[k], 'base64'));
    console.log('three.js wrote', Object.keys(out).join(' '));
  } else for (const f of fs.readdirSync(top, { recursive: true }).filter(f => f.endsWith('.glb')).sort()) {
    said.length = 0; files++;
    let g, wrong = [];
    try { g = await page.evaluate(u => window.open_(u), '/f/' + f.split(path.sep).map(encodeURIComponent).join('/')); } catch (e) { wrong.push('does not open: ' + String(e.message).split('\n')[0]); }
    wrong.push(...new Set(said));
    if (g) {
      const n = numbers(path.join(top, f)), off = Math.max(...[0, 1, 2].flatMap(k => [Math.abs(n.lo[k] - g.lo[k]), Math.abs(n.hi[k] - g.hi[k])]));
      if (!n.skinned && !n.turned && off > 1e-3) wrong.push(`stands off by ${off.toFixed(4)} m`);
      if (!g.tris) wrong.push('nothing is seen');
      if (to) { fs.mkdirSync(to, { recursive: true }); await page.locator('canvas').screenshot({ path: path.join(to, f.replace(/[\\/]/g, '_').replace(/glb$/, `${lib}.png`)) }); }
    }
    if (wrong.length) { bad++; console.log(f + '\n   ' + wrong.slice(0, 6).join('\n   ')); }
  }
  if (what !== 'write') console.log(`${lib}: ${files} files, ${bad} wrong`);
} finally { await browser.close(); server.close(); }
process.exitCode = bad ? 1 : 0;
