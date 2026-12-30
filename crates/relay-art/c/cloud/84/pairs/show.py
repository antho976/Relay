# show.py <png> <wide> name=x,y,z ..: each pair from one side: the heavy one, what the light one looks like baked before and now (folders of make.sh), and its shade before and now
import sys, os, subprocess
from PIL import Image, ImageDraw, ImageFont
out, W = sys.argv[1], int(sys.argv[2]); F = ImageFont.load_default(size=max(12, W // 80)); rows = []
for a in sys.argv[3:]:
    n, s = a.split('=')
    for o in ('before', 'now'): subprocess.run(['python3', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'measure.py'), 'pairs', o, f'view-{o}', n], env=dict(os.environ, SIDE=s), stdout=subprocess.DEVNULL, check=True)
    A, B = (Image.open(f'view-{o}/{n}.png') for o in ('before', 'now')); w = A.width // 4; c = lambda i, k: i.crop((k * w, 0, k * w + w, i.height)); rows.append([c(A, 0), c(A, 1), c(B, 1), c(A, 3), c(B, 3)])
w = W // 5; H = [int(r[0].height * w / r[0].width) for r in rows]; H = [min(h, int(w * 1.25)) for h in H]; top = F.size + 10; c = Image.new('RGB', (W, sum(H) + top), (18, 18, 20)); d = ImageDraw.Draw(c); y = top
for k, t in enumerate(('heavy mesh', 'light, baked before', 'light, baked now', 'shade before', 'shade now')): d.text((k * w + 6, 4), t, font=F, fill=(230, 230, 230))
for r, h in zip(rows, H):
    for k, i in enumerate(r): s = min((w - 6) / i.width, h / i.height); i = i.resize((max(1, int(i.width * s)), max(1, int(i.height * s))), Image.LANCZOS); c.paste(i, (k * w + (w - i.width) // 2, y + (h - i.height) // 2))
    y += h
c.save(out, quality=88); print(c.size)
