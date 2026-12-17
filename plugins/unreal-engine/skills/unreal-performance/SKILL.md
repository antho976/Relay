---
name: unreal-performance
description: Frame rate, stutter and memory in Unreal Engine 5.9. Load before adding lights, hair, fog, particles or many characters, before changing Lumen, MegaLights, shadow, Nanite, TSR or dynamic resolution settings, when a game is slow, hitches or fills the video memory, and before quoting any speed. Has budgets per pass, what each setting costs, and a script that compares two settings fairly without a screen.
---

# Unreal performance

Tags: [tested] measured in our test project, [source] read in the 5.9 engine source, [docs] Epic's documentation or talk,
[practice] studios and practitioners, [judgement] our opinion.
Our example is a realistic third-person game: 1440p at 30 fps on a 12 GB RTX 4070, Linux, Vulkan. Other targets need other numbers, not another method.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_profile,mcp__unreal__ue_play,mcp__unreal__ue_console,mcp__unreal__ue_asset_audit,mcp__unreal__ue_asset_refs,mcp__unreal__ue_screenshot,mcp__unreal__ue_log`.

| Tool | What it gives you |
|---|---|
| `ue_profile` | frame, game, draw and GPU times while the game runs |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_console` | one console command or variable |
| `ue_asset_audit` | oversized textures, missing references, source files newer than their import |
| `ue_asset_refs` | what uses an asset, and what it uses |
| `ue_screenshot` | a picture from any place in the level |
| `ue_log` | the editor's or game's log, filtered |

## Which page to read

| You are about to | Read |
|---|---|
| Measure anything, compare two settings, open a trace, use the engine's perf tools | `reference/measuring.md` |
| Change lighting, shadows, hair, fog, resolution or a quality level | `reference/gpu-budget-and-settings.md` |
| Hunt a stutter, memory, ticks, many enemies, loading | `reference/cpu-memory-hitches.md` |
| Look up a command or console variable | `reference/console-commands.md` |

Script: `python3 scripts/csvperf.py show run.csv`, `... compare --a A*.csv --b B*.csv`, `... ab run.csv r.Some.CVar` (standard library only).

## What good looks like

- 99 of 100 frames stay under the budget (33.3 ms at 30 fps) in the worst place of the game, not the average place.
- No frame over twice the budget after loading, including the first shot, first explosion and first enemy.
- Dynamic resolution rarely sits at its lower limit. If it does, the content is too expensive and the picture is paying for it.
- Two gigabytes of video memory stay free for the desktop and for surprises. [judgement]

**What an agent can do alone:** find the expensive pass, compare settings, fix ticks, loading and shadow caching, set budgets. Off-screen captures of whole-frame times and hitches work well. [tested] The per-pass switch and the engine's A/B switch we know from the source only.

**What stays weak:** how smooth it feels. Off-screen there is no window and no display to wait for, so frame pacing can't be judged there.
A cheaper setting can also look worse in motion in a way no still picture shows. Ask the person for one minute of play with the final settings.

## First decide where the time goes

Game thread, render thread and GPU work at the same time. The frame takes about as long as the slowest one.

| What you see | Meaning | Next |
|---|---|---|
| `GPUTime` close to `FrameTime` | GPU bound. The normal case for a realistic game; every capture of our test project was (GPU 10 to 30 ms, game thread 1 to 5 ms) [tested] | Passes from `-csvGpuStats` |
| `GameThreadTime` close to `FrameTime` | Ticks, animation, physics, loading | `cpu-memory-hitches.md` |
| `RenderThreadTime` highest | Too many draw calls or visibility work. Development builds can also count waiting for the GPU as render thread time, a bug Epic confirmed [practice] | Check in a trace before acting |
| All low, frame high | A wait, a frame cap, or a hitch that no counter covers | A trace |

## Big choices

Costs are for 1440p output. Sources and the cases behind them are in `gpu-budget-and-settings.md`.

