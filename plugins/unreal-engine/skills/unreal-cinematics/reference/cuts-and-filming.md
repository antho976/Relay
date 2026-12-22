# Clean cuts, filming off-screen, review

Tags as in SKILL.md.

## What the engine does at a cut

The renderer builds each picture from earlier ones: upscaling (TSR), motion blur, bounce light, reflections, fog, auto exposure. At a cut the earlier pictures are wrong. One flag on the view, `bCameraCut`, tells all of them to start fresh. [source: TemporalSuperResolution.cpp, PostProcessing.cpp, LumenScreenProbeGather.cpp, VolumetricFog.cpp, PostProcessEyeAdaptation.cpp]

- `APlayerCameraManager::SetGameCameraCutThisFrame()` sets it for one frame. Call it in the frame in which the camera jumps. A frame earlier or later does nothing useful. [source: PlayerCameraManager.h, LocalPlayer.cpp, GameViewportClient.cpp]
- The engine guesses by itself only above 75 degrees of turn or 100 m of movement (`r.CameraCutTranslationThreshold`, 10000). Then it resets the old transforms, so no motion smear, but TSR still reads only the flag and keeps its history. [source: SceneVisibility.cpp] A normal cut between two faces is far below that.
- Sequencer's Camera Cut track sets the flag for hard cuts, not for blends. [source: MovieSceneCameraCutGameHandler.cpp]
- A cut flag without a jump costs one rough frame. Don't send it at a blend.
- Beats that don't start with a shot (a jump from a filmed part straight into play, a teleport) need the flag too. They are easy to forget.

Thrown away means built up again: about 10 frames for Lumen bounce light, 12 for reflections. [source: LumenScreenProbeGather.cpp, LumenReflections.cpp] The first frames after a cut are always a bit noisier. Dark, rough, close walls show it most.

## A director that cuts cleanly

```cpp
#include "ContentStreaming.h"

// 0.5 s before the cut, and again at load for the first shot.
void Warm(const FVector& NextEye, TConstArrayView<AActor*> InShot)
{
	IStreamingManager::Get().AddViewLocation(NextEye, 1.f, false, 0.7f);        // textures for the next camera
	for (AActor* One : InShot) if (One) One->PrestreamTextures(2.f, true);
	// lights of the next shot on here, people of the next shot placed here
}

// In the frame of the cut, before the camera is updated.
void Cut(APlayerController* Player, TConstArrayView<USkeletalMeshComponent*> Bodies, bool bPeopleJumped)
{
	if (Player && Player->PlayerCameraManager) Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	for (USkeletalMeshComponent* One : Bodies) if (One)
	{
		One->TickAnimation(0.f, false);      // a clip that starts now shows its first pose now
		One->RefreshBoneTransforms();
		if (bPeopleJumped) One->ResetSceneVelocity();
	}
	// people who jumped: reset hair and cloth simulation too
}

// Guard for development builds: tells you about every jump that nobody announced.
void Watch(const FMinimalViewInfo& Now, const FMinimalViewInfo& Before, bool bAnnounced)
{
	const double Move = FVector::Dist(Now.Location, Before.Location);
	const double Turn = FMath::RadiansToDegrees(Now.Rotation.Quaternion().AngularDistance(Before.Rotation.Quaternion()));
	if (!bAnnounced && (Move > 60 || Turn > 25)) UE_LOG(LogTemp, Warning, TEXT("CUT NOT ANNOUNCED move %.0f cm turn %.0f"), Move, Turn);
	if (bAnnounced && Move < 2 && Turn < 1) UE_LOG(LogTemp, Warning, TEXT("CUT ANNOUNCED BUT NOTHING JUMPED"));
}
```

This is a sketch from 5.9 signatures, not compiled as it stands. [source] Run `Watch` only while the scene owns the camera. A player can turn 25 degrees in a frame with the mouse.

**Lights.** A light with intensity 0 is not added to the renderer at all. [source: LightComponent.cpp, `CreateRenderState_Concurrent`] Turning it up at the cut means: created, shadow drawn and bounce light started in the frame you show. Turn it on 0.25 s before, out of the previous camera's view. If it would be seen, hold it at a tiny value above 0 so it exists, and jump to full at the cut. Turn it off one frame **after** the next cut, never by a fade that ends before it. At 30 fps a lead of 0.02 s is no frame at all: give times in frames, or at least 0.1 s. [judgement on the lead time]

**Order in the tick:** cues, then lights, poses, focus, then camera. A cue that runs after the camera shows up one frame late.

**If one frame still flickers:** `r.SkipPresentOnCameraCut 1` shows the previous picture for one frame more. [source: ConsoleManager.cpp, off by default] It hides the fault on a screen, and perhaps not in frames you dump. Last resort.

## C++ or Sequencer

C++ with a table wins for agents in most scenes [judgement, from building a 4.5 minute opening that way, tested]:
- every time, lens and light is text in version control, and two agents can work on it;
- shots can follow the real length of each line;
- `seek to second 41` is one command, so filming one shot takes seconds;
- the player's own character, lights and code run on both sides of the join.

It loses where you need to drag a hand by 2 cm on one frame, stack clips with masks, or render slower than real time. Then make a Level Sequence for that beat and start it from the director. For the join: turn on blending on the Camera Cut track in the editor. It is off by default and scripts can't set it. [source: MovieSceneCameraCutTrack.h, toolset skill] Or keep the camera in C++ and let the sequence move only people.

