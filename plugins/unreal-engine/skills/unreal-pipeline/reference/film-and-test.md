# Filming, robots and pictures that show the problem

## Filming off-screen [tested]
**First try `ue_film`**: second A to second B, with the sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things. What follows is for a film it can't make.

```bash
"$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Game.uproject" /Game/Maps/Start -game -RenderOffscreen -Unattended -DeterministicAudio \
  -ResX=1920 -ResY=1080 -ForceRes -usefixedtimestep -fps=30 -dumpmovie -dpcvars=my.Scene=1,my.Film=1 > film.log 2>&1 &
```
- Pictures land in `Saved/Screenshots/LinuxEditor/MovieFrame*.png`. Move them to `Saved/`, never to `/tmp`.
- Give the game three switches: start at scene N, play by itself, stop and print `FILM DONE`. Wait for that line, with a time limit and a look at whether the process lives.
- Sound: record the game's own mixer to a wav from the first frame and stop it at the last. With a fixed step both have the same length. Join them in ffmpeg with one plain gain and a limiter; no loudness normalising, it pumps.
- Starting in the middle of a story can look different from playing up to it. A flicker that shows only when you jump in is not worth an hour; one that shows in the whole film is.
- A fixed step hides slowness. The film shows the look, never the speed. Say so when you show it.
- Physics is limited to a step of 1/30 s by default: at 10 frames a second carried things lag behind. Turn on substepping, or test at 30.

## Looking at a scene without watching it
1. A sheet of one frame every 2.5 s for the whole scene: wrong light, missing people, black shots.
2. Around every cut, three frames before and three after: flashes, smears, hair that pops, bodies that jump.
3. Around every contact (hand on cup, foot on step), a strip at 15 frames a second, cropped to the hand.
4. One full-size crop of each face, each hand and each thing held. Small sheets hid a bottle whose cap seemed to float and a white seam at the back of a head. [tested]
5. Differences between neighbouring frames as a number: a single-frame flash is a spike.
6. Voice against subtitle: find where each recorded line begins in the film's sound by correlation and compare with the frame the subtitle appears.

## A robot that plays [tested]
A C++ class that presses the real keys, walks on the navmesh to the next goal, looks at things before using them, and logs where it is stuck. It starts with a switch, off-screen and silent, and prints `ROBOT ... FINISHED` or `GAVE UP` with the reason.
- It finds dead ends, prompts that never come, keys that need two presses, things he carries that break and leave the story stuck. It found all of these here.
- It does not find: boring, confusing, unfair, ugly. A robot that dies says little about difficulty until it can dodge and take cover.
- Tests that place the player by hand make false alarms: put into a chair, he was thrown 1.4 m. Walk there instead.
- Keep a second, short check with one case per bug that came back.

## Testing controls
Press and **release**. Our worst bug, walking on after the key was let go, passed every test that only pressed. [tested]
Write down position, speed and both feet every frame while keys go down and up, and look at the numbers between.
