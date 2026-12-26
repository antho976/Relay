#!/usr/bin/env python3
"""Writes src/rig/acting/recorded.txt: how a sword is put in a blow's way, out of the Touché recordings (CC BY 4.0, see LICENSE).

  python3 -I blows.py <folder with the mf_crz_swd_static_*.CSV files, in any folders below it> <out: recorded.txt>

Those recorded only ward off: every move of theirs is a parry, so a cut or a thrust is nobody's here. Each kind of block is one parry
whose arm and blade end as that block's do. A body is said in the words of `Set` (body.py); its trunk as how far that is from how it
stood before it, for a guard of any other. Needs numpy."""
import glob, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from body import *

# Take, the frame of 30 a second it is there in, how many before and after it are of it.
KINDS = {'high': ('05', 1494, 13, 20), 'right': ('05', 656, 13, 20), 'left': ('02_B', 37, 13, 20), 'low': ('05', 2762, 13, 20)}
REF = np.array([.5 ** .5, .5 ** .5, 0, 0])  # how their bones lie as it stands straight

def load(pat):
    """Names of the bones, seconds, and place and turn of each a frame, theirs in centimetres and left-handed."""
    first = lambda f: int(open(f).read(100000).split('\n')[1].split(',')[0]); t, X = [], []
    for f in sorted(glob.glob(f'{sys.argv[1]}/**/mf_crz_swd_static_{pat}*.CSV', recursive=True), key=first):
        h, *rows = [l.split(',') for l in open(f).read().splitlines()]
        cols = [i for i, c in enumerate(h) if c.split(':')[1:2] == ['cs'] and c.split(':')[2] in ('position', 'quaternion')]
        names = list(dict.fromkeys(h[i].split(':')[0] for i in cols))
        t += [float(r[1]) for r in rows]; X += [[float(r[i]) for i in cols] for r in rows]
    X = np.array(X).reshape(len(X), len(names), 7)
    return {k: i for i, k in enumerate(names)}, np.array(t), X[..., :3] * [.01, -.01, .01], X[..., 3:] * [1, -1, 1, -1]

def words(pat):
    I, t, P, Q = load(pat); at = lambda n: P[:, I[n]]
    long = lambda a, b: np.linalg.norm(at(a) - at(b), axis=1)
    leg = np.median(long('l_leg', 'l_knee') + long('l_knee', 'l_ankle')); high = leg + at('l_ankle')[:, 2].mean()
    speed = np.linalg.norm(np.gradient(at('r_weapon_01'), t, axis=0), axis=1); still = speed < .6
    # It faces where it looks while it waits.
    face = np.median(told(qmul(Q[:, I['head']], inv(REF)))[still, 1])
    R = axis([0, 0, 1], -face); o = (at('l_ankle').mean(0) + at('r_ankle').mean(0)) / 2 * [1, 1, 0]
    P, Q = turn(R, P - o), qmul(R, Q); at = lambda n: P[:, I[n]]
    j = {'hip_l': at('l_leg'), 'hip_r': at('r_leg')}
    for s in 'lr':
        for a, b in (('shoulder', 'arm'), ('elbow', 'elbow'), ('wrist', 'wrist')): j[f'{a}_{s}'] = at(f'{s}_{b}')
    q = {k: qmul(Q[:, I[b]], inv(REF)) for k, b in (('pelvis', 'COG'), ('chest', 'sternum'), ('head', 'head'))}
    for s in 'lr':
        v = unit(turn(inv(q['chest']), at(s + '_arm') - at(s + '_shoulder')))
        q['clav_' + s] = qmul(q['chest'], between(np.broadcast_to(unit(v.mean(0)), v.shape), v))
    b = body(j, q, leg, high); b['blade'] = unit(at('r_weapon_01') - (at('r_wrist') + at('l_wrist')) / 2)
    return b

say = lambda v, n: ','.join(f'{x:.{n}f}'.replace('-0.00', '0.00') if n else f'{x:.0f}'.replace('-0', '0') if abs(x) < .5 else f'{x:.0f}' for x in v)
out = ['# Made by assets/motion/blows.py from the Touché recordings (Dehesa, Vidler, Lutteroth, Padget, CHI 2020, CC BY 4.0), changed.',
       '# How a sword is put in a blow\'s way, 30 frames a second, 0 the one it is there in. hips, pelvis, chest, head, sh0, sh1: how far from',
       '# how it stood before; arm1: as `Set` has it; blade: where that points.']
made = {}
for kind, (pat, there, a, b) in KINDS.items():
    if pat not in made: made[pat] = words(pat)
    w = made[pat]; first = slice(there - a - 2, there - a + 1); out.append(f'\n{kind}')
    g = {k: w[k][first].mean(0) for k in ('hips', 'pelvis', 'chest', 'head')}; g['sh'] = [s[first].mean(0) for s in w['sh']]
    for i in range(-a, b + 1):
        f = there + i
        out.append(f'at={i} hips={say(w["hips"][f] - g["hips"], 3)} ' + ' '.join(f'{k}={say(w[k][f] - g[k], 0)}' for k in ('pelvis', 'chest', 'head')) + f' sh0={say(w["sh"][0][f] - g["sh"][0], 0)} sh1={say(w["sh"][1][f] - g["sh"][1], 0)} arm1={say(w["arm"][1][f][:2], 0)},{w["arm"][1][f][2]:.2f},{w["arm"][1][f][3]:.0f} blade={say(w["blade"][f], 2)}')
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
