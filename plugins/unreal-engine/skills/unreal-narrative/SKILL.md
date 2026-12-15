---
name: unreal-narrative
description: Story and text in an Unreal Engine 5.9 game - writing lines that sound like people, scenes told by actions, environmental storytelling, branching dialogue, barks, quests, story flags and saving them, data-driven dialogue, voice lines, subtitles, localization. Use when writing or structuring story, or building dialogue, quest, story-flag, subtitle or localization systems. Cutscenes are in unreal-cinematics.
---

# Story, dialogue and quests

Story is words plus what the game remembers. Words live in a script file and in `FText`. What the game remembers lives in Gameplay Tags and is saved.
[tested] = happened in our test project, [source] = read in the 5.9 engine, [judgement] = our opinion.

Read before you start:
- `reference/writing-guide.md`: before you write **any** line. Plain talk, lengths, voices, translation, a script checker.
- `reference/story-state.md`: flags, counters, events and the save, in C++.
- `reference/dialogue-system.md`: conversations as data, the code that runs them, choices, barks.
- `reference/quest-system.md`: stages, objectives, fail states, in C++.
- `reference/story-in-things.md`: a story without cutscenes, told by items, places, a few people and how a boss enters.

Cutscenes, cameras, skipping: `unreal-cinematics`, its `reference/level-sequences.md`.

Related: `unreal-audio`, `unreal-ui` (dialogue and subtitle widgets), `unreal-world` (places that tell something), `unreal-gameplay` (pacing),
`unreal-gameplay-framework` (saving), `unreal-multiplayer`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_data_table,mcp__unreal__ue_film,mcp__unreal__ue_play,mcp__unreal__ue_search_assets,mcp__unreal__ue_python`.

| Tool | What it gives you |
|---|---|
| `ue_data_table` | a Data Table out to CSV or JSON, and back in |
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_python` | run Python in the editor: create, change and save assets |

## What to expect

You can build all the systems alone. Lines are the weak part: the first drafts of a model are written to sound good, and people reject them for it. [tested]
So:
1. **Say the scene in one sentence** (who wants what from whom) and get a yes from the person before you write it.
2. Write what people **do**. Then the few lines that are left. Plain talk between people who know each other.
3. Read it aloud. Cut what sounds like a trailer.
4. Let a person read it **before** anything is recorded or animated. A changed line costs a take, a face and a gesture.

## Structure

- Story comes when the pressure is off: after a fight, on arriving. Never in the middle of a test of skill.
- What the player wants to do and what the character wants should be the same thing. Each scene ends with something clear to do.
- Say what matters twice in different ways: an action and a line, or a line and an objective. Players miss half. [judgement]
- Branches come back together soon. Keep one or two real ones, remember them as flags and pay them off later.

## Places that tell

One spot, one question: what happened here? It has to be readable at a glance: two coats on the hook, one pair of boots. First the big shape from far, then
the room, then the note. Most players never read the note, so nothing the game needs may be only there. A place that changes (burnt, flooded, empty) is a
Data Layer switched by a flag: `unreal-world`.

## How it fits together

| Content | Where | Made from |
|---|---|---|
| Lines | script file (CSV) in git | written |
| Conversation with choices | `UDialogueAsset`, a Data Asset | the script, by Python or `DataAssetToolset` |
| Barks, plain lines, notes | Data Table | the same CSV: `fill_data_table_from_csv_file`, or `DataTableToolset` |
| Quest | `UQuestAsset` | script or editor |
| People | Data Asset by tag `Character.X`: name, colour, voice | |
| UI words | String Table | CSV, or `StringTableToolset` |
| What happened | tags in `UStoryStateSubsystem` | set by the game |

Tags: `Story.Chapter.2`, `Story.Choice.SparedWarden`, `Dialogue.Mira.Met`, `Quest.Harbor.Complete`, `Event.Kill.Wolf`, `Character.Mira`. Make them with
`GameplayTagsToolset.AddTag` or in `Config/Tags/Story.ini`. Levels and triggers only **send events**. Quests and dialogue listen. No story logic in level
Blueprints.

The toolsets are experimental, not tried by us, and set up as in `unreal-pipeline`, `reference/engine-tools.md`.

## Conversations

