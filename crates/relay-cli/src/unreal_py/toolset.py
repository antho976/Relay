# ue_toolset: Epic's own toolsets (UE 5.8+), through the editor's ToolsetRegistry. Actions: find,
# describe, call, poll. The registry's schemas are megabytes of JSON, so only signatures leave the
# editor, and a call's arguments are checked against its schema here, before the engine sees them.
import base64
import re

LIMIT = int(ARGS.get("limit") or 20000)
SHAPES = {"vec": ("x", "y", "z"), "rot": ("pitch", "yaw", "roll"), "vec2": ("x", "y"), "color": ("r", "g", "b", "a")}
PLAIN = {"string": "str", "number": "num", "integer": "int", "boolean": "bool"}


def registry():
    r = getattr(unreal, "ToolsetRegistry", None)
    if r is None or not r.is_available():
        raise RuntimeError("this editor has no ToolsetRegistry (UE 5.8+ with the ToolsetRegistry and AllToolsets plugins, on by default from 5.9): use ue_python instead")
    return r


def index(fresh=False):
    """{full tool name: (toolset, schema)}, kept in the editor between calls."""
    state = relay_state()
    if fresh or not getattr(state, "toolset_index", None):
        sets = json.loads(registry().get_all_toolset_json_schemas())
        state.toolset_index = {t["name"]: (s["name"], t) for s in sets for t in s["tools"]}
        state.toolset_about = {s["name"]: first_sentence(s.get("description")) for s in sets}
    return state.toolset_index


def first_sentence(text, limit=160):
    text = " ".join((text or "").split())
    text = re.split(r"(?<=[.!?]) ", text)[0]
    return text if len(text) <= limit else text[:limit - 1] + "…"


def short(name):
    """EditorToolset.LevelToolset.TraceWorld -> LevelToolset.TraceWorld"""
    return ".".join(name.split(".")[-2:])


def shape(schema):
    props = tuple((schema.get("properties") or {}))
    if props == ("refPath",):
        return "ref"
    for name, keys in SHAPES.items():
        if props == keys:
            return name
    if props == ("translation", "rotation", "scale3D"):
        return "xform"
    return None


def type_of(schema, depth):
    """One type as short text; nested structs are spelled out `depth` levels down."""
    if not isinstance(schema, dict):
        return "any"
    if "enum" in schema:
        values = [str(v) for v in schema["enum"]]
        return "|".join(values[:12]) + ("|…%d more" % (len(values) - 12) if len(values) > 12 else "")
    if schema.get("type") == "array":
        return type_of(schema.get("items") or {}, depth) + "[]"
    known = shape(schema)
    if known == "ref":
        title = (schema.get("title") or "").split(".")[-1]
        return "ref" if title in ("", "Object") else "ref<%s>" % title
    if known:
        return known
    if schema.get("properties"):
        if depth <= 0:
            return (schema.get("title") or "struct").split(".")[-1]
        need = schema.get("required") or []
        return "{" + ", ".join(k + ("" if k in need else "?") + ": " + type_of(v, depth - 1) for k, v in schema["properties"].items()) + "}"
    return PLAIN.get(schema.get("type"), str(schema.get("title") or schema.get("type") or "any"))


def returned(tool):
    return ((tool.get("outputSchema") or {}).get("properties") or {}).get("returnValue")


def signature(name, tool, depth=0):
    inputs = tool.get("inputSchema") or {}
    need = inputs.get("required") or []
    params = ", ".join(k + ("" if k in need else "?") + ": " + type_of(v, depth) for k, v in (inputs.get("properties") or {}).items())
    out = returned(tool)
    back = type_of(out, depth) if out else "null"
    return "%s(%s)%s" % (short(name), params, "" if back == "null" else " -> " + back)


def words(text):
    return [w.lower() for w in re.findall(r"[A-Z]+(?![a-z])|[A-Z]?[a-z]+|\d+", text)]


COMMON = set("a an the in on of to for from by with and or into at is it its this that between".split())


def stem(word):
    for end in ("ing", "es", "ed", "s"):
        if word.endswith(end) and len(word) - len(end) >= 3:
            word = word[:-len(end)]
            break
    return word[:-1] if len(word) > 3 and word[-1] == "e" else word


