# A whole character from a concept picture in one file. Its lines were traced off the picture with art_trace.

# ---- the helmet: one egg, blunt at the chin, longer behind
def egg(grow=0):
    ZC, UP, DOWN = .146, .112, .206
    def at(u, v):
        a = u * 2 * math.pi
        # From the chin's flat to the crown, closer together at both ends.
        s = -math.cos(v * math.pi)
        if s >= 0:
            w, z = math.sqrt(max(0, 1 - s * s)), ZC + UP * s
            x, y0, y1 = .099 * w, .113 * w, .126 * w
        else:
            t = -s
            z = ZC - DOWN * t
            x = .099 * math.pow(max(0, 1 - math.pow(t, 2.2)), .56)
            y0 = .113 * math.pow(max(0, 1 - math.pow(t, 3.4)), .55)
            y1 = .126 * math.pow(max(0, 1 - math.pow(t, 1.9)), .62)
        c, q = math.cos(a), math.sin(a)
        k = 1 + grow
        return (x * q * k, (-y0 * c if c > 0 else -y1 * c) * k + .004, (z - .05) * k + .05)
    return solid.surface(at, nu=64, nv=48, close_u=True)

L = {
    "collar_top": ["upperarm_l:0.003@29.8", "upperarm_l:0.002@13.4", "upperarm_l:-0.006@-7.2", "upperarm_l:-0.026@-23.6", "spine_05:0.368@52.3", "spine_05:0.299@39.8", "spine_05:0.210@27.9", "spine_05:0.151@21.4", "spine_05:0.111@17.6!", "spine_05:-0.113@18", "spine_04:0.799@18.2", "spine_04:0.719@21.4", "spine_04:0.643@23.7"],
    "collar_low": ["upperarm_l:0.024@22.6", "upperarm_l:0.023@6.5", "upperarm_l:0.016@-13.3", "spine_05:0.339@62.1", "spine_05:0.289@50.6", "spine_05:0.205@37.8", "spine_05:0.091@27.5", "spine_05:0.003@22.5", "spine_05:-0.081@19.7", "spine_04:0.787@18.9"],
    "collar_thin": ["upperarm_l:0.047@13.8", "upperarm_l:0.039@-7.2", "spine_05:0.288@60.9", "spine_05:0.236@51.6", "spine_05:0.138@38.3", "spine_05:0.003@27.7", "spine_05:-0.096@22.4", "spine_04:0.796@19.5"],
    "swirl": ["upperarm_l:0.076@12.8", "upperarm_l:0.103@3.5", "upperarm_l:0.132@-6", "spine_04:0.889@66.6", "spine_04:0.762@64.1", "spine_04:0.648@55.5", "spine_04:0.594@47", "spine_04:0.615@41.6", "spine_04:0.693@38.1", "spine_04:0.774@37.1", "spine_04:0.831@40.7", "spine_04:0.845@50.3"],
    "swirl_top": ["spine_05:-0.051@65.3", "spine_05:0.045@62", "spine_05:0.099@55.5", "spine_05:0.100@48.2", "spine_05:0.040@37.9", "spine_05:-0.045@30.4", "spine_05:-0.111@25.8", "spine_04:0.778@22.4", "spine_04:0.731@20.8"],
    "arm_front": ["upperarm_l:0.217@78.8", "upperarm_l:0.236@61.6", "upperarm_l:0.268@49.9", "upperarm_l:0.305@41.4", "upperarm_l:0.346@36.9", "upperarm_l:0.402@36.7", "upperarm_l:0.464@37", "upperarm_l:0.539@36.1", "upperarm_l:0.618@33.3", "upperarm_l:0.700@32.9", "upperarm_l:0.763@30.3", "upperarm_l:0.818@15.3", "upperarm_l:0.877@-4.7", "upperarm_l:0.944@-25.6"],
    "arm_front2": ["upperarm_l:0.275@105.7", "upperarm_l:0.283@71.9", "upperarm_l:0.308@55.5", "upperarm_l:0.349@45.1", "upperarm_l:0.408@43.9", "upperarm_l:0.470@44.4"],
    "arm_in": ["upperarm_l:0.117@55.1", "upperarm_l:0.144@40.3", "upperarm_l:0.177@26.4", "upperarm_l:0.217@11.7", "upperarm_l:0.259@-3", "spine_04:0.551@81.3"],
    "arm_in2": ["upperarm_l:0.109@45.6", "upperarm_l:0.133@28.7", "upperarm_l:0.165@14.6", "upperarm_l:0.204@2.6", "upperarm_l:0.235@-5.4"],
    "side": ["upperarm_l:0.345@-3", "spine_04:0.212@90.6", "spine_04:0.098@83.5", "spine_04:-0.144@74.2", "spine_03:0.766@75.4", "spine_03:0.515@66.9", "spine_03:0.346@60.1", "spine_03:0.164@57.6", "spine_03:0.018@54.9", "spine_03:-0.126@51", "spine_02:0.770@44.4", "spine_02:0.960@35"],
    "side_low": ["upperarm_l:0.538@-10.5", "spine_03:0.270@94", "spine_03:0.019@95", "spine_02:0.793@91.8", "spine_02:0.483@84.2"],
    "side_top": ["spine_03:0.466@84.2", "spine_03:0.472@81.2", "spine_03:0.406@67.3", "spine_03:0.333@60.3"],
    "elbow": ["upperarm_l:0.885@54.9", "upperarm_l:0.887@47.2", "upperarm_l:0.927@-6.1", "upperarm_l:1.000@-30.7"],
    "fore_a": ["upperarm_l:0.994@57.8", "upperarm_l:1.080@30.1", "lowerarm_l:0.215@22.4", "lowerarm_l:0.229@6.5"],
    "fore_b": ["lowerarm_l:0.147@70.3", "lowerarm_l:0.240@33.1", "lowerarm_l:0.255@28.6", "lowerarm_l:0.368@7.3", "lowerarm_l:0.515@-1.4", "lowerarm_l:0.543@-2.5", "lowerarm_l:0.689@0.8", "lowerarm_l:0.765@4.5"],
    "cuff": ["lowerarm_l:0.873@83.2", "lowerarm_l:0.834@35.2"],
    "cuff_b": ["lowerarm_l:0.863@30.8"],
    "plate_side": ["spine_05:0.03@17", "spine_04:0.74@13", "spine_04:0.68@12", "spine_04:0.35@8"],
    "plate_mid": ["spine_05:0.34@0", "spine_05:0.09@0", "spine_04:1.03@0", "spine_04:0.74@0", "spine_04:0.66@0", "spine_04:0.30@0"],
    "clasp": ["spine_05:0.16@18", "spine_05:0.31@8", "spine_05:0.34@-1"],
    "throat": ["spine_05:0.62@0", "spine_05:0.34@0"],
    "bust": ["spine_03:0.51@60", "spine_03:0.45@49", "spine_03:0.43@38", "spine_03:0.51@26", "spine_03:0.65@19", "spine_03:0.89@13"],
    "filigree": ["spine_03:0.40@52!", "spine_03:0.41@38", "spine_03:0.50@26", "spine_03:0.77@15!", "spine_03:0.44@20", "spine_03:0.22@22", "spine_02:0.96@32!", "spine_03:0.15@43", "spine_03:0.29@50"],
    "hook": ["spine_03:0.02@55!", "spine_02:0.69@72!", "spine_02:0.82@75", "spine_02:0.95@72"],
    "band": ["spine_02:0.77@-44", "spine_02:0.68@-38", "spine_02:0.69@-15", "spine_02:0.69@2"],
    "scroll": ["spine_02:0.45@82", "spine_02:0.53@77", "spine_02:0.53@65", "spine_02:0.41@55", "spine_02:0.20@48", "spine_01:0.92@45", "spine_01:0.62@45", "spine_01:0.37@46", "spine_01:0.14@47"],
    "scroll_in": ["spine_02:0.20@79", "spine_02:0.33@73", "spine_02:0.34@64", "spine_02:0.22@55", "spine_02:0.13@51"],
    "stem": ["spine_02:0.78@90", "spine_02:0.46@84", "spine_02:0.09@78", "spine_01:0.91@69", "spine_01:0.87@65", "spine_01:0.55@55", "spine_01:0.14@47", "pelvis:0.86@48"],
    "hip_out": ["spine_01:1.03@91", "spine_01:0.74@77", "spine_01:0.69@75", "spine_01:0.31@66", "pelvis:0.97@65", "pelvis:0.39@62", "pelvis:0.20@61"],
    "hip_in": ["spine_01:0.97@98", "spine_01:0.71@83", "spine_01:0.61@78", "spine_01:0.23@70", "pelvis:0.83@71", "pelvis:0.73@71!", "pelvis:0.73@80", "pelvis:0.52@87", "pelvis:0.17@91", "thigh_l:-0.06@74", "thigh_l:0.01@77"],
    "front": ["spine_02:0.66@30", "spine_02:0.33@28", "spine_01:0.92@25", "spine_01:0.50@25", "spine_01:0.11@26", "pelvis:0.72@33", "pelvis:0.22@43", "pelvis:-0.01@50", "pelvis:0.19@56", "pelvis:0.50@59", "pelvis:0.82@57"],
    "vee": ["pelvis:0.71@33", "pelvis:0.22@19", "pelvis:-0.26@2", "pelvis:-0.35@-1"],
    "vee_in": ["pelvis:0.26@-18", "pelvis:0.19@-2"],
    "pleat1": ["spine_01:0.90@62", "spine_01:0.77@46"],
    "pleat2": ["spine_01:0.07@62", "spine_01:0.29@50"],
    "pleat3": ["pelvis:0.58@62", "spine_01:0.09@49"],
    "pleat4": ["spine_01:0.58@55", "spine_01:0.45@46"],
    "strap": ["thigh_l:-0.06@74", "pelvis:-0.10@84", "thigh_l:-0.04@40", "thigh_l:0.02@30", "thigh_l:0.05@22", "thigh_l:0.07@9", "thigh_l:0.07@-10"],
    "strap2": ["thigh_l:-0.00@62", "thigh_l:-0.00@46", "thigh_l:-0.01@31"],
    "thigh_a": ["thigh_l:0.02@30", "thigh_l:0.09@20", "thigh_l:0.13@16", "thigh_l:0.20@4", "thigh_l:0.20@2", "thigh_l:0.27@-15", "thigh_l:0.28@-19"],
    "thigh_b": ["thigh_l:0.06@21", "thigh_l:0.13@10", "thigh_l:0.14@8", "thigh_l:0.21@-5", "thigh_l:0.23@-10", "thigh_l:0.26@-18"],
    "thigh_c": ["thigh_l:0.09@75", "thigh_l:0.15@55", "thigh_l:0.20@43", "thigh_l:0.27@32", "thigh_l:0.28@31", "thigh_l:0.35@22", "thigh_l:0.36@20", "thigh_l:0.43@13", "thigh_l:0.51@6", "thigh_l:0.55@2", "thigh_l:0.63@-5", "thigh_l:0.70@-13", "thigh_l:0.72@-15"],
    "thigh_d": ["thigh_l:0.27@31", "thigh_l:0.32@9", "thigh_l:0.36@-13", "thigh_l:0.37@-23"],
    "thigh_e": ["thigh_l:0.41@15", "thigh_l:0.39@8", "thigh_l:0.43@-17", "thigh_l:0.43@-23"],
    "hip_edge": ["spine_01:1.06@90", "spine_01:0.73@76", "spine_01:0.61@73", "spine_01:0.21@64", "spine_01:0.07@63", "pelvis:0.40@63", "pelvis:0.16@61!", "pelvis:0.46@70", "pelvis:0.37@79", "pelvis:0.03@87", "thigh_l:-0.02@70", "thigh_l:0.05@76", "thigh_l:0.07@78", "thigh_l:0.14@90", "thigh_l:0.18@100!"],
    "hip_back": ["thigh_l:0.10@97", "thigh_l:0.07@92", "thigh_l:0.00@84", "thigh_l:-0.02@81", "pelvis:0.14@93", "pelvis:0.29@91", "pelvis:0.67@81", "pelvis:0.72@71!", "spine_01:0.14@69", "spine_01:0.53@77", "spine_01:0.85@91", "spine_01:0.91@94"],
    "vneck_r": ["thigh_l:0.16@44", "pelvis:-1.73@-7", "pelvis:-1.25@-21", "pelvis:-0.78@-34", "pelvis:-0.42@-43", "pelvis:-0.10@-52"],
    "vneck": ["thigh_l:0.16@-44", "pelvis:-1.73@7", "pelvis:-1.25@21", "pelvis:-0.78@34", "pelvis:-0.42@43", "pelvis:-0.10@52"],
    "pull_b1": ["spine_04:0.52@67", "spine_04:0.56@53", "spine_04:0.57@50", "spine_04:0.60@40", "spine_04:0.60@37", "spine_04:0.50@30", "spine_04:0.17@27", "spine_03:0.83@31"],
    "pull_b2": ["spine_04:0.44@63", "spine_04:0.46@50", "spine_04:0.40@40", "spine_04:0.23@37"],
    "pull_b3": ["spine_04:0.32@66", "spine_04:0.29@55", "spine_04:0.19@44", "spine_04:0.17@42"],
    "pull_b4": ["spine_05:0.02@48", "spine_04:0.88@39", "spine_04:0.82@36", "spine_04:0.66@29", "spine_04:0.33@25"],
    "pull_b5": ["spine_04:0.78@36", "spine_04:0.60@29", "spine_04:0.48@21", "spine_04:0.36@17"],
    "pull_b6": ["spine_04:0.33@7", "spine_04:0.48@14", "spine_04:0.66@20"],
    "pull_u1": ["spine_03:0.63@2", "spine_03:0.61@10", "spine_03:0.54@17"],
    "pull_u2": ["spine_03:0.40@2", "spine_03:0.34@11", "spine_03:0.24@19"],
    "pull_u3": ["spine_03:0.15@-0", "spine_03:0.12@12", "spine_02:1.02@26"],
    "pull_h1": ["pelvis:0.93@72", "spine_01:0.28@75", "spine_01:0.60@87", "spine_01:0.89@106"],
    "pull_h2": ["pelvis:0.86@73", "spine_01:0.16@78", "spine_01:0.35@92", "spine_01:0.37@95"],
    "pull_h3": ["pelvis:0.82@74", "pelvis:1.01@85", "pelvis:1.10@100"],
    "pull_h4": ["pelvis:0.74@77", "pelvis:0.65@89", "pelvis:0.42@99"],
    "pull_w1": ["spine_02:0.47@31", "spine_02:0.59@43", "spine_02:0.86@54", "spine_02:1.02@57"],
    "pull_w2": ["spine_02:0.33@32", "spine_02:0.37@45", "spine_02:0.67@58"],
    "pull_w3": ["spine_02:0.86@92", "spine_02:0.79@88", "spine_02:0.46@82"],
    "pull_s1": ["pelvis:0.11@65", "pelvis:0.23@75", "pelvis:0.04@84", "pelvis:-0.27@88"],
    "rim": ["head:2.18@37", "head:2.02@50", "head:1.81@54", "head:1.55@52", "head:1.18@48", "head:1.11@47", "head:0.77@39", "head:0.72@38", "head:0.47@27", "head:0.30@14", "head:0.27@1", "head:0.33@-11", "head:0.48@-19"],
    "crown": ["head:2.18@37!", "head:2.30@12", "head:2.27@-17", "head:2.13@-39"],
    "crown_up": ["head:2.18@37", "head:2.32@52", "head:2.42@90", "head:2.43@100", "head:2.34@141"],
    "crown_side": ["head:2.07@106", "head:2.11@103", "head:2.25@80", "head:2.29@51"],
    "crown_arc": ["head:2.12@100", "head:2.29@104", "head:2.42@96"],
    "spike_a": ["head:2.18@37", "head:1.99@23", "head:1.74@16", "head:1.44@11"],
    "spike_a2": ["head:2.00@23", "head:2.15@19", "head:2.29@12"],
    "spike_b": ["head:2.30@12", "head:2.18@3", "head:2.02@-6", "head:1.89@-4"],
    "spike_b2": ["head:2.04@-6", "head:2.15@-15", "head:2.22@-24"],
    "arch": ["head:2.29@12", "head:2.41@-0", "head:2.41@-16", "head:2.32@-26", "head:2.19@-26"],
    "ear_a": ["head:1.72@122", "head:1.91@102", "head:1.94@98", "head:1.93@77", "head:1.80@65"],
    "ear_b": ["head:1.11@93", "head:1.02@76", "head:1.18@66", "head:1.33@64"],
    "jaw_seam": ["head:0.78@79", "head:0.87@71", "head:0.74@63", "head:0.43@48", "head:0.33@44"],
    "tear": ["head:1.44@-4", "head:1.16@-3", "head:0.90@0", "head:0.72@2", "head:0.49@2", "head:0.30@4"],
    "tear_l": ["head:0.74@18", "head:0.72@11", "head:0.82@3"],
    "tear_r": ["head:0.86@-0", "head:0.70@-5", "head:0.68@-13"],
    "jaw_out": ["head:0.70@42", "head:0.54@47", "head:0.38@41", "head:0.17@35", "head:0.08@33", "head:-0.17@17", "head:-0.24@-5", "head:0.02@-7"],
}

