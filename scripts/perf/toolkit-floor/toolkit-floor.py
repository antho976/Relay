#!/usr/bin/env python3
"""What a window costs at rest, per toolkit: GTK 4 (each renderer), GPUI and wgpu.

Every window opens inside a private `kwin_wayland --virtual`, never on the desktop. For each
case the window is started, left to settle, then watched for a while with nobody touching it:
memory (PSS and RSS from smaps_rollup), CPU time and voluntary context switches (wakeups) over
the window, thread count and the card memory nvidia-smi gives the process.

    scripts/perf/toolkit-floor/toolkit-floor.py [--runs 2] [--settle 10] [--watch 30] [--out FILE]

The GTK side is gtk_floor.c beside this file (compiled into target/toolkit-floor). The wgpu side
is Relay Code's desktop window on a fresh data folder (its pairing screen), which must already be
built: cargo build --release --manifest-path apps/relay-code/native/Cargo.toml -p relay-code
The GPUI side is gpui_floor beside this file, its own small workspace, built with
CARGO_TARGET_DIR=target/gpui-floor cargo build --release --manifest-path scripts/perf/toolkit-floor/gpui_floor/Cargo.toml
"""
import argparse, json, os, signal, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "target" / "toolkit-floor"
TCK = os.sysconf("SC_CLK_TCK")


def rollup(pid):
    vals = {}
    for line in open(f"/proc/{pid}/smaps_rollup"):
        p = line.split()
        if len(p) >= 3 and p[-1] == "kB":
            vals[p[0].rstrip(":")] = int(p[1])
    return vals


def cpu_ticks(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return int(f[11]) + int(f[12])


def wakeups(pid):
    n = 0
    for t in os.listdir(f"/proc/{pid}/task"):
        try:
            for line in open(f"/proc/{pid}/task/{t}/status"):
                if line.startswith("voluntary_ctxt_switches"):
                    n += int(line.split()[1])
        except OSError:
            pass
    return n


def gpu_mib(pid):
    try:
        out = subprocess.run(["nvidia-smi", "--query-compute-apps=pid,used_memory", "--format=csv,noheader,nounits"],
                             capture_output=True, text=True, timeout=10).stdout
    except Exception:
        return None
    for line in out.splitlines():
        p = [x.strip() for x in line.split(",")]
        if p and p[0] == str(pid):
            return int(p[1])
    return 0


def measure(name, cmd, env, settle, watch):
    full = dict(os.environ, **env)
    full.pop("DISPLAY", None)
    t0 = time.monotonic()
    proc = subprocess.Popen(["timeout", str(int(settle + watch + 30))] + cmd, env=full,
                            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    time.sleep(1.0)
    kids = subprocess.run(["pgrep", "-P", str(proc.pid)], capture_output=True, text=True).stdout.split()
    if not kids:
        err = proc.stderr.read()[-600:] if proc.poll() is not None else ""
        proc.kill()
        return {"case": name, "error": "did not start: " + err}
    pid = int(kids[0])
    time.sleep(settle - 1.0)
    if proc.poll() is not None:
        return {"case": name, "error": "exited while settling: " + proc.stderr.read()[-600:]}
    c0, w0, m0 = cpu_ticks(pid), wakeups(pid), time.monotonic()
    time.sleep(watch)
    c1, w1, m1 = cpu_ticks(pid), wakeups(pid), time.monotonic()
    r = rollup(pid)
    row = {
        "case": name,
        "pss_mib": round(r.get("Pss", 0) / 1024, 1),
        "rss_mib": round(r.get("Rss", 0) / 1024, 1),
        "private_mib": round((r.get("Private_Clean", 0) + r.get("Private_Dirty", 0)) / 1024, 1),
        "cpu_ms_per_s": round((c1 - c0) / TCK * 1000 / (m1 - m0), 2),
        "wakeups_per_s": round((w1 - w0) / (m1 - m0), 1),
        "threads": len(os.listdir(f"/proc/{pid}/task")),
        "gpu_mib": gpu_mib(pid),
        "watch_s": round(m1 - m0, 1),
    }
    os.kill(pid, signal.SIGTERM)
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
    time.sleep(1.0)
    return row


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=int, default=2)
    ap.add_argument("--settle", type=float, default=10)
    ap.add_argument("--watch", type=float, default=30)
    ap.add_argument("--out", default=str(OUT / "readings.json"))
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)

    gtk = OUT / "gtk_floor"
    flags = subprocess.run(["pkg-config", "--cflags", "--libs", "gtk4"], capture_output=True, text=True, check=True).stdout.split()
    subprocess.run(["gcc", "-O2", "-o", str(gtk), str(Path(__file__).with_name("gtk_floor.c"))] + flags, check=True)
    wgpu = ROOT / "apps/relay-code/native/target/release/relay-code"

    sock = f"relay-floor-{os.getpid()}"
    kwin = subprocess.Popen(["kwin_wayland", "--virtual", "--no-lockscreen", f"--socket={sock}", "--width", "1440", "--height", "900"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    rt = Path(os.environ["XDG_RUNTIME_DIR"])
    for _ in range(200):
        if (rt / sock).exists():
            break
        time.sleep(0.05)
    base = {"WAYLAND_DISPLAY": sock, "GDK_BACKEND": "wayland"}
    cases = [
        ("gtk4 cairo", [str(gtk)], dict(base, GSK_RENDERER="cairo")),
        ("gtk4 ngl", [str(gtk)], dict(base, GSK_RENDERER="ngl")),
        ("gtk4 vulkan", [str(gtk)], dict(base, GSK_RENDERER="vulkan")),
    ]
    if wgpu.exists():
        cases.append(("wgpu (relay-code)", [str(wgpu), "--data", str(OUT / "relay-code-data")], base))
    else:
        print("no wgpu binary at", wgpu, file=sys.stderr)
    gpui = ROOT / "target/gpui-floor/release/gpui_floor"
    if gpui.exists():
        cases.append(("gpui", [str(gpui)], base))
    else:
        print("no GPUI binary at", gpui, file=sys.stderr)
    if a.only:
        cases = [c for c in cases if a.only in c[0]]
    rows = []
    try:
        for run in range(a.runs):
            for name, cmd, env in cases:
                row = measure(name, cmd, env, a.settle, a.watch)
                row["run"] = run + 1
                rows.append(row)
                print(json.dumps(row), flush=True)
    finally:
        kwin.terminate()
    Path(a.out).write_text(json.dumps(rows, indent=1))


if __name__ == "__main__":
    main()
