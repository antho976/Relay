# A story without cutscenes

For games that tell in the way the souls games do: things, places, a few people, and a player who puts it together. It is also by far the cheapest way: text, light and where something lies, no faces. Tags as in `SKILL.md`; what has none is [judgement]. The plot of Dark Souls is carried mostly by places, the texts of items and people who talk. [practice, Wikipedia and essays]

## 1. Write it whole, then take it apart
**You have to know everything.** The player gets a third. If the writer doesn't know either, players notice: the pieces don't fit together, and nobody goes on looking.

1. Write what happened, one page, in order, with dates. It stays in the repository (`docs/story/truth.md`) and never goes into the game.
2. Cut it into **facts**, one sentence each, with a name: `F12 The warden opened the gate himself`.
3. Sort them. **Must**: without it he doesn't know what to do or why the end is an end. Five at most. **Good**: turns the story round. **Extra**: for those who dig.
4. Give every fact its places. A must is told three times in three ways, one of them on the way he has to go. A good one twice. An extra once, and well hidden.
5. Leave out **one thing on purpose**, and write down that you did. The gap has to have a shape: he knows that something is missing, and what it would answer.

```
Fact, Weight, Text, Place, Person, Where he is when he learns it
F12,  good,   "Warden's key", gate with no scratches on the outside, -, before the second boss
```
A script checks: every must has three, nothing is told before it may be known, no text names something that appears nowhere else. The flags are in `story-state.md`.

## 2. The text of a thing
Two to four sentences, at most 60 words. He reads it while he does something else, usually standing in a menu.

1. **What it is and what it does**, plainly. He looked for that.
2. **Whose it was**, or where it came from. One detail that can be seen on the thing.
3. **Something that doesn't fit.** A fact from the list, said by the way, never as news.

| Written to sound deep | Better |
|---|---|
| "A key of forgotten sorrow. Some gates should never be opened." | "Opens the outer gate. The teeth are worn on one side only: it was turned from within, many times." |
| "The armour of a once great knight, lost to darkness." | "Heavy. Keeps out fire. The name inside the collar has been scratched out and written again by a child." |

- The voice is dry: somebody who lists things in a store room. No riddles, no "they say", no "perhaps" twice on one page.
- **The thing and the text have to agree**: the scratch is on the model. A picture at full size beside the text before it goes in.
- A set of things tells one story in pieces: helmet, coat, ring. Who has only one of them still has a whole sentence.
- Where it lies is half of the text. The ring on a hand that reaches for a door.
- Never hide a rule of the game in pretty words. Numbers stand above, story below.

## 3. Places
Like `SKILL.md`, "Places that tell", and in addition:
- The big shape first: who built this, what for, what went wrong. Readable from the first view, without words.
- **Traces of one decision**, not of a disaster. Beds pushed against a door say more than blood.
- What the enemy does when he doesn't see the player is story as well: he sweeps, he kneels at a grave, he guards a door that leads nowhere.
- Things that repeat get a meaning: the same candle at every place where somebody waited. The third time he sees it, he knows before he looks.

## 4. People who say little
- Three to six in the whole game, each in a place of their own. They want something, and it isn't to explain.
- 2 to 4 short lines for each visit, then they repeat **one** that bears repeating. New ones only after something has happened.
- They are wrong, or lie, or know only their half. Two who contradict each other are better than one who knows.
- Their story goes on without the player and can end badly because he didn't come. Show that: the empty place, the coat.
- No choices, or one. Stand, listen, go: nothing to animate but breath, eyes and hands that do something.

## 5. A boss is a person, too
- Before: something of them is found, hours ahead. A name, a toy, a room.
- The entrance: 5 to 15 s, one act that says who they are. One line at most. Better none.
- In the fight: what they protect is where they go back to. In the last phase they stop doing the thing they did for others.
- After: the thing they leave behind turns the first one round. (`unreal-gameplay`, `reference/bosses.md`)

## 6. What it can't do
- A third of the players will find none of it. The game has to be good without. Must-facts are therefore on the way, in what he does and sees.
- It can't do a turn at a fixed moment, or the love between two people on the screen. For one such moment build one scene: `unreal-cinematics`.
- It doesn't repair having no story. Vague isn't deep.

## 7. Prove it
- [ ] The table: each must three times, in three ways. Nothing before its time.
- [ ] Give a person only the texts, shuffled, and let them tell you what happened. They should get the musts, and argue about the rest.
- [ ] After playing: "who was the warden, and what did they do?" One sentence is enough. "No idea" from two of three people is too little, the whole truth from everyone is too much.
- [ ] Read every text aloud. Cut the last sentence if it only sounds good.
