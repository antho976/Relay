# Sources

Read in December 2026. "Abstract" or "second hand" means we did not read the whole work.

## Models and licences
- Kimodo, README, docs and licence files (github.com/nv-tlabs/kimodo, weights 1.2): sentences, 10 s limit, pinned frames, memory, licences, chain of prompts.
- ARDY, README (github.com/nv-tlabs/ardy): skeletons, encoder memory, 10 s history, scores against Kimodo.
- HY-Motion 1.0, README and License.txt (github.com/Tencent-Hunyuan/HY-Motion-1.0): 24 to 26 GB, territory without EU, UK, South Korea, 1 million users.
- KawaiiPhysics, documentation, FAQ and Fab page: MIT, Windows officially supported, versions up to 5.6 in the table we found.
- Epic, Game Animation Sample page and blog: more than 500 clips, setting for dense and sparse databases.

## People
- ter Bekke, Drijvers, Holler 2024, "Hand Gestures Have Predictive Potential During Conversation", Cognitive Science 48: gesture 644 ms and stroke 193 ms before the word, with spreads. Read. It also cites others with 370 to 820 ms.
- Nirme and others 2024, "Early or synchronized gestures facilitate speech recall", Frontiers in Psychology: late by half a second hurts, sharp drop beyond 400 ms, early does not; stroke length; summary of older limits (within about 200 ms seen as one; another study has beats 520 ms early rated most natural: sources disagree). Read in part.
- Leonard and Cummins 2011, timing of beat gestures: furthest point near the pitch peak. Second hand.
- Study of standing turns with free and held head, Journal of Applied Biomechanics 2022 (Liverpool John Moores repository 17597): start times of eyes, head, chest, hips, feet; head 9 to 21 degrees ahead. Read.
- Bentivoglio and others 1997, "Analysis of blink rate patterns in normal subjects": 17, 26, 4.5 a minute. Summary.
- Frontiers in Human Neuroscience 2017, 00489: blink 150 to 300 ms, 15 to 20 a minute, 11 in its own test. Read in part.
- Papers on measuring breath by radar (several, search results): 4 to 12 mm chest movement, 12 to 20 breaths a minute. Second hand.

## Animation and engine
- NVIDIA MotionBricks (github.com/NVlabs/motionbricks) and its SOMA model card: poses in and out, lengths, licence. Run by us on the processor.
- Holden, "Dead Blending" (theorangeduck.com/page/dead-blending): how it works, 0.2 s as a normal length, what goes wrong in long blends.
- Bollo, "Inertialization", GDC 2018 and SIGGRAPH 2017: origin of the method, saves evaluating two clips. Abstract only.
- Prazak, Hoyet, O'Sullivan 2011, "Perceptual evaluation of footskate cleanup": sliding under 21 mm is seen in most cases, sideways below 20; cleaning is better than leaving it; small changes of leg length are hardly noticed. Read in part.
- Prazak, O'Sullivan 2011, "Perceiving human motion variety": three walks are enough for a crowd. Second hand.
- Barquero and others 2024, FlowMDM: peak jerk as a measure for bad crossings. Abstract.
- Teaching texts on overlapping action: two to four frames between parts. Custom of the trade, no measurement.
- Forum reports on Chaos Cloth cost: 0.35 ms to tens of ms. Anecdotes.

## Unreal 5.9.0 source
- `BlendSpaceScriptingLibrary.h`, `BlendSpaceController.h`, `SkeletalMeshEditorSubsystem.h`, `IKRetargetBatchOperation.h`, `IKRetargeterController.h`, `IAnimationDataController.h`, `AnimationBlueprintLibrary.h`, `AnimMontageFactory.h`: what Python can make, and that montage sections are closed to it.
- `AnimCharacterMovementLibrary.h`, `AnimDistanceMatchingLibrary.h`, `DistanceCurveModifier.h`, `FootstepAnimEventsModifier.h`, `AnimNode_StrideWarping.h`, `AnimNode_OrientationWarping.h`, `AnimNode_OffsetRootBone.h`, `PoseSearchTrajectoryLibrary.h`: walking.
- `AnimNotify.h`, `AnimNotifyState.h`, `SkinnedMeshComponent.h`, `CharacterMovementComponent.cpp`, `Character.cpp`: notifies, off-screen updates, acceleration of remote players.
- `AnimNode_DeadBlending.h`, `AnimNode_Inertialization.h/.cpp`, `AnimNode_Slot.cpp`, `AnimMontage.h/.cpp`, `AnimInstanceProxy.cpp`, `AnimNodeBase.h`: blending recipe and the folded-property trap.
- `AnimNode_RigidBody.h`, `AnimNode_FootPlacement.h`, `PoseSearchDatabase.h`, `PoseSearchLibrary.h`, `AnimPose.h`, `MotionWarpingComponent.h`: defaults and marks.
- `.uplugin` files: experimental and beta marks.
- `Plugins/Experimental/Toolsets/`: AnimBlueprint, AnimationAssistant, RewindDebugger, SequencerAnimMixer, ChaosClothAsset, DataflowAgent, Physics, SceneCapture and Media toolsets: names and limits of the tools.

## Could not confirm
A commercial licence for any speech-to-gesture model. A minimum number of clips for Motion Matching. The cost of Chaos Cloth or the ML Deformer on our kind of machine. How often a standing person shifts weight. A study behind "two to four frames of overlap".