def turned(a, b, t):
    return [a[k] + (b[k] - a[k]) * t for k in range(3)]

def unit(v):
    n = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return [v[0] / n, v[1] / n, v[2] / n]

def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]

# ---- a shoulder cap: an egg round the joint, cut to the outline the picture has (ways from its middle, to her left)
def cap():
    R = (.072, .070, .080)
    mid = unit([.62, -.42, .10])
    # Its edge: the peak at the neck, down the front to a corner, along the arm, and round behind.
    edge = [[.378, -.320, .869], [.319, -.677, .664], [.171, -.928, .332], [-.017, -1, .011], [-.249, -.930, -.272], [-.214, -.893, -.396], [-.010, -.946, -.323], [.176, -.918, -.356], [.317, -.835, -.449], [.440, -.734, -.517],
        [.651, -.565, -.506], [.796, -.385, -.467], [.906, -.077, -.415], [.90, .30, -.38], [.72, .62, -.30], [.55, .82, -.05], [.42, .78, .45], [.38, .45, .80], [.36, .05, .92]]
    front = [[.502, -.444, .742], [.412, -.745, .524], [.271, -.921, .279], [.177, -.972, .158], [.221, -.975, -.038], [.287, -.921, -.263], [.384, -.800, -.462]]
    plate = front + [[.56, -.66, -.49], [.73, -.44, -.49], [.87, -.10, -.36], [.87, .28, -.32], [.70, .60, -.24], [.54, .80, -.02], [.44, .76, .42], [.44, .45, .74], [.45, .05, .86]]
    def way(a, b, t):
        a, b = unit(a), unit(b)
        w = math.acos(min(1, a[0] * b[0] + a[1] * b[1] + a[2] * b[2]))
        return a if w < .001 else unit([(a[k] * math.sin((1 - t) * w) + b[k] * math.sin(t * w)) for k in range(3)])
    on = lambda d, k=1.0: (d[0] * R[0] * k, d[1] * R[1] * k, d[2] * R[2] * k)
    along = lambda l, m, ring=True: [way(l[i], l[(i + 1) % len(l)], j / m) for i in range(len(l) - (0 if ring else 1)) for j in range(m)] + ([] if ring else [unit(l[-1])])
    def dome(l, k, t):
        return solid.surface(lambda u, v: on(way(mid, l[int(u * len(l) + .5) % len(l)], max(.01, v)), k), nu=len(l), nv=14, close_u=True).thicken(t)
    e, q = along(edge, 4), along(plate, 4)
    gold = solid.tube([on(d, 1.012) for d in e], .0042, closed=True).add(solid.tube([on(d, 1.075) for d in q], .0019, closed=True))
    gold = gold.add(solid.tube([on(way(mid, d, .93), 1.045) for d in along(edge[:5], 6, False)], .0022, cap=True))
    # Ribs between the front edge and the plate.
    for k in range(6):
        t = .42 + k * .10
        a, b = way(edge[2 + int(t * 2)], edge[3 + int(t * 2)], (t * 2) % 1), way(front[3 + int(t * 2)], front[4 + int(t * 2)], (t * 2) % 1)
        gold = gold.add(solid.tube([on(way(a, b, .12), 1.052), on(way(a, b, .9), 1.052)], .0014, cap=True))
    c = [.696, -.712, .093]
    e1 = unit(cross(c, [0, 0, 1]))
    e2 = cross(c, e1)
    disc = lambda f, r, k: solid.tube([on(unit([c[i] + math.tan(math.radians(f)) * (e1[i] * math.cos(math.radians(a)) + e2[i] * math.sin(math.radians(a))) for i in range(3)]), k) for a in range(0, 360, 12)], r, closed=True)
    gold = gold.add(disc(12.5, .0022, 1.092)).add(disc(9.5, .0013, 1.092)).add(solid.ball((.010, .010, .010), at=on(c, 1.045)))
    return dome(e, 1.0, .003).add(dome(q, 1.045, .003)), gold, dome(e, .965, .002)

