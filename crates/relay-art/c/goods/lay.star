# ---- goods put down by the dozen: what goes together, and how it stands on a shelf, lies on a table or fills a crate
ALIAS = {"bread": "loaf", "bun": "roll", "donut": "doughnut", "biscuit": "cookie", "book stack": "books", "open book": "book", "wrench": "spanner", "flashlight": "torch", "lamp": "desk lamp", "extension": "rope", "chips": "fries", "crisp bag": "crisps", "bottle of wine": "wine", "whisky": "spirits", "whiskey": "spirits", "rum": "spirits", "water": "water bottle", "tin": "can", "tuna": "flat can", "sardines": "flat can", "jar": "jam", "honey": "jam", "sugar": "flour", "cereal box": "cereal", "teddy": "teddy bear", "bear": "teddy bear", "robot": "toy robot", "car": "toy car", "train": "toy train", "duck": "rubber duck", "top": "spinning top", "money": "banknote", "cash": "banknotes", "gold": "gold bars", "treasure": "hoard", "chicken": "roast chicken", "roast": "roast chicken", "cup": "mug", "glass": "tumbler", "saucepan": "pot", "frying pan": "pan", "knife": "kitchen knife", "nails": "screws", "saw blade": "saw", "brush": "paintbrush", "paint can": "paint", "paint tin": "paint", "gas can": "jerrycan", "bulb": "light bulb", "fire extinguisher": "extinguisher", "spectacles": "glasses", "telephone": "dial phone", "mobile": "phone", "computer": "laptop", "gauze": "bandage", "tablets": "pills", "medicine bottle": "cough syrup", "violin": "lute", "recorder": "flute", "newspapers": "newspaper", "paper": "page", "sheet": "page", "note": "letter", "ink": "quill", "watch": "pocket watch", "candles": "candle", "tablet box": "medicine", "box": "parcel", "cardboard box": "parcel", "tomatoes": "tomato", "apples": "apple", "potatoes": "potato", "pencils": "pencil"}
SAID = {"on": "new", "off": "new", "lit": "new", "whole": "new", "half eaten": "eaten", "half-eaten": "eaten", "bitten": "eaten", "worn": "used", "dirty": "used", "mouldy": "rotten", "sliced": "cut", "fresh": "new", "shut": "new", "closed": "new", "full": "new", "opened": "open"}
SETS = {
    "grocer": ("rows", ["can", "can", "cereal", "jam", "pickles", "tea", "coffee", "flour", "spice", "flat can", "crisps", "chocolate", "matches", "milk", "soda", "water bottle"]), "pantry": ("rows", ["jam", "pickles", "flour", "can", "spice", "flat can", "tea", "coffee", "jug", "milk bottle", "wine", "cereal"]),
    "household": ("rows", ["detergent", "soap", "toilet roll", "matches", "battery", "light bulb", "spray can", "toothbrush"]), "fruit": ("heap", ["apple", "orange", "pear", "lemon", "tomato", "melon"]), "vegetables": ("heap", ["potato", "onion", "carrot", "pepper", "cucumber", "corn", "cabbage", "garlic"]),
    "baker": ("rows", ["loaf", "round loaf", "roll", "croissant", "baguette", "muffin", "pie", "doughnut", "pretzel", "cookie", "cake"]), "butcher": ("rows", ["ham", "steak", "sausages", "bacon", "roast chicken", "drumstick", "fish"]), "dairy": ("rows", ["cheese wheel", "cheese", "butter", "milk", "milk bottle", "eggs"]),
    "drinks": ("rows", ["soda", "beer", "water bottle", "wine", "milk", "spirits"]), "bar": ("rows", ["spirits", "wine", "spirits", "beer", "bottle", "wine glass", "beer glass", "tumbler"]), "alchemist": ("rows", ["potion", "poison", "flask", "bottle", "mortar", "skull", "candle", "hourglass", "books", "scroll"]),
    "crockery": ("rows", ["plate", "small plate", "bowl", "mug", "teacup", "tumbler", "wine glass", "jug", "teapot"]), "kitchen": ("loose", ["cutting board", "kitchen knife", "loaf", "pot", "bowl", "jug", "egg", "onion", "wooden spoon", "spice", "mug", "tomato"]), "supper": ("loose", ["plate", "bowl", "mug", "fork", "spoon", "table knife", "loaf", "cheese", "roast chicken", "wine", "wine glass", "stew", "candle", "jug"]), "tavern": ("loose", ["tankard", "wooden bowl", "stew", "candle", "jug", "round loaf", "cheese", "ham", "goblet", "coins"]),
    "workshop": ("loose", ["hammer", "screwdriver", "spanner", "pliers", "saw", "chisel", "drill", "tape measure", "toolbox", "paint", "paintbrush", "screws", "bolts", "tape", "torch", "rope", "gear"]), "paint": ("rows", ["paint", "spray can", "paint", "motor oil", "paintbrush"]), "desk": ("loose", ["laptop", "mug", "papers", "pen", "pencil", "book", "books", "desk lamp", "glasses", "folder", "phone", "keyboard", "mouse"]), "study": ("loose", ["books", "book", "candle", "quill", "papers", "map", "scroll", "globe", "magnifier", "hourglass", "compass", "letter", "pocket watch", "skull"]),
    "books": ("rows", ["book row", "book row", "book row", "books", "book row", "globe", "photo frame"]), "chemist": ("rows", ["pills", "medicine", "cough syrup", "medicine", "bandage", "first aid kit", "soap", "poison"]), "medicine": ("loose", ["pills", "medicine", "syringe", "bandage", "thermometer", "cough syrup", "first aid kit"]), "treasure": ("loose", ["coins", "gold bars", "gem", "purse", "ring", "goblet", "hoard", "gold bar", "coin"]), "money": ("loose", ["banknotes", "banknote", "coins", "coin", "purse", "gold bar"]),
    "toys": ("rows", ["teddy bear", "toy car", "blocks", "toy robot", "ball", "spinning top", "doll", "toy train", "puzzle cube", "rubber duck", "drum", "yoyo"]), "playroom": ("loose", ["teddy bear", "toy car", "blocks", "ball", "toy train", "spinning top", "doll", "cards", "dice", "rubber duck", "puzzle cube"]), "music": ("loose", ["flute", "harmonica", "tambourine", "bell", "trumpet", "drum"]), "bathroom": ("rows", ["soap", "toothbrush", "comb", "hand mirror", "perfume", "toilet roll", "pills", "detergent"])}
