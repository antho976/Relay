# Where the skills' claims come from

For whoever changes a skill; no agent needs it to do a task. Read in December 2026 unless noted. The tags the skills use are defined at the top of each skill.

## unreal-animation

Read in December 2026. "Abstract" or "second hand" means we did not read the whole work.

### Models and licences
- Kimodo, README, docs and licence files (github.com/nv-tlabs/kimodo, weights 1.2): sentences, 10 s limit, pinned frames, memory, licences, chain of prompts.
- ARDY, README (github.com/nv-tlabs/ardy): skeletons, encoder memory, 10 s history, scores against Kimodo.
- HY-Motion 1.0, README and License.txt (github.com/Tencent-Hunyuan/HY-Motion-1.0): 24 to 26 GB, territory without EU, UK, South Korea, 1 million users.
- KawaiiPhysics, documentation, FAQ and Fab page: MIT, Windows officially supported, versions up to 5.6 in the table we found.
- Epic, Game Animation Sample page and blog: more than 500 clips, setting for dense and sparse databases.

### People
- ter Bekke, Drijvers, Holler 2024, "Hand Gestures Have Predictive Potential During Conversation", Cognitive Science 48: gesture 644 ms and stroke 193 ms before the word, with spreads. Read. It also cites others with 370 to 820 ms.
- Nirme and others 2024, "Early or synchronized gestures facilitate speech recall", Frontiers in Psychology: late by half a second hurts, sharp drop beyond 400 ms, early does not; stroke length; summary of older limits (within about 200 ms seen as one; another study has beats 520 ms early rated most natural: sources disagree). Read in part.
- Leonard and Cummins 2011, timing of beat gestures: furthest point near the pitch peak. Second hand.
- Study of standing turns with free and held head, Journal of Applied Biomechanics 2022 (Liverpool John Moores repository 17597): start times of eyes, head, chest, hips, feet; head 9 to 21 degrees ahead. Read.
- Bentivoglio and others 1997, "Analysis of blink rate patterns in normal subjects": 17, 26, 4.5 a minute. Summary.
- Frontiers in Human Neuroscience 2017, 00489: blink 150 to 300 ms, 15 to 20 a minute, 11 in its own test. Read in part.
- Papers on measuring breath by radar (several, search results): 4 to 12 mm chest movement, 12 to 20 breaths a minute. Second hand.

### Animation and engine
- NVIDIA MotionBricks (github.com/NVlabs/motionbricks) and its SOMA model card: poses in and out, lengths, licence. Run by us on the processor.
- Holden, "Dead Blending" (theorangeduck.com/page/dead-blending): how it works, 0.2 s as a normal length, what goes wrong in long blends.
- Bollo, "Inertialization", GDC 2018 and SIGGRAPH 2017: origin of the method, saves evaluating two clips. Abstract only.
- Prazak, Hoyet, O'Sullivan 2011, "Perceptual evaluation of footskate cleanup": sliding under 21 mm is seen in most cases, sideways below 20; cleaning is better than leaving it; small changes of leg length are hardly noticed. Read in part.
- Prazak, O'Sullivan 2011, "Perceiving human motion variety": three walks are enough for a crowd. Second hand.
- Barquero and others 2024, FlowMDM: peak jerk as a measure for bad crossings. Abstract.
- Teaching texts on overlapping action: two to four frames between parts. Custom of the trade, no measurement.
- Forum reports on Chaos Cloth cost: 0.35 ms to tens of ms. Anecdotes.

### Unreal 5.9.0 source
- `BlendSpaceScriptingLibrary.h`, `BlendSpaceController.h`, `SkeletalMeshEditorSubsystem.h`, `IKRetargetBatchOperation.h`, `IKRetargeterController.h`, `IAnimationDataController.h`, `AnimationBlueprintLibrary.h`, `AnimMontageFactory.h`: what Python can make, and that montage sections are closed to it.
- `AnimCharacterMovementLibrary.h`, `AnimDistanceMatchingLibrary.h`, `DistanceCurveModifier.h`, `FootstepAnimEventsModifier.h`, `AnimNode_StrideWarping.h`, `AnimNode_OrientationWarping.h`, `AnimNode_OffsetRootBone.h`, `PoseSearchTrajectoryLibrary.h`: walking.
- `AnimNotify.h`, `AnimNotifyState.h`, `SkinnedMeshComponent.h`, `CharacterMovementComponent.cpp`, `Character.cpp`: notifies, off-screen updates, acceleration of remote players.
- `AnimNode_DeadBlending.h`, `AnimNode_Inertialization.h/.cpp`, `AnimNode_Slot.cpp`, `AnimMontage.h/.cpp`, `AnimInstanceProxy.cpp`, `AnimNodeBase.h`: blending recipe and the folded-property trap.
- `AnimNode_RigidBody.h`, `AnimNode_FootPlacement.h`, `PoseSearchDatabase.h`, `PoseSearchLibrary.h`, `AnimPose.h`, `MotionWarpingComponent.h`: defaults and marks.
- `.uplugin` files: experimental and beta marks.
- `Plugins/Experimental/Toolsets/`: AnimBlueprint, AnimationAssistant, RewindDebugger, SequencerAnimMixer, ChaosClothAsset, DataflowAgent, Physics, SceneCapture and Media toolsets: names and limits of the tools.

