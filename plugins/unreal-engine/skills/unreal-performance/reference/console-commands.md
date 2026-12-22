# Commands and variables

Checked against the 5.9 source unless the note says otherwise. Before you use one that isn't here: `rg -F '"r.Name"' Engine/Source Engine/Plugins`.
Run them with `-ExecCmds="a,b"`, `-dpcvars=x=1,y=2`, `ue_python console`, or from an ini. `DefaultEngine.ini`, `[SystemSettings]`, sets them for the project, `DefaultScalability.ini` per quality level.

**Who wins**, weakest first: constructor, quality level, game setting, project setting, `[SystemSettings]`, device profile (`-dpcvars` too), ConsoleVariables.ini, command line, code, console. A weaker writer is ignored. [source] `IConsoleManager.h`
Type a name without a value to see the current value and who set it. `ECVF_ReadOnly` variables only take values from ini or command line.

## On the command line

| Flag | Does |
|---|---|
| `-game -RenderOffscreen -Unattended -NoSound -ResX=2560 -ResY=1440 -ForceRes` | A run without a window at a fixed size |
| `-csvGpuStats` | GPU passes in every CSV frame |
| `-csvCaptureFrames=N` | Capture from the very first frame, to look at startup |
| `-csvABTest="r.X=0,1"`, `-csvABTestSwitchDuration=150` | Flip a setting during the capture |
| `-csvMetadata="key=value,key2=value2"` | Write what you tested into the file |
| `-csvStartOnEvent=`, `-csvStopOnEvent=` | Capture from one mark to another |
| `-Deterministic -FPS=30` | Fixed step and fixed random seed |
| `-trace=default,task -tracefile=<path>` | A trace into a file |
| `-trace=default,memory`, `-trace=default,loadtime,assetloadtime,file` | Memory; loading |
| `-statnamedevents` | Stat names in traces, at some cost |
| `-clearPSODriverCache` | Start with no built shaders from the engine's cache |

## Capture and report

| Command | Does |
|---|---|
| `csvprofile start`, `stop`, `frames=N`, `exitoncompletion` | One argument per call |
| `r.ProfileGPU.ShowUI 0`, then `ProfileGPU` | One frame of passes into the log |
| `Trace.Start`, `Trace.Stop`, `Trace.File`, `Trace.Bookmark`, `Trace.RegionBegin` | Traces while running |
| `Trace.SnapshotFile` | Saves the last seconds: good for a hitch that already happened |
| `stat dumphitches` | Logs what ran in each hitch. The limit is `t.HitchFrameTimeThreshold`, 60 ms by default: set 50 for a 30 fps game |
| `memreport -full`, `rhi.DumpMemory`, `rhi.DumpResourceMemory 50` | Memory |
| `obj list class=Texture2D`, `dumpticks` | Objects, ticks |

## On screen (put them in a screenshot)

`stat unit`, `unitgraph`, `gpu`, `game`, `scenerendering`, `initviews`, `rhi`, `anim`, `physics`, `niagara`, `streaming`, `memory`, `levels`, `slate`, `PSOPrecache`, `none`.

View modes: `viewmode lit`, `unlit`, `shadercomplexity`, `quadoverdraw`, `lightcomplexity`, `lodcoloration`.
Shadows: `r.Shadow.Virtual.Visualize cache`, `vpage`, and `r.Shadow.Virtual.Stats 1`. Nanite: `r.Nanite.Visualize Overdraw`, `r.Nanite.ShowStats 1`. MegaLights: `r.MegaLights.Visualize`.
Turn every one off before you time anything.

## Quick tests: what is the cost made of?

Change one, compare, put it back.

| Set | If the frame gets much faster, the cost is |
|---|---|
| `r.ScreenPercentage 50` | Pixels: light, fog, hair, post |
| `r.Lumen.DiffuseIndirect.Allow 0`, `r.Lumen.Reflections.Allow 0` | Lumen |
| `r.Shadow.Virtual.Cache 0` (it gets slower) | The gap is what caching saves. A small gap means the cache is already useless |
| `r.Shadow.Virtual.SMRT.RayCountLocal 0` | Soft shadow sampling |
| `r.VolumetricFog 0` | Fog |
| `r.HairStrands.Strands 0` | Hair strands |
| `r.Nanite.MaxPixelsPerEdge 4` | Triangles |
| `r.Streaming.MipBias 1` | Texture memory |

## Distance and density

| Variable | Note |
|---|---|
| `r.ViewDistanceScale`, `foliage.DensityScale`, `foliage.LODDistanceScale`, `grass.CullDistanceScale` | Set by quality levels |
| `r.ForceLOD`, `r.StaticMeshLODDistanceScale`, `r.SkeletalMeshLODBias` | For testing. Fix the mesh instead |
| `r.LightMaxDrawDistanceScale` | Scales every light's `MaxDrawDistance`. Set that distance on small lamps |

## Quality levels

`sg.ViewDistanceQuality`, `sg.AntiAliasingQuality`, `sg.ShadowQuality`, `sg.GlobalIlluminationQuality`, `sg.ReflectionQuality`, `sg.PostProcessQuality`, `sg.TextureQuality`, `sg.EffectsQuality`, `sg.FoliageQuality`, `sg.ShadingQuality`: 0 to 4. `sg.ResolutionQuality` is a percentage. `scalability 0..3` sets all.
Fog belongs to shadow quality, hair samples to shading quality. `UGameUserSettings` changes them from a menu.

## Collector

| Variable | Note |
|---|---|
| `gc.TimeBetweenPurgingPendingKillObjects` | 61.1 s from the engine's ini |
| `gc.AllowIncrementalReachability` | Off, experimental |
| `gc.CollectGarbageEveryFrame 1` | Finds missing references. Never ship it |
| `obj gc` | Collect now |