def find(query):
    tools = index()
    want = {stem(w) for w in words(query) if w not in COMMON}
    if not want:
        sets = {}
        for name, (owner, _) in tools.items():
            sets[owner] = sets.get(owner, 0) + 1
        return {"_text": ", ".join("%s %d" % (s.split(".")[-1], n) for s, n in sorted(sets.items(), key=lambda kv: -kv[1]))}
    # A word counts for more the fewer tools use it, and for more in a name than in a text.
    bags = []
    for name, (owner, tool) in tools.items():
        bags.append((name, tool, {stem(w) for w in words(name.split(".")[-1])}, {stem(w) for w in words(owner.split(".")[-1])}, {stem(w) for w in words(tool.get("description", ""))}))
    rarity = {w: math.log(len(bags) / (1.0 + sum(1 for b in bags if w in b[2] or w in b[3] or w in b[4]))) + 0.1 for w in want}
    scored = []
    for name, tool, own, owner, text in bags:
        score = sum(r * (3.0 if w in own else 2.0 if w in owner else 1.0 if w in text else 0.0) for w, r in rarity.items())
        if score > 0:
            scored.append((score / (1.0 + 0.05 * len(own - want)), name, tool))
    scored.sort(key=lambda s: (-s[0], s[1]))
    best = scored[:int(ARGS.get("max") or 12)]
    # The likeliest with their structs spelled out, so one search is often enough to call it.
    return {"_text": "\n".join("%s: %s" % (signature(n, t, 1 if i < 3 else 0), first_sentence(t.get("description"), 120)) for i, (_, n, t) in enumerate(best)) or "nothing matches"}


def resolve(name):
    """A tool by its full name, Toolset.Tool, or the tool's name alone when only one has it."""
    tools = index()
    if name in tools:
        return name
    low = name.lower()
    hits = [n for n in tools if n.lower().endswith("." + low)]
    if len(hits) == 1:
        return hits[0]
    if hits:
        raise RuntimeError("%s is in several toolsets: %s" % (name, ", ".join(short(h) for h in hits[:12])))
    tail = low.split(".")[-1]
    near = sorted(tools, key=lambda n: (-closeness(tail, n.split(".")[-1].lower()), n))[:5]
    sets = sorted(relay_state().toolset_about, key=lambda s: (-closeness(low, s.split(".")[-1].lower()), s))[:3] if "." not in name else []
    raise RuntimeError("no tool %s. Closest: %s%s" % (name, ", ".join(short(n) for n in near), "; toolsets: %s" % ", ".join(s.split(".")[-1] for s in sets) if sets else ""))


def closeness(a, b):
    import difflib
    return difflib.SequenceMatcher(None, a, b).ratio()


def describe(names):
    tools, out = index(), []
    for name in names:
        group = [n for n, (owner, _) in tools.items() if owner.lower() == name.lower() or owner.split(".")[-1].lower() == name.lower()]
        if group:
            owner = tools[group[0]][0]
            out.append("# %s: %s" % (owner.split(".")[-1], relay_state().toolset_about.get(owner, "")))
            for n in sorted(group):
                sig = signature(n, tools[n][1]).split(".", 1)[1]
                out.append("%s: %s" % (sig, first_sentence(tools[n][1].get("description"), 110)))
            continue
        full = resolve(name)
        tool = tools[full][1]
        out.append(signature(full, tool, 3))
        out.append((tool.get("description") or "").strip())
        for key, schema in (tool.get("inputSchema", {}).get("properties") or {}).items():
            extra = [" ".join((schema.get("description") or "").split())]
            if schema.get("default") not in (None, ""):
                extra.append("default " + json.dumps(schema["default"]))
            if any(extra):
                out.append("  %s: %s" % (key, "; ".join(e for e in extra if e)))
    return {"_text": "\n".join(out)}


