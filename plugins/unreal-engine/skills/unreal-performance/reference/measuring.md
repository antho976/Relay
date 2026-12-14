# Measuring without a screen

## Which build

| Build | Use it for | Limits |
|---|---|---|
| `-game` with the editor binary | Comparing settings, finding passes. No cook needed | Slower CPU and more memory than the real thing |
| Packaged Development | The number you report | Stats and the CSV profiler are in |
| Packaged Test | Closest to Shipping with profiling | Needs an engine built from source: the installed Linux engine has DebugGame, Development and Shipping only [source] `BaseEngine.ini`, `InstalledPlatforms` |
| Shipping | Last check with a stopwatch or an outside frame counter | No CSV profiler, no GPU stats by default [source] `CsvProfilerConfig.h` |
| Play in the editor, `ue_profile` | A quick look while the editor is open | Contains the editor's own cost. It reports the average, 95th percentile and worst frame; don't compare it with the other rows |

## One capture

```bash
env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEODRIVER=dummy \
"$UE/Engine/Binaries/Linux/UnrealEditor" "$PROJECT" /Game/Maps/Worst -game \
  -RenderOffscreen -Unattended -NoSplash -NoSound -ResX=2560 -ResY=1440 -ForceRes \
  -csvGpuStats -csvMetadata="setting=A,place=worst" \
  -dpcvars=r.DynamicRes.OperationMode=0,r.ScreenPercentage=67,r.RDG.AsyncCompute=0 \
  -ExecCmds="t.MaxFPS 0,csvprofile exitoncompletion,csvprofile frames=2400"
```
The file lands in `Saved/Profiling/CSV/`. Then `python3 scripts/csvperf.py show <file>`.

- **`-csvGpuStats` is the switch that matters.** It adds one column per GPU pass to every frame, so you get percentiles per pass instead of one snapshot. It is off by default. [source] `CsvProfiler.cpp`, `GPUProfiler.cpp` Only the graphics queue is written, so work on async compute is missing: turn async compute off while you read passes.
- `csvprofile` takes one argument per call, so `exitoncompletion` and `frames=` are two commands. [source]
- Without a window nothing waits for a display. Frames come as fast as the card allows, unless your game sets a cap itself.
- Start each run from the same saved place with the same input: a camera path, a scripted fight, or a fixed camera.
- Don't poll `nvidia-smi`, don't film, don't compile, don't run a second engine.

### Fixed step or real time

| Question | Use | Why |
|---|---|---|
| Which setting costs more GPU time? | `-Deterministic -FPS=30` | Every frame moves the game by 1/30 s and the random seed is fixed, so frame 500 shows the same picture in both runs. [source] `LaunchEngineLoop.cpp` |
| Does it stutter? Does loading keep up? | No fixed step | With it the game waits for slow frames, and streaming gets more or less real time per game second than a player would give it [judgement] |

`FrameTime` in the CSV is real time in both cases. [source]
Dynamic resolution, physics substeps and anything that reads the clock behave differently under a fixed step. Film with it, compare passes with it, don't judge smoothness with it.

## Comparing two settings

### Way 1: separate runs (works for everything)
```bash
for i in 1 2 3; do
  for s in A B; do ./capture.sh $s $i; done      # A B A B A B, so a warming card hits both sides
done
python3 scripts/csvperf.py compare --a A1.csv A2.csv A3.csv --b B1.csv B2.csv B3.csv
```
`capture.sh` is the command above with the setting swapped in `-dpcvars`, moving the newest CSV to its name.
The script prints A, B, the difference and the noise, for the frame and for the passes that changed most. `REAL` needs all runs of one side below all runs of the other, and a gap larger than the spread within a side.

### Way 2: switching inside one run (best for small differences)
The engine can flip a console variable while it captures:
```bash
  -csvABTest="r.Shadow.Virtual.SMRT.RayCountLocal=4,8" -csvABTestSwitchDuration=150
```
```bash
python3 scripts/csvperf.py ab run.csv r.Shadow.Virtual.SMRT.RayCountLocal --settle 60
```
[source] `CsvProfiler.cpp`, class `FCsvABTest`. The engine writes the active value into a column. The script drops 60 frames after each switch and compares neighbouring blocks, so slow drift cancels out.

- **Raise the switch duration.** The default is 7 frames. Lumen, TSR and the shadow cache carry history for longer than that, so the default mixes both settings. [judgement]
- Use a fixed camera or a slow loop. The two sides never show the same frame.
- Don't set the same variable with `-ExecCmds`. The console has a higher priority than the test, so the flip is ignored without a word. `-dpcvars` is fine. [source] `IConsoleManager.h`
- Numbers only. Not for read-only variables, and not for anything that reallocates memory or compiles shaders, such as pool sizes.
- Not in Shipping.

We tested the script on our own captures and on made-up data with a known difference of 1.2 ms under a drift of 4 ms; it found 1.2 ms. [tested] The engine's A/B switch itself we have only read in the source.

## One frame in detail

