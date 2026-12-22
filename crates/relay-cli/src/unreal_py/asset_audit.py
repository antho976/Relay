# ue_asset_audit: facts about textures, meshes, references and redirectors, with the problems
# they show. Loads assets, so it is bounded by `limit` and shows progress in the editor, where
# Cancel stops it and returns what was found so far.
import hashlib
import os

registry = unreal.AssetRegistryHelpers.get_asset_registry()
root = ARGS.get("path", "/Game")
checks = set(ARGS.get("checks") or ["textures", "meshes", "references", "redirectors", "sources"])
limit = int(ARGS.get("limit", 400))
findings = []
counts = {}
cancelled = False


def finding(kind, asset, problem, fix):
    if len(findings) < 400:
        findings.append({"kind": kind, "asset": asset, "problem": problem, "fix": fix})


assets = assets_under(root)
by_class = {}
for d in assets:
    by_class.setdefault(class_name(d), []).append(d)
summary = dict((k, len(v)) for k, v in sorted(by_class.items()))


def pow2(n):
    return n > 0 and (n & (n - 1)) == 0


NORMAL_HINTS = ("_n", "_normal", "_nrm")
MASK_HINTS = ("_orm", "_arm", "_rma", "_mask", "_m", "_r", "_ao", "_rough", "_metal")

if "textures" in checks:
    textures = by_class.get("Texture2D", [])[:limit]
    counts["textures_checked"] = len(textures)
    with unreal.ScopedSlowTask(len(textures), "Auditing textures") as task:
        task.make_dialog(True)
        for d in textures:
            if task.should_cancel():
                cancelled = True
                break
            task.enter_progress_frame(1)
            path = str(d.package_name)
            t = unreal.load_asset(path)
            if t is None:
                finding("texture", path, "failed to load", "open it in the editor and read the log")
                continue
            w, h = t.blueprint_get_size_x(), t.blueprint_get_size_y()
            name = path.rsplit("/", 1)[-1].lower()
            comp = t.get_editor_property("compression_settings")
            srgb = t.get_editor_property("srgb")
            never_stream = t.get_editor_property("never_stream")
            mips = t.get_editor_property("mip_gen_settings")
            if not (pow2(w) and pow2(h)):
                finding("texture", path, "%dx%d is not a power of two: no mips, no streaming" % (w, h), "resize to a power of two at the source")
            if max(w, h) > 4096:
                finding("texture", path, "%dx%d is larger than 4096" % (w, h), "check it needs that resolution; set a Max Texture Size or LOD bias")
            if name.endswith(NORMAL_HINTS) and comp != unreal.TextureCompressionSettings.TC_NORMALMAP:
                finding("texture", path, "named like a normal map but compression is %s" % comp, "set Compression Settings to Normalmap (and sRGB off)")
            if name.endswith(MASK_HINTS) and srgb:
                finding("texture", path, "named like a mask/packed texture but sRGB is on", "turn sRGB off for linear data")
            if never_stream and max(w, h) >= 1024:
                finding("texture", path, "Never Stream is on for a %dx%d texture" % (w, h), "turn it off unless this is UI or must stay resident")
            ui = "ui" in path.lower().split("/") or name.startswith(("t_ui_", "ui_"))
            if mips == unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS and not ui:
                finding("texture", path, "no mipmaps on what looks like a world texture", "use FromTextureGroup mips (keep NoMipmaps for UI)")

if "meshes" in checks and not cancelled:
    meshes = by_class.get("StaticMesh", [])[:limit]
    counts["meshes_checked"] = len(meshes)
    sm = None
    try:
        sm = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    except Exception:
        sm = unreal.EditorStaticMeshLibrary
    with unreal.ScopedSlowTask(len(meshes), "Auditing static meshes") as task:
        task.make_dialog(True)
        for d in meshes:
            if task.should_cancel():
                cancelled = True
                break
            task.enter_progress_frame(1)
            path = str(d.package_name)
            m = unreal.load_asset(path)
            if m is None:
                continue
            try:
                verts = sm.get_number_verts(m, 0)
                lods = sm.get_lod_count(m)
                simple = sm.get_simple_collision_count(m)
            except Exception as error:
                finding("mesh", path, "could not read mesh stats: %s" % error, "")
                continue
            nanite = False
            try:
                nanite = bool(m.get_editor_property("nanite_settings").get_editor_property("enabled"))
            except Exception:
                pass
            complex_as_simple = False
            try:
                body = m.get_editor_property("body_setup")
                complex_as_simple = "USE_COMPLEX_AS_SIMPLE" in str(body.get_editor_property("collision_trace_flag")).upper()
            except Exception:
                pass
            if simple == 0 and not complex_as_simple:
                finding("mesh", path, "no simple collision", "add simple collision (or UCX_ meshes at import) unless it is decoration nobody touches")
            if verts > 50000 and not nanite and lods <= 1:
                finding("mesh", path, "%d vertices, one LOD, Nanite off" % verts, "enable Nanite (opaque, non-deforming) or generate LODs")

