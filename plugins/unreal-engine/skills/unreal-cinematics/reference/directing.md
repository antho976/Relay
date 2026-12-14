# Directing: shots, cuts, cameras

Read this before you write a shot table. Tags as in SKILL.md.

## The shot table

Write this first, as text. Show it to the person before you build anything: it is cheap to change here.

| # | See | Why we cut here | Size, lens | Stands on line | Moves | Light from | Hides |
|---|---|---|---|---|---|---|---|
| 1 | Both at the table, window behind | Where are we | Wide, 28 mm | + | Slow push | Lamp over the table | Legs are cut by the table |
| 2 | She asks | She speaks | Close, 65 mm | + | Held by hand | Lamp | Her hands |
| 3 | He looks at the door | He heard it, she did not | Close, 65 mm | + | Still | Lamp, dark side to us | |

"Hides" is the column that saves you: what is weak in this shot, and does the frame keep it out?

## Why to cut

Good reasons: someone starts to speak, someone reacts, someone looks at something (then show it), an action starts or ends, the place changes. Murch ranks the reasons: feeling first, at about half the weight, then story, then rhythm. Where the eye is on the screen and the geometry of the room come last. [practice: Murch] So a cut that keeps the feeling and bends the geometry beats the opposite.

**Cut on movement.** Viewers missed 32% of cuts that fell on the start of a movement, 25% of other cuts inside a scene, and only 11% of cuts that followed a look. [practice: Smith and Henderson 2008] Cut when a hand has started to reach, not before and not after it arrives. For agents this has a second use: the movement's start and end are often the stiff parts, and the cut removes one of them. [judgement]

**Cut on a sound.** The same group found that much of the effect goes away without the soundtrack. Put the bang, the door or the first word across the cut.

**Cut to the one who listens.** The line tells us what is said. The listener's face tells us what it means. It also halves your lip-sync risk. Let a line start on one face and end on the other.

Timing in seconds that work as a start [judgement, except where marked]:

| Cut | Where |
|---|---|
| To a speaker | 0.1 to 0.3 s before the voice. We use 0.22 [tested] |
| To a listener | On the word that matters, or 0.2 to 0.5 s after it |
| On movement | 2 to 4 frames after it starts |
| On a look | Head turns, hold 0.3 s, then show the thing |
| Before a scare | Hold longer than is comfortable. Cut late or not at all |

## How long

Mean length in films today is about 4 s. [practice: Cornell] One big count gave horror 15.7 s a shot and action 4 s. [practice: Follows] Treat both with care. Film scholars warn that shot lengths are very uneven, so a mean says little: use the median and look at the spread. [practice: Redfern]

Rules we would start with [judgement]:
- Under 0.7 s the viewer gets one thing only. Use it for a hit, not for a face.
- A face that speaks a full thought: 2.5 to 6 s.
- A close-up of a small object: as long as it takes to read it out loud, then half a second.
- A quiet horror shot: 6 to 15 s, with one thing that changes in it. Long shots need good bodies, so only take them where nobody has to act much, or where the room does the acting.
- Never the same length four times in a row. `cutcheck.py` prints the spread: if the longest shot is under three times the median, the scene has no breath.
- Shots get shorter up to the worst moment, then one long one.

## Sizes and lenses

For a 16:9 frame on a 24.9 mm wide sensor. Distances are from the formula, not from taste.

| Lens | Field of view | Camera to person, medium (frame 1.6 m wide) | Close (0.8 m) | Very close (0.53 m) |
|---|---|---|---|---|
| 28 mm | 48° | 1.8 m | 0.9 m | 0.6 m |
| 35 mm | 39° | 2.3 m | 1.1 m | 0.7 m |
| 50 mm | 28° | 3.2 m | 1.6 m | 1.1 m |
| 65 mm | 22° | 4.2 m | 2.1 m | 1.4 m |
| 75 mm | 19° | 4.8 m | 2.4 m | 1.6 m |