# What stands on another of its kind, how many high at most, and what a shop has only one or two of beside one another.
STACKS = {"can": 3, "flat can": 5, "matches": 4, "soap": 3, "chocolate": 5, "medicine": 4, "tea": 2, "plate": 6, "small plate": 6, "screws": 4, "tape": 4, "butter": 3, "paint": 2, "cheese wheel": 2, "cereal": 1, "parcel": 2, "gold bar": 4, "banknotes": 5, "crate": 3, "magazine": 6}
ROUND = ["apple", "orange", "pear", "lemon", "tomato", "melon", "onion", "potato", "egg", "ball", "garlic", "pumpkin", "cabbage", "mushroom", "roll", "strawberry", "pepper", "gem", "muffin"]
# Where a container is empty: half its width and depth inside, its floor and its rim; and whether it is round.
HOLDS = {"crate": (.225, .135, .022, .232, False), "basket": (.162, .112, .02, .150, False), "bowl": (.060, .060, .010, .056, True), "wooden bowl": (.060, .060, .010, .056, True), "pot": (.095, .095, .006, .135, True), "pan": (.110, .110, .005, .040, True), "plate": (.085, .085, .010, .012, True), "small plate": (.055, .055, .010, .012, True), "cutting board": (.150, .095, .020, .021, False), "toolbox": (.19, .075, .01, .11, False), "mug": (.030, .030, .01, .08, True), "jug": (.03, .03, .02, .16, True)}
# What a table has one of.
ONE = ["pocket watch", "clock", "alarm clock", "laptop", "desk lamp", "globe", "toolbox", "drill", "typewriter", "hoard", "dial phone", "keyboard", "mouse", "radio", "camera", "skull", "first aid kit", "pot", "cutting board", "roast chicken", "ham", "guitar", "drum", "teddy bear", "tape measure", "phone", "quill", "hourglass", "magnifier", "compass", "glasses", "gold bars", "trumpet"]
def size_(k): return SIZES.get(k) or (.1, .1, .1, 0, 0)
def turned_(R, x, y, z): cx, sx, cy, sy, cz, sz = R; y, z = y * cx - z * sx, y * sx + z * cx; x, z = x * cy + z * sy, z * cy - x * sy; return (x * cz - y * sz, x * sz + y * cz, z)
def turns_(rx, ry, rz): a, b, c = radians(rx), radians(ry), radians(rz); return (cos(a), sin(a), cos(b), sin(b), cos(c), sin(c))
# Where a good goes that turns about its own middle: `at` is where that middle comes.
def about_(k, at, rot): w, d, h, cx, cy = size_(k); x, y, z = turned_(turns_(*rot), cx, cy, h / 2); return (at[0] - x, at[1] - y, at[2] - z) + tuple(rot)
def bag_(r, l):
    l = list(l); o = []
    for i in range(len(l)): o.append(l.pop(int(r.random() * len(l)) % len(l)))
    return o
