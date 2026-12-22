#!/usr/bin/env python3
"""The window on a stage: a throwaway engine with chats in it (relay-core's chat_stage example),
a private virtual compositor, and the window filling it. Nothing opens on a desktop, nothing of
the person's own Relay is touched, and no Claude usage is spent.

    stage.py up [--turns N] [--live] [--claude [--model M] [--effort E]] [--rows FILE.sql] [--changes N [--files M]] [--repo PATH] [--size 1600x1000] [--frames] [--session-bus]
                                                          start it all; runs until `down`. --frames: the
                                                          window draws every frame and writes its frame
                                                          times to target/desktop-stage/frames.jsonl.
                                                          A clip the window plays sounds nowhere
                                                          (SDL_AUDIODRIVER=dummy)
    stage.py drag X Y DX DY [STEPS]                       press, move in STEPS frames, release (a scrollbar's thumb:
                                                          KWin's fake wheel carries no click steps, which GPUI wants)
    stage.py shot OUT.png                                 a picture of the window
    stage.py click X Y | rclick X Y | move X Y | scroll X Y DY   pointer, in window pixels (rclick: the right button)
    stage.py type "words" | key enter|ctrl+c|shift+pageup  the keyboard, on a US layout whatever the desktop's is
    stage.py stat                                         the window's memory and processor time
    stage.py told SECONDS [press]                         be the notification service for that long: each
                                                          notification is printed, and pressed with `press`
    stage.py down

Needs: kwin_wayland, dbus-run-session, python-gobject and Pillow; `cargo build -p relay-cli -p
relay-core --example chat_stage` at the root, and the window built in release
(`CARGO_TARGET_DIR=target/relay-desktop cargo build --release` in apps/relay-desktop).
"""
import json, os, signal, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
# Two builds compared are two stages: each names its own folder, window and engine.
OUT = Path(os.environ.get("STAGE_OUT") or ROOT / "target" / "desktop-stage")
STATE = OUT / "state.json"
# V5_WINDOW names another build of the window, to compare two on one machine.
WINDOW = Path(os.environ.get("V5_WINDOW") or ROOT / "target" / "relay-desktop" / "release" / "relay-desktop")
STAGE = Path(os.environ.get("V5_ENGINE") or ROOT / "target" / "debug" / "examples" / "chat_stage")
FAKE = ROOT / "scripts" / "wayland-fake-input.py"
TCK = os.sysconf("SC_CLK_TCK")

# evdev codes for what `type` and `key` can press.
KEYS = {c: k for k, row in ((16, "qwertyuiop"), (30, "asdfghjkl"), (44, "zxcvbnm")) for k, c in zip(range(k, k + len(row)), row)}
KEYS.update({" ": 57, ".": 52, ",": 51, "-": 12, "/": 53, "1": 2, "2": 3, "3": 4, "4": 5, "5": 6, "6": 7, "7": 8, "8": 9, "9": 10, "0": 11})
KEYS.update({";": 39, "'": 40, "`": 41, "\\": 43, "=": 13, "[": 26, "]": 27})
# What Shift makes of a key on a US layout.
SHIFTED = dict(zip('~!@#$%^&*()_+{}|:"<>?', "`1234567890-=[]\\;',./"))
NAMED = {"enter": 28, "escape": 1, "tab": 15, "backspace": 14, "up": 103, "down": 108, "left": 105, "right": 106, "pageup": 104, "pagedown": 109,
         "home": 102, "end": 107, "insert": 110, "delete": 111, "ctrl": 29, "shift": 42, "alt": 56}


def code(char):
    """The key that types `char`, with Shift held when it takes it; None for one the layout lacks."""
    if char in KEYS:
        return str(KEYS[char])
    plain = SHIFTED.get(char, char.lower() if char.isupper() else None)
    return f"42+{KEYS[plain]}" if plain in KEYS else None


def clean_env():
    env = {k: v for k, v in os.environ.items() if not k.startswith("RELAY_") or k == "RELAY_BIN"}
    env.pop("WAYLAND_DISPLAY", None)
    env["DISPLAY"] = ""
    return env