Field of view = 2 × atan(sensor width / (2 × lens)). The engine's own formula also multiplies by squeeze. [source: CineCameraComponent.cpp] Its default camera is 23.76 mm wide with a 35 mm lens at f/2.8. [source: BaseEngine.ini]

- **Faces: 50 to 75 mm.** Games that show faces at 40 to 48 degrees stand under a metre away. The nose grows, the ears shrink, and it reads as a game camera. [judgement]
- **Rooms and fear: 24 to 35 mm**, low or from a corner, with a lot of dark around the person.
- **In a small room** a long lens ends up in the wall. Take the wall away for that shot. Keep its shadow: a mesh can stay hidden and still cast one (`bCastHiddenShadow`).
- Don't zoom and move at once unless you want the viewer to notice.

**Focus.** How deep the sharp zone is depends on frame width and f-stop, not on the lens. Total depth, computed for a blur of 0.02 mm on the sensor (2 pixels at 1440p):

| Frame width | f/2 | f/2.8 | f/4 | f/5.6 |
|---|---|---|---|---|
| 1.6 m, medium | 33 cm | 46 cm | 66 cm | 93 cm |
| 0.8 m, close | 8 cm | 12 cm | 17 cm | 23 cm |
| 0.53 m, very close | 4 cm | 5 cm | 7 cm | 10 cm |

f/2.8 on a close-up is the look of film: eyes and ears just hold. f/2 and lower makes a miniature. For hands and small props use f/5.6. Focus on the near eye, measured each frame from the head bone, not from the look-at point. Hair edges and glass are where the blur breaks first, so look there.

## The line and the looks

Put a line through both heads. Every camera of the talk stays on one side.

```cpp
// true when both cameras are on the same side of the line between A and B
bool SameSide(const FVector& A, const FVector& B, const FVector& Cam1, const FVector& Cam2)
{
	const FVector Side = FVector::CrossProduct(B - A, FVector::UpVector);
	return FVector::DotProduct(Cam1 - A, Side) * FVector::DotProduct(Cam2 - A, Side) > 0;
}
// true when a cut is big enough to look meant: 30 degrees round the person, or clearly another size
bool BigEnough(const FVector& Who, const FVector& Cam1, float Fov1, const FVector& Cam2, float Fov2)
{
	const double Turn = FMath::RadiansToDegrees(FMath::Acos(((Cam1 - Who).GetSafeNormal() | (Cam2 - Who).GetSafeNormal())));
	const double W1 = FVector::Dist(Cam1, Who) * FMath::Tan(FMath::DegreesToRadians(Fov1 / 2));
	const double W2 = FVector::Dist(Cam2, Who) * FMath::Tan(FMath::DegreesToRadians(Fov2 / 2));
	return Turn >= 30 || FMath::Max(W1, W2) / FMath::Min(W1, W2) >= 1.6;
}
```

Run both over the whole table at load in a development build and log the rows that fail. [judgement: 30 degrees is a common rule of thumb, 1.6 is our choice]

Break the line on purpose only once, at the moment the relation between them turns, or walk the camera across it in view.

**Where they look.** In close shots the eyes look past the lens, not into it: the target is the other person's eyes, and the camera stands 10 to 25 degrees beside that line. The closer the camera is to the line, the more intimate. Keep the same angle on both sides. Eye level of the camera at eye level of the person, unless you mean it: slightly below for threat, above for small.

**Over the shoulder.** Camera behind the near person at 60 to 90 cm, a little above the shoulder, 50 mm or longer. The near person fills at most a third of the frame, out of focus, with ear and cheek line in view. It shows two people without showing them touch, and the near one needs no face at all. Cheapest good shot there is. [judgement]

**Room in front of the face.** Leave more space on the side they look to. Taking it away is a tool for fear: short side in front, dark behind.

## Frame out what is weak

