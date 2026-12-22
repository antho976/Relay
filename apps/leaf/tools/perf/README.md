# Leaf perf harness

Readings: `outputs/leaf-2026-11-28/perf-baseline.md` (baseline, and its FIXES section).

- `native/crates/leaf-app/examples/perf.rs`: drives the real `App` headless on the real clock,
  renders every frame offscreen and waits for the GPU; one JSON line per run. Journeys: `cold`,
  `home-scroll`, `list-scroll --page home|following|updates`, `space-tabs`, `series`, `reader`,
  `search`, `idle`, `fonts`.
- `sandbox.sh DRIVER`: a network namespace with loopback only (it refuses to run if a site
  answers), a local Suwayomi and leaf-server on `apps/leaf/.dev` copies, then the driver inside.
  Run it capped: `systemd-run --user --scope -q -p MemoryMax=3G -p MemorySwapMax=0 unshare -rn
  apps/leaf/tools/perf/sandbox.sh apps/leaf/tools/perf/driver.sh`.
- Drivers: `driver.sh` (2-series journeys, API latency, the server's pass), `driver2.sh` (165
  series, GraphQL cost), `driver3.sh` (flat profiles), `driver_lib.sh` (`/v1/library` before and
  after: `BASE_BIN`, `NEW_BIN`), `driver_app.sh` (the app's fixes: `BASE_PERF`, `NEW_PERF`),
  `driver_gql.sh` (Suwayomi one series a request vs 40).
- Scale: `scale_proxy.py` (the phone's side: leaf-server's 2 series as N), `scale_server.py` and
  `suwa_proxy.py` (the server's side: N works whose manga ids Suwayomi's two stand for).
- `summarize.py`, `fix_summary.py`: the tables.

Nothing here reaches a real site or the owner's server: everything runs against `.dev` copies
inside the namespace.
