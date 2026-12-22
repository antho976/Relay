"""new_project.py of the skill unreal-pipeline, against a small stand-in for an engine's templates."""
import json, os, subprocess, sys, tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[5] / "plugins/unreal-engine/skills/unreal-pipeline/scripts/new_project.py"


def check(ok, what):
    if not ok:
        sys.exit("FAILED: " + what)


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    engine, t = tmp / "UE", tmp / "UE/Templates/TP_Walk"
    write(engine / "Engine/Build/Build.version", json.dumps({"MajorVersion": 5, "MinorVersion": 9, "PatchVersion": 0}))
    write(t / "TP_Walk.uproject", json.dumps({"Modules": [{"Name": "TP_Walk", "Type": "Runtime"}], "EpicSampleNameHash": "1"}))
    write(t / "Config/TemplateDefs.ini", '[X]\nLocalizedDisplayNames=(Language="en",Text="Walk")\nFoldersToIgnore=Secret\nFilesToIgnore="%TEMPLATENAME%.uproject"\nFilesToIgnore="Config/TemplateDefs.ini"\nSharedContentPacks=(MountName="Bodies", DetailLevels=("Standard"))\n')
    write(t / "Config/DefaultEngine.ini", "[/Script/EngineSettings.GameMapsSettings]\nGlobalDefaultGameMode=/Script/TP_Walk.TP_WalkGameMode\n")
    write(t / "Source/TP_Walk.Target.cs", "class TP_WalkTarget {}")
    write(t / "Source/TP_Walk/TP_WalkGameMode.h", '#include "TP_WalkGameMode.generated.h"\nclass TP_WALK_API ATP_WalkGameMode {};')
    write(t / "Secret/x.txt", "no")
    write(t / "Binaries/y.so", "no")
    write(engine / "Templates/TemplateResources/Standard/Bodies/Content/Man.uasset", "\0TP_Walk")

    def run(*args):
        env = {k: v for k, v in os.environ.items() if k != "UE_ROOT"}
        return subprocess.run([sys.executable, "-B", str(SCRIPT), *args, "--engine", str(engine)], capture_output=True, text=True, env=dict(env, HOME=str(tmp)))

    into = tmp / "game"
    made = run("Hero", "--template", "TP_Walk", "--into", str(into))
    check(made.returncode == 0, "making it: " + made.stderr)
    files = sorted(p.relative_to(into).as_posix() for p in into.rglob("*") if p.is_file())
    check({"Hero.uproject", "Source/Hero.Target.cs", "Source/Hero/HeroGameMode.h", "Content/Bodies/Man.uasset", ".gitignore"} <= set(files), "the files: %s" % files)
    check(not any(f.startswith(("Secret", "Binaries")) or "TemplateDefs" in f for f in files), "what stays behind: %s" % files)
    check("class HERO_API AHeroGameMode" in (into / "Source/Hero/HeroGameMode.h").read_text(), "the classes are named after the project")
    check((into / "Content/Bodies/Man.uasset").read_text() == "\0TP_Walk", "a binary asset is copied as it is")
    project = json.loads((into / "Hero.uproject").read_text())
    check(project["EngineAssociation"] == "5.9" and project["Modules"][0]["Name"] == "Hero", "the project file: %s" % project)
    ini = (into / "Config/DefaultEngine.ini").read_text()
    check("/Script/Hero.HeroGameMode" in ini and 'OldClassName="TP_WalkGameMode",NewClassName="HeroGameMode"' in ini, "old classes are found by their new names: " + ini)

    for args, why in [(("Hero", "--template", "TP_Walk", "--into", str(into)), "already holds"), (("2Hero", "--template", "TP_Walk", "--into", str(tmp / "b")), "starts with a letter"),
                      (("Hero", "--template", "TP_Fly", "--into", str(tmp / "b")), "no template TP_Fly"), (("Hero", "--template", "TP_Walk", "--variant", "Combat", "--into", str(tmp / "b")), "no variant Combat")]:
        refused = run(*args)
        check(refused.returncode != 0 and why in refused.stderr and not (tmp / "b").exists(), "%s: %s" % (why, refused.stderr))

print("ok")
