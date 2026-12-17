# ue_level_actors: the open level as short rows, or with check=true what is wrong with it, from
# numbers: what floats, sinks, lies twice in one place, shows no mesh or the default material.
NOT_PLACED = ("Light", "Sky", "Fog", "Volume", "Note", "PlayerStart", "Camera", "Reflection", "Nav", "Trigger", "Sequence", "Cloud", "Niagara", "Emitter", "Sound", "Landscape", "WorldSettings", "Brush", "Decal", "Text", "Partition", "DataLayer")
DEFAULTS = ("WorldGridMaterial", "DefaultMaterial", "DefaultDeferredDecalMaterial")
SL = unreal.SystemLibrary


def spot(v, digits=0):
    return [round(c, digits) if digits else int(round(c)) for c in vec(v)]


def box(actor):
    """Middle and half size of what it shows. An actor's own bounds also hold the boxes that only
    feel for the player, and the icons of the editor."""
    low, high = None, None
    for c in actor.get_components_by_class(unreal.MeshComponent):
        origin, extent, radius = SL.get_component_bounds(c)
        if radius > 0:
            o, e = vec(origin), vec(extent)
            low = [min(a, b - d) for a, b, d in zip(low or o, o, e)]
            high = [max(a, b + d) for a, b, d in zip(high or o, o, e)]
    if low is None:
        origin, extent = actor.get_actor_bounds(False, False)
        return vec(origin), vec(extent)
    return [(a + b) / 2 for a, b in zip(low, high)], [(b - a) / 2 for a, b in zip(low, high)]


def rows(actors):
    out = []
    for a in actors:
        origin, extent = box(a)
        out.append([a.get_actor_label(), a.get_class().get_name(), spot(a.get_actor_location()), [int(round(e * 2)) for e in extent],
                    int(round(a.get_actor_rotation().yaw)), str(a.get_folder_path()).replace("None", "")])
    return out


