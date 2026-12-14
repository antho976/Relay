# Sources

Web pages read or searched in December 2026. "Summary" means we saw a search result or abstract, not the whole text.

## Engine source, 5.9.0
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

## Epic's documentation
- [Audio Driven Animation](https://dev.epicgames.com/documentation/en-us/metahuman/audio-driven-animation): settings, moods, the realtime solver is offline in an asset and gives no head movement.
- [Controlling MetaHuman levels of detail](https://dev.epicgames.com/documentation/metahuman/controlling-metahuman-levels-of-detail-lods-in-unreal-engine): LODSync, 8 levels, cards.
- [Hair groom component for UEFN](https://dev.epicgames.com/documentation/metahuman/hair-groom-component-for-unreal-editor-for-fortnite): strands at level 0, cards 20 to 30% faster. Summary.
- [Groom scalability and performance](https://dev.epicgames.com/documentation/en-us/unreal-engine/groom-scalability-and-performance-with-unreal-engine): what hair costs and which switches help. No milliseconds.
- [Creating human skin](https://dev.epicgames.com/documentation/unreal-engine/creating-human-skin-in-unreal-engine): roughness 0.4, specular 0.35.
- [Lumen technical details](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine): walls of 10 cm, small things, update speed, skeletal meshes.
- [Getting started with parametric clothing](https://dev.epicgames.com/documentation/unreal-engine/getting-started-with-parametric-clothing): outfits that change size. Summary.

## Film and perception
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

## People
- Bentivoglio and others 1997, [blink rates](https://pubmed.ncbi.nlm.nih.gov/9399231/): 17, 26 and 4.5 a minute.
- [Gaze in talk, dual eye tracking](https://pubmed.ncbi.nlm.nih.gov/29523822/) and reviews beside it: short looks of about 2.2 s, looking away at the start of a turn, with disagreement. Summary.
- ter Bekke, Drijvers, Holler 2024, [gestures before words](https://pure.mpg.de/pubman/item/item_3565972_2/component/file_3565973/TerBekke_Drijvers_Holler_2024_hand%20gestures%20have....pdf), and a [paper on gesture detection](https://arxiv.org/html/2404.14952v1): 0.2 to 0.5 s. Summary.
- Tinwell and others, [missing upper-face movement](https://vbn.aau.dk/da/publications/facial-expression-of-emotion-and-perception-of-the-uncanny-valley): which feelings suffer. Summary, mostly one group.

## Studios
- [Faces in The Last of Us Part II](https://blog.playstation.com/2020/08/28/the-story-behind-the-last-of-us-part-iis-staggeringly-realistic-in-game-character-facial-animation/): small eye jumps over the aim. Summary.
- [God of War's camera](https://www.gamerevolution.com/?p=525735): scene and play joined without cuts. Summary.
- [Adam Thiery on cameras, GDC](https://www.gamedeveloper.com/game-platforms/gdc-ubisoft-s-adam-thiery-talks-camera-theory): keep the direction on screen. Summary.
- Epic forum, [first frames in Movie Render Queue](https://forums.unrealengine.com/t/movie-render-queue-camera-cuts-blur-temporal-aa/482411) and [resizing outfits](https://forums.unrealengine.com/t/parametric-metahuman-clothing-with-simulation/2717622): user reports. Summary.

## Not confirmed
- Milliseconds for strands against cards from Epic or a studio. We only have our own 16 ms.
- Measured frequencies of real handheld footage.
- Whether Lumen bounce light and reflections always follow lighting channels.
- Shot lengths in horror from a study with a clear sample.
- Anything about the engine's agent toolsets beyond reading their source.
- Any public figure for how stiff or out of time a gesture may be before players mind.