# ---- ornaments, made looking up out of what they lie on: x to her left, y up
def sun():
    s = solid.cyl(.0175, .006, seg=40).add(solid.tube(path.circle(.0135)[:-1], .0022, closed=True))
    s = s.add(solid.ball((.0085, .0085, .007), at=(0, 0, .004))).add(solid.tube(path.circle(.0092)[:-1], .0012, closed=True).move(at=(0, 0, .005)))
    ray = solid.cyl(.0026, .011, r2=.0009, rot=(-90, 0, 0), at=(0, .0215, .001), seg=8)
    s = s.add(ray.around(18))
    for m in (-1, 1):
        s = s.add(solid.sheet([(m * .007, .015), (m * .0155, .0125), (m * .028, .040)] if m > 0 else [(m * .0155, .0125), (m * .007, .015), (m * .028, .040)], [], .005, at=(0, 0, -.001)))
    return s

def key():
    ring = [(.0145 * math.sin(math.radians(a)), .018 * math.cos(math.radians(a)), .001) for a in range(0, 360, 15)]
    s = solid.tube(ring, .0034, closed=True).add(solid.ball((.006, .008, .005), at=(0, .004, .001))).add(solid.tube([(0, .018, .001), (0, -.018, .001)], .002, cap=True))
    for m in (-1, 1):
        s = s.add(solid.tube([(0, .006, .002), (m * .008, .012, .002), (m * .011, 0, .002), (m * .004, -.008, .002)], .0016, cap=True))
    s = s.add(solid.ball(.0045, at=(0, .022, .001))).add(solid.cyl(.0052, .010, rot=(90, 0, 0), at=(0, -.024, .001), seg=16))
    return s.add(solid.box((.0085, .036, .006), at=(0, -.046, .001), bev=.0015)).add(solid.box((.011, .004, .008), at=(0, -.050, .001), bev=.001))

