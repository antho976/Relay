# How near a baked light mesh looks to its heavy one, by nothing of the tool's own: measure.py <pairs> <out> <sheets> [name ..]
# From 26 sides, a pixel a texel: the way each pixel faces, of the heavy one (nine rays a pixel, averaged) and of the light one through its normal picture as an engine reads it.
import sys, os, json, struct, io, ctypes
import numpy as np
from PIL import Image
L = ctypes.CDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'raster.so'))
def norm(a): return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-12)
def raster(P, F, w, h):
    P = np.ascontiguousarray(P, np.float64); F = np.ascontiguousarray(F, np.int32); i = np.empty(w * h, np.int32); b = np.zeros((w * h, 2), np.float32); z = np.empty(w * h, np.float32); p = lambda a: a.ctypes.data_as(ctypes.c_void_p)
    L.raster(p(P), p(F), ctypes.c_int64(len(F)), w, h, p(i), p(b), p(z)); return i, b, z
def glb(path):
    b = open(path, 'rb').read(); n = struct.unpack_from('<I', b, 12)[0]; j = json.loads(b[20:20 + n]); B = b[28 + n:]
    def acc(i):
        a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]; t = {5126: '<f4', 5125: '<u4', 5123: '<u2', 5121: 'u1', 5122: '<i2', 5120: 'i1'}[a['componentType']]; s = np.dtype(t).itemsize * k; st = v.get('byteStride', s); o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        r = np.lib.stride_tricks.as_strided(np.frombuffer(B, 'u1', count=st * (a['count'] - 1) + s, offset=o), (a['count'], s), (st, 1)).copy().view(t).reshape(a['count'], k)
        return r / float(np.iinfo(t).max) if a.get('normalized') else r
    parts = []
    def node(i, M):
        nd = j['nodes'][i]; T = np.eye(4)
        if 'matrix' in nd: T = np.array(nd['matrix']).reshape(4, 4).T
        else:
            if 'rotation' in nd: x, y, z, w = nd['rotation']; T[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
            if 'scale' in nd: T[:3, :3] = T[:3, :3] * np.array(nd['scale'])
            if 'translation' in nd: T[:3, 3] = nd['translation']
        M = M @ T
        if 'mesh' in nd and not nd.get('name', '').startswith('UCX') and 'collis' not in nd.get('name', '').lower():
            for p in j['meshes'][nd['mesh']]['primitives']:
                A = p['attributes']; R = M[:3, :3]; Y = lambda v: np.stack([v[..., 0], -v[..., 2], v[..., 1]], -1); e = dict(v=Y(acc(A['POSITION']) @ R.T + M[:3, 3]).astype(float), n=Y(acc(A['NORMAL']) @ R.T), f=acc(p['indices']).reshape(-1, 3).astype(np.int64), uv=acc(A['TEXCOORD_0']) if 'TEXCOORD_0' in A else None); 
                if 'TANGENT' in A: t = acc(A['TANGENT']); e['t'] = np.concatenate([Y(t[:, :3] @ R.T), t[:, 3:]], 1)
                m = j['materials'][p['material']] if 'material' in p else {}; pic = lambda t: np.asarray(Image.open(io.BytesIO(B[j['bufferViews'][j['images'][j['textures'][t['index']]['source']]['bufferView']].get('byteOffset', 0):][:j['bufferViews'][j['images'][j['textures'][t['index']]['source']]['bufferView']]['byteLength']])).convert('RGB'), np.float32) / 255
                if 'normalTexture' in m: e['map'] = pic(m['normalTexture']) * 2 - 1
                if 'occlusionTexture' in m: e['ao'] = pic(m['occlusionTexture'])[..., 0]
                parts.append(e)
        for c in nd.get('children', []): node(c, M)
    for i in j['scenes'][j.get('scene', 0)]['nodes']: node(i, np.eye(4))
    return parts
def soft(V, F):
    a = V[F]; g = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]); k = np.unique(np.round(V / 1e-7).astype(np.int64), axis=0, return_inverse=True)[1].ravel(); s = np.zeros((k.max() + 1, 3))
    for c in range(3): 
        for x in range(3): s[:, x] += np.bincount(k[F[:, c]], g[:, x], len(s))
    s = norm(s); g = norm(g); n = s[k[F]]; return np.where((np.einsum('ijk,ik->ij', n, g) > .77)[..., None], n, g[:, None])