# As a shop has them: each kind a few beside one another, in rows to the back, one on another where they stand so; its front to the front.
def rows_(tops, kinds, full, r, add):
    left = []; done = 0
    for x0, y0, x1, y1, z, high in tops:
        x = x0 + .006; tries = 0
        for turn in range(400):
            if x >= x1 - .02 or tries >= 14: break
            if not left: left = bag_(r, kinds)
            e = left.pop(); k = e["kind"]; w, d, h, cx, cy = size_(k); w += .003; d += .004; tries += 1
            if h > high - .012 or d > y1 - y0 + .02 or w > x1 - x: continue
            tries = 0; most = 1 if w > .22 else max(1, int((.34 if h > .1 else .26) / w)); one_ = k in ONE or k in ("photo frame", "books", "cake", "flask", "mortar", "candle"); n_ = 1 if one_ else max(1, min(int((x1 - x) / w), 1 + int(r.random() * most * .999) if most > 1 else 1)); deep = 1 if one_ else max(1, min(4 if d < .12 else 2, int((y1 - y0 - .006) / d))); up = min(STACKS.get(k, 1), int((high - .012) / h)); up = 1 if up < 1 else 1 + int(r.random() * up * .999); seed = int(r.random() * 3)
            for i in range(n_):
                gone = 0
                for j in range(deep):
                    if r.random() > full * (1.12 if j else 1.0) and not (e.get("fixed")): continue
                    for q in range(max(1, up - (1 if r.random() < .3 else 0))): add(e, seed, (x + w * (i + .5) + r.uniform(-.0012, .0012) - cx, y0 + .008 + d * (j + .5) + r.uniform(-.0014, .0014) - cy, z + q * h * .996, 0, 0, r.uniform(-1.6, 1.6)))
            x += w * n_ + .004 + (.02 * r.random() if r.random() < .5 else 0); done += 1
    return done