def up(args):
    size = args[args.index("--size") + 1] if "--size" in args else "1600x1000"
    width, height = size.split("x")
    OUT.mkdir(parents=True, exist_ok=True)
    for needed in (WINDOW, STAGE):
        assert needed.is_file(), f"build {needed} first (see this file's head)"
    env = clean_env()
    sock = f"relay-desktop-stage-{os.getpid()}"
    children = []

    def end(*_):
        for child in reversed(children):
            try:
                os.killpg(child.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        STATE.unlink(missing_ok=True)
        sys.exit(0)

    signal.signal(signal.SIGTERM, end)
    signal.signal(signal.SIGINT, end)
    # A bus of its own, so the compositor's names are not the desktop's; with no services to
    # start, so nothing of the desktop's (portals, the keyring) is started on it.
    conf = OUT / "bus.conf"
    conf.write_text('<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><policy context="default">'
                    '<allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>')
    bus = subprocess.Popen(["dbus-daemon", f"--config-file={conf}", "--print-address=1", "--nofork"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
                           env=env, start_new_session=True)
    children.append(bus)
    address = bus.stdout.readline().strip()
    env["DBUS_SESSION_BUS_ADDRESS"] = address
    kwin = subprocess.Popen(["kwin_wayland", "--virtual", "--no-lockscreen", f"--socket={sock}", "--width", width, "--height", height],
                            env=dict(env, KWIN_WAYLAND_NO_PERMISSION_CHECKS="1", KWIN_XKB_DEFAULT_KEYMAP="1", XKB_DEFAULT_LAYOUT="us"), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    children.append(kwin)
    runtime = Path(os.environ["XDG_RUNTIME_DIR"])
    deadline = time.monotonic() + 15
    while not (runtime / sock).exists():
        assert kwin.poll() is None and time.monotonic() < deadline, "kwin_wayland --virtual did not start"
        time.sleep(0.05)
    stage_args = [a for a in args if a not in ("--size", size, "--frames", "--session-bus")]
    stage = subprocess.Popen([str(STAGE), *stage_args], env=env, stdout=subprocess.PIPE, text=True, start_new_session=True)
    children.append(stage)
    stage_runtime, live = None, None
    while True:
        line = stage.stdout.readline()
        assert line, "the stage's engine ended before it was ready"
        if line.startswith("runtime "):
            stage_runtime = line.split(" ", 1)[1].strip()
        if line.startswith("ready "):
            live = line.split("live=")[1].split()[0]
            break
    # A clip played on the stage is heard nowhere: ffplay's sound goes to SDL's dummy device.
    window_env = dict(env, WAYLAND_DISPLAY=sock, RELAY_SOCKET=f"{stage_runtime}/relay-v4/test.sock", RELAY_DESKTOP_WINDOW="maximized", SDL_AUDIODRIVER="dummy")
    if "--session-bus" in args:
        # For a memory reading as on the desktop: the window (and only it) on the bus this was
        # started from, where the settings portal answers. Pictures still come from the private one.
        window_env["DBUS_SESSION_BUS_ADDRESS"] = os.environ.get("DBUS_SESSION_BUS_ADDRESS", address)
    if "--frames" in args:
        window_env["RELAY_DESKTOP_FRAMES"] = str(OUT / "frames.jsonl")
    window = subprocess.Popen([str(WINDOW)], env=window_env,
                              stdout=open(OUT / "window.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
    children.append(window)
    STATE.write_text(json.dumps({"up": os.getpid(), "bus": address, "wayland": sock, "window": window.pid, "stage_runtime": stage_runtime, "live": live,
                                 "width": int(width), "height": int(height)}))
    print(f"up: window {window.pid}, live chat {live}", flush=True)
    while True:
        for child in children:
            if child.poll() is not None:
                print(f"{child.args[0]} ended ({child.returncode})", flush=True)
                end()
        time.sleep(0.5)


def state():
    assert STATE.is_file(), "nothing is up: stage.py up"
    return json.loads(STATE.read_text())


def shot(out):
    import gi
    gi.require_version("Gio", "2.0")
    from gi.repository import Gio, GLib
    from PIL import Image
    s = state()
    bus = Gio.DBusConnection.new_for_address_sync(s["bus"], Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
    read, write = os.pipe()
    fds = Gio.UnixFDList.new()
    at = fds.append(write)
    os.close(write)
    answer, _ = bus.call_with_unix_fd_list_sync("org.kde.KWin", "/org/kde/KWin/ScreenShot2", "org.kde.KWin.ScreenShot2", "CaptureWorkspace",
                                                GLib.Variant("(a{sv}h)", ({}, at)), None, Gio.DBusCallFlags.NONE, 10000, fds, None)
    meta = answer.unpack()[0]
    del fds
    data = b""
    with os.fdopen(read, "rb") as pipe:
        data = pipe.read()
    # QImage's formats: 4 to 6 are 0xAARRGGBB words (BGRA in memory), 16 to 18 are bytes in RGBA order.
    order = "BGRA" if meta.get("format", 6) in (4, 5, 6) else "RGBA"
    image = Image.frombuffer("RGBA", (meta["width"], meta["height"]), data, "raw", order, meta["stride"], 1).convert("RGB")
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    image.save(out)
    print(f"{out} {image.width}x{image.height}")


def told(seconds, press):
    """Stands in for the desktop's notification service on the stage's bus for `seconds`: each
    notification is printed, and pressed half a second later when `press`."""
    import gi
    gi.require_version("Gio", "2.0")
    from gi.repository import Gio, GLib
    bus = Gio.DBusConnection.new_for_address_sync(state()["bus"], Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
    face = Gio.DBusNodeInfo.new_for_xml("""<node><interface name="org.freedesktop.Notifications">
      <method name="Notify"><arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
        <arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method>
      <method name="GetCapabilities"><arg type="as" direction="out"/></method>
      <method name="GetServerInformation"><arg type="s" direction="out"/><arg type="s" direction="out"/><arg type="s" direction="out"/><arg type="s" direction="out"/></method>
      <method name="CloseNotification"><arg type="u" direction="in"/></method>
      <signal name="ActionInvoked"><arg type="u"/><arg type="s"/></signal><signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal>
    </interface></node>""").interfaces[0]
    path, name, count = "/org/freedesktop/Notifications", "org.freedesktop.Notifications", [0]

    def act(note):
        if press:
            bus.emit_signal(None, path, name, "ActionInvoked", GLib.Variant("(us)", (note, "default")))
        bus.emit_signal(None, path, name, "NotificationClosed", GLib.Variant("(uu)", (note, 2)))
        return False

    def call(_bus, _sender, _path, _face, method, args, answer):
        if method == "Notify":
            count[0] += 1
            _, _, _, title, body, actions, _, _ = args.unpack()
            print(json.dumps({"title": title, "body": body, "actions": actions}), flush=True)
            GLib.timeout_add(500, act, count[0])
            answer.return_value(GLib.Variant("(u)", (count[0],)))
        elif method == "GetCapabilities":
            answer.return_value(GLib.Variant("(as)", (["actions", "body"],)))
        elif method == "GetServerInformation":
            answer.return_value(GLib.Variant("(ssss)", ("stage", "relay", "1", "1.2")))
        else:
            answer.return_value(None)

    bus.register_object(path, face, call, None, None)
    Gio.bus_own_name_on_connection(bus, name, Gio.BusNameOwnerFlags.NONE, None, None)
    loop = GLib.MainLoop()
    GLib.timeout_add(int(seconds * 1000), loop.quit)
    loop.run()


def fake(*args):
    s = state()
    subprocess.run(["python3", str(FAKE), *map(str, args)], env=dict(os.environ, WAYLAND_DISPLAY=s["wayland"]), check=True, timeout=20)


def stat():
    """What the window holds: its share of memory with what was swapped out counted (a busy
    machine swaps an idle window out, and that memory is still the window's). That share moves
    with how many other programs have the graphics driver loaded, by 20 MiB for the same window
    (and what no other program shares moves with it): to compare two builds, read `rss_mib`,
    which only the window moves, on a machine that is not swapping."""
    pid = state()["window"]
    roll = {}
    for line in open(f"/proc/{pid}/smaps_rollup"):
        part = line.split()
        if len(part) >= 3 and part[-1] == "kB":
            roll[part[0].rstrip(":")] = int(part[1])
    fields = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    switches = 0
    for task in os.listdir(f"/proc/{pid}/task"):
        try:
            switches += sum(int(line.split()[1]) for line in open(f"/proc/{pid}/task/{task}/status") if line.startswith("voluntary_ctxt"))
        except OSError:
            pass  # It ended meanwhile: a model is drawn by threads of its own.
    print(json.dumps({"held_mib": round((roll["Pss"] + roll.get("SwapPss", 0)) / 1024, 1), "pss_mib": round(roll["Pss"] / 1024, 1), "swapped_mib": round(roll.get("SwapPss", 0) / 1024, 1),
                      "rss_mib": round(roll["Rss"] / 1024, 1), "wakeups": switches, "cpu_s": round((int(fields[11]) + int(fields[12])) / TCK, 2),
                      "threads": len(os.listdir(f"/proc/{pid}/task"))}))


def main():
    what, args = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "up":
        up(args)
    elif what == "shot":
        shot(args[0])
    elif what in ("click", "rclick", "move", "drag"):
        fake(what, *args)
    elif what == "scroll":
        fake("scroll", *args)
    elif what == "type":
        # One client for the whole text, after a tap of Shift: the first key of a new fake
        # keyboard arrives with its keymap and is lost.
        fake("keys", 0, 42, *filter(None, map(code, args[0])))
    elif what == "key":
        # A named key or one character, after the keys held with it: ctrl+c, ctrl+shift+v.
        fake("keys", 0, 42, "+".join(str(NAMED.get(name) or KEYS[name]) for name in args[0].split("+")))
    elif what == "ask":
        # One request to the stage's own throwaway engine, as the window sends them, and its answer.
        import socket
        with socket.socket(socket.AF_UNIX) as link:
            link.connect(str(Path(state()["stage_runtime"]) / "relay-v4" / "test.sock"))
            # An id of its own each time: the engine refuses one it has seen with other words.
            link.sendall((json.dumps({"v": 1, "id": str(__import__("uuid").uuid4()), "actor": "user", "op": args[0], "payload": json.loads(sys.stdin.read() if args[1] == "-" else args[1]) if len(args) > 1 else {}}) + "\n").encode())
            print(link.makefile().readline().strip())
    elif what == "told":
        # told SECONDS [press]: be the notification service for that long, pressing each one.
        told(float(args[0]), args[1:] == ["press"])
    elif what == "stat":
        stat()
    elif what == "down":
        os.kill(state()["up"], signal.SIGTERM)
    else:
        print(__doc__)
        sys.exit(2)


main()
