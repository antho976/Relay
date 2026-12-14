# Level Sequences: build, play, skip, check

When to use one instead of a C++ director is in SKILL.md. Tags as there. Everything here was read in 5.9. We have not built a sequence through these tools, so try each step once on a small one.

## The parts

- A **Level Sequence** asset holds tracks for people, cameras, sound, light, events and fades. One **Camera Cut** track per sequence says which camera is live.
- A **binding** ties tracks to an object. *Possessable*: an actor that is in the level. *Spawnable*: an actor the sequence makes and removes. *Replaceable*: a stand-in in the editor, the real one in the game.
- Use possessables for things in the room, spawnables for cameras and people who exist only in the scene, and a tagged binding for the player.
- Every animated section has a rule for its end. **Restore State** is the default, so people and doors go back when it ends. **Keep State** leaves them.
- Frames are display frames (30 a second at 30 fps), end frames are not included. Pre-roll is the exception: `SetPreRollFrames` counts ticks, 24000 a second unless changed. 15 there does nothing. [source: MovieSceneSectionExtensions.h]

## Build one with Python

Run it with the engine's `execute_python_in_editor`, or with `ue_python`. The editor must have a scene open. [source: signatures from MovieSceneSectionExtensions.h, LevelSequenceEditorSubsystem.h and the engine's own tests]

```python
import unreal
FPS = 30
Lib, Sec = unreal.LevelSequenceEditorBlueprintLibrary, unreal.MovieSceneSectionExtensions
Bind, Trk = unreal.MovieSceneBindingExtensions, unreal.MovieSceneTrackExtensions
Seq = unreal.MovieSceneSequenceExtensions
sub = unreal.get_editor_subsystem(unreal.LevelSequenceEditorSubsystem)

seq = Lib.create_level_sequence("/Game/Scenes", "LS_Table")      # fails if it exists already
Lib.open_level_sequence(seq)                                     # most calls need it open
Seq.set_display_rate(seq, unreal.FrameRate(FPS, 1))
Seq.set_playback_range(seq, 0, 12 * FPS)

def key(section, values, frame):
    """values: {"Location.X": 120.0, ...}. Picks float or double by itself."""
    for ch in Sec.get_numeric_channels(section):
        v = values.get(str(ch.channel_name))
        if v is None: continue
        add = Sec.add_double_key if ch.channel_type == unreal.MovieSceneNumericChannelType.DOUBLE else Sec.add_float_key
        add(ch, unreal.FrameNumber(frame), v)

def camera(start, end, a, b, yaw, pitch=0.0):
    """One shot. a and b are the positions of the camera at the start and the end."""
    cam = sub.create_camera_binding(True)                        # adds the Camera Cut track if there is none
    tracks = Bind.find_tracks_by_type(cam, unreal.MovieScene3DTransformTrack)
    sections = Trk.get_sections(tracks[0]) or [Trk.add_section(tracks[0])]
    Sec.set_range(sections[0], start, end)
    for frame, p in ((start, a), (end - 1, b)):
        key(sections[0], {"Location.X": p[0], "Location.Y": p[1], "Location.Z": p[2],
                          "Rotation.X": 0.0, "Rotation.Y": pitch, "Rotation.Z": yaw}, frame)
    return cam

shots = [(0, 90, camera(0, 90, (300, 0, 140), (290, 0, 140), 180.0)),
         (90, 360, camera(90, 360, (60, 160, 125), (62, 150, 125), -110.0))]
cuts = Seq.find_tracks_by_type(seq, unreal.MovieSceneCameraCutTrack)[0]
for old in Trk.get_sections(cuts): Trk.remove_section(cuts, old)
for start, end, cam in shots:
    s = Trk.add_section(cuts)
    Sec.set_range(s, start, end)
    Sec.set_camera_cut_binding(s, cam, seq)
unreal.EditorAssetLibrary.save_loaded_asset(seq)
```

Keep the shot list as data at the top of a script in version control. The asset is binary: delete it and build it again rather than patching it. [judgement]

**An actor with a clip:** `sub.add_actors([actor])`, then `Bind.add_track(binding, unreal.MovieSceneSkeletalAnimationTrack)`, `Trk.add_section`, `Sec.set_range`, `Sec.set_skeletal_animation(section, "/Game/Anim/A_Sit")`.

## The same through the engine's toolsets

Load the engine's own skill first: `sequencer_core`, `sequencer_camera`, `sequencer_bindings`, `sequencer_keyframing`, `sequencer_control_rig`, `sequencer_gameplay`, `director`, `animmixer`.

| Step | Call | Trap |
|---|---|---|
| New sequence | `LevelSequenceEditorBlueprintLibrary.CreateLevelSequence` | Never overwrites |
| People | `LevelSequenceEditorSubsystem.AddActors`, `AddSpawnableFromClass` | `AddActors` already adds a transform track. A preview actor placed without `bSnapToGround` floats |
| Change a spawnable | Edit it, then `SaveDefaultSpawnableState` | Without it the change is lost |
| Camera | `CreateCameraBinding` | Its transform track is all zeros and wins over the actor's place. Key the track. `CreateCamera(false)` makes a stand-in that doesn't render in the game |
| Cuts | `SetCameraCutBinding`, then `SetRange` | Making a camera doesn't lengthen the cut section |
| Lens and focus | Float tracks, `SetPropertyNameAndPath`: `CurrentFocalLength`, `CurrentAperture`, `FocusSettings.ManualFocusDistance` | A wrong path gives a dead track and no error |
| Warm-up | `SetPreRollFrames` on the cut section, in ticks | It streams textures for the next camera. It doesn't warm light |
| Alternative takes | `SetSectionRowIndex` | On one row the later one hides the other |
| Clips | `SetSkeletalAnimation` | Clip from another skeleton: no movement, no error |
| Fix a hand | `MakeControlRigReference`, `FindOrCreateControlRigTrackFromReference` with `bIsLayeredControlRig=true`, `KeyControlsAtFrames` | Not layered means it wipes the clip below. A layered rig needs a backwards solve |
| Layers, masks | Anim Mixer track, `SequencerAnimMixerTools.add_control_rig_to_layer` | Experimental plugin. Blends come from the overlap of two sections |
| Call the game | `SequencerDirectorToolset.AddEventKey` | Uses the function's C++ name. Arguments can't be set. Compile the Director blueprint |
| Gate by a story flag | `CreateConditionEndpoint` | Skipped without a word until the Director blueprint is compiled |
| Look | `SetLockCameraCutToViewportAsync(true)`, `SetPlayheadFrameAsync`, `WaitForEvaluationAsync`, `SceneCaptureToolset.CaptureEditorViewport` | Await each one, or you photograph the pose before |
| Check | `SequenceValidator` plugin: gaps, double keys, empty bindings | Experimental |