def blur(A, r):
    for x in (0, 1): c = np.cumsum(np.concatenate([np.zeros_like(A.take(range(1), x)), A], x), x); n = A.shape[x]; i = np.arange(n); A = c.take(np.minimum(i + r + 1, n), x) - c.take(np.maximum(i - r, 0), x)
    return A
def sample(M, uv):
    h, w = M.shape[:2]; x = (uv[:, 0] % 1) * w - .5; y = (uv[:, 1] % 1) * h - .5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); a, b = (x - i)[:, None], (y - j)[:, None]; M = M.reshape(h, w, -1); g = lambda jj, ii: M[jj % h, ii % w]
    return (g(j, i) * (1 - a) + g(j, i + 1) * a) * (1 - b) + (g(j + 1, i) * (1 - a) + g(j + 1, i + 1) * a) * b
SIDES = [np.array(d, float) / np.linalg.norm(d) for d in [(x, y, z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1)] if abs(d[0]) + abs(d[1]) + abs(d[2]) in (1, 3)]
def pair(root, out, sheets, name, limit=900):
    p = json.load(open(f'{root}/{name}/pair.json')); hv, hf, n = [], [], 0
    for q in p['parts']: d = np.load(f'{root}/{name}/high_{q}.npz'); hv.append(d['v']); hf.append(d['f'] + n); n += len(d['v'])
    hv, hf = np.concatenate(hv).astype(float), np.concatenate(hf).astype(np.int64); hn = soft(hv, hf); low = glb(f'{out}/SM_{name.capitalize()}.glb'); area = tex = 0
    for e in low:
        a = e['v'][e['f']]; area += np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1).sum() / 2; u = e['uv'][e['f']]; s = e['map'].shape[0] if 'map' in e else 1024; k = u[:, 1:] - u[:, :1]; tex += np.abs(k[:, 0, 0] * k[:, 1, 1] - k[:, 0, 1] * k[:, 1, 0]).sum() / 2 * s * s
    lo, hi = hv.min(0), hv.max(0); mid = (lo + hi) / 2; ppm = min(np.sqrt(tex / area), limit / np.linalg.norm(hi - lo)); all_e, all_w, apart, rows, lost, aos = [], [], [], [], [], []
    for d in SIDES:
        up = np.array([0, 0, 1.]) if abs(d[2]) < .95 else np.array([0, 1., 0]); r = norm(np.cross(up, d)); u = np.cross(d, r); R = np.stack([r, -u, d]); box = np.array([[x, y, z] for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]) - mid; q = np.abs(box @ R.T).max(0) * ppm + 3; w, h = int(q[0] * 2), int(q[1] * 2); to = lambda v, k: ((v - mid) @ R.T * ppm + [w / 2, h / 2, 0]) * k
        N = np.zeros((h * 3 * w * 3, 3), np.float32); i, b, z = raster(to(hv, 3), hf, w * 3, h * 3); on = i >= 0; t = i[on]; bb = np.stack([1 - b[on].sum(1), b[on, 0], b[on, 1]], 1); N[on] = norm(np.einsum('ij,ijk->ik', bb, hn[t])); Hn = N.reshape(h, 3, w, 3, 3).mean((1, 3)); Hz = np.where(on, z / 3, np.nan).reshape(h, 3, w, 3).transpose(0, 2, 1, 3).reshape(h, w, 9); full = on.reshape(h, 3, w, 3).all((1, 3)); Hz = np.where(full, Hz.mean(-1), 0)
        Z = np.full(h * w, -1e30, np.float32); Ln = np.zeros((h * w, 3)); Lg = np.zeros((h * w, 3)); Lo = np.zeros(h * w)
        for e in low:
            i, b, z = raster(to(e['v'], 1), e['f'], w, h); s = (i >= 0) & (z > Z); 
            if not s.any(): continue
            Z[s] = z[s]; t = e['f'][i[s]]; bb = np.stack([1 - b[s].sum(1), b[s, 0], b[s, 1]], 1); at = lambda A: np.einsum('ij,ijk->ik', bb, A[t]); n = at(e['n']); a = e['v'][t]; Lg[s] = norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]))
            if 'map' in e: g = at(e['t']); m = sample(e['map'], at(e['uv'])); n = g[:, :3] * m[:, :1] + np.cross(n, g[:, :3]) * g[:, 3:] * m[:, 1:2] + n * m[:, 2:]
            if 'ao' in e: Lo[s] = sample(e['ao'], at(e['uv']))[:, 0]
            Ln[s] = norm(n)
        Ln, Lg, Z = Ln.reshape(h, w, 3), Lg.reshape(h, w, 3), Z.reshape(h, w); hl = np.linalg.norm(Hn, axis=-1); H = norm(Hn); near = np.abs(Hz - Z) / ppm < p.get('apart', .12) * np.linalg.norm(hi - lo)
        ok = full & (Z > -1e29) & near & (Lg @ d > .8); wide = lambda A: norm(blur(np.where(ok[..., None], A, 0), 6)); far = np.degrees(np.arccos(np.clip((wide(H) * wide(Ln)).sum(-1), -1, 1))); err = np.full((h, w), 180.)
        for y in range(-2, 3):
            for x in range(-2, 3): q = np.roll(H, (y, x), (0, 1)); err = np.minimum(err, np.where(np.roll(full, (y, x), (0, 1)), np.degrees(np.arccos(np.clip((q * Ln).sum(-1), -1, 1))), 180.))
        ok &= err < 179; all_w.append(far[ok]); all_e.append(err[ok]); lost.append(1 - hl[ok]); lit = lambda n, on: np.where(on[..., None], np.clip((n @ norm(r * -.5 + u * .55 + d * .67))[..., None], 0, 1) * .85 + .1, .02) * np.array([1, .97, .92])
        rows.append((float(np.sort(err[ok])[-max(1, ok.sum() // 20):].mean()) if ok.sum() > 50 else 0, ok.sum(), d, np.concatenate([lit(H, full), lit(Ln, Z > -1e29), np.stack([np.where(ok, err / 40, .1), np.where(ok, err / 40 - .5, .1), np.where(ok, .0, .15)], -1), np.repeat(np.where(Z > -1e29, Lo.reshape(h, w), 0)[..., None], 3, -1)], 1)))
    e = np.concatenate(all_e); l = np.concatenate(lost); e2 = np.concatenate(all_w); s = dict(mean=e.mean(), over10=(e > 10).mean() * 100, over30=(e > 30).mean() * 100, wide=e2.mean(), wide10=(e2 > 10).mean() * 100, lost=(l > .05).mean() * 100, ppm=np.sqrt(tex / area))
    if sheets:
        rows.sort(key=lambda r: -r[0] * np.sqrt(r[1])); ims = [Image.fromarray((np.clip(r[3], 0, 1) * 255).astype(np.uint8)) for r in rows[:3]]; W = max(i.width for i in ims); o = Image.new('RGB', (W, sum(i.height for i in ims))); y = 0
        for i in ims: o.paste(i, (0, y)); y += i.height
        os.makedirs(sheets, exist_ok=True); o.save(f'{sheets}/{name}.png')
    print('%-8s off %5.2f  >10 %5.1f %%  >30 %5.2f %%  | shade %5.2f  >10 %5.2f %%  | finer than a pixel %5.1f %%  %5.0f px/m' % (name, s['mean'], s['over10'], s['over30'], s['wide'], s['wide10'], s['lost'], s['ppm']), flush=True); return s
if os.environ.get('SIDE'): SIDES = [norm(np.array([float(x) for x in os.environ['SIDE'].split(',')]))]
if __name__ == '__main__':
    root, out, sheets = sys.argv[1:4]; names = sys.argv[4:] or sorted(d for d in os.listdir(root) if os.path.exists(f'{root}/{d}/pair.json')); r = {}
    for n in names:
        if not os.path.exists(f'{out}/SM_{n.capitalize()}.glb'): print(n, 'was not made'); continue
        r[n] = pair(root, out, sheets, n)
    json.dump(r, open(f'{out}/m/measured-{names[0]}.json', 'w'), indent=1, default=float)