# As they are left lying: turned any way, apart from one another, what is tall to the back.
def loose_(tops, kinds, full, r, add):
    done = 0; had = {}; area = sum_([(t[2] - t[0]) * (t[3] - t[1]) for t in tops]); most = 999 if len(kinds) < 4 else 2 + int(area * 1.6)
    for x0, y0, x1, y1, z, high in tops:
        W, D = x1 - x0, y1 - y0; room_ = W * D * .52 * full; put__ = []; pool = []; at_back = D < .7
        for i in range(90):
            if room_ <= 0: break
            if not pool: pool = bag_(r, kinds)
            e = pool.pop(); k = e["kind"]; w, d, h, cx, cy = size_(k)
            if h > high - .01 or min(w, d) > min(W, D) or had.get(k, 0) >= (1 if k in ONE and most < 999 else most): continue
            for t in range(16):
                a = r.uniform(0, 360) if k in ROUND or max(w, d) < .16 and h < .06 or k in ("coins", "gem") else r.gauss(0, 14) if not e.get("fixed") else 0; ca, sa = cos(radians(a)), sin(radians(a)); hw, hd = abs(ca) * w / 2 + abs(sa) * d / 2, abs(sa) * w / 2 + abs(ca) * d / 2
                if hw * 2 > W or hd * 2 > D: continue
                x = r.uniform(x0 + hw, x1 - hw); y = r.uniform(y0 + hd, y1 - hd)
                if at_back and h > .12: y = y1 - hd - (y1 - hd - y) * .35
                if any([apart_(q, (x, y, ca, sa, w / 2 + .006, d / 2 + .006)) == False for q in put__]): continue
                put__.append((x, y, ca, sa, w / 2, d / 2)); add(e, int(r.random() * 2), (x - cx * ca + cy * sa, y - cx * sa - cy * ca, z, 0, 0, a)); room_ -= w * d; had[k] = had.get(k, 0) + 1; done += 1; break
    return done
def sum_(l):
    o = 0
    for x in l: o += x
    return o
def apart_(p, q):
    dx, dy = q[0] - p[0], q[1] - p[1]
    for ux, uy in ((p[2], p[3]), (-p[3], p[2]), (q[2], q[3]), (-q[3], q[2])):
        far = abs(dx * ux + dy * uy); a = p[4] * abs(ux * p[2] + uy * p[3]) + p[5] * abs(-ux * p[3] + uy * p[2]) + q[4] * abs(ux * q[2] + uy * q[3]) + q[5] * abs(-ux * q[3] + uy * q[2])
        if far > a: return True
    return False
# As they come to lie when they are tipped in: each is a row of balls along its length, and goes where it comes to rest lowest.
def heap_(x0, y0, x1, y1, floor, rim, round_, kinds, full, r, add, above=.55):
    X, Y, W, D = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2; there = []; done = 0; big = 0
    for e in kinds: w, d, h, cx, cy = size_(e["kind"]); big = max(big, min(w, d, h) if e["kind"] in ROUND else sorted([w, d, h])[1])
    base = max(floor, rim - 2.3 * big) if rim - floor > 2.9 * big else floor; top = base + (rim - base) * min(1, full * 1.1); misses = 0; pool = []; along = 0 if W >= D else 90
    for i in range(260):
        if not pool: pool = bag_(r, kinds)
        e = pool.pop(); k = e["kind"]; w, d, h, cx, cy = size_(k); is_round = k in ROUND; s = [w, d, h]; long_ = 0 if w >= d else 1; L = s[long_]; R = (s[1 - long_] + h) / 4 if not is_round else (w + d + h) / 6
        if is_round and L < R * 2.7: L = R * 2
        L = max(L, 2 * R); m = 1 if L < R * 2.6 else min(5, int(L / (2 * R)) + 1); best = None
        if 2 * R > 2.1 * min(W, D): misses += 1; continue
        for t in range(16 if m == 1 else 22):
            a = r.uniform(0, 360) if m == 1 or round_ else along + r.gauss(0, 9) + (180 if r.random() < .5 else 0); ux, uy = cos(radians(a)), sin(radians(a)); hx, hy = R + (L / 2 - R) * abs(ux), R + (L / 2 - R) * abs(uy)
            if hx > W * 1.02 or hy > D * 1.02:
                if t > 12: break
                continue
            x, y = X + r.uniform(-1, 1) * max(0, W - hx), Y + r.uniform(-1, 1) * max(0, D - hy)
            if round_ and pow((x - X) * (x - X) + (y - Y) * (y - Y), .5) + (L / 2 if m > 1 else R) > W * 1.04: continue
            z = base + R
            for j in range(m):
                o = (j - (m - 1) / 2) * ((L - 2 * R) / max(1, m - 1)); px, py = x + ux * o, y + uy * o
                for qx, qy, qz, qr in there:
                    g2 = (qx - px) * (qx - px) + (qy - py) * (qy - py); reach = (qr + R) * .96
                    if g2 < reach * reach: z = max(z, qz + pow(reach * reach - g2, .5))
            if best == None or z < best[2]: best = (x, y, z, a)
        if best == None or best[2] > top + R * (above * 2.6 * (1 - max(abs(best[0] - X) / W, abs(best[1] - Y) / D)) - .15):
            misses += 1
            if misses > 7: break
            continue
        x, y, z, a = best; ux, uy = cos(radians(a)), sin(radians(a))
        for j in range(m): o = (j - (m - 1) / 2) * ((L - 2 * R) / max(1, m - 1)); there.append((x + ux * o, y + uy * o, z, R))
        yaw = a - (90 if long_ else 0); rot = (r.uniform(-75, 75), r.uniform(-75, 75), a) if m == 1 and is_round else (r.uniform(-14, 14), r.uniform(-5, 5), yaw)
        add(e, int(r.random() * 4), about_(k, (x, y, z), rot)); done += 1
    return done
