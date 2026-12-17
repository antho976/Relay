# Feel: input, camera, shooting, melee, sound

The C++ here was written against the 5.9 headers. It has not been compiled. Names like `ATuned...` are placeholders.

## 1. Latency: what you have at 30 fps
One frame is 33 ms. With Unreal's defaults the render thread runs one frame behind the game (`r.OneFrameThreadLag 1`) and `r.GTSyncType 0` lets the graphics side lag one more (`FrameEndSync.cpp`) [source]. So a press shows after three to four frames, plus the screen.

Measured by others [practice]:
| Game | Frames a second | Press to picture |
|---|---|---|
| Halo 3, shooting and moving / jumping | 30 | 133 / 167 ms |
| Grand Theft Auto IV | 30 | 167 ms |
| Assassin's Creed Valhalla, two consoles | 30 | 116 and 153 ms |
| The same, two consoles | 60 | 62 and 68 ms |

The author of the older measurements calls 100 ms the goal for a 30 fps game and 200 ms too slow for a gun.

What you can do:
- Start something **on the frame of the press**: a hand moves, a sound starts, the body turns. Never wait for a clip to blend in.
- Offer 60 fps with lower quality. It is the largest gain there is.
- Try `r.GTSyncType 1`: waits less far behind, costs frame rate when the card is the limit. Measure both. Type 2 needs support from the platform; I could not confirm it for Linux.
- Turn on `r.VSync 0` only in tests.
- You can't measure the whole way from finger to screen off-screen. You can count the frames from `InputKey` to the first changed pose. Aim for 1.

## 2. Looking around
Order of the Enhanced Input modifiers on the stick: dead zone, curve, speed in degrees a second, frame time. On the mouse: only a scale.

Traps in 5.9 [source]:
- `UInputModifierDeadZone` starts at `LowerThreshold` 0.2 and `Radial`. Good.
- `UInputModifierResponseCurveExponential` raises **each axis by itself** to the power (`InputModifiers.cpp`). With exponent 2 a push 25 degrees off the horizontal becomes 13 degrees.
- `UInputModifierScaleByDeltaTime` exists. Without it, or the same in code, the stick adds the same angle every frame.
- `AddControllerYawInput` is multiplied by `InputYawScale`, **2.5** in `BaseGame.ini`, as long as `bEnableLegacyInputScales` is on, and it is on by default. So an input of 1.6 a frame is 4 degrees a frame: 120 degrees a second at 30 fps and 240 at 60.
- `bEnableMouseSmoothing` is on by default in `BaseInput.ini`. Check whether your mouse goes through it, and turn it off for aiming.

```cpp
// Stick only. The mouse gets its own action and no frame time.
void ATunedCharacter::LookStick(const FInputActionValue& Value)
{
	FVector2D V = Value.Get<FVector2D>();                 // after the radial dead zone
	const float Push = FMath::Min(V.Size(), 1.f);
	if (Push <= KINDA_SMALL_NUMBER) { FullPush = 0.f; return; }
	V = V / V.Size() * FMath::Pow(Push, 1.8f);            // curve on the length keeps the direction
	const float Dt = GetWorld()->GetDeltaSeconds();
	FullPush = Push > 0.95f ? FullPush + Dt : 0.f;
	const float Boost = bAiming ? 1.f : FMath::GetMappedRangeValueClamped(FVector2D(0.25f, 0.6f), FVector2D(1.f, 1.5f), FullPush);
	const FVector2D Speed = bAiming ? FVector2D(95.f, 65.f) : FVector2D(190.f, 120.f);   // degrees a second
	FRotator R = Controller->GetControlRotation();        // past InputYawScale on purpose
	R.Yaw += V.X * Speed.X * Boost * AimSlow * Dt;
	R.Pitch = FMath::ClampAngle(R.Pitch + V.Y * Speed.Y * AimSlow * Dt, -70.f, 70.f);
	Controller->SetControlRotation(R);
}
```
Speeds, exponent and boost are [judgement]. Put them in the options menu: no one value suits everybody.

