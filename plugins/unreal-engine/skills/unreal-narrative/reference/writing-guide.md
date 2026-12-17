# Writing lines, barks, subtitles and text that gets translated

[tested] = happened in our test project, [practice] = common in studios, [judgement] = our opinion.

## 1. Plain talk

A model writes lines that sound good. In our test project a person rejected those again and again. What got through was plain talk between people
who know each other. [tested]

Cut these on sight:
- **The line for the trailer.** Short, heavy, with a pause in it. "Nine years. And still it rings."
- **The name of the theme.** Nobody says what the story is about.
- **The perfect answer.** Turning the other's words round, or a comeback as the last word.
- **Telling what both know.** "As your brother, I have to warn you about the flood of last spring."
- **Feelings as a sentence.** "I'm scared of losing you." People say "Did you lock the back door?" for the third time.
- **Jokes and irony of today** in a scene that isn't a joke.
- Three things in a row, "not X, but Y", a question that answers itself.

Do this:
1. Write down what each wants **in this minute**, and what they don't say. The line is about the first. The second shows.
2. Let them talk about the things in their hands: the rope, the car, the key.
3. Let them leave things out. Who lives together doesn't use names, or whole sentences.
4. Let answers miss. One asks about tomorrow, the other says the tyre is flat.
5. Read it without the names. You should still know who speaks, from what they notice and what they avoid, not from odd spelling.

| Written to sound good | Plain |
|---|---|
| "Ring it, and the dead will listen. Maybe." | "The rope's rotten. Use the chain." |
| "You came back. I had stopped believing." | "You're early. I've only got the one bed made up." |
| "We don't have time. They are coming." | "Leave the bag. Leave it." |

## 2. What people do comes first

Before you write a line, look for the action that says it. She counts the batteries and gives him more than she keeps. He answers with his back
to her. What people do can replace most lines. [tested]

The test: play the scene without sound. If you still know what they want from each other, cut half of the lines.

Each action you write has to be animated. One that happens to a thing on the table is cheap; a hug is dear. Read `unreal-cinematics` before you write
people touching each other.

**Leave out what is hard to animate and doesn't matter.** Ask for each shot: can the story do without this hand? We animated hands at fine work for days, until the person said that the scene doesn't need it: show them before, jump in time, show that it is done. [tested] The time jump costs a cut. Ask this before anything is animated, when a line still costs nothing.

## 3. Voices

- **One mood per take.** A take that has to start calm and end in panic gives neither. Cut the text where the mood turns, record two, join them. [tested]
- Give the mood as a situation ("he is doing the washing up and doesn't look round"), not as a list of adjectives.
- Write for the ear: short words, contractions. Numbers and abbreviations written out as they're spoken.
- Nobody but a person can judge the result. Give them the words, length and loudness of each take, and let them pick. Never record over a picked one. [tested]
- After a recording the text is fixed. Changed text means a new take, and a note in the script.

## 4. Lengths [practice]

| Text | Limit |
|---|---|
| Subtitle | 42 characters a line, 2 lines |
| Reading speed | 17 characters a second, at least 1.5 s on screen |
| One spoken node | 1 or 2 sentences, 8 s |
| Choice, objective | 40 characters. Choices show what you mean to do, objectives start with a verb |
| Button | 20 characters, with room for 30 % more |
| Bark in a fight | 2 to 6 words |
| Note to read | 120 words |

Without a voice a line stays for `max(1.5, characters / 15)` seconds.

## 5. Subtitles

- On by default. Three sizes, a background box, speaker names that can be switched off. Never only a colour.
- The same words as the voice.
- Start with the first **sound** of the voice, not with the file. Measure it: `silencedetect` in ffmpeg gives the moment, your log gives the subtitle's. More
  than about 0.1 s apart looks wrong. [judgement; that measuring is needed is tested]
- Captions for sounds that matter, in brackets: `[footsteps above]`.

## 6. Barks

- Three to six of each for what happens often, one or two for the rest. Each must work alone and in any order.
- Cover: seen you, lost you, searching, reloading, hurt, friend down, grenade, idle, and the player doing something odd.
- What one shouts in a fight is an instruction to the others, not a comment: "Left side!", "Reloading!".
- Cooldown per line and per speaker, 30 to 60 s before a repeat. Callouts beat chatter.

## 7. Script file

One row per line, in git, and the only place where text is changed. The assets are written from it.
```csv
LineID,Speaker,Text,Doing,Mood,Condition,Next,Notes
Mira_Pier_010,Character.Mira,"You're early.","Coils a rope, doesn't look up","Tired, glad, hides it",,Mira_Pier_020,
Mira_Pier_020,Character.Mira,"Hold that end.",Throws him the rope,Busy,,Mira_Pier_Hub,
```
`LineID` is the node, the voice file and the key for translation. Count in tens. Never use one again for other words.

Check it before each import:
```python
import csv, sys, textwrap
seen = set()
for row in csv.DictReader(open(sys.argv[1], newline="", encoding="utf-8")):
    lid, text = row["LineID"], row["Text"]
    if lid in seen: print(lid, "ID used twice")
    seen.add(lid)
    if len(textwrap.wrap(text, 42)) > 2: print(lid, "more than 2 subtitle lines")
    if len(text) / 17 > 8: print(lid, "longer than 8 s to read")
    if not row["Doing"].strip(): print(lid, "nobody does anything")
```

## 8. Text that gets translated

- Whole sentences with named places: `"You found {Count} {Count}|plural(one=rope,other=ropes)"`. Also `|gender(...)`, `|ordinal(...)`. Never put
  pieces together in code.
- Numbers, dates and money with `FText::AsNumber`, `AsDate`, `AsCurrencyBase`.
- Puns and sayings don't survive. Keep them out of what the player needs, or leave a note in the comment column.
- German, French and Russian run 20 to 35 % longer. Let UI text wrap. Start the game with `-LEETIFYUnlocalized` to see which text was never made
  translatable. [source: TextLocalizationManager.cpp]
- A changed source text makes translations stale, which is right. A changed **key** loses them.
- Fonts need every script you ship.

## 9. Sheet for a character

```markdown
# <Name>   tag Character.<Name>
Does in the story / in play:
Wants today:                     Won't admit:
Knows about the others:          Hides from them:
Talks: <long or short, about what, what never>      Hands: <what they do while talking>
Three plain lines: <at breakfast> / <when it gets dangerous> / <when they're sorry>
Voice: <age, region, pace>       Subtitle colour:
```

## 10. Before you hand text over

- [ ] Read aloud, every line. None sounds like a trailer.
- [ ] Every line could be cut without the player losing the way, or is there for that reason.
- [ ] Each scene has somebody doing something the whole time.
- [ ] IDs are unique, lengths fit, the script above is silent.
- [ ] A person has read it. That comes before any recording.