| Weak | Frame |
|---|---|
| Hands that don't land on words | Cut at the collar. Or give the hands a job: a cup, a rope, a sleeve |
| Feet that slide | Cut above the knee, or a table or rubble in front |
| Stiff start or stop of a move | Cut in after it starts, out before it ends |
| Two people touch | Show the start in a wide, the contact in a close-up from behind one of them, the result on a face |
| Stiff crowd | Two at the back in silhouette, one in front out of focus, smoke between |
| Face without brows | Three-quarter from behind, rim light, or put the line on the listener |
| Door or drawer grips | Hand comes into a close-up already gripping |

Where hands can rest so they look at home: on a table edge with weight on the forearm, one hand over the other, in pockets, around a warm cup, on a strap, on a door frame. Arms hanging beside the body is the pose that looks like a game.

Framing hides stiffness, it does not cure it. Stills hide it too, so don't report a body as good from pictures. [tested]

## Held by hand

Noise on one slow layer looks like a drone. Unity's camera team gives a start: three layers per axis, at 0.1-0.5, 0.8-1.5 and 3-4 Hz, mostly rotation, and smaller for long lenses. [docs: Cinemachine noise profiles] The amplitudes below are ours. [judgement]

```cpp
// Degrees. Alive: 0 on a tripod, 1 held by a calm person, 2 to 3 running. Fov keeps the shake equal on screen.
FRotator HandRotation(double T, float Alive, float FovDeg)
{
	auto N = [T](float Hz, float Seed) { return FMath::PerlinNoise1D(float(T) * Hz + Seed); };
	const float Scale = Alive * FovDeg / 40.f;
	return FRotator(
		(0.45f * N(0.35f, 11.f) + 0.12f * N(1.1f, 23.f) + 0.03f * N(3.5f, 31.f)) * Scale,    // pitch
		(0.55f * N(0.28f, 47.f) + 0.14f * N(1.0f, 59.f) + 0.03f * N(3.2f, 67.f)) * Scale,    // yaw
		(0.20f * N(0.22f, 73.f) + 0.05f * N(0.9f, 89.f)) * Scale);                           // roll
}
```

- Add 0.5 to 1 cm of movement of the camera itself, slow layer only, so near things shift against far ones.
- Reset nothing at a cut. Each shot gets its own seed, so two shots don't sway the same way.
- Breathe with the person: raise `Alive` over half a second on a shock and let it fall over three.
- Use the scene clock, not real time, so that a film of the scene is the same every time.
- A push-in: 5 to 10% of the distance over the whole shot, eased at both ends. If you notice it, halve it.
- A camera that follows a person trails by 0.2 to 0.4 s. An exact lock looks like a game.

## Into play without a cut

Studios call the step from play to scene and back one of the hardest parts of game cameras. Two things help in their accounts: a camera style that is the same on both sides of the join, and a direction of travel on screen that barely changes. [practice: coverage of God of War's one-take camera; Ubisoft's Thiery at GDC, under about 90 degrees and the less the better]

What worked for us [tested]: end the scene on a shot that already stands near the player's own camera, then blend position, rotation and field of view over about 2 s with a smooth step. The order we would use around it [judgement]:

1. Last shot looks where the player will need to go.
2. Blend starts. Handheld goes down, depth of field opens up, exposure moves to the play value.
3. Looking around unlocks at 50%, walking at 80%. Full control before the blend ends, or it feels stuck.
4. If the player pushes the stick early, speed up the blend. Never yank.
5. Don't announce a cut here. Nothing jumps, and a cut flag throws away the picture history for a frame. Look at your shot code: "no shot is active any more" often takes the same path as "new shot".
6. The player's body must stand exactly where the scene left it. Blend the pose, then hand over.

Going in: wait for a natural stop (a door, a ladder, a thing picked up), then take the camera. Keep bars, letterbox and fades away if you want it to feel like one piece.

When a jump is unavoidable, cut hard on an action or a sound. A short honest cut beats a blend that flies through a wall.
