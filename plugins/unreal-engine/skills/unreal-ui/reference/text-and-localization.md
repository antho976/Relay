# Text, localization and subtitles

Every string a player reads is `FText` from the first day. `FString` and `FName` cannot be translated, and the gather step does not see them.

## Writing and formatting

```cpp
#define LOCTEXT_NAMESPACE "HUD"   // in the .cpp, after the includes

const FText Label = LOCTEXT("AmmoLabel", "Ammo");                  // namespace, key, source text
const FText Quit  = NSLOCTEXT("Menu", "QuitConfirm", "Quit to menu?");

FFormatNamedArguments Args;
Args.Add(TEXT("Current"), FText::AsNumber(Ammo));
Args.Add(TEXT("Max"), FText::AsNumber(MaxAmmo));
const FText Shown  = FText::Format(LOCTEXT("AmmoFmt", "{Current} / {Max}"), Args);
const FText Health = FText::AsPercent(HealthFraction);             // 0.5 becomes 50 %

#undef LOCTEXT_NAMESPACE
```

- Never join strings into a sentence. Another language needs another order. Use one format text with named arguments.
- The macros take literals, not variables.
- Change the key when the meaning changes.
- Save the value, not the formatted text.
- String Tables hold text that a writer owns, or that several screens share. Code and widgets look it up by key, so keep the keys stable.

## Translating

- Editor: Tools, Localization Dashboard. Add a target and cultures, then Gather, Export, Import, Compile.
- Without the editor window: `UnrealEditor-Cmd <Project>.uproject -run=GatherText -config="Config/Localization/<Target>_Gather.ini"`. The dashboard writes those config files [source, `LocalizationCommandletExecution.cpp`].
- The results are in `Content/Localization/<Target>/`.
- Start a game in a language with `-culture=de`. `-LEET` garbles every localizable text, so a text that still reads normally cannot be translated. Not in Shipping [source, `TextLocalizationManager.cpp`].
- In game: `UKismetInternationalizationLibrary::SetCurrentCulture("de", true)`. An `FText` follows by itself. A string made from it with `ToString()` does not.

## Room for longer text

German and French often need 30 to 40 % more room than English [practice]. Wrap text where a sentence can break, avoid fixed widths, and look at the longest language on the smallest screen.

## Fonts

- Use a **Font** asset with a composite font. Add sub-fonts for the character ranges you ship (Chinese, Japanese, Korean, Arabic, Cyrillic) and a fallback. A missing glyph shows as a box.
- Test right-to-left and joined scripts early.
- Avoid thin fonts. Over bright scenes use an outline or a shadow.
- Sizes are in points (`numbers.md`). Check a font's licence before you ship it.

## Subtitles

- On by default. Two lines at most, a dark plate the player can switch on, a size option, and the speaker's name when the speaker changes. Limits are in `numbers.md`, splitting and timing in `recipes.md`.
- Your own widget fed by a table (speaker, text, sound, length) gives full control of size and place.
- The engine draws subtitles of sound assets itself, through `FSubtitleManager` on the canvas. It is on by default: `bSubtitlesEnabled` in `[/Script/Engine.Engine]` [source, `BaseEngine.ini`]. When you draw your own, turn it off there or with `UGameplayStatics::SetSubtitlesEnabled(false)`, or lines can show twice.
- 5.9 also has a plugin, Subtitles And Closed Captions, beta and off by default [source].
- Time a translated line by its own length, not by the English one.

## Checks

- Every shipped language: the main menu, the HUD, one long screen, one long subtitle.
- A run with `-LEET`: nothing on screen reads normally.
- `grep` the UI code for `FText::FromString` and `SetText(` with a literal. Each hit is text nobody can translate.
