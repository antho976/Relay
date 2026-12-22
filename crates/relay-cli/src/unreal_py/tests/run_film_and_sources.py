# Checks film_record.py's cuts and joints (what the numbers say is `unreal_motion.rs`'s), and asset_audit.py's comparison of sources,
# without an engine. Usage: python3 run_film_and_sources.py   (exit status 0 when every check holds)
import contextlib, hashlib, io, json, math, os, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import unreal


def check(cond, what):
    if not cond:
        print("FAIL:", what)
        sys.exit(1)


# ---- the film
film = {"ARGS": {"test": True, "out": "/nowhere", "fps": 30, "from": 2, "to": 6, "width": 1280, "height": 720}}
exec(compile(open(os.path.join(SRC, "film_record.py")).read(), "film_record.py", "exec"), film)

# A slow walk, a whip pan, and one cut: x y z pitch yaw roll fov.
camera = [[k * 5.0, 0, 150, 0, 0, 0, 60] for k in range(40)]
camera += [[200.0, 0, 150, 0, min(90, 8.0 * k), 0, 60] for k in range(30)]
camera += [[-900.0, 400, 150, 0, 200, 0, 35] for k in range(50)]
check(film["shots"](camera) == [[0, 69], [70, 119]], "one cut, and neither the walk nor the pan is one: %s" % film["shots"](camera))
check(film["shots"]([]) == [], "no camera, no shots")


# A MetaHuman's face mesh has 200 joints and no hands: counted, it wins over the body and the arms are never looked at.
kept = [b for b in ("hand_l", "head", "FACIAL_C_NeckBackB", "FACIAL_L_ForeheadInSkin", "lowerarm_twist_01_l") if film["KEEP"].search(b) and not film["SKIP"].search(b)]
check(kept == ["hand_l", "head"], "the joints that count: %s" % kept)


# ---- a thing that moves with a hand
def held(thing, hand, lag=0, near=lambda k: True, frames=40):
    """In which frames a thing is held: `hand` and `thing` give a place and a turn round Z for a frame."""
    spot = lambda v, deg: (tuple(v), (0.0, 0.0, math.sin(math.radians(deg) / 2), math.cos(math.radians(deg) / 2)))
    grip, out = film["Grip"](), []
    box = [(x, y, z) for x in (-2, 2) for y in (-30, 30) for z in (-1, 1)]
    for k in range(1, frames):
        if grip.look(k, [spot(*hand(k)), spot(*hand(k - 1))], spot(*thing(k)) + ((1.0, 1.0, 1.0),), [(0, -30, 0), (0, 30, 0)], box, near(k)):
            out.append(k)
    return (out[0], out[-1], grip.first[0]) if out else None


swing = lambda k: ((3.0 * k, 0, 100 + k), 2.0 * k)
with_hand = lambda k: (film["placed"](((swing(k)[0]), (0.0, 0.0, math.sin(math.radians(k)), math.cos(math.radians(k))), (1, 1, 1)), (8, 5, 0)), 2.0 * k)
check(held(with_hand, swing) == (13, 39, 1), "it goes and turns with the hand: %s" % (held(with_hand, swing),))
check(held(lambda k: with_hand(k - 1), swing) == (14, 39, 2) or held(lambda k: with_hand(k - 1), swing) == (13, 39, 1), "put there a frame late: %s" % (held(lambda k: with_hand(k - 1), swing),))
check(held(lambda k: ((40, 0, 100), 0), swing) is None, "a cup the hand goes past")
check(held(lambda k: ((8, 5, 100), 0), lambda k: ((0, 0, 100), 0)) is None, "a hand that rests on a thing holds nothing yet")
check(held(lambda k: with_hand(min(k, 25)), swing)[1] <= 26, "let go of, it stays behind: %s" % (held(lambda k: with_hand(min(k, 25)), swing),))
check(held(with_hand, swing, near=lambda k: k < 20)[1] == 19, "out of reach it is not held")


# ---- the sources
class Asset:
    asset_class = "Texture2D"

    def __init__(self, name, sources):
        self.package_name, self.text = "/Game/Art/" + name, json.dumps(sources)

    def get_tag_value(self, _name):
        return self.text


