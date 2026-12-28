#!/usr/bin/env python3
"""thin.py: takes out of tools.json, which every agent pays for every time, what no agent needs. Run it again after other branches changed tools.json
(take theirs whole, then this): what is thin already stays as it is; a phrase that is no longer there is named, for somebody to look at.
A tool's arguments are never touched: service/asked.c reads them, and an unknown one is answered with the right one's name."""
import json, os, sys
AT = os.path.join(os.path.dirname(os.path.realpath(__file__)), "tools.json")
# One phrase for what nearly every tool said of the same argument.
SAME = {
    "Recipe file (.star), relative to the worktree": ".star",
    "Recipe (.star) or model file (.glb, .gltf), relative to the worktree": ".star, .glb or .gltf",
    "A .glb, an .fbx or a recipe, relative to the worktree": ".star, .glb or .fbx",
    "Asset names; all when left out": "Left out: all",
    "Which figure of a recipe; not needed when there is one": "Where a recipe has several",
}
# The list of topics is the last thing of art_spec("core"), with what each costs, and of the answer to a topic that is none: here a few of them.
SPEC = "The recipe API and these tools: read once before writing a recipe. It ends in the list of topics (figures, solids, cloth, textures, clips, render ..), each to be read before that kind of work. New to it: topic start, a person and a prop whole."
# Of one tool: (what it says, what says the same shorter).
SAID = {
    "art_build": [
        ("Builds a recipe's assets and figures through the cache and checks them: one line per asset or clip (ok, tris, cached, ms), failures with the recipe line and the fix.",
         "Builds a recipe's assets and figures (what did not change is not built again) and checks them: a line per asset or clip, what fails first, with the recipe line and the fix."),
    ],
    "art_view": [
        (" use art_query first.", " art_query is cheaper."),
    ],
    "art_query": [
        ("{\"at\": [x,y,z]}, {\"layout\"", "{\"at\": [x,y,z]}, {\"height\": [x,y]}, {\"layout\""),
    ],
    "art_render": [
        ("Everything else is render()'s options (art_spec topic render): of, light, lights, env, camera, size, sizes, mats, floor, background, tone, exposure, bloom, sheet, out; and topic atmosphere: mood (saint, hero, forge, moonlit, crypt, battle: a whole look in a word), haze, smoke, rays, motes, halo, grade; topic effects: orbs, beams, lightning, auras, trails; draft",
         "Everything else is render()'s options (art_spec topic render); mood (saint, hero, forge, moonlit, crypt, battle: a whole look in a word), haze, smoke, rays, motes, halo, grade: topic atmosphere; effects (orbs, beams, lightning, auras, trails): topic effects; draft"),
    ],
    "art_rig": [
        ("What a character or anything with bones is, and what is wrong with it: a .glb, an .fbx or a recipe's figure. ", "What a character or anything with bones is, and what is wrong with it. "),
    ],
    "art_match": [
        (" art_spec topic review.", " More: art_spec topic review."),
    ],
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
    for t in tools:
        walk(t["inputSchema"])
        if t["name"] == "art_spec": t["description"] = SPEC
        for was, now in SAID.get(t["name"], []):
            if now in t["description"]: continue
            if was not in t["description"]: left.append(f"{t['name']} no longer says: {was[:90]}"); continue
            t["description"] = t["description"].replace(was, now)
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