| Question | Take | Not when |
|---|---|---|
| Resolution | TSR at 60 to 75 % with dynamic resolution. Quality level 2: level 3 doubles the history size, which makes TSR's most expensive pass about four times as expensive [docs] | Thin wires, hair and fences shimmer: raise the percentage before the TSR level |
| Lumen tracing | Software, global distance field, while rooms are small and mirrors few. Our test scenes looked nearly the same with hardware rays [tested] | Large mirrors, glossy floors, characters in reflections, or MegaLights: those need hardware |
| Lumen level | 3 for 30 fps: designed for 8 ms at 1080p on a console, level 2 for 4 ms [docs] | Level 2 when Lumen is over 8 ms and you can't cut lights |
| Many shadowed lights | Up to about 4 moving shadowed lights on screen: virtual shadow maps [judgement]. More than that, try MegaLights: 5.5 ms for 941 lights on a PS5 at 1080p [docs] | Lamps inside shades without the fix below |
| Soft sun shadows | Ray-traced shadow map sampling (level 2 or 3) | Tight budget: the new PCSS method, `r.Shadow.Virtual.ProjectionMethodDirectional=1`, default on levels 0 and 1 [source] |
| Nanite | On for every opaque static mesh, small ones too | Faces (no morph targets [docs]), glass, hair. Foliage, assemblies and voxels are off by default in 5.9 [source] |
| Hair | Strands for the one or two heads near the camera, cards from about 3 m, nothing simulated off-screen [judgement] | Crowds |
| Substrate | Off unless a material needs layers. A pixel with two slabs pays for lighting about twice [practice] | Wet skin, car paint, cloth with a coat |
| DLSS, FSR | Not on native Linux with Vulkan: NVIDIA's Unreal plugin is Windows only, AMD's is DirectX 12 only [practice] | Windows builds |
| Frame generation | No at a 30 fps base. Intel names 40, AMD 60 as the minimum, and controls still feel like 30 [practice] | You already run 60 |

### Lamps that go dark under MegaLights
In our test project the lamps lost their light the moment MegaLights was on, and we dropped it. [tested] There were no light functions involved.
MegaLights traces against a simplified copy of the mesh, so a bulb inside a shade can end up sealed in. We have not tried the fixes yet. In this order:
1. On the light: `bOverrideRayEndBias=true` and `RayEndBias` a little larger than the distance from bulb to shade. The engine has it for exactly this case: a light inside an enclosure mesh. [source] `LightComponent.h`
2. Take the shade out of ray tracing (`bVisibleInRayTracing=false`).
3. `MegaLightsShadowMethod=VirtualShadowMap` on that light. Costs memory and time per light. [docs]
4. `bAllowMegaLights=false` on that light. It then pays the normal price.

A light function disappears for another reason: its material must fit the light function atlas, so no world position, no scene depth, no changed texture coordinates. [source] `HLSLMaterialTranslator.cpp`

## Steps that work

1. **Write the budget down** before building the scene. Copy the table below and adapt it.
2. **Pick three places**: the worst fight, the closest face, the widest view. Make each reachable with one command.
3. **Capture properly.** Fixed resolution, dynamic resolution off, no frame cap, `-csvGpuStats`, three runs, first 10 seconds dropped. The commands are in `measuring.md`.
4. **Take the biggest pass** and find its cause with a visualisation picture, not by lowering quality. Moving lights and swinging meshes usually cost more than any setting saves.
5. **Change one thing. Compare.** `csvperf.py compare` calls it real only when all runs of one side are faster than all runs of the other and the gap beats the noise.
6. **Look at both pictures at full size.** If you can't see the difference, keep the cheap one. If you can, write down what it bought.
7. **Turn dynamic resolution back on last** and check which percentage it holds in the three places.
8. **Measure the packaged build** before calling it done. `-game` with the editor binary is for comparing, not for promising.

## Numbers and limits

### Starting budget: 30 fps, 1440p output, about 67 % inside
Caps are our proposal [judgement]; the last column says what is known. We found no published per-pass numbers for an RTX 4070, so replace these with your own capture.

| Passes | Cap | Known |
|---|---|---|
| Lumen GI, reflections, scene | 8 ms | Level 3 target on consoles [docs] |
| Shadow depths and projection | 4.5 ms | Depends on how much moves. One project reported 8 to 10 ms with classic shadow maps [practice] |
| Nanite, depth, base pass | 4.5 ms | Epic's first UE5 demo: 2.5 + 2 ms, PS5, about 1400p [practice, second-hand] |
| Direct light without shadows | 2 ms | |
| Fog, smoke, glass, particles | 3 ms | Fog: 1 ms on PS4 at level 2, 3 ms on a GTX 970 at level 3 [docs] |
| Hair | 2 ms, 6 in close-ups | Up to 16 ms when one head fills the picture [tested] |
| TSR | 1.5 ms | 1.5 ms in Fortnite on consoles after async savings [docs] |
| Depth of field, blur, bloom, UI | 2 ms | |
| **Total** | **27.5 ms** | Leaves 5.8 ms for spikes |

