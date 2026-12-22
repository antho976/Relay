# Stutter, video memory, CPU, many enemies

## Stutter: find the kind first

Run in real time, not with a fixed step. `csvperf.py show` lists the worst frames with their moment, and what stood beside them.

| Beside the hitch | Cause | Fix |
|---|---|---|
| PSO misses above 0, or `LogPSOHitching` in the log | A shader was built in the middle of play | Next section |
| `sync load` above 0, `FlushAsyncLoading` in EVENTS | Something was loaded on the game thread | Load it with the level, keep a reference |
| About once a minute | Garbage collection. The base interval is 61.1 s [source] `BaseEngine.ini` | Fewer UObjects; collect behind a black screen |
| First shot, first scream, first enemy | Effect, sound, animation or a whole character created on demand | Warm everything up, pool it |
| After a door or a level border | Actors registering; the limit is 5 ms per frame and actors with many components overshoot it [source] `CoreSettings.cpp` | Fewer components, instanced meshes, packed level actors |
| Camera cut | Textures, shadow pages and Lumen start from nothing | Keep the next place loaded and lit; look at it from a hidden camera before the cut [judgement] |
| Regular, every second or so | Often the measuring itself [tested] | Stop polling the card |
| Nothing beside it, all threads short | Waiting on the driver or the frame queue | A trace with `task`, then one check in a real window |

Where Epic's hitch specialist looks, in this order: level streaming, physics, spawning actors, shader building, garbage collection, synchronous loads, heavy scripts and timers. [docs, reported by the press]

### Shaders on Vulkan
- Precaching is on (`r.PSOPrecaching`, `r.Vulkan.AllowPSOPrecaching`), and then the old bundled pipeline file cache is off on Vulkan. Don't spend time recording one. [source] `VulkanRHI.cpp`
- A build over 20 ms counts as a hitch. In the log: `Encountered 50 PSO creation hitches so far (14 graphics, 36 compute). 0 of them were precached.` We saw up to 200 in a first run, two thirds of them compute. [tested] Those are mostly global shaders that show up when a feature is first used.
- A component waits for its shaders before it appears: `r.PSOPrecache.ProxyCreationStrategy=1`. Set 2 to show a plain material instead. An effect that is missing its first time is this. The two older variables are deprecated. [source] `PSOPrecache.cpp`
- Find the gaps: `r.PSOPrecache.Validation 2`, play, then `stat PSOPrecache` and the misses in the log.
- Test like a new player: `-clearPSODriverCache` removes the engine's own cache. [source] NVIDIA's driver keeps a second one, so also start with an empty folder: `__GL_SHADER_DISK_CACHE_PATH=$(mktemp -d)`.
- Behind the loading screen, show every effect, weapon and enemy to a camera for a few frames. Wait until nothing is pending:
```cpp
#include "PipelineStateCache.h"
#include "ShaderPipelineCache.h"
bool ShadersReady()
{
    return PipelineStateCache::NumActivePrecacheRequests() == 0
        && FShaderPipelineCache::NumPrecompilesRemaining() == 0;
}
```
  Epic expects under a minute on a middling processor with an empty cache. [docs]

### Loading
```cpp
UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<UAnimSequence> Scream;
UPROPERTY() TArray<TObjectPtr<UObject>> Keep;        // or the collector throws it away again
TSharedPtr<FStreamableHandle> Handle;

void AScene::Prepare()                               // seconds before it is needed
{
    Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Scream.ToSoftObjectPath(),
        FStreamableDelegate::CreateWeakLambda(this, [this] { Keep.Add(Scream.Get()); }));
}
```
- In our test project animations and sounds were read on first use in the middle of a scene, and each cost a visible stall. Loading them when the level starts and keeping references fixed it. [tested]
- Search your code for `LoadObject`, `LoadSynchronous`, `TryLoad` and `StaticLoadObject` outside constructors and loading code.
- A hard reference loads everything behind it. `ue_assets refs` or the Size Map shows how much.
- The streaming limits: `s.AsyncLoadingTimeLimit` 5 ms, `s.PriorityAsyncLoadingExtraTime` 15 ms, `s.LevelStreamingActorsUpdateTimeLimit` 5 ms. [source]

### Garbage collection
- Incremental reachability (`gc.AllowIncrementalReachability`) is still off by default and called experimental. [source] `GarbageCollection.cpp`
- Cheaper cure: fewer objects. Structs for data, pools for shots and hits, no component per bullet hole.
- Collect on purpose at fades: `GEngine->ForceGarbageCollection(true)`.

### Pools
Spawning a character takes milliseconds. Create the enemies of a fight during loading, hidden and not ticking.
```cpp
void AEnemy::Sleep()
{
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
    GetMesh()->bPauseAnims = true;
    GetCharacterMovement()->SetComponentTickEnabled(false);
}
```
Hidden is not asleep: an actor that is only hidden keeps ticking, and its lights, sounds and particles keep their cost.
In our test project hidden places still ticked, 17 unseen smoke clouds kept simulating, and shell lights stayed on with shadows for 4 s so that several overlapped. [tested]

## Video memory on a 12 GB card

What we saw at 1440p: the game took up to 6.7 GB. [tested] How it divides:

| Part | Size | Set by |
|---|---|---|
| Render targets | 2.2 to 2.3 GB [tested] | Output size and `r.DynamicRes.MaxScreenPercentage` |
| Textures | 0.1 to 0.5 GB wanted in small places [tested] | `r.Streaming.PoolSize` is only the ceiling |
| Shadow pages | 512 MB at 4096 [source] | `r.Shadow.Virtual.MaxPhysicalPages` |
| Nanite pages | 512 MB plus root pages | `r.Nanite.Streaming.StreamingPoolSize` |
| Distance fields | 8 to 64 MB [tested] | Mesh count, voxel density |
| Lumen surface cache | grows with the square of the atlas size | `r.LumenScene.SurfaceCache.AtlasSize` |
| Hair in close-ups | grows with its size on screen | Shot distance |
| Ray tracing structures, if on | measure it | Fallback meshes, skinned meshes |
| Desktop, browser, other programs | measure it | Not yours. Leave 2 GB |

### What happens when it is full
1. The engine's own allocations reach 70 % of the card (`r.Vulkan.EvictionLimitPercentage`). From then on new textures are placed in system memory, and older ones are moved out block by block. [source] `VulkanMemory.cpp`
2. The rule stays until use drops under 60 % of that limit, so under 42 % of the card. One short peak can slow the rest of the session.
3. Render targets are not moved. If one doesn't fit, it goes to system memory (`r.Vulkan.MemoryFallbackToHost`, on by default) and the frame rate collapses.
4. Only after that does the log say `Out of Local Memory` and the game ends.

The engine counts its own use against the whole card and doesn't subtract other programs. With a browser holding 3 GB the driver runs out before the engine notices. [judgement from source]

### Finding out
- `rhi.DumpMemory` and `rhi.DumpResourceMemory 50` write the list to the log. `memreport -full` writes a file.
- `r.Vulkan.LogEvictStatus 1` shows the limit being crossed.
- The CSV columns under `GPUMem` are filled on Direct3D only. On Vulkan ask `nvidia-smi` **once**, at the worst place, not during a timing run. [source] `RHIStats.cpp`
- Try a smaller card: `r.Vulkan.FakeMemoryLimit` in MB, not in Shipping.
- The Linux engine config sets a texture pool of 70 % of the card, and the log says so at start (8597 MB of 12282). `r.Streaming.PoolSize` replaces it a moment later. [source, tested] Look for `Texture pool size now` in the log.

## Game thread

At 30 fps the processor is rarely the limit in a game with few characters: our test project used 1 to 5 ms. [tested] It becomes the limit with crowds, physics and scripts.

**Ticks.** `dumpticks` lists them. Default is no tick:
```cpp
PrimaryActorTick.bCanEverTick = true;
PrimaryActorTick.bStartWithTickEnabled = false;   // on only while somebody is near
PrimaryActorTick.TickInterval = 0.1f;             // ten times a second is enough to think
```
Timers, delegates and overlap events beat polling. Waste we found in our own ticks: the power state asked from every lamp in every frame, and about 200 names built from text per face per frame. [tested] Build an `FName` once and keep it.

**Animation.**

| Distance | Setting |
|---|---|
| Near | Full |
| Far or small | `bEnableUpdateRateOptimizations = true`, off by default [source] |
| Off-screen | `EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered`. Not for characters whose hands or feet move things: use `OnlyTickMontagesAndRefreshBonesWhenPlayingMontages` |
| More than about ten at once | Plugin AnimationBudgetAllocator (not experimental, off by default): `USkeletalMeshComponentBudgeted` instead of the normal component, `SetAutoRegisterWithBudgetAllocator(true)`, enable it per world, `a.Budget.BudgetMs` (default 1.0) |

Evaluation already runs on worker threads, if the update function stays thread safe.

**Importance.** The SignificanceManager plugin gives every registered object a number and calls you back:
```cpp
#include "SignificanceManager.h"
void AEnemy::BeginPlay()
{
    Super::BeginPlay();
    if (USignificanceManager* SM = USignificanceManager::Get(GetWorld()))
    {
        SM->RegisterObject(this, TEXT("Enemy"),
            [](USignificanceManager::FManagedObjectInfo* Info, const FTransform& View)
            {
                const AActor* A = CastChecked<AActor>(Info->GetObject());
                return 1.f / FMath::Max(1.f, float(FVector::Dist(A->GetActorLocation(), View.GetLocation())));
            },
            USignificanceManager::EPostSignificanceType::Sequential,
            [](USignificanceManager::FManagedObjectInfo* Info, float Old, float New, bool bFinal)
            {
                if (!bFinal) CastChecked<AActor>(Info->GetObject())->SetActorTickInterval(New > 1.f / 1500.f ? 0.f : 0.1f);
            });
    }
}
```
Call `Update(Viewpoints)` once per frame yourself, and `UnregisterObject` in `EndPlay`.

**Physics.** Substeps multiply the cost exactly when the frame is already slow: 1/60 s steps at 30 fps are 2 per frame, at 15 fps 4. Cap them (`MaxSubsteps` 3 to 6) and cap `MaxPhysicsDeltaTime`, or a slow frame makes the next one slower. Spheres and capsules first, convex after, the full mesh never for things that move. Let debris sleep.

**A fight with ten enemies**, as a starting plan [judgement]: 3 with full thinking and full animation, 4 that think ten times a second, 3 that only hold or flank on a simple rule. No hair strands, one shadowed muzzle light at a time, sight checks spread over frames.

## Render thread
- Nanite meshes batch by themselves. For the rest: `stat scenerendering`, instanced static meshes for copies, fewer material slots.
- Occlusion queries make the render thread wait for last frame's GPU work. `r.HZBOcclusion 1` avoids it, culls a little less, and is off by default. [source] It didn't cure our stalls. [tested]
- Off-screen captures show such waits more often than a window does. Check there before rewriting anything.