if "redirectors" in checks:
    redirectors = [str(d.package_name) for d in by_class.get("ObjectRedirector", [])]
    counts["redirectors"] = len(redirectors)
    if redirectors:
        finding("redirector", root, "%d redirectors under %s" % (len(redirectors), root),
                "right-click the folder > Fix Up Redirectors, then commit the removed files together with the fixed referencers")

if "references" in checks and not cancelled:
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True,
                                                   include_searchable_names=False, include_soft_management_references=False,
                                                   include_hard_management_references=False)
    checked = 0
    missing = 0
    for d in assets[: limit * 2]:
        package = d.package_name
        for dep in registry.get_dependencies(package, options) or []:
            dep = str(dep)
            if not dep.startswith("/Game"):
                continue
            checked += 1
            if not asset_exists(dep):
                missing += 1
                finding("reference", str(package), "references missing asset %s" % dep, "restore the asset, or fix the reference in the editor and resave")
    for d in by_class.get("Blueprint", []) + by_class.get("WidgetBlueprint", []) + by_class.get("AnimBlueprint", []):
        lost = lost_parent(d)
        if lost:
            old = "/Script/<Module>.<OldClass>" if lost == "?" else lost
            finding("blueprint", str(d.package_name), "its parent class %s does not exist: nothing of it works" % (lost if lost != "?" else "(ue_log with filter 'as Parent' names it)"), "build the C++ that has it; if the class was renamed, add to [CoreRedirects] in DefaultEngine.ini: +ClassRedirects=(OldName=\"%s\",NewName=\"/Script/<Module>.<Class>\")" % old)
    counts["references_checked"] = checked
    counts["missing_references"] = missing


def source_file(package, relative):
    """Where an import's source is: beside the asset, or beside the engine's program, as the engine
    looks for it."""
    if package.startswith("/Game/"):
        beside = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), os.path.dirname(package[len("/Game/"):]))
        path = os.path.normpath(os.path.join(beside, relative))
        if os.path.isfile(path):
            return path
    path = os.path.normpath(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.launch_dir()), relative))
    return path if os.path.isfile(path) else None


if "sources" in checks and not cancelled:
    # What the asset recorded of its source when it was imported is in the registry: nothing loads.
    known = gone = stale = older = untold = 0
    same_part = set(ARGS.get("same_part") or [])
    for d in assets:
        text = d.get_tag_value("AssetImportData")
        try:
            sources = json.loads(text) if text else []
        except ValueError:
            sources = []
        for source in sources:
            path = source_file(str(d.package_name), source.get("RelativeFilename", ""))
            if path is None:
                gone += 1
                continue
            # The same rules as unreal_sources.rs, which reads the files with no editor.
            at, then = int(os.path.getmtime(path)), max(0, int(source.get("Timestamp") or 0))
            digest = (source.get("FileMD5") or "").lower()
            told = len(digest) == 32 and bool(digest.strip("0"))
            if not then and not told:
                untold += 1  # a font face keeps neither
                continue
            known += 1
            if at == then:
                continue
            # A checkout gives every file a new time, so the content decides where it is known.
            if told:
                with open(path, "rb") as f:
                    changed = hashlib.md5(f.read()).hexdigest() != digest
            else:
                changed = True
            if changed and str(d.package_name) in same_part:
                continue  # another part of the file changed, and not what this asset is made from
            if changed and at > then:
                stale += 1
                finding("source", str(d.package_name), "%s changed after it was imported: the game still has the old one" % path,
                        "ue_model {art: the file, into: its folder} for a .glb, which renews all of it in place; an import of the file over an asset of its name renews only that one, and no clip, texture or material beside it")
            elif changed:
                older += 1
                finding("source", str(d.package_name), "%s is older than the file it was made from: importing it would put an old version back" % path,
                        "leave the asset; get the newer source from the checkout that made it")
    counts.update({"sources_compared": known, "sources_not_here": gone, "sources_changed": stale, "sources_older": older, "sources_untold": untold})

emit({"path": root, "assets_by_class": summary, "counts": counts, "findings": findings,
      "passed": not findings and not cancelled, "cancelled": cancelled, "limit": limit})