### Help with aiming, gamepad only
Insomniac's talk on Resistance 3 names the three parts: friction (the stick slows over a target), magnetism (the view follows a target a little), centring (a nudge on pressing aim). I could not get the numbers from the talk. Start with friction alone [judgement]:
- `AimSlow` = 0.6 while the middle of the screen is within 1.5 target widths of an enemy he can see, blended over 0.1 s.
- On pressing aim: turn at most 5 degrees towards the nearest enemy he can see, over 0.12 s. Never through walls, never when he already moves the stick away.
- Never for the mouse. A switch in the menu.
- Trace the shot from the camera first, then from the gun to that point. Let the trace be 4 to 8 cm thick for living targets.

## 3. Moving
| | Start | Note |
|---|---|---|
| Walk / crouch / aim / sprint | 230 / 150 / 170 / 500 cm/s | What our test project uses. Epic's third person template walks at 500, its horror variant at 250 and sprints at 600 for 3 s [source] |
| Acceleration / braking | 1500 / 1400 cm/s² | Full walk in 0.15 s, stopped in 0.16 s. The engine starts with 2048 [source] |
| Turn rate | 500 to 720 degrees/s | Epic's template 500, engine 360 [source] |
| Camera lag speed | 10 to 14 | Never lag while aiming |
| Camera blend to aim | 0.15 to 0.25 s | The shot must be allowed before the blend ends |

- Movement belongs to the movement component. Clips follow. See `unreal-animation`.
- The camera probe pulls in at once and goes out slowly. Put every movable thing that should not push the camera on a channel it ignores.
- Looking down shortens the arm, or his back fills the picture.
- Never turn the camera for the player while he touches the stick.

### Taking things and climbing
- Reach 1.5 to 2 m to use something, less for small things. Choose by angle from the middle of the picture first, then by distance.
- The thing leaves the world within 0.2 s of the press. The hand can follow. A two-second clip for a box of rounds is charming once.
- Vault: accept the press 0.3 s early and 1.2 m away, finish in 0.6 to 0.9 s, give control back before the clip ends.
- Anything longer than 1 s can be broken off by damage or by the player.

## 4. Remember the press
```cpp
// One per character. Commands ask it every frame; the input functions only write.
struct FPressBuffer
{
	FName Wanted; double Until = 0.; FVector Way = FVector::ZeroVector;
	void Press(FName What, double Now, float Keep, const FVector& InWay) { Wanted = What; Until = Now + Keep; Way = InWay; }
	bool Take(FName What, double Now)
	{
		if (Wanted != What || Now > Until) return false;
		Wanted = NAME_None; return true;
	}
};
```
Keep 0.25 s for a swing or shot, 0.3 s for a vault. Clear it when he is hit, opens a menu or dies. `Way` is the direction at the press: a player who steps back while he swings turns away, and the hit test then looks the wrong way [tested].

## 5. A shot in layers
Everything on the frame of the press, in this order of importance:

| Layer | Start |
|---|---|
| Sound | Four parts: crack, body, mechanism, tail that fits the room. Three or more variations, pitch within 3 % |
| View | Up 1.5 to 2.5 degrees, sideways at random within 0.5. Give back about 70 % over 0.2 to 0.3 s |
| Light | One point light for at least one frame, at most two. Warm. With shadows only if you can afford them |
| Gun | Kicks back 2 to 4 cm on a spring. Slide moves, case flies, case makes a sound |
| Pad | `PlayDynamicForceFeedback(0.6f, 0.08f, ...)` |
| Where it lands | Other sound, dust or blood for each surface, and a mark |
| Enemy | Starts to react in the same frame, towards where the bullet went |

Last round: make the mechanism louder over the last two. System Shock gives the last bullet more damage [practice]. Do that only together with a sound for it.

For a game that lives on its guns: recoil as a pattern, weak spots and numbers over heads in `builds-and-loot.md` 6.

Hit reactions: one clip each for head, chest, left, right, leg. A leg hit slows him to about half for 2 s. Blend the hit in over 0.05 s, out over 0.2 s. If clips are missing, push the spine bone with physics for 0.2 s: a cheap answer beats none.

**Every reaction needs a time without the next** (1 to 1.5 s), or a fast weapon holds him forever.