def beads(n, r, y):
    s = solid.ball(r, at=(0, y, 0), seg=12)
    for k in range(1, n):
        s = s.add(solid.ball((r * (.8 if k % 2 else 1.1), r * (1.5 if k % 2 else 1), r * (.8 if k % 2 else 1.1)), at=(0, y - k * r * 2.1, 0), seg=12))
    return s

def lion():
    s = solid.ball((.012, .013, .007)).add(solid.ball((.007, .006, .008), at=(0, -.004, .004)))
    for a in range(0, 360, 30):
        x, y = math.sin(math.radians(a)), math.cos(math.radians(a))
        s = s.add(solid.ball((.0042, .0042, .004), at=(.0135 * x, .0135 * y, 0), seg=10))
    for m in (-1, 1):
        s = s.add(solid.tube([(m * .010, .004, 0), (m * .019, .001, 0), (m * .0225, -.012, 0), (m * .0215, -.022, 0)], .0021, cap=True))
        s = s.add(beads(7, .0034, -.024).move(at=(m * .0215, 0, 0)))
    return s

def rods():
    s = solid.tube([(0, .055, 0), (0, -.038, 0)], .0016, cap=True).add(solid.tube([(-.029, .003, 0), (.029, .003, 0)], .0016, cap=True))
    for m in (-1, 1):
        s = s.add(solid.cyl(.0027, .044, rot=(90, 0, 0), at=(m * .0105, -.018, 0), seg=12)).add(solid.ball(.0042, at=(m * .0105, .005, 0), seg=12)).add(beads(3, .0036, -.040).move(at=(m * .0095, 0, 0)))
    return s

