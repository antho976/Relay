#!/usr/bin/env python3
"""A new Unreal project from one of the engine's templates, made as the engine's own New Project
dialog makes it, without opening anything. Also gives C++ to a Blueprint-only project.

  new_project.py --list
  new_project.py MyGame --template TP_ThirdPerson [--into .] [--variant Combat]
  new_project.py --add-cpp path/to/MyGame.uproject

The engine is --engine, else UE_ROOT, else the newest one Epic's Install.ini names."""
import argparse, json, os, re, shutil, stat, sys, uuid
from pathlib import Path

TEXT = {".cpp", ".h", ".ini", ".cs"}


def fail(why):
    sys.exit("error: " + why)


def engines():
    """Every installed engine's folder, the newest version first."""
    places = [os.environ.get("UE_ROOT")]
    for ini in ("~/.config/Epic/UnrealEngine/Install.ini", "~/Library/Application Support/Epic/UnrealEngine/Install.ini"):
        ini = Path(ini).expanduser()
        if ini.is_file():
            places += [line.split("=", 1)[1].strip() for line in ini.read_text(errors="replace").splitlines() if "=" in line]
    if os.name == "nt":
        places += [str(p) for p in Path("C:/Program Files/Epic Games").glob("UE_*")]
    found = {}
    for place in filter(None, places):
        version = Path(place) / "Engine/Build/Build.version"
        if version.is_file():
            v = json.loads(version.read_text(encoding="utf-8-sig"))
            found.setdefault(Path(place).resolve(), (v["MajorVersion"], v["MinorVersion"], v.get("PatchVersion", 0)))
    return sorted(found.items(), key=lambda e: e[1], reverse=True)


def renamed(text, template, name):
    """In two passes, as the engine does: a new name that holds the old one is not replaced again."""
    marks = ((template.upper(), "\1", name.upper()), (template.lower(), "\2", name.lower()))
    for old, mark, _ in marks:
        text = text.replace(old, mark)
    text = re.sub(re.escape(template), lambda _: name, text, flags=re.I)
    for _, mark, new in marks:
        text = text.replace(mark, new)
    return text


def put(source, target, change=None):
    """A copy that can be written to: an installed engine's files are read-only."""
    target.parent.mkdir(parents=True, exist_ok=True)
    if change:
        raw = source.read_bytes()
        text = raw.decode("utf-16") if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else raw.decode("utf-8-sig")
        target.write_text(change(text), encoding="utf-8", newline="")
    else:
        shutil.copyfile(source, target)
    target.chmod(0o644 | (source.stat().st_mode & stat.S_IXUSR))


def set_ini(path, section, lines):
    """Add lines to a section, each one that names a key already there left as it is."""
    text = path.read_text(encoding="utf-8") if path.is_file() else ""
    header = "[%s]" % section
    if header not in text:
        text = text.rstrip() + "\n\n" + header + "\n"
    before, after = text.split(header, 1)
    body = re.split(r"(?m)^\[", after, maxsplit=1)
    have = {line.split("=", 1)[0].strip() for line in body[0].splitlines() if "=" in line}
    new = [line for line in lines if line.startswith("+") or line.split("=", 1)[0] not in have]
    body[0] = body[0].rstrip("\n") + "\n" + "".join(line + "\n" for line in new) + ("\n" if len(body) > 1 else "")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text((before + header + "[".join(body)).lstrip(), encoding="utf-8")


def source_files(folder, template, name, root):
    """Where each file under `folder` (a template's, or only its Source) goes."""
    for file in sorted(folder.rglob("*")):
        if file.is_file():
            parts = list(file.relative_to(root).parts)
            if file.suffix in TEXT:
                parts[-1] = renamed(file.stem, template, name) + file.suffix
            if parts[0] == "Source" and len(parts) > 2 and parts[1] in (template, template + "Editor"):
                parts[1] = name + parts[1][len(template):]
            yield file, Path(*parts)


