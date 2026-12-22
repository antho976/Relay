---
name: unreal-audio
description: Unreal 5.9 audio - Cues and MetaSounds (also by script), attenuation, concurrency, submixes, ducking, music with Quartz, voice lines, recording the mix. Load for any sound effect, music, footsteps or volume setting, a crash while a sound plays, or silence where a sound should be.
---

# Unreal audio

Checked against the 5.9 source. [source] = read in the engine, [tested] = happened in our test project,
[practice] = common in studios, [judgement] = our opinion.

**You can't hear.** So never report "it sounds good". For every sound write down what is said or what it is, the length,
the loudness and where it plays. Then let a person judge by ear. Never replace a sound a person has picked. [tested]

**Making and checking sounds.** Relay's `sound.make` makes effects, voice and music with the person's ElevenLabs key; you never see
or ask for the key. Give `expect` (breath, hit, voice, ...), a few `takes` and `to`: the takes are checked and the best is put in
your checkout. `sound.check` hears any file for you (a moan where a breath was asked for, two hits, clipping, a loop that does not
meet) and draws it: open the picture. `sound.plan` says the credits first. Don't make the person choose; they say later what to swap.

Code, footsteps, sliders and the recording recipe are in `reference/audio-cookbook.md`: read it before you write code.

Load with ToolSearch: `select:mcp__unreal__ue_film,mcp__unreal__ue_toolset,mcp__unreal__ue_play`. `ue_film`: a film with sound, and what is wrong in it; `ue_play`: play with keys, clicks and checks.

## Crash: sounds loaded by name

A sound that is loaded by name and played once with `PlaySound...` belongs to nobody. Garbage collection can take it away
**while it is playing**, and the game crashes, often minutes later and somewhere else. Hold every sound in a `UPROPERTY`:
on the actor, or in one subsystem with `UPROPERTY() TArray<TObjectPtr<USoundBase>>` that loads them at the start. That also
removes the hitch at the first play. [tested]

## Who can do what

| Job | First choice | Second |
|---|---|---|
| Import, class, attenuation, concurrency on many waves | `ue_python` | `EditorToolset.SoundWaveToolset` (`ImportFile`, `ExportWav`), `ObjectToolset.SetProperties` |
| Make Attenuation, Concurrency, Class, Submix assets | Python with the asset's factory | Content Browser > Add > Audio |
| MetaSound graph | `MetaSoundToolset` (`MetaSoundAuthoringToolset`, `...DiscoveryToolset`, `...InspectionToolset`) | Python with `unreal.MetaSoundBuilderSubsystem` and `MetaSoundEditorSubsystem` |
| Sound Cue graph | Don't. Use a MetaSound or pick the wave in code | Sound Cue editor |
| Making a sound, a voice line, music | `sound.make` | |
| Hearing a file | `sound.check` | |
| Cutting, joining, loudness of files | ffmpeg before the import | |

They run through `ue_toolset`. We have not tried the MetaSound one [source]: read Epic's `MetaSoundFundamentalsSkill` first (`AgentSkillToolset.GetSkills`, see `unreal-pipeline` `reference/engine-tools.md`).

## Choose the asset

- **MetaSound Source** for anything with logic: variations, layers, engines, stems.
- **Sound Wave** alone for a plain one-off and for voice lines.
- **Sound Cue** only where a project already has them.
- **Audio Modulation** for volume sliders and mix states. The plugin is finished (2.0, not beta) but **off by default**. [source]
- **Attenuation** and **Concurrency** as shared assets per kind of sound, never per sound.

## Files

- 48 kHz, 16 or 24 bit. **Mono for everything that has a place in the world**, stereo for music, beds and UI.
- 5.9 imports wav, aiff, ogg, flac, opus and mp3. Use wav: ogg, opus and mp3 get compressed a second time. [source: SoundFactory.cpp]
- Three to eight takes of each frequent sound, random without repeats, pitch within 3 to 5 %, volume within 1 to 2 dB. [practice]
- Set the loudness per category before the import, not with hundreds of volumes on assets.

Voice lines [tested]:
- Join takes with **one plain gain for the whole line, and a limiter**. Loudness normalising (`loudnorm` and the like) pumps:
  it turns breaths up and shouts down.
- One mood per take. Two moods in one take give neither.
- Measure the silence at the start of each file. It decides whether a subtitle or a mouth seems late.

## MetaSounds

- Runtime parameters are graph inputs. The name in code must match exactly; a wrong name is ignored without a word.
- A one-shot Source (interface `UE.Source.OneShot`) has to trigger **On Finished**, or its voice never ends.
- One footstep graph with presets per surface beats ten graphs. A preset can only change input defaults.
- Keep `USoundBase*` in C++. The module `MetasoundEngine` is then not needed.

With the toolset [source, from its own guidance]:
- `BuildToAsset` always makes a **new** asset. To change one: `AttachBuilderToAsset`, edit, `CommitBuilderToAsset`.
  Building from an attached builder leaves you with a silent copy.