How to build, play, skip and check one is in `level-sequences.md`.

## Filming

| Way | Good for | Not for |
|---|---|---|
| Movie Render Graph | Trailers: many samples, warm-up, EXR | Scenes that live in C++ |
| **`ue_film`**, or by hand: `-game` off-screen, fixed step, frames dumped | **Default.** The real game with its real light, hair and sound. The tool also gives back every joint in every frame and lists freezes, jumps, and hands or feet inside things | Better quality than the game has |
| `SceneCaptureToolset.RecordViewport` | A quick look in the editor | Judging. 15 fps and 1280 px by default, a red border, old recordings get deleted |

### The real game

`ue_film` with `map`, `from_s` and `to_s` does all of this. It records the sound, cuts one still per shot and takes its turn on the machine. It needs no code in the game. Give it what starts your scene in `console` or `extra_args`. The lines below are for films it can't make.

```bash
"$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Game.uproject" /Game/Maps/Scene -game -RenderOffscreen -Unattended \
  -ResX=2560 -ResY=1440 -ForceRes -UseFixedTimeStep -FPS=30 -DeterministicAudio -DUMPMOVIE
```

- `-UseFixedTimeStep -FPS=30`: each frame is 1/30 s of game, however long it takes. `-Deterministic` adds a fixed random seed. `-FPS` is not in Shipping builds. [source: LaunchEngineLoop.cpp] Use this and not `-benchmark`: with that one our sound drifted away from the picture. [tested]
- `-DeterministicAudio` makes the audio mixer move with the frames instead of with the clock. [source: AudioDeviceManager.cpp] Record with `StartRecordingOutput` and stop into a path of your choice from C++ with `StopRecordingOutputToAnyPath`. Don't pass `-NoSound`. [tested]
- `-DUMPMOVIE` writes every frame as a picture and hides messages on screen. [source] A 4.5 minute film at 1440p is many gigabytes, so write to a disk. On some systems `/tmp` is memory: 10 GB of frames there got our sessions killed. [tested]
- Let the scene run half a second in black before the first shot. First light, first textures and first shaders land there.
- Pack with ffmpeg at 30 fps plus the wav. Compare length of sound and picture: more than one frame apart is a fault.

### Movie Render Graph on Linux

The plugin runs on Linux and is not beta, but it is off until you enable it. **The MP4 node is Windows only:** elsewhere it fails at start. [source: MovieGraphMP4EncoderNode.cpp] ProRes is Windows and Mac, DNx is Windows. So write PNG or EXR plus the wav from the audio node, and encode with ffmpeg.

- `MovieGraphWarmUpSettingNode`: `NumWarmUpFrames` is 0 by default. Use 30 or more for cloth, hair and Lumen. [source; the number is judgement] `bEmulateMotionBlur` gives the first frame its blur. Set each `bOverride_` first, or the value is ignored.
- Agents: make the job with `MoviePipelineEditorLibrary.create_job_from_sequence`, give it the graph with `job.set_graph_preset`, start with `render_queue_with_executor(unreal.MoviePipelinePIEExecutor)`, then ask `is_rendering()` in short calls. Never wait inside one call: it stops the editor that has to render. `add_labeled_edge` returns whether an old link was broken, not whether it worked.
- Forum users report first frames that stay blurred in spite of warm-up when temporal samples are above 1. [practice] Try spatial samples instead.

## Review without watching

1. **Cuts by machine.** `scripts/cutcheck.py film.mp4 strips/`. On our 266 s film it took 13 s, found 94 cuts and flagged 14. Most were gunfire, fades and titles. One was a real fault nobody had placed: the light went out two frames before a cut. [tested] It misses small things, such as hair in the old place.
2. **What passes between camera and face.** In a shot over the shoulder the listener's own gesture can cover the lens. Look at every shot of that kind at its loudest word and where a hand is highest. [tested]
3. **Strips.** Eight frames from two before the cut. Is the first new frame the same picture as the third? Then read the last old one.
4. **One full-size frame per shot**, at 40% of its length, plus the loudest word of each line.
5. **Crops at full size:** `ue_film` cuts the worst places and every hand that holds something (`closeups`). Others: `ffmpeg -ss 41.2 -i film.mp4 -frames:v 1 -vf "crop=900:700:600:120" face.png`. Faces, then hands, then neck and cuffs.
6. **Movement.** Six frames 0.1 s apart show whether an arm moves in one block. They can't show weight or rhythm. `ue_film` lists freezes and jumps for every person, and `scripts/film_look.py` draws the path of hands and head. Judge the body with the method in `unreal-animation`.
7. **Subtitles against voice.** Compare the time each line starts in the log, in the loudness of the wav, and in the picture. Start on the first sound, or within 1 to 2 frames. If speech starts within half a second after a cut, start the subtitle on the cut. End 2 frames before a cut or at least half a second after it. [practice: Netflix timing guide, half a second is 15 frames at 30 fps]
8. **Sound.** Loudness over time, silence where there should be none, peaks. Then write down for the person which words to listen for.
9. **Ask.** One film, one or two questions: "Does it drag before the door?" beats "what do you think?"

`MediaToolset.SkimVideo` can do a first look through `ue_toolset`, and `SampleFrames` can look closer. [source] Both scale pictures down and drop doubles, so neither finds a one-frame fault.