### Could not confirm
A commercial licence for any speech-to-gesture model. A minimum number of clips for Motion Matching. The cost of Chaos Cloth or the ML Deformer on our kind of machine. How often a standing person shifts weight. A study behind "two to four frames of overlap".

## unreal-cinematics

Web pages read or searched in December 2026. "Summary" means we saw a search result or abstract, not the whole text.

### Engine source, 5.9.0
Paths are below `Engine/`.
- `Source/Runtime/Engine/Classes/Camera/PlayerCameraManager.h`, `Private/LocalPlayer.cpp`, `Private/GameViewportClient.cpp`: how a cut is announced and when the flag is cleared.
- `Source/Runtime/Renderer/Private/SceneVisibility.cpp`: the automatic limits of 75 degrees and 100 m.
- `.../TemporalSuperResolution.cpp`, `PostProcessing.cpp`, `VolumetricFog.cpp`, `PostProcessEyeAdaptation.cpp`: what the flag resets.
- `.../Lumen/LumenScreenProbeGather.cpp`, `LumenReflections.cpp`, `LumenMeshCards.cpp`: history of 10 and 12 frames, smallest mesh.
- `.../FrontLayerTranslucency.cpp`, `PostProcess/PostProcessSubsurface.cpp`: reflections on glass off by default, skin scattering at half resolution.
- `Source/Runtime/Engine/Private/Components/LightComponent.cpp`, `Classes/Components/LightComponent.h`, `PrimitiveComponent.h`: lights at 0, channels, transmission, specular and diffuse scale.
- `Source/Runtime/Engine/Classes/Components/LODSyncComponent.h`: which part decides the detail level.
- `Source/Runtime/Launch/Private/LaunchEngineLoop.cpp`, `AudioDeviceManager.cpp`: fixed step, film and audio switches.
- `Source/Runtime/CinematicCamera`, `Config/BaseEngine.ini`: lens formula, default sensor and lens.
- `Plugins/MovieScene/MovieRenderPipeline`: warm-up node, MP4 node.
- `MovieSceneCameraCutGameHandler.cpp`, `MovieSceneCameraCutTrackInstance.cpp`, `MovieSceneCameraCutTrack.h`: cuts and pre-roll in Sequencer.
- `MovieSceneSequencePlayer.h/.cpp`, `LevelSequencePlayer.h/.cpp`, `LevelSequenceActor.h`, `MovieSceneSequencePlaybackSettings.h`, `PlayerController.cpp`: playing, skipping, which event fires when, what `bHideHud` hides.
- `MovieSceneSkeletalAnimationSystem.cpp`, `MovieSceneSkeletalAnimationSection.h`, `AnimCustomInstanceHelper.h`, `SequencerAnimationOverride.h`: when a clip uses a slot and when it takes over.
- `Plugins/MovieScene/SequencerScripting`, `Plugins/MovieScene/LevelSequenceEditor`: Python functions and their time units.
- `Plugins/MetaHuman/*`, `Plugins/Animation/AudioDrivenAnimation/StreamingADA`: platforms, moods, speech solver.
- `Plugins/Runtime/HairStrands`: teleport distance, cards, console variables.
- `Plugins/Experimental/Toolsets`: AnimationAssistantToolset, SequencerAnimMixerToolset, MovieRenderPipelineToolset, SceneCaptureToolset, MediaToolset, MetaHumanGenerator.