def check_name(name):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,19}", name):
        fail("a project's name is 1 to 20 letters, digits and _, and starts with a letter: not %r" % name)


def create(args, engine, version):
    name, template = args.name, args.template
    check_name(name)
    source = engine / "Templates" / template
    if not (source / (template + ".uproject")).is_file():
        fail("there is no template %s in %s; --list names them" % (template, engine))
    into = Path(args.into).resolve()
    if into.is_dir() and list(into.glob("*.uproject")):
        fail("%s already holds %s" % (into, list(into.glob("*.uproject"))[0].name))
    defs = (source / "Config/TemplateDefs.ini").read_text(encoding="utf-8-sig", errors="replace")
    live = "\n".join(line for line in defs.splitlines() if not line.startswith(";"))
    skip = [f.strip().strip('"') for f in re.findall(r"(?m)^FoldersToIgnore=(.+)$", live)] + ["Binaries", "Intermediate", "Saved", "Media"]
    drop = {f.replace("%TEMPLATENAME%", template).lower() for f in re.findall(r'(?m)^FilesToIgnore="?([^"\n]+)"?$', live)}
    jobs, classes = [], []
    for file, target in source_files(source, template, name, source):
        rel = file.relative_to(source).as_posix()
        if rel.lower() in drop or any(rel.startswith(f + "/") for f in skip):
            continue
        jobs.append((file, target, (lambda text: renamed(text, template, name)) if file.suffix in TEXT else None))
        if file.suffix == ".h" and file.stem != target.stem and ".generated.h" in file.read_text(encoding="utf-8-sig", errors="replace"):
            classes.append((file.stem, target.stem))
    packs = [(m, level) for m, level in re.findall(r'(?m)^SharedContentPacks=\(MountName="([^"]+)",\s*DetailLevels=\("?(\w+)', live)]
    variants = dict(re.findall(r'(?m)^Variants=\(Name="([^"]+)".*?MountName="([^"]+)"', live))
    if args.variant:
        if args.variant not in variants:
            fail("%s has no variant %s; it has %s" % (template, args.variant, ", ".join(variants) or "none (a C++ template holds them all)"))
        packs.append((variants[args.variant], "Standard"))
    for mount, level in packs:
        pack = next((p for p in (engine / "Templates/TemplateResources" / l / mount for l in (level, "High", "Standard")) if p.is_dir()), None)
        if pack is None:
            fail("the template needs the content pack %s, which %s does not have" % (mount, engine))
        for part, under in (("Content", "Content/" + mount), ("__ExternalActors__", "Content/__ExternalActors__/" + mount), ("__ExternalObjects__", "Content/__ExternalObjects__/" + mount)):
            jobs += [(f, Path(under) / f.relative_to(pack / part), None) for f in sorted((pack / part).rglob("*")) if f.is_file()]
    taken = [str(t) for _, t, _ in jobs if (into / t).exists()]
    if taken:
        fail("these are there already, nothing was written: " + ", ".join(taken[:5]))
    for file, target, change in jobs:
        put(file, into / target, change)
    project = json.loads((source / (template + ".uproject")).read_text(encoding="utf-8-sig"))
    project["EngineAssociation"] = "%d.%d" % version[:2]
    project.pop("EpicSampleNameHash", None)
    for module in project.get("Modules", []):
        module["Name"] = module["Name"].replace(template, name)
    (into / (name + ".uproject")).write_text(json.dumps(project, indent="\t") + "\n", encoding="utf-8")
    config = into / "Config"
    # What the dialog sets: Lumen, virtual shadow maps and Substrate on, and the renamed classes found.
    set_ini(config / "DefaultEngine.ini", "/Script/Engine.RendererSettings", [
        "r.GenerateMeshDistanceFields=True", "r.DynamicGlobalIlluminationMethod=1", "r.ReflectionMethod=1", "r.Shadow.Virtual.Enable=1",
        "r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange=True", "r.DefaultFeature.LocalExposure.HighlightContrastScale=0.8",
        "r.DefaultFeature.LocalExposure.ShadowContrastScale=0.8", "r.SkinCache.CompileShaders=True", "r.RayTracing=True"]
        + (["r.Substrate=True"] if version >= (5, 7) else []))
    if project.get("Modules"):
        set_ini(config / "DefaultEngine.ini", "/Script/Engine.Engine",
                ['+ActiveGameNameRedirects=(OldGameName="%s",NewGameName="/Script/%s")' % (old, name) for old in (template, "/Script/" + template)]
                + ['+ActiveClassRedirects=(OldClassName="%s",NewClassName="%s")' % pair for pair in classes])
    set_ini(config / "DefaultGame.ini", "/Script/EngineSettings.GeneralProjectSettings", ["ProjectID=" + uuid.uuid4().hex.upper(), "ProjectName=" + name])
    ignore = Path(__file__).resolve().parent.parent / "reference/gitignore-template.md"
    if not (into / ".gitignore").exists() and ignore.is_file():
        (into / ".gitignore").write_text(ignore.read_text().split("```gitignore\n", 1)[1].split("```", 1)[0])
    return into / (name + ".uproject"), bool(project.get("Modules"))