def fit(value, schema, where):
    """`value` in the form the schema asks for: an asset path for a ref, [x, y, z] for a vector.
    Raises on a name the schema does not have, which the engine would ignore or only half explain."""
    if not isinstance(schema, dict) or value is None:
        return value
    if schema.get("type") == "array" and isinstance(value, (list, tuple)):
        return [fit(v, schema.get("items"), "%s[%d]" % (where, i)) for i, v in enumerate(value)]
    if schema.get("type") == "array" and not isinstance(value, dict):
        return [fit(value, schema.get("items"), where)]
    known, props = shape(schema), schema.get("properties") or {}
    if known == "ref" and isinstance(value, str):
        leaf = value.rsplit("/", 1)[-1]
        # /Game/T/Door names the package; the object in it is /Game/T/Door.Door.
        return {"refPath": actor_path(value) if "/" not in value else value if "." in leaf or not value.startswith("/") else value + "." + leaf}
    if known in SHAPES and isinstance(value, (list, tuple)):
        if len(value) > len(props) or len(value) < min(3, len(props)):
            raise ValueError("%s takes %s" % (where, list(props)))
        return dict(zip(SHAPES[known], value))
    # A struct of one field, such as DirectoryPath {path}, given as its field alone.
    if len(props) == 1 and isinstance(value, (str, int, float)):
        return {next(iter(props)): value}
    # A whole tool result where only its reference is wanted: {refPath, ...}.
    if props and isinstance(value, dict):
        low = {k.lower(): k for k in props}
        out = {}
        for key, v in value.items():
            name = key if key in props else low.get(key.lower())
            if name is None:
                # An instanced struct names only its type; its fields are the named type's.
                if schema.get("additionalProperties") is True or "_structType" in props:
                    out[key] = v
                    continue
                raise ValueError("%s has no %r; it takes %s" % (where, key, ", ".join(props)))
            out[name] = fit(v, props[name], where + "." + name)
        missing = [k for k in schema.get("required") or [] if k not in out]
        if missing:
            raise ValueError("%s needs %s" % (where, ", ".join(missing)))
        return out
    return value


def actor_path(label):
    """An actor by the label it has in the Outliner, in the running game if there is one."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if world else actor_subsystem().get_all_level_actors()
    hits = [a for a in actors if label in (a.get_actor_label(), a.get_name())]
    if len(hits) != 1:
        raise ValueError("%s actors are called %r; a ref takes one actor's label, or the path of an object, asset or class" % (len(hits) or "no", label))
    return hits[0].get_path_name()


def unwrap(args, schema):
    """Many tools take one struct called request: its fields given directly are put inside it."""
    props = schema.get("properties") or {}
    if len(props) != 1 or not args or next(iter(props)) in args:
        return args
    name, inner = next(iter(props.items()))
    return {name: args} if set(args) <= set(inner.get("properties") or {}) else args


def refer(value, results):
    """"$name", "$name.field" and "$name.0.field" stand for an earlier call's result."""
    if isinstance(value, dict):
        return {k: refer(v, results) for k, v in value.items()}
    if isinstance(value, list):
        return [refer(v, results) for v in value]
    m = re.fullmatch(r"\$(\w+)((?:\.\w+)*)", value) if isinstance(value, str) else None
    if not m:
        return value
    if m.group(1) not in results:
        raise ValueError("%s: no earlier call is named %r (named so far: %s)" % (value, m.group(1), ", ".join(results) or "none"))
    at = results[m.group(1)]
    for step in filter(None, m.group(2).split(".")):
        at = at[int(step)] if isinstance(at, list) else at[step]
    return at


def keep_images(value, label):
    """Images out of a result and into files: base64 is no use to the caller as text."""
    run = relay_state().toolset_run
    if isinstance(value, dict):
        if str(value.get("mimeType", "")).startswith("image/") and value.get("data"):
            file = "%s/toolset_%s_%d.%s" % (ARGS["out_dir"], run["id"], len(run["images"]), value["mimeType"].split("/")[1])
            with open(file, "wb") as f:
                f.write(base64.b64decode(value["data"]))
            run["images"].append({"label": value.get("label") or label, "path": file})
            return dict({k: v for k, v in value.items() if k != "data"}, data="(image %d)" % len(run["images"]))
        return {k: keep_images(v, label) for k, v in value.items()}
    if isinstance(value, list):
        return [keep_images(v, label) for v in value]
    return value