def hexed():
    o = [(0, .030), (.024, .012), (.024, -.012), (.004, -.030), (-.022, -.004), (-.022, .010)]
    return solid.sheet(o, [], .009, bev=.0012).add(solid.sheet([(x * .72, y * .72) for x, y in o], [[(x * .56, y * .56) for x, y in o][::-1]], .013)).add(solid.sheet([(x * .36, y * .36) for x, y in o], [], .013))

# ---- her body and what she wears, from the skin outward
f = Figure("SK_Saint")
f.human(height=1.78, masc=0, muscle=.4, weight=.25, shoulders=.84, hips=.86, head=.8, neck=.3, arms=1.05, legs=1.09, tris=20000)
SUIT = ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf", "foot", "ball", "neck"]
BOTH = lambda *names: [p for n in names for p in f.line(L[n], both=True)]
SEWN = ["collar_top", "collar_low", "collar_thin", "scroll", "swirl", "side", "side_low", "arm_front", "swirl_top", "bust", "side_top", "arm_in", "fore_a", "thigh_a", "thigh_b", "thigh_c", "clasp", "hook", "stem", "elbow", "hip_edge", "hip_back"]
f.wear("Suit", SUIT, out=.004, folds=1.3, fabric="silk", crease=.017, seams=BOTH(*SEWN), pulls=BOTH(*[k for k in L if k.startswith("pull") and k not in ("pull_b5", "pull_b6")]))
f.gloves("fitted", "Glove", cuff=.02, thick=.0022, stitch=False)

# ---- raised panels, their outlines traced off the picture
front, side = L["front"], L["side"]
f.panel("Hip", "White", L["hip_edge"] + L["hip_back"][1:-1], trim="Gold", both=True, rim=.0042, thick=.003, fine=.006)
f.panel("Flank", "White", ["spine_02:.66@30!", "spine_02:.33@28", "spine_01:.92@25", "spine_01:.50@25", "spine_01:.11@26", "pelvis:.72@33", "pelvis:.22@43", "pelvis:-.01@50", "pelvis:.19@56", "pelvis:.80@56", "spine_01:.37@47", "spine_01:.92@46", "spine_02:.41@55", "spine_02:.60@48!"], trim="Gold", both=True, rim=.0028, thick=.0032)
f.panel("Corset", "White", ["spine_02:.68@0", "spine_02:.66@27!", "spine_02:.33@25", "spine_01:.92@22", "spine_01:.50@22", "spine_01:.11@23", "pelvis:.71@31!", "pelvis:.22@17", "pelvis:-.35@0!", "pelvis:.22@-17", "pelvis:.71@-31!", "spine_01:.11@-23", "spine_01:.50@-22", "spine_01:.92@-22", "spine_02:.33@-25", "spine_02:.66@-27!"], trim="Gold", rim=.0032, thick=.0036)
f.panel("Placket", "White", ["spine_05:.30@0", "spine_05:.16@17!", "spine_04:.74@13", "spine_04:.35@8", "spine_04:.10@6", "spine_04:.10@-6", "spine_04:.35@-8", "spine_04:.74@-13", "spine_05:.16@-17!"], trim="Gold", rim=.0024, thick=.0022)
f.panel("Filigree", "GoldWork", L["filigree"], trim="Gold", both=True, rim=.0032, thick=.0034, fine=.006)

# ---- piping, thick and thin
f.cord("Gold", BOTH("collar_top"), wide=.0085)
f.cord("Gold", BOTH("collar_low"), wide=.0055)
f.cord("Gold", BOTH("scroll"), wide=.009)
f.cord("Gold", BOTH("clasp", "hook", "stem", "elbow", "strap2"), wide=.0055)
f.cord("Gold", BOTH("swirl", "side", "side_low", "arm_front", "strap", "scroll_in"), wide=.0045)
f.cord("Gold", BOTH("arm_front2", "arm_in2"), wide=.0032)
f.cord("Gold", BOTH("collar_thin", "swirl_top", "bust", "side_top", "arm_in", "fore_a", "thigh_a", "thigh_b", "pleat2", "pleat3"), wide=.0036)
f.cord("Gold", BOTH("thigh_c", "thigh_d", "thigh_e", "fore_b"), wide=.0028)
f.cord("Gold", f.line(L["throat"]) + f.line(["spine_05:.34@0", "spine_04:.30@0"]), wide=.0042)