## 6. Hit stop
No studio number for a 30 fps third-person game turned up. What exists, all at 60 fps: Nijman speaks of about 20 ms a hit (second hand); Smash Bros. Ultimate uses damage x 0.65 + 6 frames, at most 30 (measured by fans); a Capcom column on fighting games uses 8, 12, 16 frames as an example. Those games want it seen. Here: 1 frame for a light hit, 2 for a heavy one, 3 for the kill [judgement].

Stop the two who touch, not the world: music, rain and the other enemies go on. `AActor::CustomTimeDilation` slows the actor and its components' ticks (`Actor.h`) [source], not world timers, not sounds already playing.
```cpp
void HitStop(AActor* A, AActor* B, float Seconds)         // 0.033, 0.066 or 0.1
{
	for (AActor* X : { A, B })
	{
		if (!X || X->CustomTimeDilation < 0.5f) continue;  // never add one to another
		X->CustomTimeDilation = 0.02f;
		FTimerHandle H;                                    // world timers ignore the actor's own time
		X->GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(X, [X] { X->CustomTimeDilation = 1.f; }), Seconds, false);
	}
}
```
Rules: no hit stop on bullets except the kill. Never on the player when several strike him. Let the camera go on moving. Sakurai lets the body shake on the spot while it stands: 1 to 2 cm, getting smaller [practice].

## 7. Melee
- Swing: 0.12 to 0.2 s to the hit, hits for 0.1 s, then 0.3 to 0.5 s during which the next press is remembered. Moving breaks off the second half of the recovery.
- Sweep a sphere of 30 to 40 cm along the path of the weapon between this frame and the last. At 30 fps a fist moves half a metre in one frame, and a test at points misses.
- Help: turn at most 30 degrees and step at most 60 cm towards the nearest enemy in front.
- Push back 0.5 to 1 m. Check for a wall, and play something if he hits it.
- Fists buy a second, they don't win fights. A weapon that breaks shows and sounds it two blows before.

## 8. When the player is hit
View jolts up to 5 degrees and comes back, the picture darkens at the edges for under 0.5 s, breath, pad. Then 0.6 to 1 s in which nothing else hurts him. Never take the controls away for longer than 0.4 s. Show the direction: sound from that side, and the jolt goes away from it.

## 9. Sound
- Whole game about -23 LUFS on average over at least 30 minutes, within 2; handhelds -18 (Sony's group, 2012) [practice]. Nine released games averaged -18.5: most are louder than the advice. Keep true peaks under -1 dB [judgement].
- Order of loudness: shot, hit, a tell from behind, speech, steps of enemies, own steps, room.
- A tell from outside the picture needs its own sound, 0.5 s before the strike. No sound, no strike from there.
- Own steps match the noise the enemies hear. If running is loud for them, it must be loud for him.
- Silence is a layer: take the room tone down 6 dB for 2 s before something comes. Use it rarely, and sometimes let nothing come.

Walls: `bEnableOcclusion` alone does nothing, because `OcclusionLowPassFilterFrequency` is 20000 and `OcclusionVolumeAttenuation` 1.0 [source]. Start with 1200 Hz, 0.5 and an `OcclusionInterpolationTime` of 0.25 s. It is one trace every 0.1 s: open or blocked, and it can't find the way round a corner. Trace on your own channel, or railings and triggers mute a monster.

Measuring without ears [source, not tried]:
- One wave: `unreal.get_editor_subsystem(unreal.WaveformEditorSubsystem).analyze_loudness(wave)` stores `lufs` and `sample_peak_db`. The plugin `WaveformEditor` is beta and off by default.
- The whole mix in the editor: Audio Insights' query subsystem, `FindOutputLoudness` (true peak, momentary, short term, long term).
- The whole mix in the game: `UAudioMixerBlueprintLibrary::StartRecordingOutput`, then ffmpeg's `ebur128` filter on the wav. This is the one to trust.
- MetaSounds: `MetaSoundToolset` can make a source, add nodes, connect them and save it. It can't tell you how it sounds. Record it, then look at loudness, length, peaks and the spectrum, and let the person listen to two versions.