### Epic's documentation
- [Audio Driven Animation](https://dev.epicgames.com/documentation/en-us/metahuman/audio-driven-animation): settings, moods, the realtime solver is offline in an asset and gives no head movement.
- [Controlling MetaHuman levels of detail](https://dev.epicgames.com/documentation/metahuman/controlling-metahuman-levels-of-detail-lods-in-unreal-engine): LODSync, 8 levels, cards.
- [Hair groom component for UEFN](https://dev.epicgames.com/documentation/metahuman/hair-groom-component-for-unreal-editor-for-fortnite): strands at level 0, cards 20 to 30% faster. Summary.
- [Groom scalability and performance](https://dev.epicgames.com/documentation/en-us/unreal-engine/groom-scalability-and-performance-with-unreal-engine): what hair costs and which switches help. No milliseconds.
- [Creating human skin](https://dev.epicgames.com/documentation/unreal-engine/creating-human-skin-in-unreal-engine): roughness 0.4, specular 0.35.
- [Lumen technical details](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine): walls of 10 cm, small things, update speed, skeletal meshes.
- [Getting started with parametric clothing](https://dev.epicgames.com/documentation/unreal-engine/getting-started-with-parametric-clothing): outfits that change size. Summary.

### Film and perception
- Smith and Henderson 2008, [Edit Blindness](https://www.mdpi.com/1995-8692/2/2/11): share of cuts missed, by type.
- Smith and others, [follow-up on matched action](https://ualresearchonline.arts.ac.uk/id/eprint/21208/): movement and sound after the cut. Summary.
- Cutting, DeLong, Nothelfer 2010, through [Cornell's news page](https://news.cornell.edu/index%2ephp/node/271563): shots now about 4 s. We could not open the paper.
- Cutting and Armstrong 2015, through [EurekAlert](https://www.eurekalert.org/news-releases/568876): close shots up to 3 s shorter.
- Stephen Follows, [shots per film](https://stephenfollows.com/many-shots-average-movie/) and [by genre](https://stephenfollows.com/?p=63989): horror 15.7 s, action 4 s. Summary. The horror number is far above the others we found, so use it as a direction only.
- Nick Redfern, [Analysing motion picture cutting rates](https://widescreenjournal.org/analysing-motion-picture-cutting-rates-by-nick-redfern): why a mean shot length misleads. Summary.
- Walter Murch, through [PremiumBeat](https://www.premiumbeat.com/blog/cutting-on-the-blink-editing-tips-from-walter-murch): order of reasons to cut, cutting before the blink. Summary.
- [Lighting ratios, University of Texas](https://cloud.wikis.utexas.edu/wiki/spaces/rtf318/pages/80022816/Lighting+ratios) and [StudioBinder](https://www.studiobinder.com/blog/lighting-ratios/): stops and ratios. Summary.
- [Netflix subtitle timing](https://partnerhelp.netflixstudios.com/hc/en-us/articles/360051554394-Timed-Text-Style-Guide-Subtitle-Timing-Guidelines): times around sound and cuts.
- [Unity Cinemachine noise profiles](https://docs.unity3d.com/Packages/com.unity.cinemachine@3.1/manual/CinemachineNoiseProfiles.html): three layers for a camera held by hand.

### People
- Bentivoglio and others 1997, [blink rates](https://pubmed.ncbi.nlm.nih.gov/9399231/): 17, 26 and 4.5 a minute.
- [Gaze in talk, dual eye tracking](https://pubmed.ncbi.nlm.nih.gov/29523822/) and reviews beside it: short looks of about 2.2 s, looking away at the start of a turn, with disagreement. Summary.
- ter Bekke, Drijvers, Holler 2024, [gestures before words](https://pure.mpg.de/pubman/item/item_3565972_2/component/file_3565973/TerBekke_Drijvers_Holler_2024_hand%20gestures%20have....pdf), and a [paper on gesture detection](https://arxiv.org/html/2404.14952v1): 0.2 to 0.5 s. Summary.
- Tinwell and others, [missing upper-face movement](https://vbn.aau.dk/da/publications/facial-expression-of-emotion-and-perception-of-the-uncanny-valley): which feelings suffer. Summary, mostly one group.

### Studios
- [Faces in The Last of Us Part II](https://blog.playstation.com/2020/08/28/the-story-behind-the-last-of-us-part-iis-staggeringly-realistic-in-game-character-facial-animation/): small eye jumps over the aim. Summary.
- [God of War's camera](https://www.gamerevolution.com/?p=525735): scene and play joined without cuts. Summary.
- [Adam Thiery on cameras, GDC](https://www.gamedeveloper.com/game-platforms/gdc-ubisoft-s-adam-thiery-talks-camera-theory): keep the direction on screen. Summary.
- Epic forum, [first frames in Movie Render Queue](https://forums.unrealengine.com/t/movie-render-queue-camera-cuts-blur-temporal-aa/482411) and [resizing outfits](https://forums.unrealengine.com/t/parametric-metahuman-clothing-with-simulation/2717622): user reports. Summary.

### Not confirmed
- Milliseconds for strands against cards from Epic or a studio. We only have our own 16 ms.
- Measured frequencies of real handheld footage.
- Whether Lumen bounce light and reflections always follow lighting channels.
- Shot lengths in horror from a study with a clear sample.
- Anything about the engine's agent toolsets beyond reading their source.
- Any public figure for how stiff or out of time a gesture may be before players mind.

## unreal-gameplay

"Second hand" means: we read a report about it, not the thing itself.

### Read in full or in the part used
- Mark Botta, *Infected AI in The Last of Us*, Game AI Pro 2, ch. 33 (gameaipro.com): noise as a radius for each character and behaviour, walls partly block it, step noise grows with speed, infected hear about six times better than people, features dropped because they could not be shown.
- Travis McIntosh, *Human Enemy AI in The Last of Us*, Game AI Pro 2, ch. 34: view angle shrinks with distance, 1 to 2 s to notice, one trace point (chest or head), 10 s and 5 m rules, the cycle cut from about 2 minutes to 30 s.
- Martin Walsh, *Modeling Perception and Awareness in Splinter Cell Blacklist*, Game AI Pro 2, ch. 28: coffin and box shapes, 8 bones traced, sound through doors and windows, hearing halved for guards outside the picture, why fairness beats truth, behaviour when the player can't be reached.
- Michael Dawe, *Beyond the Kung-Fu Circle*, Game AI Pro, ch. 28: places and budgets for attackers in Kingdoms of Amalur, with numbers.
- Michael Booth, *The AI Systems of Left 4 Dead*, Valve, 2009 (PDF on Valve's server): the pacing states, 3 to 5 s of peak, 30 to 45 s of rest.
- Chris Butcher, Jaime Griesemer, *The Illusion of Intelligence*, GDC 2002 (slides): what Bungie threw out, the playtest of weak and tough enemies. The slides give no number of testers.
- Medlock and others, *Using the RITE method to improve products*, 2002: 16 people, six versions of the Age of Empires II tutorial.
- Woods and others, Frontiers in Human Neuroscience 2015, 9:131: 231 ms mean reaction to a simple picture for 1,469 adults, about 18 ms of it equipment.
- Roohi and others, arXiv 2107.12061: best runs of an agent follow human pass rates better than its average. A puzzle game.

### Read through a summary of the page
- Mick West, *Measuring Responsiveness in Video Games* (gamedeveloper.com, 2008): press to picture for 14 games, counted from film.
- NX Gamer's latency table for Assassin's Creed Valhalla, as printed by attackofthefanboy.com: 116 and 153 ms at 30 fps, 62 and 68 at 60.
- *Enemy design and enemy AI for melee combat systems* (gamedeveloper.com): a strike every 2 to 3 s on average, less damage from outside the picture in Dead Island 2. Gives no tell lengths.
- *Tricks of the trade* (gamedeveloper.com): BioShock's first shot and 1 to 2 s of safety, from its developers.
- *Behind the curtain* (gamedeveloper.com): last health in Doom and Assassin's Creed, last bullet in System Shock, Amnesia's hidden enemies.
- Naughty Dog's melee in The Last of Us Part II (gamedeveloper.com): longer and clearer tells because dodging was added.
- Mikami on ammunition, reported by MIXED News, November 2026, from Inven Global: 1.5 to 2 times the least number of bullets. Third hand.
- Garry Taylor of Sony on loudness (designingsound.org, 2012): -23 LUFS, within 2, at least 30 minutes, -18 for a handheld.
- Sakurai's column on hit stop, translated by fans (sourcegaming.info): same stop for both, a limit, shaking on the spot.
- SmashWiki, *Hitlag*: the measured formula for Smash Bros. Ultimate.
- Epic, *Navigation Links* (dev.epicgames.com): generated links since 5.5, experimental, what they cost.
- Maddy Thorson, *Celeste & Forgiveness*: which kinds of help exist. No frame counts.

### Only search results or second hand
- Remnant 2, weight and dodge (Fextralife's wiki, Twinfinite): brackets at 25, 50 and 75, the dearer dodge. The patch that added protected frames: exputer.com.
- Elden Ring wiki (eldenring.wiki.gg), *Quickstep*: 15 protected frames at 30 a second. Players' work. We found no source for the rolls that we trust.
- Rebecca Vessal, *Psychonauts 2* boss fights from modular manoeuvres, GDC 2023, as reported by gamedeveloper.com: tell, attack, recovery.
- Destiny 2 on PC, recoil: Mark Noseworthy's statements in 2017, as reported by PCGamesN and others.
- Reaction of 350 to 450 ms when there is a choice (scienceinsights.org).
- Nijman, *The Art of Screenshake*: about 20 ms of stop for a hit.
- Capcom's column for Street Fighter V players: 8, 12 and 16 frames as an example.
- Griesemer, *Design in Detail*, GDC 2010: 0.5 to 0.7 s for the sniper rifle.
- Nick Weihs, *Techniques for Building Aim Assist*, GDC 2013: the names of the three parts. The numbers are behind a login.
- Dead Space's Intensity Director: reports of interviews with EA Motive.
- Resident Evil 4 (2023) hidden ranks: players' research. Capcom has published nothing we found.
- Nine games at -18.5 on average: Schappler 2013.

### The engine, 5.9.0
- `EnhancedInput/.../InputModifiers.h` and `.cpp`; `InputSettings.cpp`; `BaseGame.ini`; `BaseInput.ini`; `PlayerController.cpp`: dead zone, curves, frame time, the 2.5 scale.
- `RenderCore/Private/FrameEndSync.cpp`: how far the render side may lag.
- `Actor.h`, `Actor.cpp`: what `CustomTimeDilation` slows.
- `SoundAttenuation.h`, `ActiveSound.cpp`, `AudioSettings.h`: occlusion defaults, one trace, every 0.1 s.
- `AISense_Hearing.cpp`, `AISenseConfig_*.h`: ranges, no walls.
- `LinkGenerationConfig.h`, `RecastNavMesh.h`, `NavLinkProxy.h`, `GeneratedNavLinksProxy.h`: generated and placed links.
- `Templates/TP_ThirdPerson/.../Variant_Combat` and `Variant_Platforming`, `Templates/TP_FirstPerson/.../Variant_Horror` and `Variant_Shooter`: Epic's own numbers and StateTree tasks in C++.
- `Plugins/Experimental/Toolsets`: `AIModuleToolset`, `StateTreeToolset`, `NavMeshToolset`, `InputToolset`, `CheatsToolset`, `AutomationTestToolset`, `RewindDebuggerToolset`, `MetaSoundToolset`, `SceneCaptureToolset`.
- `Pawn.cpp`, `AIController.cpp`, `AIInterfaces.cpp`, `AISystem.cpp`: who gets a brain and when, teams, move defaults.
- `AISense_Sight.h` and `.cpp`, `NavigationData.h`, `CrowdManager.cpp`, `SmartObjectSubsystem.h`: limits for each tick, kinds of navmesh updates, 50 in a crowd.
- `BTTaskNode.h`, `BTService.h`, `BTDecorator_Blackboard.cpp`, `BlackboardComponent.h`, `BlackboardEditingSubsystem.h`, `BehaviorTreeToolset.h`.
- `StateTreeComponent.cpp`, `StateTreeComponentSchema.cpp`, `StateTreeState.h`, `StateTreeEditorData.h`, `StateTreeEditingSubsystem.h`, and the test of the `StateTreeToolset`, which makes the asset from Python.
- `GameplayDebuggerLocalController.cpp`, `VisualLogger.cpp`, `StateTreeModule.cpp`: the console commands.
- `Character.cpp`: jumping and `CanJumpWhileFalling`. `PerlinNoiseCameraShakePattern.cpp`: what a shake starts with.
- `CSVImportFactory.h`, `DataTableFunctionLibrary.h`, `DataTableToolset.h`, `CurveTableToolset.h`, `EnhancedInputUserSettings.h`.
- `WaveformEditorSubsystem.h`, `AudioInsightsQuerySubsystem.h`, `AudioMixerBlueprintLibrary.h`: loudness and recording.

### Could not confirm
- Length of tells, hit stop or parry windows in Resident Evil, Gears or God of War. No studio source found.
- Official damage and health tables of those games, or the last bullet of Gears.
- How many strike at once in Doom (2016), The Last of Us or Arkham.
- Response curve and aim help numbers of any released game.

## unreal-performance

### Engine source and config, 5.9.0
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

### Epic's documentation and talks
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

### Practice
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

### Our test project
About a dozen captures (Development, `-game`, off-screen, RTX 4070, 620 driver) with the totals quoted here. None of them had `-csvGpuStats`, so we have no pass times of our own except hair.

## unreal-ui

The C++ and Python samples were checked against headers. They were not compiled or run.

### Standards, guides and talks

- [docs] Microsoft, Xbox Accessibility Guideline 101, Text size (archived page): 26 px and 18 px at 1080p, body height, scaling to 200 %.
- [docs] W3C, WCAG 2.2: 1.4.3 Contrast (Minimum), 1.4.11 Non-text Contrast (seen only in a caption), 2.3.1 Three Flashes or Below Threshold.
- [docs] Netflix Partner Help, Timed Text Style Guide, General Requirements: 5/6 s to 7 s per event, two lines.
- [docs] Epic, CommonUI input routing, 5.9 documentation: the default config, and the advice not to use the standard input mode calls.
- [docs] Epic, UMG optimisation guide: invalidation boxes, retainer cost, volatile widgets. Search summary only.
- [practice] Secondary subtitle guides citing Netflix (20 characters a second, 42 a line) and the BBC (160 to 180 words a minute). Their conversions disagree.
- [practice] Naughty Dog, accessibility options post: subtitle size, background, colour, names; HUD scale and flashing.
- [practice] Dino Ignacio, GDC 2013, "Crafting Destruction: The Evolution of the Dead Space User Interface": interface in the world. Summary only.
- [practice] A Halo 3 HUD specification on a personal site; author not confirmed.
- [practice] One forum report on Slate tick time with invalidation boxes.

### Engine source (paths under `Engine/`)

Config: `Config/BaseEngine.ini` (viewport client, game user settings class, UI scale curve, subtitles switch).

Slate, `Source/Runtime/SlateCore`:
- `Public/Fonts/SlateFontInfo.h`, `Private/Fonts/FontCacheFreeType.cpp`: points and 96 dpi.
- `Private/Widgets/SWidget.cpp`, `Private/FastUpdate/WidgetProxy.cpp`: what a render transform invalidates.
- `Public/Input/NavigationReply.h`: navigation rules.
- `Private/SlateCoreClasses.cpp`: `Slate.Contrast`, `Slate.EnableGlobalInvalidation`. `Public/SlateGlobals.h`: the stat groups.
- `Private/Trace/SlateTrace.cpp`: the `slate` trace channel. `Plugins/Slate/SlateInsights`: its view.
- `Private/Debugging/ConsoleSlateDebugger*.cpp`: the `SlateDebugger` commands.
- `Public/Rendering/RenderingCommon.h`: colour-vision types. `Source/Runtime/SlateRHIRenderer/Private/SlateRHIRenderer.cpp` and `SlateRHIRenderingPolicy.cpp`: where the pass runs.

UMG, `Source/Runtime/UMG`:
- `Public/Blueprint/UserWidget.h`, `Private/Slate/SObjectWidget.cpp`: lifecycle, focus, animations.
- `Public/Components/`: `Widget.h`, `SlateWrapperTypes.h`, `ListView.h`, `WidgetComponent.h`, `RetainerBox.h`, `InvalidationBox.h`, `Image.h`. `Public/Blueprint/IUserObjectListEntry.h`, `WidgetBlueprintLibrary.h`, `WidgetLayoutLibrary.h`.
- `Private/Animation/UMGSequenceTickManager.cpp`: animations run on Slate's clock.

Engine and core, `Source/Runtime`:
- `Engine/Classes/GameFramework/`: `PlayerController.h` (input modes), `Controller.h` (`OnPossessedPawnChanged`), `GameUserSettings.h`.
- `Engine/Private/`: `GameViewportClient.cpp` (screenshot commands, OS scale), `UserInterface/CanvasItem.cpp`, `HUD.cpp` (safe zone), `GameInstance.cpp`.
- `ApplicationCore/Private/GenericPlatform/GenericApplication.cpp`: the safe zone ratio.
- `Core/Private/Internationalization/TextLocalizationManager.cpp`: culture options.
- `CoreUObject/Private/UObject/Obj.cpp` and `DeveloperSettings/Private/Engine/PlatformSettingsManager.cpp`: which ini file holds platform settings.

Editor:
- `Source/Editor/UMGEditor`: `Public/WidgetBlueprintEditorSubsystem.h`, `Classes/WidgetBlueprintFactory.h`, `Private/WidgetBlueprintCompiler.cpp` (binding errors), `Debugging/UMGDebuggerSubsystem.h`.
- `Source/Developer/AssetTools/Public/IAssetTools.h`: `AssetToolsHelpers`.
- `Source/Editor/BlueprintEditorLibrary/Public/BlueprintEditorLibrary.h`, `Plugins/Editor/EditorScriptingUtilities` (`EditorAssetLibrary.h`).
- `Source/Editor/LocalizationCommandletExecution`, `Source/Developer/Localization`: the gather commandlet and its config files.

### Plugins

- `Plugins/Runtime/CommonUI/Source/CommonInput`: `CommonInputSettings.h`, `CommonInputBaseTypes.h`, `CommonInputSubsystem.h` and `.cpp` (the cursor).
- `Plugins/Runtime/CommonUI/Source/CommonUI`: `CommonActivatableWidget.h`, `CommonUserWidget.h`, `CommonGameViewportClient.cpp`, `CommonButtonBase.h`, `CommonTabListWidgetBase.h`, `CommonActionWidget.h`, `CommonUITypes.h`, `CommonUIEditorSettings.h`, `Input/CommonUIInputTypes.h`, `Input/UIActionBindingHandle.h`, `Input/CommonBoundActionBar.h`, `Widgets/CommonActivatableWidgetContainer.h`, `Private/Input/UIActionRouterTypes.cpp` (focus), `Private/Input/CommonUIActionRouterBase.cpp`.
- `Plugins/EnhancedInput/Source/EnhancedInput/Public`: `UserSettings/EnhancedInputUserSettings.h`, `InputTriggers.h`, `EnhancedInputSubsystemInterface.h`.
- `Plugins/Runtime/ModelViewViewModel/Source`: `MVVMViewModelBase.h`, `MVVMSubsystem.h`, `MVVMGameSubsystem.h`, `View/MVVMView.h`, `MVVMBlueprintViewModelContext.h`.
- `Plugins/Experimental/Toolsets`: the headers and `.uplugin` files of the toolsets in `toolsets.md`, and the Python skill files named there.
- `Plugins/Experimental`: `SlateDebugger`, `WidgetFinder`, `WidgetExecutor`, `ModelContextProtocol`.

## unreal-world

Read in December 2026, unless noted.

### Engine source, 5.9
- `PostProcessEyeAdaptation.cpp`, `Scene.h`: exposure modes, the physical camera default, light units, default ranges.
- `LumenScene.cpp`, `GlobalDistanceField.cpp`, `DistanceFieldAtlas.cpp`: size of the distance field cells, smallest mesh that gets cards, skylight leaking.
- `PointLightComponent.cpp`, `SpotLightComponent.cpp`, `LocalLightComponent.h`: how lumens become candela, source radius 0.
- `ExponentialHeightFogComponent.cpp`, `BaseScalability.ini`: fog defaults and grid.
- `NaniteCullRaster.cpp`, `EngineTypes.h`: tessellation on by default, displacement 4 cm, fade in pixels.
- `RecastNavMesh.h`, `NavigationSystem.h`, `CoreSettings.cpp`: step height 35 cm, path functions, time limit for streaming.
- `MeshUVFunctions.h`, `MeshAssetFunctions.h`, `ListUtilityFunctions.h`: texel density per triangle.
- `Engine/Plugins/Experimental/Toolsets`: names and gaps of the agent tools.
- `CharacterMovementComponent.cpp`, `Character.cpp`, `TP_ThirdPersonCharacter.cpp`: default sizes and speeds.
- `LandscapeProxy.h`, `InstancedFoliageActor.h`: what scripts can do with landscapes and plants.
- `WorldPartitionBlueprintLibrary.h`, `DataLayerManager.h`, `WorldPartitionEditorModule.cpp`, `WorldPartitionHLODsBuilder.cpp`: loading by guid, data layers, command lines for the builders.
- `NavigationData.h`, `InterchangeLODDataParser.cpp`, `NaniteResources.cpp`: navmesh modes, collision names, Nanite switches.

### Epic's documentation
- [Lumen technical details](https://dev.epicgames.com/documentation/unreal-engine/lumen-technical-details-in-unreal-engine): 10 cm walls, separate meshes, 12 cards, emissive limits.
- [Lumen performance guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine): 8 ms and 4 ms, roughness 0.4.
- [MegaLights](https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine): hardware ray tracing, fixed samples, label "experimental".
- [5.9 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes): MegaLights without its software path, PCG navmesh node, toolsets, Fab interface for agents.
- [5.8 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes): MegaLights "production ready". Seen only in a search result.
- [Nanite](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine): what it can't do, fallback mesh.

### Level design
- [The Level Design Book, cover](https://book.leveldesignbook.com/process/combat/cover): cover heights from Uncharted 4.
- [The Level Design Book, metrics](https://book.leveldesignbook.com/process/blockout/metrics): doors, halls, stairs.
- [Arnaldo Licea on the flooded mall](https://gameworldobserver.com/2021/10/20/naughty-dogs-lead-designer-arnaldo-licea-on-making-flooded-mall-level-in-tlou-2): unclear heights, vertical shapes at exits, tuning to the end.
- [Max Pears, level design for combat](https://www.gamedeveloper.com/design/level-design-for-combat): cover at the door on the right side, main ways twice as wide.
- [Butcher and Griesemer, The Illusion of Intelligence](https://www.jmeiners.com/shamans/papers/ai/the_illusion_of_intelligence.pdf): what a fighting space needs. Slides only.
- [Bungie on eight years of Halo AI](https://gamedeveloper.com/game-platforms/in-depth-bungie-on-eight-years-of-i-halo-i-ai): enter, plan, do in 30 seconds. Seen only in a search result.
- [Gears multiplayer map theory](https://udn.epicgames.com/Three/GearsMultiplayerMapTheory.html): figure eight and H. The page is gone; seen in search results and quoted by the Level Design Book.
- [Booth, AI Systems of Left 4 Dead](https://cdn.fastly.steamstatic.com/apps/valve/2009/ai_systems_of_l4d_mike_booth.pdf): four states, 3 to 5 and 30 to 45 seconds.
- [Dead Space's Intensity Director](https://80.lv/articles/dead-space-remake-developers-shared-how-they-keep-atmosphere-intense): 1,200 events, a break after each.
- [Worch and Smith, What Happened Here?](https://slidetodoc.com/level-design-workshop-what-happened-here-environmental-storytelling/): telling events through a space. A copy of the slides.
- [Why are the doors so big](https://www.gamesradar.com/why-are-the-doors-so-big-in-video-games-some-developers-explain): the camera must fit. Seen only in a search result.
- [Arma Reforger environment metrics](https://community.bistudio.com/wiki/Arma_Reforger:Environment_Metrics): doors of 125 × 237 cm. Seen only in a search result.
- Lock before key: PC Gamer and other press on the Resident Evil 2 police station, through search results. No primary source from Capcom found.

### Art and light
- [Lagarde, Water drop 3b](https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/): the formulas for wet surfaces.
- [The Ultimate Trim, GDC 2015](https://gdcvault.com/play/1022323/The-Ultimate-Trim-Texturing-Techniques): trim sheets. Abstract and write-ups only.
- [Vertex School](https://www.vertexschool.com/texel-density-guide), [RebusFarm](https://rebusfarm.net/blog/texel-density-basics-every-artist-should-know), Polycount threads: texel density. No standard, seen in search results.
- [Philips 36 W and 58 W tubes](https://www.signify.com/api/assets/v1/file/Signify/content/LP_CF_TLD8_EU.en_NZ.PROF.CF/MASTER_TL_D_Super_80.pdf): lumens. Seen in search results.
- [70 W sodium lamp](https://www.bulbs.com/product/LU70-ED17) and similar listings: lumens and kelvin. Seen in search results.
- [Exposure value](https://en.wikipedia.org/wiki/Exposure_value) and [Ken Rockwell](https://kenrockwell.com/tech/ev.htm): EV tables, which disagree.

### Licences
- [Fab licence summary](https://www.fab.com/eula) and [licences and pricing](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab).
- [Digital Production, 13 November 2026](https://digitalproduction.com/2026/11/13/quixel-megascans-free-again): Megascans free again, refunds, AI training. CG Channel and 80.lv report the same.

### Not found
Official metrics from Capcom, Epic or Naughty Dog for doors and corridors. Room counts or distances between save rooms in Resident Evil. Interviews about keeping dark levels readable. Figures for exit signs.