def add_cpp(uproject, engine):
    uproject = Path(uproject).resolve()
    if not uproject.is_file():
        fail("%s does not exist" % uproject)
    name, root = uproject.stem, uproject.parent
    check_name(name)
    if (root / "Source").exists():
        fail("%s already has a Source folder" % root)
    blank = engine / "Templates/TP_Blank"
    for file, target in source_files(blank / "Source", "TP_Blank", name, blank):
        put(file, root / target, lambda text: renamed(text, "TP_Blank", name))
    project = json.loads(uproject.read_text(encoding="utf-8-sig"))
    project["Modules"] = [{"Name": name, "Type": "Runtime", "LoadingPhase": "Default"}]
    uproject.write_text(json.dumps(project, indent="\t") + "\n", encoding="utf-8")
    return uproject, True


def main():
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("name", nargs="?")
    ask.add_argument("--template", default="TP_ThirdPerson")
    ask.add_argument("--variant", help="of a Blueprint template, e.g. Combat")
    ask.add_argument("--into", default=".", help="the folder the .uproject goes in, default this one")
    ask.add_argument("--engine")
    ask.add_argument("--list", action="store_true")
    ask.add_argument("--add-cpp", metavar="UPROJECT")
    args = ask.parse_args()
    if args.engine:
        os.environ["UE_ROOT"] = args.engine
    found = engines()
    if args.engine:
        found = [e for e in found if e[0] == Path(args.engine).resolve()]
    if not found:
        fail("no engine found; give its folder (the one that holds Engine/) with --engine")
    engine, version = found[0]
    if args.list:
        for other, v in found:
            print("%s  %d.%d.%d" % ((other,) + v))
        for folder in sorted((engine / "Templates").glob("TP_*")):
            defs = folder / "Config/TemplateDefs.ini"
            text = defs.read_text(encoding="utf-8-sig", errors="replace") if defs.is_file() else ""
            says = re.search(r'(?m)^LocalizedDisplayNames=\(Language="en",\s*Text="([^"]+)"', text)
            variants = re.findall(r'(?m)^Variants=\(Name="([^"]+)"', text)
            print("  %-22s %s%s%s" % (folder.name, says[1] if says else "", ", C++" if (folder / "Source").is_dir() else "", "; variants " + ", ".join(variants) if variants else ""))
        return
    if args.add_cpp:
        made, code = add_cpp(args.add_cpp, engine)
    elif args.name:
        made, code = create(args, engine, version)
    else:
        ask.error("a name, --list or --add-cpp")
    print("made %s for engine %d.%d. Next: %sue_editor launch" % (made, version[0], version[1], "ue_build, then " if code else ""))


if __name__ == "__main__":
    main()