# ---- the helmet: one shell, all its gold laid on it
f.add(egg(), "Helm", at="head+0,0,0", bone="head", hide=True)
f.cord("Gold", f.line(["head:2.29@0", "head:2.18@37", "head:2.02@50", "head:1.81@54", "head:1.55@52", "head:1.18@48", "head:.77@39", "head:.47@27", "head:.27@0"], both=True), wide=.0085, high=.005, on="Helm")
f.panel("Jaw", "GoldWork", ["head:.24@0", "head:.44@26", "head:.74@38", "head:.84@41!", "head:.70@50!", "head:.40@46", "head:.12@37", "head:-.10@20", "head:-.16@0", "head:-.10@-20", "head:.12@-37", "head:.40@-46", "head:.70@-50!", "head:.84@-41!", "head:.74@-38", "head:.44@-26"], trim="Gold", rim=.004, thick=.006, out=.001, on="Helm")
f.panel("Clasp", "Gold", ["head:.20@11!", "head:-.18@9!", "head:-.18@-9!", "head:.20@-11!"], trim="Gold", rim=.002, thick=.0045, on="Helm")
f.cord("Gold", BOTH("crown_up", "crown_side", "crown_arc", "ear_a"), wide=.004, on="Helm")
f.cord("Gold", BOTH("spike_a", "spike_a2"), wide=.0036, on="Helm")
f.cord("Gold", f.line(["head:2.29@12", "head:2.40@0", "head:2.29@-12"]) + f.line(["head:1.50@0", "head:1.20@0"]), wide=.0026, on="Helm")
f.cord("Gold", f.line(L["tear"][2:]), wide=.007, on="Helm")
f.cord("Gold", f.line(["head:.74@18", "head:.70@11", "head:.80@3", "head:1.0@0"], both=True) + f.line(["head:1.22@0", "head:.88@0"]), wide=.0034, on="Helm")
f.cord("White", BOTH("ear_b"), wide=.003, on="Helm")
f.cord("Dark", f.line(["head:.74@66", "head:.43@50"], both=True), wide=.006, on="Helm")

# ---- hands: a white plate over the back of each, two lames of it, edged with gold
HAND = [(-.030, .030), (-.012, .036), (.012, .036), (.030, .030), (.036, .004), (.033, -.022), (.022, -.030), (.012, -.021), (0, -.034), (-.012, -.021), (-.022, -.030), (-.033, -.022), (-.036, .004)]
f.add(solid.sheet(HAND[::-1], [], .003, bev=.0008), "White", at="hand_l:.42@90", bone="hand_l", bend=True, both=True)
f.add(solid.tube([(x, y, .0015) for x, y in HAND], .0016, closed=True).add(solid.tube([(-.014, .030, .003), (-.014, -.012, .003)], .0026, cap=True)).add(solid.tube([(.010, .034, .003), (.010, .002, .003)], .0034, cap=True)), "Gold", at="hand_l:.42@90", bone="hand_l", bend=True, both=True)
f.plate("Cuff_l", "White", trim="Gold", along=["lowerarm_l:.80", "lowerarm_l:.99"], over=["lowerarm_l"], hold="lowerarm_l", face=(0, 0, 1), arc=300, out=.007, thick=.002, rim=.0026, top=[.022, .004, -.004], flare=(.004, 0), fine=.008, both=True)

# ---- what is put on: cowl, caps, ornaments
HOOD = [("-.104,-.02,.02", ".104,-.02,.02"), ("-.106,.02,.09", ".106,.02,.09"), ("-.088,.07,.14", ".088,.07,.14"), ("-.050,.118,.17", ".050,.118,.17")]
f.add(cloth.hang(.20, along=["head+" + a for a, b in HOOD] + ["head+0,.132,.18"] + ["head+" + b for a, b in HOOD[::-1]], on=f, w=.54, flare=-.1, fabric="satin", step=.010, tris=24000), "Cowl", bone="neck_01")
f.add(cloth.scarf(.26, on=f, w=1.0, folds=3, fabric="satin", step=.007, tris=44000, round="neck_01+0,.005,-.03"), "Cowl", bone="spine_05")
dome, rims, lining = cap()
f.add(lining, "White", at="upperarm_l+.020,-.006,-.012", bone="clavicle_l", both=True)
f.add(dome, "Plate", at="upperarm_l+.020,-.006,-.012", bone="clavicle_l", both=True)
f.add(rims, "Gold", at="upperarm_l+.020,-.006,-.012", bone="clavicle_l", both=True)
f.add(solid.sheet([(-.014, .004), (0, .018), (.014, .004), (.004, -.004), (0, -.026), (-.004, -.004)], [], .006, bev=.001), "Gold", at="spine_05:.34@0", bone="spine_05")
f.add(sun(), "Gold", at="spine_04:.02@0", bone="spine_04")
f.add(key(), "Gold", at="spine_03:.46@0", bone="spine_03", bend=True)
f.add(lion(), "Gold", at="spine_02:.50@0", bone="spine_02", bend=True)
f.add(rods(), "Gold", at="spine_01:.55@0", bone="spine_01", bend=True)
f.add(solid.ball((.007, .010, .005)), "Gold", at="spine_01:.81@62", bone="spine_01", both=True)
f.add(solid.ball(.0065), "Gold", at="pelvis:.83@47", bone="pelvis", both=True)
f.add(hexed(), "Gold", at="head+.093,-.045,.158", rot=(90, 0, 62), bone="head", both=True)

for at, r in [(".62@22", .0045), (".52@28", .004), (".46@35", .0045), (".44@43", .0035), (".34@34", .004), (".30@28", .0045), (".20@33", .004), (".42@25", .0035), (".12@32", .003)]:
    f.add(solid.ball((r, r, r * .8)), "Gold", at="spine_03:" + at, bone="spine_03", both=True)

