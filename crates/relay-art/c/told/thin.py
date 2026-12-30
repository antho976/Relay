#!/usr/bin/env python3
"""thin.py: takes out of tools.json, which every agent pays for every time, what no agent needs. Run it again after other branches changed tools.json
(take theirs whole, then this): what is thin already stays as it is; a phrase that is no longer there is named, for somebody to look at.
A tool's arguments are never touched: service/asked.c reads them, and an unknown one is answered with the right one's name."""
import hashlib, json, os, sys
AT = os.path.join(os.path.dirname(os.path.realpath(__file__)), "tools.json")
# One phrase for what nearly every tool said of the same argument.
SAME = {
    "Recipe file (.star), relative to the worktree": ".star",
    "Recipe (.star) or model file (.glb, .gltf), relative to the worktree": ".star, .glb or .gltf",
    "A .glb, an .fbx or a recipe, relative to the worktree": ".star, .glb or .fbx",
    "Asset names; all when left out": "Left out: all",
    "Which figure of a recipe; not needed when there is one": "Where a recipe has several",
}
# What a tool says of itself: (the first letters of the sha256 of what this replaces, the short text). Where another branch wrote it anew, neither is there, and it is named.
SAID = {
    "art_spec": ("2eecd3ce", "How to write a recipe and use these tools. Read it once first with no topic: it leads to the page for what you make. topic: a page, several (\"clay photo textures\"), or any words (\"a torn sail\", \"tex.stamp\")."),
    "art_build": ("847896d7", "Builds a recipe's assets and figures and checks them: what fails first, with the recipe's line and the fix."),
    "art_check": ("b9dff993", "All there is to know of a model file and what is wrong where (holes, thin walls, pieces through each other, UVs, pictures), or a recipe's game checks."),
    "art_query": ("63571b57", "Numbers instead of pictures. q is one of {\"bbox\": asset}, {\"clearance\": [a, b]}, {\"section\": [asset, z]}, {\"ray\": {\"from\": [x,y,z], \"dir\": [x,y,z]}}, {\"at\": [x,y,z]}, {\"height\": [x,y]}, {\"layout\": true}, {\"physics\": asset | true}, {\"texels\": asset}; of parts and bodies {\"parts\": asset}, {\"sizes\": figure}, {\"fit\": [a, b]}, {\"sweep\": [a, b], \"clip\"}, {\"sym\": asset}, {\"see\": part, \"turn\"} (art_spec topic review)."),
    "art_where": ("42119d95", "Which recipe line made the surface nearest a point (metres, Z up; where the level has things, there)."),
    "art_view": ("cb1e0dcc", "A quick look at a model: one sheet of small pictures, and in words what is amiss and where. overlay, one or a list: lit, clay (form only), color, normal, rough, metal, ao, emit, uv, stretch, texels, faces (turned wrong: magenta), parts, all, or faults (what art_check finds, where). from, one or a list: front back left right top below, 3/4, 3/4 back, +x, [turn, tilt], \"photo:<name>\". near: [x, y, z], the name of a part, mark or photo point, or a list: close up. photo: \"photo/1.jpg\": its outline on the model; near=[x, y] its pixels. light: studio day grazing flat. away: metres, as large as in the game. With recipe= and asset= alone: a 2x2 sheet (overlay also materials wear dirt textured maps height edge)."),
    "art_diff": ("63c67010", "What changed between two recipe files, per asset; b: \"HEAD\" (git's) or \"snap\" (the last art_snap) is the recipe itself before."),
    "art_export": ("50e0c45a", "Writes .glb files and manifest.json into dir, all or nothing; refuses while a check fails that accept does not name with a reason. engine: unreal (the default), godot (into its project), web, any (Blender, three.js, a viewer: each .glb whole)."),
    "art_rig": ("4b2a329d", "What a figure or anything with bones is, and what is wrong with it. clip: that clip measured (sliding feet, joints, hands in the body, loop, ground speed). bones + times: where those are. contacts: [{\"a\": \"hand_r\", \"b\": \"grip+0,0.02,0\", \"from\": s, \"to\": s, \"within\": m}]."),
    "art_film": ("bcb95077", "A clip in clay, to judge a move by: a strip of frames, a row a view. Painted and lit: art_render with sheet or video. paint: materials, weights, bones. follow: a travelling body stays in the middle. No clip: the figure standing. figure may be an effect: its loop."),
    "art_render": ("28fb3648", "A finished picture, path traced: a recipe's render(..) by name, `of` an asset, or a file. Its options: art_spec topic render; mood to grade: atmosphere; effects; set, many alike on a sheet: sets. draft=true: a look in a second. Answers with findings to act on."),
    "art_effect": ("7cffa17b", "Smoke, fire, a blast, magic as a flipbook for the game, from a real simulation, with no recipe: art_spec topic atmosphere more."),
    "art_show": ("ab1bc1d4", "Puts a model before the person, live, in the Viewport tab of their window. No picture comes back. Call it at each real step; it then follows art_build by itself. of: a name or a list. pins: [{\"on\": part or bone, \"text\"}] or {\"at\": [x,y,z], \"text\"}. before: true: a before/after slider."),
    "art_convert": ("1c12c784", "Writes a .glb (or .obj, faces of four kept) from a .glb, an .fbx or a recipe's figure, with bones, clips and face shapes. turn: degrees round Z. small: packed for phones and the web. A picture to .ktx2: pictures, fine 1 to 100. A recipe that put() things: one .glb of the whole place."),
    "art_adopt": ("d2322199", "A model no recipe made (AI-made, sculpted, scanned, bought) as a game asset in one call: mended, upright, thinned, new UVs, its look baked over without painted-in light, LODs, collision, checks, export; and a recipe to go on in (art_spec topic adopt). path may be a picture where art.toml has a [generate] command."),
    "art_match": ("1579cd41", "Holds a model against photographs of it (or a sketch, a painting) instead of your eye: finds each picture's camera, says the five worst places of the outline, which way and how far to move them, colour and a score. Start with it when there is a reference: with points by name and no path it gives the cameras and those places in metres (art_spec topic photo). Unsure of the camera? points, box, polygon, mask, turn, tilt. A posed figure: landmarks {\"head_top\": [x, y], ..}, clip, time. mine: a finished picture instead of a model."),
    "art_trace": ("3a1402f5", "Lines drawn on a reference picture become places on a figure's body, for f.line, f.cord, f.panel and at=. The camera: joints={\"head\": [x, y], \"upperarm_l\": .., \"hand_r\": ..}, four or more. lines={\"collar\": [[x, y], [x, y, \"!\"], ..]}, pixels or shares, \"!\" a corner. Before what hangs over the body is on it (art_spec topic review more)."),
    "art_review": ("d40f1dcf", "The gate before you call work done: every check, what no number shows (flicker, parts through each other over the clips, flat paint, jumping LODs, cost), at most ten findings with the fix, a verdict, and one sheet. Look at the sheet too."),
    "art_brief": ("da51727a", "What a piece must be, kept in the worktree and checked by art_review; art_export refuses while it is unmet. set: {reference, must: [..], size, tris, clips, score}. met: {must-have: {\"part\" | \"material\" | \"bone\" | \"clip\" | \"region\": name}}. drop: {must-have: why}. None: how it stands."),
    "art_snap": ("0a23b544", "Remembers what a recipe makes and says what changed since, with pictures; meant: what you changed on purpose, the others are marked not_meant. Before and after an edit of a recipe that makes several things."),
}
# The same of a tool's argument, tool.argument; "" is no text at all.
ARGS = {
    "art_check.beside": ("667c53c5", "Another model file, for the distance both ways"),
    "art_check.size": ("016f9a25", "[wide, deep, high] metres asked for"),
    "art_check.more": ("2a1e1361", "Every place of a finding by its name, parts, skins, all"),
    "art_view.recipe": ("a7e70cbf", ""),
    "art_view.more": ("7d2b6824", "With faults: these checks alone, every place"),
    "art_view.across": ("c52a524b", "Metres near shows (photo: its pixels)"),
    "art_view.at": ("8df1659e", "The picture's middle"),
    "art_export.small": ("0c173ab5", "Light: art_spec small"),
    "art_convert.small": ("0c173ab5", "Light: art_spec small"),
    "art_export.together": ("ec91bbf6", "web: one file of this name"),
    "art_export.accept": ("1e7c77bc", "Failing checks to leave; mend them first"),
    "art_rig.timing": ("84d7add7", "With clip: when each part starts, peaks, stops"),
    "art_rig.tree": ("fcc5699e", "Every bone, over 90 too"),
    "art_film.views": ("5a8e365b", "front side top back solid, degrees: 40, 60/-30 from below"),
    "art_film.onion": ("3dc70ff0", "All frames over each other"),
    "art_film.near": ("adc0ae3d", "A bone, or [bone, metres]"),
    "art_film.shutter": ("86f017e0", "Blur, .5 as in film"),
    "art_film.size": ("b7d9f36c", "Pixels of one picture, 260"),
    "art_film.out": ("43e5c95d", "A .png (video: .mp4)"),
    "art_film.video": ("e81f7c3c", ".mp4 too"),
    "art_render.crop": ("0179aa34", "[left, top, wide, high], pixels or shares"),
    "art_render.zoom": ("3e870ad2", "crop so many times finer"),
    "art_render.beside": ("b903194e", "A reference: its same part at the left"),
    "art_render.draft": ("621ab697", ""),
    "art_render.cut": ("149f0ea3", "Metres: all above taken off"),
    "art_render.fresh": ("d73ed127", "Again though nothing changed"),
    "art_effect.size": ("e12fd6bd", "The sheet's longer side, 2048"),
    "art_show.note": ("2e77226a", "One line: what to look at"),
    "art_show.reference": ("d642bf8d", "A picture to hold it against"),
    "art_adopt.up": ("326a01e1", "Which way of it is up; z"),
    "art_adopt.only": ("cc884421", "One material's faces"),
    "art_adopt.unlit": ("35c77a10", "0 keeps the painted light; 1"),
    "art_adopt.skin": ("93d7f66e", "One new closed skin over it"),
    "art_adopt.origin": ("cdb96d5a", "{by, licence, seed, from}"),
    "art_adopt.seeds": ("ef918c49", "Of a picture: how many to make, minutes each"),
    "art_match.reference": ("bdcfa89f", "\"refs/a.jpg\", or a list, or {\"path\", \"turn\": 90, \"points\", \"camera\", \"box\", \"mask\", ..}: turn about: 0 front, 90 its left, 180 back"),
    "art_match.points": ("8ba2c8d5", "[{\"photo\": [x, y], \"model\": [x, y, z]}, ..], four or more. Without path: {\"beak\": {\"1\": [812, 455], \"3\": [640, 470], \"x\": 0}, \"ear_l\": ..}"),
    "art_match.camera": ("0c43fc88", "Its name to keep; \"new\" finds it again"),
    "art_match.near": ("1fdf5f30", "Close up: a number of the answer's outline, [x, y] on the photo, a list"),
    "art_match.across": ("02b61b95", "Pixels of the photo near shows"),
    "art_match.against": ("528cdbbf", "An earlier match's id, or false"),
    "art_match.outline": ("475a32e3", "With points by name: each photo's outline"),
    "art_trace.on": ("b1229336", "Parts or materials it lies on"),
}
def thin(tools):
    left = []
    def walk(o, top=False):
        if isinstance(o, list):
            for x in o: walk(x)
        if not isinstance(o, dict): return
        # An argument may have any name, these too: only a schema's own words go.
        if o.get("type") == "object" and o.get("additionalProperties") is False: del o["additionalProperties"]
        if o.get("required") == []: del o["required"]
        if isinstance(o.get("description"), str): o["description"] = SAME.get(o["description"], o["description"])
        for x in o.values(): walk(x)
    of = lambda text: hashlib.sha256(text.encode()).hexdigest()[:8]
    for t in tools:
        walk(t["inputSchema"])
        for key, (was, now), o in [(t["name"], SAID.get(t["name"], (None, None)), t)] + [(k, v, t["inputSchema"]["properties"].get(k.split(".")[1], {})) for k, v in ARGS.items() if k.split(".")[0] == t["name"]]:
            said = o.get("description", "")
            if was is None: left.append(f"{key}: a new tool, not thinned"); continue
            if said == now: continue
            if of(said) != was: left.append(f"{key} says something new; shorten it here: {said[:90]}"); continue
            if now: o["description"] = now
            else: del o["description"]
    return left
if __name__ == "__main__":
    text = open(AT, encoding="utf-8").read()
    tools = json.loads(text)
    names = [(t["name"], sorted(t["inputSchema"]["properties"])) for t in tools]
    left = thin(tools)
    assert names == [(t["name"], sorted(t["inputSchema"]["properties"])) for t in tools]
    new = json.dumps(tools, ensure_ascii=False, separators=(",", ":"))
    open(AT, "w", encoding="utf-8").write(new)
    print(f"{len(text)} letters, now {len(new)}")
    for l in left: print(l)
    sys.exit(bool(left))