def check(actors):
    world, problems = editor_world(), []

    def say(actor, what, fix):
        # The same thing said of several actors is one row: a set of pieces sunk on purpose.
        who = actor.get_actor_label() if actor else ""
        row = next((r for r in problems if r[1:] == [what, fix]), None)
        row[0].append(who) if row else problems.append([[who], what, fix])

    solid, seen, twice, starts, lights = [], {}, set(), [], 0
    for a in actors:
        kind = a.get_class().get_name()
        if isinstance(a, unreal.PlayerStart):
            starts.append(a)
        lights += 1 if a.get_components_by_class(unreal.LightComponentBase) else 0
        scale = vec(a.get_actor_scale3d())
        if any(abs(s) < 0.001 for s in scale):
            say(a, "scale %s: it has no size" % spot(a.get_actor_scale3d(), 3), "set the scale")
        meshes = a.get_components_by_class(unreal.StaticMeshComponent)
        for c in meshes:
            mesh = c.get_editor_property("static_mesh")
            if mesh is None:
                if isinstance(a, unreal.StaticMeshActor):
                    say(a, "no mesh", "set static_mesh on its component, or delete it")
                continue
            names = [m.get_name() if m else "none" for m in c.get_materials()]
            if any(n in DEFAULTS or n == "none" for n in names):
                say(a, "shows the default material (%s)" % ", ".join(names), "give %s a material" % mesh.get_name())
            t = c.get_world_transform()
            key = (mesh.get_path_name(), tuple(int(round(v)) for v in vec(t.translation)), tuple(int(round(v * 50)) for v in vec(t.scale3d)), int(round(c.get_world_rotation().yaw)) % 360)
            if key in seen and seen[key] is not a:
                say(a, "the same mesh in the same place as %s: it flickers and draws twice" % seen[key].get_actor_label(), "delete one")
                twice.add(a)
                twice.add(seen[key])
            seen.setdefault(key, a)
        if (meshes or a.get_components_by_class(unreal.SkeletalMeshComponent)) and not a.get_attach_parent_actor() and not any(n in kind for n in NOT_PLACED):
            solid.append(a)

    traced = unreal.DrawDebugTrace.NONE
    channel = getattr(unreal.TraceTypeQuery, "ECC_VISIBILITY" if hasattr(unreal.TraceTypeQuery, "ECC_VISIBILITY") else "TRACE_TYPE_QUERY1")
    kinds = unreal.ObjectTypeQuery
    solids = [kinds.ECC_WORLD_STATIC, kinds.ECC_WORLD_DYNAMIC, kinds.ECC_PHYSICS_BODY]
    limit = int(ARGS.get("limit") or 400)
    for a in solid[:limit]:
        if a in twice:
            continue
        (x, y, z), (ex, ey, ez) = box(a)
        if max(ex, ey, ez) < 1 or max(ex, ey) > 20000:
            continue
        bottom = z - ez
        # Straight down from the middle and near the corners of its footprint, past itself.
        gaps, sunk = [], []
        for dx, dy in ((0, 0), (0.7, 0.7), (0.7, -0.7), (-0.7, 0.7), (-0.7, -0.7)):
            px, py = x + ex * dx, y + ey * dy
            hit = SL.line_trace_single(world, unreal.Vector(px, py, z + ez + 1), unreal.Vector(px, py, bottom - 20000), channel, True, [a], traced, True)
            if hit is None:
                continue
            at = hit.to_tuple()
            if at[1]:
                continue
            (sunk if at[4].z > bottom else gaps).append(abs(at[4].z - bottom))
        touching = SL.box_overlap_actors(world, unreal.Vector(x, y, z), unreal.Vector(ex + 4, ey + 4, ez + 4), solids, None, [a])
        touching = [t for t in (touching or []) if not any(n in t.get_class().get_name() for n in NOT_PLACED)]
        if not sunk and not touching:
            if gaps and min(gaps) > 4:
                say(a, "floats %d cm above what is under it and touches nothing" % min(gaps), "move it down by %d cm" % min(gaps))
            elif not gaps:
                say(a, "nothing is under it at all", "move it over the level, z is %d" % bottom)
        elif len(sunk) >= 3 and sorted(sunk)[len(sunk) // 2] > max(10.0, ez * 2 * 0.4):
            deep = sorted(sunk)[len(sunk) // 2]
            say(a, "sunk %d of its %d cm into what is under it" % (deep, ez * 2), "move it up by %d cm, if it should stand on it" % deep)
    for s in starts:
        at = s.get_actor_location()
        capsule = s.get_component_by_class(unreal.CapsuleComponent)
        r, h = (capsule.get_scaled_capsule_radius(), capsule.get_scaled_capsule_half_height()) if capsule else (40, 92)
        inside = [t.get_actor_label() for t in (SL.capsule_overlap_actors(world, at, r - 2, h - 4, solids[:2], None, [s]) or [])]
        if inside:
            say(s, "stands inside %s: the player cannot spawn or is stuck" % ", ".join(inside[:3]), "move it clear")
        hit = SL.line_trace_single(world, at, unreal.Vector(at.x, at.y, at.z - 100000), channel, True, [s], traced, True)
        if hit is None:
            say(s, "no ground under it: the player falls out of the world", "move it over a floor that has collision")
    if not starts:
        say(None, "no PlayerStart: the player appears at the world's origin", "add one")
    if not lights:
        say(None, "no light in the level", "add a directional light and a sky light")
    problems = [["%s and %d more" % (", ".join(who[:3]), len(who) - 3) if len(who) > 4 else ", ".join(who), what, fix] for who, what, fix in problems]
    return {"checked": {"actors": len(actors), "placed_things": min(len(solid), limit), "of": len(solid)}, "columns": ["actor", "problem", "fix"], "problems": problems[:100], "more": max(0, len(problems) - 100),
            "not_checked": "gameplay, navigation, and whether it looks right: ue_play and ue_screenshot show those"}


actors = list(actor_subsystem().get_selected_level_actors() if ARGS.get("selected_only") else actor_subsystem().get_all_level_actors())
total = len(actors)
cf, nf = (ARGS.get("class_filter") or "").lower(), (ARGS.get("name_filter") or "").lower()
actors = [a for a in actors if (not cf or cf in a.get_class().get_name().lower()) and (not nf or nf in a.get_actor_label().lower())]
level = editor_world().get_path_name()
if ARGS.get("check"):
    emit(dict(check(actors), level=level))
else:
    limit = int(ARGS.get("limit") or 200)
    emit({"level": level, "in_level": total, "matching": len(actors),
          "columns": ["label", "class", "at", "size", "yaw", "folder"], "actors": rows(actors[:limit])})
