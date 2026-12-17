# Deciding what to build, and writing it down

Read this before you plan a game or a feature, write a design document or a spec, or cut something. Numbers belong into data (`balancing.md`), fights into `pacing-and-supplies.md`.

The decisions belong to the person. Your work: make them visible, offer two or three real choices, build the cheapest thing that answers the question, and write down what was decided.

## 1. Before anything is built
1. **Fantasy**: one sentence. Who am I, what do I do.
2. **Pillars**: three to five. Each has to **forbid** something. "Fun fights" forbids nothing. "Every bullet counts" forbids crates of ammunition.
3. **Verbs**: three to six. For each: the key, what the player sees and hears within 0.1 s, what it costs, why he would not always do it.
4. **Loops**: seconds (look, sneak, strike, take), minutes (an area, a goal, a way out), hours (what he learns, owns, wants to know). Say what each hands to the next.
5. **Feeling, then cause**: for each feeling you promise, name the situation that makes it and the rule that makes the situation. A feeling without a rule is a wish.
6. **The three riskiest questions**, with the smallest test for each.

**Alone or together? Decide it before the first line of code.** Playing together later means rebuilding nearly everything: who owns each value, every hit, every enemy, saving, time, pause. If the answer is "perhaps", build for two from the start: rules on the server, nothing looked up with `GetPlayerController(0)`, no slowing of the whole world, and test with two players from the first week (`unreal-multiplayer`). If it is "no", write the no down and use what becomes simple. Ask the person, don't guess.

**A new wish comes in**: which pillar does it serve, which loop does it feed? None: say so before you build it, and offer what could be cut for it.

## 2. Small before big
- Answer the risky questions first, in grey boxes. Prototypes go into `/Game/Prototypes/<Name>`, so that one can throw them away whole.
- **First playable**: the whole loop, ugly. **Vertical slice**: ten minutes as good as the finished game. A slice proves how long good takes. Multiply that before you promise a size.
- Each milestone ends with something one can check by playing, never with "90 % done".
- Keep the cut list sorted. When time runs out, cut from the bottom, never from the core loop.
- A fight, a room, an enemy: one at full quality beats five at half. [judgement]

## 3. How hard, and what comes next
- A new thing in four steps: safe, alone, together with something known, turned around.
- Tension goes up and down, with each peak above the last. How to measure it: `pacing-and-supplies.md` 1.
- The player gets better **and** his character gets stronger. Plan both, or the game becomes trivial or a chore.
- Settings for difficulty are data assets read in one place (`DA_Difficulty_Story`, `_Normal`, `_Hard`). Never `if (Difficulty == Hard)` all over the code.

## 4. What each kind of game needs first
| | Get this right before anything else |
|---|---|
| Horror | Not knowing, sound, supplies, quiet. A monster seen for long becomes an obstacle |
| Melee | Tells, remembered presses, who may strike, when one may break off |
| Shooter | Shots to kill for each distance, recoil, help for the pad, sure signs of a hit. Several players: decide early who is right about a hit (`unreal-multiplayer`) |
| Boss fights, souls-like | Dodge and stamina before any enemy (`dodge-and-stamina.md`), then one boss in grey (`bosses.md`). Story in things and places (`unreal-narrative`) |
| Shooter with builds | One gun that feels good, then the sentence each build says (`builds-and-loot.md`). Loot last |
| Platformer | Jump height, falling, forgiving the edge, the camera. Measure the gaps from the jump, then build (`unreal-world`) |
| Role playing | Saving from day one, values in tables, quests as data (`unreal-narrative`) |
| Puzzle | One idea for each. Is there a second solution? Hints in steps. Never punish trying |
| Survival | Two or three needs whose times cross. Risk has to pay |

## 5. Everybody can play: plan it now, later it costs three times
- **Keys**: `UEnhancedInputUserSettings` is on by default in 5.9 (`bEnableUserSettings`) [source]. Give each action that may be changed its Player Mappable Key Settings, then `MapPlayerKey`, `ApplySettings`, `AsyncSaveSettings`.
- **Hold or press**: a choice for aim, sprint, crouch. Nothing that needs hammering a key, or a switch for it.
- **Speech as text**: on by default or asked at the first start, with the speaker's name, in three sizes, with a dark ground. Important sounds too ("steps behind you"). The engine's own switch is `UGameplayStatics::SetSubtitlesEnabled`; the real work is in `unreal-ui`.
- **Colour never alone**: add a shape. `UWidgetBlueprintLibrary::SetColorVisionDeficiencyType` corrects, and shows you what others see. Take pictures of the screen in all three types.
- **Movement**: shake, field of view, swaying, motion blur (`r.MotionBlurQuality`), flashes: each has its own switch.
- **Help as single switches**, not one slider: damage taken, longer tells, help with aiming, skipping a key sequence.
- **Text size**: readable from a sofa at 1080p.
- Horror: a warning about spiders, blood or the like costs one line.

## 6. The documents
As text in the repository, for example `Docs/Design/`. Write numbers **once**, in the asset; in the document stands the name of the asset. If you quote one, write "(start)".

### One page: always first
```markdown
# <Title>
Fantasy:            Kind of game, like A meets B:
Where played, with what:            One session:        Whole game:
## Pillars            1. <name>: forbids <what>
## Verbs              <verb, key, cost> ...
## Loops              seconds: a > b > c     minutes: ...     hours: ...
## What nobody else does
## Riskiest questions 1. <question>: we build <what> by <when>
```

### A feature: before you program it
```markdown
# <Feature>            Serves pillar:     Loop:     State: idea / tried / building / done / cut
## What the player lives through       two sentences
## Rules                               numbered, each can be tested: "Dodge moves him 350 cm in 0.35 s. Nothing hurts him for the first 0.2 s."
## Keys and states                     which press, how long remembered, what breaks it off, what it breaks off
## Signs                               picture, sound, camera, pad, screen; and the same for who can't see or hear it
## Values                              | name | start | from-to | asset |
## Edges                               wall, ledge, while hit, dead, twice at once, loading a save, 20 fps
## Proof                               what a test checks, what a robot checks, the one question for a person
## Smallest version                    what we ship when time runs out
```
Values, signs and edges are what people forget. Fill them before you start.

### The whole game
One file for each chapter: overview, loops, hero and movement measures, each system, enemies (`name | role | tell | answer | asset`), places (`name | purpose | new thing | minutes | map`), order in which things are learned, difficulty, tags and asset types, screens, sound, help for players, technical limits, tests, milestones, cut list. It lists **where** things are. It never repeats them.

### A decision
```markdown
### <date>: <decision>
Question:       Choices: A, B, C       Taken: <one>, because <pillar or what a test showed>
Changes:        Look again when: <sign>
```

At the end of every document: **open questions for the person**. Don't invent answers to them.

## 7. Trying an idea fast
1. On one of Epic's templates or an empty map, with boxes. The third person template has ready fights, platforming and side view; the first person one has horror and a shooter. [source]
2. The logic in C++ with the values as properties, or in a Blueprint if a person wants to turn the knobs while playing (`unreal-blueprints`).
3. Lines and words on the screen instead of effects.
4. Ten minutes of play by the person, one question.
5. Keep, change or throw away. Write the decision down on the same day.
6. Only what stays gets clean code, saving, sound and art.
