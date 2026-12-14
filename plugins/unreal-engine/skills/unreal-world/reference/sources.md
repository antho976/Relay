# Sources

Read in December 2026, unless noted.

## Engine source, 5.9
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

## Epic's documentation
- [Lumen technical details](https://dev.epicgames.com/documentation/unreal-engine/lumen-technical-details-in-unreal-engine): 10 cm walls, separate meshes, 12 cards, emissive limits.
- [Lumen performance guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine): 8 ms and 4 ms, roughness 0.4.
- [MegaLights](https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine): hardware ray tracing, fixed samples, label "experimental".
- [5.9 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes): MegaLights without its software path, PCG navmesh node, toolsets, Fab interface for agents.
- [5.8 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes): MegaLights "production ready". Seen only in a search result.
- [Nanite](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine): what it can't do, fallback mesh.

## Level design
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

## Art and light
- [Lagarde, Water drop 3b](https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/): the formulas for wet surfaces.
- [The Ultimate Trim, GDC 2015](https://gdcvault.com/play/1022323/The-Ultimate-Trim-Texturing-Techniques): trim sheets. Abstract and write-ups only.
- [Vertex School](https://www.vertexschool.com/texel-density-guide), [RebusFarm](https://rebusfarm.net/blog/texel-density-basics-every-artist-should-know), Polycount threads: texel density. No standard, seen in search results.
- [Philips 36 W and 58 W tubes](https://www.signify.com/api/assets/v1/file/Signify/content/LP_CF_TLD8_EU.en_NZ.PROF.CF/MASTER_TL_D_Super_80.pdf): lumens. Seen in search results.
- [70 W sodium lamp](https://www.bulbs.com/product/LU70-ED17) and similar listings: lumens and kelvin. Seen in search results.
- [Exposure value](https://en.wikipedia.org/wiki/Exposure_value) and [Ken Rockwell](https://kenrockwell.com/tech/ev.htm): EV tables, which disagree.

## Licences
- [Fab licence summary](https://www.fab.com/eula) and [licences and pricing](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab).
- [Digital Production, 13 November 2026](https://digitalproduction.com/2026/11/13/quixel-megascans-free-again): Megascans free again, refunds, AI training. CG Channel and 80.lv report the same.

## Not found
Official metrics from Capcom, Epic or Naughty Dog for doors and corridors. Room counts or distances between save rooms in Resident Evil. Interviews about keeping dark levels readable. Figures for exit signs.