# One call's laying: `tops` are the flat places there are (x0, y0, x1, y1, z, how high it is free above), or None and `holds` a container's name.
def stock_(tops, holds, of, how, full, seed, state, size):
    kinds = []; usual = None
    for f in of:
        if type(f) == "dict": kinds.append(f); continue
        f = f.lower() if f.lower() in SETS or f.lower() in KINDS else ALIAS.get(f.lower(), f)
        if f in SETS: usual = usual or SETS[f][0]; kinds += [{"kind": k} for k in SETS[f][1]]
        else: kinds.append({"kind": f}); usual = usual or ("heap" if KINDS[f]["family"] == "fruit" and tops == None else None)
    r = Rng("stock%d" % seed); all_ = {}; order = []
    def add(e, v, at):
        k = e["kind"]; st = e.get("state") or (state if state in KINDS[k]["states"] else "new"); v = e["seed"] if e.get("fixed") else seed + v; name = "%s|%s|%d|%s" % (k, st, v, e.get("label"))
        if name not in all_: all_[name] = ({"kind": k, "state": st, "seed": v, "color": e.get("color"), "label": e.get("label")}, []); order.append(name)
        all_[name][1].append(at)
    if tops == None:
        w, d, z0, z1, rd = HOLDS[holds]; heap_(-w, -d, w, d, z0, z1, rd, kinds, full, r, add) if (how or usual or "heap") != "loose" and z1 - z0 > .005 else loose_([(-w, -d, w, d, z1, 9)], kinds, full, r, add)
    else:
        how = how or usual or ("rows" if max([t[5] for t in tops] + [0]) < 1.0 else "loose")
        if how == "rows": rows_(tops, kinds, full, r, add)
        elif how == "loose": loose_(tops, kinds, full, r, add)
        else: [heap_(x0, y0, x1, y1, z, z + min(high * .7, .09), False, kinds, full, r, add, above=1.0) for x0, y0, x1, y1, z, high in tops]
    return [all_[k] for k in order]
def good_(kind, state, seed, color, label):
    g = KINDS[kind]["fn"]({"state": state, "seed": seed, "color": color, "label": label, "rng": Rng("%s%d" % (kind, seed)), "kind": kind}); up = SUNK.get("%s|%s" % (kind, state), SUNK.get(kind, 0))
    if up: g["parts"] = [(s, mat, (at[0], at[1], at[2] + up), rot) for s, mat, at, rot in g["parts"]]
    return g
# An asset of one, or of anything that has parts and paint.
def asset_(name, goods, size, lods, collide, hulls):
    a = Asset(name); a.add(goods); p = goods.paint()
    if p: a.texture(p, size=size)
    if collide == "convex": a.done(collide=collide, hulls=hulls, lods="auto" if lods else [])
    else: a.done(collide=collide, lods="auto" if lods else [])
