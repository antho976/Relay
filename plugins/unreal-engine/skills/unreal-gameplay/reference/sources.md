# Sources

"Second hand" means: we read a report about it, not the thing itself.

## Read in full or in the part used
- Mark Botta, *Infected AI in The Last of Us*, Game AI Pro 2, ch. 33 (gameaipro.com): noise as a radius for each character and behaviour, walls partly block it, step noise grows with speed, infected hear about six times better than people, features dropped because they could not be shown.
- Travis McIntosh, *Human Enemy AI in The Last of Us*, Game AI Pro 2, ch. 34: view angle shrinks with distance, 1 to 2 s to notice, one trace point (chest or head), 10 s and 5 m rules, the cycle cut from about 2 minutes to 30 s.
- Martin Walsh, *Modeling Perception and Awareness in Splinter Cell Blacklist*, Game AI Pro 2, ch. 28: coffin and box shapes, 8 bones traced, sound through doors and windows, hearing halved for guards outside the picture, why fairness beats truth, behaviour when the player can't be reached.
- Michael Dawe, *Beyond the Kung-Fu Circle*, Game AI Pro, ch. 28: places and budgets for attackers in Kingdoms of Amalur, with numbers.
- Michael Booth, *The AI Systems of Left 4 Dead*, Valve, 2009 (PDF on Valve's server): the pacing states, 3 to 5 s of peak, 30 to 45 s of rest.
- Chris Butcher, Jaime Griesemer, *The Illusion of Intelligence*, GDC 2002 (slides): what Bungie threw out, the playtest of weak and tough enemies. The slides give no number of testers.
- Medlock and others, *Using the RITE method to improve products*, 2002: 16 people, six versions of the Age of Empires II tutorial.
- Woods and others, Frontiers in Human Neuroscience 2015, 9:131: 231 ms mean reaction to a simple picture for 1,469 adults, about 18 ms of it equipment.
- Roohi and others, arXiv 2107.12061: best runs of an agent follow human pass rates better than its average. A puzzle game.

## Read through a summary of the page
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

## Only search results or second hand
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

## The engine, 5.9.0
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

## Could not confirm
- Length of tells, hit stop or parry windows in Resident Evil, Gears or God of War. No studio source found.
- Official damage and health tables of those games, or the last bullet of Gears.
- How many strike at once in Doom (2016), The Last of Us or Arkham.
- Response curve and aim help numbers of any released game.