- Read pin names with `DescribeNodeClass`. The output of a mono wave player isn't called "Out".
- An input takes one wire. Join triggers with Trigger Any or Trigger Accumulate.
- A cycle is refused only at the build. Break it with a delayed variable.
- Wave Player loop and repeat counts: 0 means forever. Print Log nodes stay in a shipped game.
- It can't play a sound, so it can't tell you how it sounds.

## Attenuation

- Start with the `Natural Sound` curve, a small inner radius, and Attenuate with Low Pass Filter. The loss of highs tells
  distance better than volume does.
- Occlusion is a trace per playing sound. Only for enemies, shots, voices.
- Binaural needs a spatialisation plugin, chosen in Project Settings > Platforms > your platform > Audio.
- Third person: `PlayerController->SetAudioListenerOverride(Component, Location, Rotation)` measures distance from the character
  and not from the camera.
- Rooms: an Audio Volume with reverb and interior settings. Priority decides where two overlap.

## Voices: concurrency and virtualisation

Concurrency asset: Max Count, Limit to Owner, Retrigger Time and a Resolution Rule. The default rule is Stop Farthest Then Oldest.

| Sound | Start with [judgement] |
|---|---|
| Footsteps | Limit to Owner, 2 |
| Impacts | 6 to 8 for all, Stop Farthest Then Oldest |
| Voice | 1 per speaker, Stop Oldest. Limit to Owner |
| UI | 1 or 2, Stop Oldest |

Virtualisation says what happens to a sound nobody hears [source: SoundBase.h]:
- `Disabled`: it is stopped for good. A loop stays gone when you come back. The usual reason for "the fire is silent".
- `Play When Silent`: goes on playing and **keeps its voice**.
- `Restart`: gives the voice up and starts from the beginning when it is heard again. Right for most loops.
- `Seek Restart`: gives the voice up and comes back at the right place. Experimental since 5.6.

## Mix

- Classes: Master > Music, SFX, Voice, UI. Every sound has one; set a default in Project Settings > Audio.
- Sliders and ducking: Audio Modulation. A volume bus takes a linear gain from 0 to 1, so 0.5 is -6 dB. [source]
- What the player has to hear (enemy steps, reload, voice) wins: duck beds and music under it. Silence before a loud moment
  does more than a louder moment. [judgement]

## Music

- Layers: one MetaSound with one trigger for all Wave Players, each with its own gain through `InterpTo`. Same length and tempo.
- Changes on the beat: Quartz. See the cookbook.
- Music that goes on in the pause menu needs `bIsUISound = true` on its component.

## Subtitles in 5.9

- **Dialogue Waves send their text to the new plugin `SubtitlesAndClosedCaptions` (beta, off by default).** The variable
  `au.UseNewSubtitles` is 1. With the plugin off no subtitle comes up: turn the plugin on, or set the variable to 0. [source: DialogueWave.cpp]
- The plugin has Subtitle assets that hang on a sound, a Sequencer track, captions and audio description, and its own widget.
  From code: `USubtitlesBlueprintFunctionLibrary::QueueSingleSubtitle` (`QueueSubtitle` is deprecated in 5.8).
- For a game with a dialogue system, show the line from your own data in your own widget: see `unreal-narrative`.
- Compare the start of the subtitle and the start of the **voice** by measuring both, not the start of the file. [tested]

## Silent in an off-screen run

- A window without focus has volume 0. Set `au.DisableAppVolume 1`, or `[Audio] UnfocusedVolumeMultiplier=1.0` in
  `DefaultEngine.ini`. [source: AudioDevice.cpp]
- `-nosound` is right for tests that don't need sound. Never play test sounds on the person's speakers.
- To get the mix as a file, record it: cookbook, last section.

## Memory and CPU

- Loading Behavior per wave or class: `Retain On Load` for shots, steps and UI, `Prime On Load` for soon, `Load On Demand` for
  music and voices.
- Compression: Bink Audio by default. RAD Audio sounds better at about the same cost, but only at 24, 32, 44.1 or 48 kHz. ADPCM
  for very short, very frequent sounds. [source: SoundWave.h]
- Play the player's own shot, step and click on the input, not after the server answered.

## Look inside

`au.Debug.Sounds 1`, `au.Debug.SoundWaves`, `au.Debug.SoundMixes`, `au.Debug.Modulation`, `au.3dVisualize.Enabled 1`, `stat Sounds`, `stat AudioMixer`.
The plugin Audio Insights is on by default and records voices, submixes and buses with Unreal Insights. Log: `LogAudio`,
`LogAudioMixer`, `LogMetaSound`.

New sounds that stop starting after a while: one-shots without On Finished, or no concurrency. A slider that does nothing: its mix was never activated.

## Check before you finish

- [ ] Every sound has a class, attenuation if it has a place, and concurrency.
- [ ] Voices go back to the old number after a one-shot (`au.Debug.Sounds 1`).
- [ ] You recorded the mix and measured it: not silent, peak below 0 dB, line starts where they belong.
- [ ] The person got a list with words, length and loudness, and was asked to listen.