def advance():
    """Run the queued calls in order until one has to wait for the editor to tick, or all are done."""
    run = relay_state().toolset_run
    while run["next"] < len(run["calls"]) or run["pending"]:
        if run["pending"] is None:
            call = run["calls"][run["next"]]
            entry = {"tool": call.get("tool")}
            run["results"].append(entry)
            run["next"] += 1
            try:
                full = resolve(str(call.get("tool") or ""))
                owner, tool = index()[full]
                entry["tool"] = short(full)
                try:
                    args = unwrap(refer(call.get("args") or {}, run["named"]), tool.get("inputSchema") or {})
                    args = fit(args, tool.get("inputSchema") or {}, "args")
                except (ValueError, KeyError, IndexError, TypeError) as e:
                    raise ValueError("%s. Signature: %s" % (e, signature(full, tool, 2)))
                run["pending"] = (registry().execute_tool(owner, full.split(".")[-1], json.dumps(args)), call, entry)
            except Exception as e:
                entry["error"] = str(e)[:3000]
        if run["pending"]:
            result, call, entry = run["pending"]
            if not result.is_complete:
                return
            run["pending"] = None
            if result.error:
                entry["error"] = str(result.error)[:3000]
            else:
                value = json.loads(result.value) if result.value else {}
                value = value.get("returnValue", value or None) if isinstance(value, dict) else value
                value = keep_images(value, entry["tool"])
                # A graph write warns about every entry it left alone, which is what it is for. It
                # does not say that their comment boxes are gone (5.9): a person's notes.
                if isinstance(value, dict) and isinstance(value.get("warnings"), list):
                    other = [w for w in value["warnings"] if "it was kept (writes upsert)" not in str(w)]
                    if len(other) < len(value["warnings"]):
                        entry["note"] = "comment boxes of the entries this write left out are gone, if there were any. With scope \"EventGraph/`the entry`\", or Edit, they stay, and the answer is short"
                    value["warnings"] = other
                # Some tools report a failure inside an answer that says it worked.
                if isinstance(value, dict) and value.get("errorMessage") and (value.get("bSuccess") is False or value.get("result") == "Refused"):
                    entry["error"] = value["errorMessage"]
                for name in (call.get("as"), str(run["next"] - 1)):
                    if name:
                        run["named"][name] = value
                text = value if isinstance(value, str) else json.dumps(value)
                if len(text) > LIMIT:
                    value = text[:LIMIT] + "… [%d more characters; narrow the call or raise limit]" % (len(text) - LIMIT)
                if value is not None or "error" not in entry:
                    entry["result"] = "done" if value is None else value
        if "error" in entry and run["stop"]:
            left = len(run["calls"]) - run["next"]
            if left:
                run["skipped"] = left
            run["next"] = len(run["calls"])


def tick(_delta=0.0):
    run = relay_state().toolset_run
    try:
        advance()
    except Exception as e:
        run["results"].append({"error": "the runner failed: %s" % e})
        run["pending"], run["next"] = None, len(run["calls"])
    if not busy(run) and run.get("handle"):
        unreal.unregister_slate_post_tick_callback(run.pop("handle"))


def busy(run):
    return bool(run and (run["pending"] or run["next"] < len(run["calls"])))


def report(run):
    out = {"done": not busy(run), "results": run["results"]}
    if run.get("skipped"):
        out["skipped"] = run["skipped"]
    if out["done"]:
        out["_images"] = run["images"]
    return out


action = ARGS["action"]
if action == "find":
    emit(find(ARGS.get("query") or ""))
elif action == "describe":
    emit(describe(ARGS.get("names") or []))
elif action == "call":
    if busy(getattr(relay_state(), "toolset_run", None)):
        raise RuntimeError("an earlier ue_toolset call is still running in the editor; ask for it with action=poll")
    index(fresh=bool(ARGS.get("refresh")))
    relay_state().toolset_run = {"id": ARGS["id"], "calls": ARGS["calls"], "next": 0, "pending": None, "results": [], "named": {}, "images": [],
                                 "stop": ARGS.get("stop_on_error", True)}
    tick()
    if busy(relay_state().toolset_run):
        relay_state().toolset_run["handle"] = unreal.register_slate_post_tick_callback(tick)
    emit(report(relay_state().toolset_run))
elif action == "poll":
    run = getattr(relay_state(), "toolset_run", None)
    if run is None:
        raise RuntimeError("no ue_toolset call has run in this editor")
    emit(report(run))
else:
    raise RuntimeError("unknown action %r" % action)