```
r.ProfileGPU.ShowUI 0
ProfileGPU
```
prints the whole pass tree into the log. Without the first line the engine tries to open a window. Useful: `r.ProfileGPU.Root` (filter), `r.ProfileGPU.ThresholdPercent`, `r.ProfileGPU.Sort`. One frame is a clue, never a result.

## Traces: Unreal Insights without its window

Record with `-trace=default,task -tracefile=/path/run.utrace`. `default` is cpu, gpu, frame, log, bookmark, screenshot and region. [source] `TraceAuxiliary.cpp`
For loading add `loadtime,assetloadtime,file`; for memory start with `-trace=default,memory`.

The engine ships `Engine/Binaries/Linux/UnrealInsightsMCP`, an experimental program that reads traces with no window. We ran it on a sample trace: help, server mode and export work. [tested]

```bash
UnrealInsightsMCP run.utrace -summary
UnrealInsightsMCP run.utrace -logger=CpuProfiler -mode=Csv -columns=TimerName,ThreadName,StartTime,Duration
UnrealInsightsMCP run.utrace -logger=Counters -counter="*Texture*"
```
Started without arguments it is an MCP server over stdin and stdout. Set `UNREAL_INSIGHTS_MCP_MAX_MEMORY_MB`, because it may take half of your RAM by default.

| Step | Tool |
|---|---|
| Open the file | `trace_open` with `file_path`, plus `include_gpu`, `include_asset_loading` or `include_memory` when needed |
| List and describe the rest | `list_toolsets`, `describe_toolset` (argument `toolset_name`), then `call_tool` |
| Percentiles and hitches | `trace-cpu`: `trace_frame_summary`, `trace_hitch_analysis` (`hitch_threshold_ms`) |
| What was in one bad frame | `trace_frame_details`, `trace_timing_calltree` |
| Before and after | `trace_compare_frames`, which takes a second open trace |
| GPU busy or waiting | `trace-gpu`: `trace_gpu_overview`, `trace_gpu_frame_summary` (`budget_ms=33.3`) |
| What was loaded when | `trace-assets`: `trace_asset_load_requests` |

Busy times of different GPU queues overlap. Don't add them.

### Name your own code
```cpp
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/CsvProfiler.h"
CSV_DEFINE_CATEGORY(Enemies, true);                       // in one .cpp

void UEnemyBrain::Think()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UEnemyBrain::Think);    // seen in traces
    CSV_SCOPED_TIMING_STAT(Enemies, Think);               // a column in every CSV
    CSV_CUSTOM_STAT(Enemies, Awake, NumAwake, ECsvCustomStatOp::Set);
}

void AFight::Begin()
{
    CSV_EVENT_GLOBAL(TEXT("FightStart"));                 // a mark in the EVENTS column
}
```
Marks in the EVENTS column tell you which moment a hitch belongs to. Add them for every scene, fight and level load.

## The engine's toolsets for agents

All experimental in 5.9, reached through the editor's MCP server (see `unreal-pipeline`). We have read them, not used them for real work. [source]

**PerfToolset**

| Step | Class and tool | Can't |
|---|---|---|
| Read a capture | `CsvProfilerToolset`: `GetCsvInfo`, `TopStats`, `ReduceStat` (average, min, max, P50, P90, P95, P99 over a frame range), `ReadStatValues`, `ListEvents` | Start a capture, or compare two. Wants paths like `/Saved/Profiling/CSV/Run.csv` |
| One frame of GPU passes | `GpuProfilerToolset.TriggerGPUProfile` (`MinInclusiveMs`) | More than one frame |
| Timings now | `StatsToolset`: `GetFrameTimings`, `GetFrameTree`, `ListStatGroups`, `GetStatCounters` | Smooth over time. It measures the process it lives in, normally the editor |
| Memory | `MemoryToolset.GetProcessMemory` | Video memory. It sees system RAM only |

So: captures come from the command line, and `ReduceStat` is a fine reader for them. For comparisons use our script.

**AutomationTestToolset** (editor only): `DiscoverTests` first, then `RunTestsByFilter`, `GetTestStatus`, `GetTestResults`. Good for a pass or fail test such as "no hitch over 66 ms in this walk". It doesn't time anything itself.

**ConfigSettingsToolset** (editor only): `SearchSettings` finds a project setting by label, tooltip or console variable and returns the variable's name. Use it to look up. For writing, edit the ini text: `SetSectionProperties` saves through the settings object, can't reach `[SystemSettings]`, and we could not confirm that comments survive.

## Reading the result

1. `GPUTime` median near `FrameTime` median: GPU bound.
2. 99th percentile more than 1.4 times the median: look at the hitch list before any pass. [judgement]
3. Passes over their cap, largest first.
4. Hitches with `PSO misses` above 0: shaders. With `sync load` above 0: something loaded on the game thread. With neither, and all threads short: trace it, and check it once in a real window. We had frames of 0.2 to 0.8 s off-screen in which the game thread, render thread and GPU totals all stayed under 40 ms. [tested] We never proved the cause.