with tempfile.TemporaryDirectory() as root:
    art = os.path.join(root, "Content", "Art")
    os.makedirs(art)
    md5 = lambda b: hashlib.md5(b).hexdigest()
    assets = []
    for name, imported, now, at, digest in [
        ("same", b"a", b"a", 100, True),          # untouched
        ("checked_out", b"a", b"a", 900, True),   # another time, the same content
        ("edited", b"a", b"b", 900, True),
        ("other_part", b"a", b"b", 900, True),    # the file changed, and Relay found this asset's part of it the same
        ("older_no_digest", b"a", b"b", 50, False),
        ("newer_no_digest", b"a", b"b", 900, False),
    ]:
        path = os.path.join(art, name + ".png")
        with open(path, "wb") as f:
            f.write(now)
        os.utime(path, (at, at))
        assets.append(Asset(name, [{"RelativeFilename": name + ".png", "Timestamp": "100", "FileMD5": md5(imported) if digest else "0" * 32}]))
    assets += [Asset("gone", [{"RelativeFilename": "../../elsewhere/x.png", "Timestamp": "1", "FileMD5": ""}]), Asset("made_here", [])]
    # A font face, as Unreal 5.9 imports one: the year 1 and no MD5.
    open(os.path.join(art, "font.ttf"), "wb").close()
    assets.append(Asset("font", [{"RelativeFilename": "font.ttf", "Timestamp": "-62135596800", "FileMD5": ""}]))

    class Registry:
        def get_assets_by_path(self, _root, recursive=True):
            return assets

        def is_loading_assets(self):
            return False

    unreal.AssetRegistryHelpers = type("H", (), {"get_asset_registry": staticmethod(Registry)})
    unreal.Paths = type("P", (), {"convert_relative_path_to_full": staticmethod(lambda p: p), "project_content_dir": staticmethod(lambda: os.path.join(root, "Content")),
                                  "launch_dir": staticmethod(lambda: root)})
    code = "ARGS_JSON = %r\n%s\n%s" % (json.dumps({"checks": ["sources"], "same_part": ["/Game/Art/other_part"]}), open(os.path.join(SRC, "common.py")).read(), open(os.path.join(SRC, "asset_audit.py")).read())
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(compile(code, "asset_audit.py", "exec"), {})
    said = json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])
    check(sorted(f["asset"].rsplit("/", 1)[1] for f in said["findings"]) == ["edited", "newer_no_digest", "older_no_digest"], "the changed sources: %s" % said["findings"])
    check([f["asset"] for f in said["findings"] if "old version" in f["problem"]] == ["/Game/Art/older_no_digest"], "an older source is not to be imported: %s" % said["findings"])
    check(said["counts"] == {"sources_compared": 6, "sources_not_here": 1, "sources_changed": 2, "sources_older": 1, "sources_untold": 1}, "the counts: %s" % said["counts"])

# ---- the plugin's dodge calculator
sys.path.insert(0, os.path.join(SRC, "../../../../plugins/unreal-engine/skills/unreal-gameplay/scripts"))
import dodge_check as dodge
plain, string, fast, fire = dodge.EXAMPLE
_, way, blows, notes = dodge.check(plain, dodge.DODGE, 60)
check(way["new"] and blows >= 1 and not notes, "a plain cut is fair to everybody: %s" % notes)
check(len(dodge.window(dodge.ready(plain, 60)[0], dodge.DODGE, 60)) == 13, "0.30 s of protection against a 0.10 s blow leaves 217 ms")
check(len(dodge.check(string, dodge.DODGE, 60)[1]["good"]) == 3, "a string of three takes three dodges")
check(dodge.check(string, dict(dodge.DODGE, cost=40.0), 60)[1]["by heart"] is None, "and three dodges need the stamina for three")
check(dodge.check(fast, dodge.DODGE, 60)[1]["good"] is None and dodge.check(fast, dodge.DODGE, 60)[1]["by heart"], "a blow faster than the eye is only for those who know it")
check(dodge.check(fire, dodge.DODGE, 60)[1]["by heart"] is None, "nothing lasts through half a second of fire")
check(dodge.check(dict(fire, hits=[dict(fire["hits"][0], clear=200, locks=0.5)]), dodge.DODGE, 60)[1]["new"], "but he can leave it when it is small enough")

print("ok")