# ---- rings and chains down her right arm
f.add(solid.tube(path.circle(.020)[:-1], .005, closed=True), "Gold", at="upperarm_r+-.0846,-.0256,-.0494", rot=(90, 0, -72), bone="clavicle_r")
f.chain(at="upperarm_r:.27@76", long=.17, link=.020, mat="Gold", name="Arm0")
f.chain(at="upperarm_r:.27@58", long=.13, link=.016, mat="Gold", name="Arm1")
f.add(beads(10, .0056, .02), "Gold", at="upperarm_r:.48@44", bone="upperarm_r")
f.add(solid.box((.034, .009, .008), at=(0, .024, 0), bev=.002).add(solid.tube(path.circle(.014)[:-1], .0036, closed=True)), "Gold", at="upperarm_r:.86@72", bone="upperarm_r")

# ---- cloth
# The drape: cut to the V it hangs from, a third wider than where it hangs, so that it falls in folds.
Z = 1.0605
V = [(.142, .005), (.120, -.015), (.090, -.045), (.054, -.078), (.022, -.100), (0, -.108)]
TOP = [(x, Z + z) for x, z in V] + [(-x, Z + z) for x, z in V[:-1][::-1]]
PINS = [(TOP[i][0] + (TOP[i + 1][0] - TOP[i][0]) * j / 4, TOP[i][1] + (TOP[i + 1][1] - TOP[i][1]) * j / 4) for i in range(len(TOP) - 1) for j in range(4)] + [TOP[-1]]
drape = cloth.sheet([(-.136, .12), (.136, .12)] + TOP, fabric="silk", step=.008, lay=lambda u, v: (u * .60, -.128 + u * u * 1.3, v), on=[f], pin=PINS)
f.add(drape, "Drape", bone="pelvis", swing=True)
f.add(drape.cord("hem", .0032), "Gold")
for m in (-1, 1):
    f.add(drape.cord([(m * .068, Z - .055), (m * .060, Z - .11), (m * .050, Z - .19), (m * .052, Z - .36), (m * .044, Z - .52), (m * .050, .14)], .0022), "Gold")
    f.add(drape.cord([(m * .051, Z - .305), (m * .0535, Z - .325), (m * .051, Z - .345)], .0048), "Gold")
f.add(cloth.hang(1.5, along=["spine_04+-.13,.11,.02", "spine_04+0,.16,.02", "spine_04+.13,.11,.02"], on=f, w=.55, flare=1.8, fabric="silk", step=.018, wind=(-1.6, 1.5, 0), time=5), "Veil", swing=False, bone="spine_04")
f.add(cloth.hang(1.2, along=["pelvis+.16,.03,.03", "pelvis+.10,.15,.05"], on=f, w=.32, flare=2.4, fabric="silk", step=.018, wind=(2.2, -.9, .2), time=5), "Veil", swing=False, bone="pelvis")

# ---- the sword, and the hand closed on it
f.socket("grip_r", "hand_r")
BLADE = (-20, 17, 0)
def hilt():
    s = solid.cyl(.0125, .13, seg=20)
    for t in range(6):
        s = s.add(solid.tube(path.circle(.0132)[:-1], .0016, closed=True).move(at=(0, 0, -.050 + t * .018)))
    # The guard: a block with horns down the blade, one of them up along the hand, scrolls on both faces.
    g = [(-.013, .056), (.013, .056), (.024, .070), (.046, .050), (.036, .092), (.036, .125), (.024, .170), (.015, .142), (0, .128), (-.015, .142), (-.024, .170), (-.036, .125), (-.034, .086), (-.024, .070)]
    s = s.add(solid.sheet(g, [], .026, bev=.003, rot=(90, 0, 0)))
    for m in (-1, 1):
        for w in (-1, 1):
            s = s.add(solid.tube([(w * .004, m * .0135, .070), (w * .018, m * .0135, .082), (w * .025, m * .0135, .105), (w * .018, m * .0135, .122), (w * .008, m * .0135, .112), (w * .012, m * .0135, .100)], .0022, cap=True))
            s = s.add(solid.tube([(w * .030, m * .0125, .115), (w * .022, m * .0125, .152), (w * .012, m * .0125, .128)], .0016, cap=True))
        s = s.add(solid.ball((.007, .005, .010), at=(0, m * .0125, .092)))
    # The pommel: a crown of spikes, the longest outward.
    p = [(-.012, -.060), (.012, -.060), (.017, -.078), (.034, -.100), (.040, -.172), (.020, -.128), (.012, -.150), (.002, -.120), (-.020, -.122), (-.026, -.098), (-.016, -.078)]
    return s.add(solid.sheet(p[::-1], [], .022, bev=.004, rot=(90, 0, 0))).add(solid.tube(path.circle(.0155)[:-1], .004, closed=True).move(at=(0, 0, -.066)))
f.add(hilt(), "Gold", at="grip_r", rot=BLADE)
f.add(solid.sweep("blade", [(0, 0, .125), (0, 0, .55), (0, 0, .97)], .058, scale=lambda t: 1 - .22 * t if t < .9 else (1 - t) * 8 + .01), "Blade", at="grip_r", rot=BLADE)
f.grip("hand_r")