`ue_screenshot` with a camera is a second way to look at a frame, and `ue_anim_preview` shows a single clip.

By hand, if a tool refuses: double-click the sequence, **+ Track > Actor to Sequencer**, the camera button adds a camera with a cut, right-click a section > **Properties** for `When Finished` and the slot.

**Camera blends** need `Can Blend` on the Camera Cut track (right-click the track). Scripts can't set it, and without it overlaps and ease times do nothing. [source: MovieSceneCameraCutTrack.h]

## Clips in a sequence and the Animation Blueprint

What happens depends on the mesh, not on one switch. [source: MovieSceneSkeletalAnimationSystem.cpp, AnimCustomInstanceHelper.h]

| The mesh | The clip |
|---|---|
| Has no Animation Blueprint | Takes over the whole body. Right for people who exist only in the scene |
| Has one | Plays into the section's slot, `DefaultSlot` unless you name another. **Without that Slot node in the AnimGraph nothing moves, and nothing is logged** |
| Has one, and the section has `bForceCustomMode`, or the blueprint allows it through `ISequencerAnimationOverride::AllowsCinematicOverride` | Takes over the whole body while the section runs |

The engine's `sequencer_gameplay` skill speaks of an animation mode `UseAnimationBlueprint` on the section and calls custom mode the default. We found no such setting on the section in 5.9: `bForceCustomMode` is off by default.

For the player, who has to come out of the scene into play: keep the Animation Blueprint, use a slot, ease the section out over 0.2 to 0.4 s, and end in a pose that the idle also has. A variable of the Animation Blueprint shows up in Sequencer only with **Expose to Cinematics**.

## Play it from C++

```cpp
// Build.cs: "LevelSequence", "MovieScene"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"

// Header:
//   UPROPERTY(EditAnywhere) TObjectPtr<ULevelSequence> Sequence;
//   UPROPERTY() TObjectPtr<ALevelSequenceActor> Playing;
//   bool bSceneDone = false;
//   UFUNCTION() void SceneOver();

void ASceneTrigger::PlayScene(APawn* Pawn)
{
	FMovieSceneSequencePlaybackSettings Settings;
	Settings.bDisableMovementInput = true;
	Settings.bDisableLookAtInput = true;
	Settings.bHideHud = true;              // only hides an AHUD, see below
	Settings.bHidePlayer = false;          // true if the scene brings its own double

	ALevelSequenceActor* Actor = nullptr;
	ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Sequence, Settings, Actor);
	if (!Player || !Actor) { return; }
	Playing = Actor;
	bSceneDone = false;
	Playing->SetBindingByTag(TEXT("Player"), { Pawn });
	Player->OnStop.AddDynamic(this, &ASceneTrigger::SceneOver);       // natural end and skip
	Player->OnFinished.AddDynamic(this, &ASceneTrigger::SceneOver);   // natural end with bPauseAtEnd
	Player->Play();
}

void ASceneTrigger::Skip()
{
	if (ULevelSequencePlayer* Player = Playing ? Playing->GetSequencePlayer() : nullptr) { Player->GoToEndAndStop(); }
}

void ASceneTrigger::SceneOver()
{
	if (bSceneDone) { return; }
	bSceneDone = true;
	// Everything the scene changes in the game goes here: flags, objective, doors, where the player stands, HUD widgets.
}
```

**A skip never fires `OnFinished`.** `GoToEndAndStop` jumps to the last frame and stops. That fires `OnStop`. `OnFinished` only comes when the sequence plays to its end. [source: MovieSceneSequencePlayer.cpp, `GoToEndAndStop`, `StopInternal`, `FinishPlaybackInternal`] A flag set in `OnFinished` alone is lost on every skip, and the story gets stuck. The same jump does not fire the events between here and the end, so event tracks are for sound and effects, not for story state. [source: MovieSceneSequencePlayer.h, `Jump`]

- `Stop()` goes back to the **start** and stops. For a skip that is wrong.
- `bHideHud` switches `AHUD::bShowHUD`. UMG widgets stay on the screen. Hide them yourself and bring them back in `SceneOver`. [source: PlayerController.cpp, `ClientSetCinematicMode`]
- While it plays, the pawn may still take damage and enemies may still think. Freeze or move them.
- Put the tag on the binding in the sequence first (`MovieSceneBindingTagExtensions.TagBinding`, or right-click the binding > **Tags**). `SetBindingByTag` on a tag that isn't there binds nobody.
- Hold to skip, 0.5 to 1 s, with a visible ring. [judgement]
- Subtitles can live in the sequence or in the dialogue system. Choose one. Two clocks drift.

Test a skip at 1 s, in the middle and 1 s before the end, and compare flags, player position, input and HUD with a full play.
