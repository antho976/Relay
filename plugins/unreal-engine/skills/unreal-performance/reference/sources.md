# Sources

## Engine source and config, 5.9.0
- `Engine/Config/BaseScalability.ini`: every quality level value in these pages.
- `Engine/Config/BaseEngine.ini`: garbage collection interval, trace presets, which builds the installed Linux engine offers.
- `Engine/Config/Linux/*.ini`: texture pool of 70 % of the card, Substrate defaults.
- `Core/Private/ProfilingDebugging/CsvProfiler.cpp`: capture commands, the A/B switch and its 7 frame default, the GPU switch.
- `Core/Private/ProfilingDebugging/TraceAuxiliary.cpp`: what the trace presets contain.
- `Core/Public/HAL/IConsoleManager.h`: which writer of a variable wins.
- `RHI/Private/GPUProfiler.cpp`: ProfileGPU options, only the graphics queue in the CSV.
- `RHI/Private/PipelineStateCache.cpp`, `Engine/Private/PSOPrecache.cpp`: shader precaching, the 20 ms hitch limit, the proxy strategy.
- `RHI/Private/RHIStats.cpp`: GPU memory columns are filled on Direct3D only.
- `VulkanRHI/Private/VulkanMemory.cpp`, `VulkanRHI.cpp`: what happens when the card fills up, precaching against the file cache.
- `Engine/Private/DynamicResolution.cpp`, `UnrealEngine.cpp`: headroom, reaction time, GPU time only, fixed step.
- `Renderer/Private/VirtualShadowMaps/*`: page size and layers, caching, resolution scale, time budget.
- `Renderer/Private/MegaLights/*`, `Engine/Classes/Components/LightComponent.h`: shadow methods, ray end bias.
- `Engine/Private/Materials/HLSLMaterialTranslator.cpp`: which light functions fit the atlas.
- `Engine/Private/Rendering/NaniteResources.cpp`: what Nanite supports by default.
- `Engine/Private/CoreSettings.cpp`, `CoreUObject/Private/UObject/GarbageCollection.cpp`: streaming limits, collector.
- `Plugins/Experimental/Toolsets/PerfToolset`, `AutomationTestToolset`, `ConfigSettingsToolset`: what each tool does.
- `Plugins/Runtime/AnimationBudgetAllocator`, `SignificanceManager`: status and signatures.
- `Binaries/Linux/UnrealInsightsMCP`: its own help and tool list. Its source isn't shipped.

## Epic's documentation and talks
- [Lumen performance guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine): 8 and 4 ms targets, half per level, 100 000 instances, 1 ms for screen space reflections on Series S.
- [MegaLights](https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine): needs, shadow methods, light functions, limits.
- [MegaLights talk, SIGGRAPH 2025](https://www.advances.realtimerendering.com/s2025/content/MegaLights_Stochastic_Direct_Lighting_2025.pdf): 5.51 ms on PS5 pass by pass; lamps shaped by meshes; when shadow maps are still needed.
- [Virtual shadow maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine): what breaks the cache, the two bills, coarse pages, views.
- [Temporal super resolution](https://dev.epicgames.com/documentation/en-us/unreal-engine/temporal-super-resolution-in-unreal-engine): 1.5 ms in Fortnite, history cost, lower limit of 50 %.
- [Volumetric fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine): 1 ms on PS4, 3 ms on a GTX 970, shadowed lights three times dearer. Old hardware, old numbers.
- [Groom performance](https://dev.epicgames.com/documentation/en-us/unreal-engine/groom-scalability-and-performance-with-unreal-engine): what each hair variable trades. No times.
- [Nanite](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine): no morph targets on skinned Nanite, fallback error.
- [PSO precaching](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine?lang=en-US): validation, loading screen, clearing the cache.
- [Animation budget allocator](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-budget-allocator-in-unreal-engine): setup and defaults.
- [5.9 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes): MegaLights 10 to 15 % faster sampling, one switch for Lumen hardware tracing, new shadow map options. We read most of the page, not its last part.
- [Substrate overview](https://dev.epicgames.com/documentation/unreal-engine/overview-of-substrate-materials-in-unreal-engine): blendable against adaptive, through search results.

## Practice
- [Epic forum, Lumen hardware tracing](https://forums.unrealengine.com/t/lumen-performance-less-relies-on-hwrt-in-5-7/2731297): staff want hardware to become the default path.
- [Epic forum, render thread time](https://forums.unrealengine.com/t/enabling-stats-causes-wait-for-gpu-to-be-counted-as-renderthread-time/2671875): GPU waits counted as render thread time, issue UE-320688. We don't know if 5.9 has the fix.
- [Epic forum, hair memory](https://forums.unrealengine.com/t/excessive-gpu-memory-usage-from-hair-strands-transient-buffers-in-close-up-scenes/2636560): close-up buffers and when they are freed.
- [Epic forum, Lumen feedback](https://forums.unrealengine.com/t/lumen-gi-and-reflections-feedback-thread/501108): reflection times on an RTX 3060, one poster.
- [Epic forum, shadow depths](https://forums.unrealengine.com/t/very-high-shadowdepths-cost-with-csm-despite-aggressive-shadow-optimization-ue-5-5-4/2735050): a project with 8 to 10 ms of shadow depths; card not named.
- [Epic forum, Substrate](https://forums.unrealengine.com/t/substrate-feedback-thread/691314): two slabs, twice the lighting. Users, not Epic.
- [Beyond3D](https://forum.beyond3d.com/goto/post?id=2205933): Nanite times of the first UE5 demo, second-hand.
- [Hitch talk, Unreal Fest 2025, as reported](https://wccftech.com/unreal-engine-declares-great-hitch-hunt-rid-games-stutters/amp/): the order of causes.
- [NVIDIA forum](https://forums.developer.nvidia.com/t/linux-support-for-ue5-dlss-plugin/328014): no Linux DLSS plugin for Unreal; the last posts are from April 2026.
- [FSR 4.1 report](https://wccftech.com/amd-fsr-4-1-finally-makes-its-vulkan-debut-in-doom-the-dark-ages-as-unreal-engine-plugin-gets-4-1-2-update/): AMD's Unreal plugin is DirectX 12 only.
- [Frame generation guide](https://wccftech.com/how-to/how-to-use-nvidia-dlss-amd-fsr-intel-xess-frame-generation-technologies/): minimum frame rates named by AMD and Intel.

## Our test project
About a dozen captures (Development, `-game`, off-screen, RTX 4070, 620 driver) with the totals quoted here. None of them had `-csvGpuStats`, so we have no pass times of our own except hair.