- A hub with two to four topics that come back to the hub. Used ones disappear, remembered by a flag.
- Several entries with conditions (first meeting, later, after the quest), not one giant tree. The last one has no condition.
- Show a locked choice only when knowing about it is interesting.
- Answer a choice soon, with a line or a changed thing.

## Quests

Inactive, active with stages, completed or failed. One objective at a time, starting with a verb. Each has a place and a sign that it is done. Better that failing
opens another way than that it ends the game. Check that every flag a quest waits for is set somewhere.

## Delivering lines

- Files: `VO/<Character>/<LineID>.wav`, mono when it comes from a place. Joining and loudness: `unreal-audio`. One mood per take. [tested]
- Keep the sound in a `UPROPERTY` (or on a component) while it plays, or it can be collected and the game crashes. [tested]
- **Show subtitles from your own dialogue data in your own widget**: name, text, box. The engine's old subtitles are plain, and the new plugin
  `SubtitlesAndClosedCaptions` is beta and off. Dialogue Waves send their text to that plugin by default, so without it nothing is shown: `unreal-audio`. [source]
- Compare the start of the subtitle with the start of the **voice** by measuring both. Silence at the front of the file makes the subtitle come
  early. [tested]
- Lower music and effects under voices. One line per speaker at a time.
- No voice yet: show the line for `max(1.5, characters / 15)` seconds. Mark stand-in files with `_TEMP`.

## Text that can be translated

- Everything a player sees is `FText`: `LOCTEXT`, `NSLOCTEXT` or a String Table. `FText::FromString` on written text makes it untranslatable; it is for names the
  player typed.
  ```cpp
  #define LOCTEXT_NAMESPACE "Quests"
  FFormatNamedArguments Args;
  Args.Add(TEXT("Count"), Remaining);
  const FText Line = FText::Format(LOCTEXT("Harbor_Collect", "Collect {Count} {Count}|plural(one=rope,other=ropes)"), Args);
  #undef LOCTEXT_NAMESPACE
  ```
- String Table from a file, at the start of the module: `LOCTABLE_FROMFILE_GAME("UI_ST", "UI", "Localization/StringTables/UI.csv")`, path from `Content`, columns
  `Key,SourceString,Comment`. Use with `LOCTABLE("UI_ST", "Pause_Title")`. The csv must be in the package: add its folder to the additional
  non-asset directories.
- **Gathering without the editor window**: the Localization Dashboard (Tools) is needed once, to set the target and its languages. It writes
  `Config/Localization/Game_Gather.ini`, `_Export.ini`, `_Import.ini` and `_Compile.ini`. From then on:
  ```sh
  UnrealEditor-Cmd Game.uproject -run=GatherText -config="Config/Localization/Game_Gather.ini;Config/Localization/Game_Compile.ini" -unattended -nullrhi
  ```
  [source: GatherTextCommandlet.cpp, LocalizationConfigurationScript.cpp]
- Add each language to "Localizations to Package", or it's missing in the package.
- Switch with `UKismetInternationalizationLibrary::SetCurrentCulture(TEXT("fr"), true)` or `-culture=fr`. `-LEETIFYUnlocalized` shows what was forgotten.

## Faults and where they come from

| You see | Cause |
|---|---|
| Story stuck after a skipped cutscene | The flag was set when the sequence finished. A skip never gets there: `unreal-cinematics` |
| Progress gone after an update | A tag was renamed or deleted |
| A flag counts that was never set | `HasTag` and not `HasTagExact` |
| The wolf quest counts bears | It listens to `Event.Kill` |
| A line can't be translated | `FString`, `FromString`, or text in a texture |
| Subtitle early, next line late | Silence at the ends of the file |
| The same bark twice in a row | No memory per speaker |
| The lines get rejected | Written to sound good: writing guide, section 1 |

## Check before you finish

- [ ] A person has read the lines, and heard the takes.
- [ ] The script checker is silent. Dialogue and quest assets validate (`AssetToolset.ValidateAssets`).
- [ ] Save, quit, load: flags, counters and quests are as before. In a started game, not only in the editor.
- [ ] Every conversation reached its end in each of its entries. Every quest can be finished.
- [ ] Each voice line has a subtitle, and both starts were measured.
- [ ] A gather run finds the new text. No "was not found" for tags in the log.