CPU: 8 ms game thread, 6 ms render thread is plenty at 30 fps. [judgement]

### Limits worth knowing
- **Dynamic resolution aims lower than you think.** Target = `FrameTimeBudget` x 0.9. A budget of 31 gives 27.9 ms. It reads GPU time only, so it never helps a CPU problem. [source] `DynamicResolution.cpp`
- **Video memory on Vulkan:** once the engine's own allocations pass 70 % of the card (8.6 GB of 12), new textures go to system memory, and stay going there until use falls under 42 % (5.2 GB). The game doesn't crash, it gets slow. [source] `VulkanMemory.cpp`
- **The shadow page pool is memory you always pay:** pages x 128 KB. 4096 pages are 512 MB. Too few pages means missing shadows. [source]
- **`r.Streaming.PoolSize=3000` is a limit, not a use.** Our scenes wanted under 500 MB of it. [tested] Render targets took 2.2 to 2.3 GB at 1440p. [tested]
- **Test builds need an engine built from source.** The installed Linux engine offers DebugGame, Development and Shipping. [source] The CSV profiler is off in Shipping, so measure packaged Development.

## Mistakes and how to notice them

| Mistake | How it shows | Do instead |
|---|---|---|
| Polling `nvidia-smi` during a run | Regular stutter that nobody sees in play. Our own poll once a second caused the hitches we were hunting [tested] | Ask once before and once after |
| Comparing with dynamic resolution on | Both settings take the same time | `r.DynamicRes.OperationMode 0`, fixed `r.ScreenPercentage` |
| One run each | A "gain" of 0.5 ms that flips next time | Three runs per side, alternating A B A B A B |
| Averages | Good numbers, complaints about stutter | Median, 99th percentile, worst, and the time of each hitch |
| Another program on the card | All passes slower by the same factor | Check the card is idle first; one engine at a time |
| Measuring the first seconds | Shader and streaming work counted as rendering | Drop 10 seconds; look at them separately as loading |
| `-benchmark` or a fixed step for stutter hunting | Game time no longer follows the clock, so stalls don't show up in play | Fixed step for comparing passes, real time for stutter |
| `r.AllowOcclusionQueries=0` to "simplify" | Ran our machine out of memory, twice [tested] | `r.HZBOcclusion=1` is the safe comparison |
| Lowering `sg.*` levels first | Everything looks a bit worse, the cause stays | Find the light or mesh behind the pass |
| Async compute off "for clean numbers", then shipped | Slower game | Off while reading passes, then decide. We keep it off on Vulkan because hair vanished for single frames, 5 in 8000 filmed, and none with it off [tested] |
| A capture stopped by killing the game | The file has no closing header; late columns have no names. `csvperf.py` says so | `csvprofile exitoncompletion` |

## Checklist

By machine:
- [ ] Three captures per place, `-csvGpuStats`, 2560x1440 forced, percentage written into the metadata.
- [ ] 99th percentile under budget in all three places, packaged Development build.
- [ ] `csvperf.py show` lists no hitch after the warm-up, or each has a named cause.
- [ ] No pass over its cap without a written reason.
- [ ] The log has no `Encountered ... PSO creation hitches`, no `Page Pool overflow`, no `Out of ... Memory`.
- [ ] Every console variable you wrote exists: `rg -F '"r.Name"' Engine/Source`.
- [ ] Video memory asked once at the worst place: total of all programs under 10 GB of 12.

By picture:
- [ ] Virtual shadow map cache view: standing still, the room is green; only what moves is red.
- [ ] Same frame with the old and the new setting, full size, side by side: the loss is named or there is none.
- [ ] Close-up of hair, a lamp and a mirror at the lowest percentage dynamic resolution reaches.

By the person: one minute in the worst place, in a real window.