# ---- paint
WHITE = "#f1ede4"
f.texture(tex.body(f) | {
    "Suit": tex.like("satin", color="#d3d1ca", rough=.33, dirt=0, age=0, wear=0),
    "Glove": tex.like("satin", color="#d0cdc6", rough=.33, dirt=0, age=0, wear=0),
    "White": tex.like("porcelain", color=WHITE, wear=0, dirt=.05, age=0),
    "Helm": tex.like("porcelain", color="#f4f1ea", rough=.3, wear=0, dirt=0, age=0),
    "Cowl": tex.like("silk", color="#f3efe6", dirt=0, age=0, wear=0),
    "Drape": tex.like("satin", color="#dedbd2", rough=.3, dirt=0, age=0, wear=0),
    "Veil": tex.like("silk", color="#d9d0b8", dirt=.02, age=.1, wear=0).add(tex.engrave("plain", border=["line", "line"], size=.5, line=.005, wide=.04)),
    "Blade": tex.like("porcelain", color="#c9cfcf", wear=0, dirt=0, age=0),
    "Dark": tex.like("iron", dirt=.4),
    "Gold": tex.like("gold", wear=.05, dirt=.25),
    "Plate": tex.like("gold", wear=.25, dirt=.12),
    "GoldWork": tex.like("gold", wear=.08, dirt=.4).add(tex.engrave("filigree", metal="gold", size=.035, line=.0014, high=1)),
}, size=4096)
f.done()

# ---- she stands
c = f.clip("Stand", loop=True)
c.idle(6, stance="relaxed")
c.key(0, "head", (10, 0, 18), add=True)
c.key(0, "upperarm_r", (0, -5, 0), add=True)
c.key(0, "upperarm_l", (0, 3.5, 0), add=True)
c.key(0, "neck_01", (14, 0, 0), add=True)
c.key(0, "thigh_l", (0, 4, 0), add=True)
c.key(0, "thigh_r", (0, 2, 0), add=True)
c.key(0, "neck_02", (0, -4, 0), add=True)
for b in ["spine_01", "spine_02", "spine_03", "spine_04"]:
    c.key(0, b, (0, 0, -5), add=True)
c.key(0, "lowerarm_r", (16, 10, 0), add=True)
c.key(0, "hand_r", (22, -27, 10), add=True)

# ---- the picture: cliffs out of focus behind her, a warm light on her back, a thin halo, embers
for k, (w, h, seed) in enumerate([(1.6, 6.5, 3), (1.4, 6.5, 8)]):
    c = Asset("SM_Cliff%d" % k)
    c.add(world.rock((w, 1.4, h), kind="cliff", seed=seed, rough=.8), "Rock")
    c.texture({"Rock": tex.like("stone", color="#6d6152")}, size=2048).done()
s = Asset("SM_Shard")
s.add(world.rock((.16, .12, .22), seed=5, rough=.7), "Rock")
s.texture({"Rock": tex.like("stone", color="#6d6152")}, size=512).done()
# Sparks along the halo: small ones, more of them near it.
k = Asset("SM_Sparks")
def rnd(i, j):
    x = math.sin(i * 12.9898 + j * 78.233) * 43758.5453
    return x - math.floor(x)
sparks = solid.ball(.001, at=(0, 0, .232), seg=6)
for i in range(420):
    a, q = 6.2832 * rnd(i, 1), rnd(i, 2)
    r = .232 + (q * q * q) * .09 * (1 if rnd(i, 3) < .65 else -.6)
    size = .0007 + .0019 * rnd(i, 4) * rnd(i, 5)
    sparks = sparks.add(solid.ball(size, at=(r * math.cos(a), (rnd(i, 6) - .5) * .02, r * math.sin(a)), seg=6))
k.add(sparks, "Spark").done()
material("Spark", glow="#ffb45a", power=60)
render("Mist", of=[{"of": "SK_Saint", "clip": "Stand", "time": 1.6}, {"of": "SM_Sparks", "at": [.089, .153, 1.779], "yaw": -39}, {"of": "SM_Cliff0", "at": [1.52, 3.66, -1.6]}, {"of": "SM_Cliff1", "at": [3.72, 2.31, -1.6], "yaw": 40},
    {"of": "SM_Shard", "at": [2.1, 1.75, 1.12], "yaw": 30}, {"of": "SM_Shard", "at": [1.9, 1.6, .72], "yaw": 130, "scale": .6}, {"of": "SM_Shard", "at": [2.3, 1.7, 1.5], "yaw": 230, "scale": .5}],
  light="none", background={"mood": "clouds", "color": "#aaa898", "dark": "#3a362c", "power": 1.0}, haze={"much": .05, "color": "#b2bcae", "ahead": .5, "uneven": .7},
  camera={"from": [-1.836, -2.236, 1.185], "to": [-.026, -.013, 1.247], "lens": 85, "fstop": 4.5, "focus": [-.03, -.1, 1.45]}, size=[784, 1311], samples=128, tone="agx", bloom=.6, vignette=.4, exposure=-.15, grade={"contrast": .3, "warm": .12},
  lights=[{"area": [.05, .25, 2.9], "to": [0, .02, 1.7], "size": .35, "power": 26, "color": "#fff4e0"}, {"area": [1.25, -1.6, 2.4], "to": [0, 0, 1.35], "size": .7, "power": 44, "color": "#fff0d6"}, {"area": [-1.6, .3, 3.2], "to": [0, 0, 1.4], "size": .5, "power": 24, "color": "#fff0d2"}, {"area": [1.35, .95, 2.5], "to": [0, 0, 1.4], "size": .6, "power": 120, "color": "#ffdfb0"}, {"area": [-.7, 1.7, 2.2], "to": [0, 0, 1.3], "size": .6, "power": 120, "color": "#ffe6c0"},
    {"area": [-.6, -2.6, .7], "to": [0, 0, 1.3], "size": 1.4, "power": 8, "color": "#cdd6cc"}, {"area": [.8, 1.85, 5.5], "to": [2.0, 3.4, .8], "size": 2.0, "power": 330, "color": "#e8dcc0"}],
  motes=[{"kind": "embers", "many": 160, "size": .4, "blur": .4, "glow": 2.0}], halo={"at": "head+.08,.20,.045", "r": .232, "width": 1.5, "color": "#ff9c36", "power": 60})
material("Veil", like="silk", sheer=.35)
material("Suit", like="silk")
material("Cowl", like="silk")
material("Drape", like="silk")
