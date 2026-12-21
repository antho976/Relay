# One script, and a rough film of it

A scene is one text file, `Story/dinner.story`, in git. The voices, the game's table, the cuts, the subtitles and the person all read this one, so a changed line is
changed once. Nothing here needs the editor. `relay` is in every agent's shell.

```
scene Dinner
why: Lily wants to tell them about the job, and her mother worries about something else.
takes: Art/Voice/takes
person Maria: at 62 30, faces 180, sits, tall 166
person Lily: at -62 45, faces 0, sits, tall 158
thing table: at 0 0, size 90 190 75
thing book: at -20 45 75, size 22 30 3

D06 Maria > Lily: [tired] The clinic was *crazy* today.
  see wide
  hands puts the pot down
D07 Lily > Maria +0.35: Did you at least get a break?
  see Lily
beat B1 2.4: Lily pushes the book over.
  see book
D08 Maria > Lily -0.2: The book?
  mood Happy 0.5
  see over Lily at Maria
```

- **Places** are the level's own centimetres and degrees; copy them from `ue_level_actors`. `camera NAME: at X Y Z, looks X Y Z, fov 40` gives one of the game's cameras.
- **A line** is `ID Who > Whom +pause: words`. The pause counts from the end of the line before (0.3 s when left out); a minus speaks into it. `[directions]` go to the voice
  only, `*stars*` mark the stressed word. A `beat` is time without words.
- **Under a line:** `see` (`wide`, a person, `Anna medium` or `full`, `over Anna at Ben`, a thing, a camera), `mood NAME 0.5`, `hands`, `does`, `looks`, `sound`, `note`,
  `when`, `next`. A cut sits 0.2 s before its line; `see Lily at 1.2` or `see Lily on break` puts one inside it.
- **Takes** are `<ID>.wav` in the folder `takes:` names. A line lasts as long as its take, else 15 characters a second.

| Command | Does |
|---|---|
| `relay story check FILE` | every line and shot with its seconds, then what is wrong: a line that says other words than its take, a picture cut to itself, a person hidden behind another, a shot too short to read, long stretches in which nobody does anything |
| `relay story cut FILE` | the rough film beside the script, `dinner.rough.mp4`: grey figures, the planned cuts, quick voices where there is no take. Seconds, not hours |
| `relay story at FILE 12.3 --note "..."` | which line and shot are at that second; the note stays with the line in the script |
| `relay story write FILE` | `dinner.json` with everything (times, stressed words, shots) for scripts and C++, `dinner.csv` for a Data Table |

## In this order

1. Write `why:` and what people do. `check` until it is silent, or you can say why not.
2. `cut`, and give the person the film with `ask.review`, **before a voice is recorded or a body acted**. Each mark has a second: `at --note` puts their words under the line.
   Change, cut again. The film shows length, order and cuts. It says nothing about acting, light or voice.
3. Record the takes, and `cut` again: now the lengths are real.
4. `write`, and import the table: `ue_assets import` with `/Game/Story/DT_Dinner` and `Story/dinner.csv`. Time gestures, faces and cuts from `dinner.json`. Its `stress` seconds are by share of
   letters; for a gesture on the word take the word times of `video.transcribe`.
5. Never edit the `.json` or `.csv`. A build step that runs `relay story write` keeps them right; files whose text is the same are left alone.

The row of the table:
```cpp
USTRUCT(BlueprintType)
struct FStoryLine : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Speaker;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName To;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Start = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Seconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Mood;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float MoodWeight = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Hands;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Does;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Looks;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString See;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Stress;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString When;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Next;
};
```
A project that has its lines in several files: write the `.story` from them once with a small script, look at `cut`, then let the old files be made from `dinner.json`.
