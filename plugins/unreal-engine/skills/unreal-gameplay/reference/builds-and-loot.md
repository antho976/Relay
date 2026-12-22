# Weapons, perks and loot

How a player becomes someone in particular. Tags as in `SKILL.md`. Formulas and tables: `balancing.md`. The machinery for effects: `unreal-gas`. We have not built such a system: numbers without another tag are [judgement].

## 1. What it is for
A build is a **sentence the player says about how he plays**: "I stay close and it heals me." Everything here serves that. Three or four such sentences per game, written down first, and each has to win the same fights in another way. If two sentences play the same, cut one.

## 2. The parts
| Part | Changes | How many |
|---|---|---|
| Weapon | the rhythm: how often, from where, what it costs | 6 to 10 that differ in what the hand does. Not 60 that differ in numbers |
| Perk | a **rule**: "the first shot after a dodge can't miss" | 20 to 30, he wears 3 or 4 |
| Ability | what he can do at all, with a cooldown | 2 at a time |
| Gear | a trade: weight against protection (`dodge-and-stamina.md` 1) | 3 classes |
| Numbers | +5% here and there | as filler between the rest, or not at all |

**Rules before numbers.** "+8% damage" is felt by nobody, but every player can tell you what "reloads when you dodge" does. The test for a perk: can he describe it after a fight without having read it?

Write each as: **when** (trigger) → **what** (effect), **how often** (limit), **what it fits with** (tags). Two perks with the same tag should do more together than apart. That is a build. Say the tag in the text, so that he can find it.

## 3. Numbers that don't run away
- **Add within a kind, multiply between kinds**, and only a few kinds: `Base * (1 + sum of damage perks) * (weak spot) * (state of the enemy)`. Three boni of 30% are 1.9 added and 2.2 multiplied, with ten it is 4 against 13.8. In GAS that is `MultiplyAdditive` against `MultiplyCompound`.
- Weak spot 1.5 to 2 for fast weapons, 2.5 to 4 for slow ones.
- Every trigger gets a limit: once every 5 s, or three times each magazine. Without one somebody finds the circle in which two perks start each other.
- **Count in shots to kill** (`balancing.md` 5). A perk that changes 4 shots to 4 shots does nothing. From 4 to 3 is a different weapon. Print the table for every weapon with every set of perks against every enemy: a few thousand rows in a second, from the CSV. Look for rows that are twice as good as the middle, and for perks that change no row at all.
- He gets stronger by 20 to 30% an hour at the most, and half of it through choice, not level. Enemies follow in steps for each area, never along with him: then nothing would be gained.

## 4. Loot
- **What he needs to go on is never chance.** Chance decides between good things.
- A guarantee: after N tries without it comes the rare one. Show the counter or don't, but have it.
- One good find every 10 to 15 minutes. One that makes him change something, every hour.
- Never the same one twice: it becomes material, an upgrade, or another one falls.
- Compare on the spot: what gets better, what worse, and the one rule it changes. Three lines (`unreal-ui`).
- Changing a build is cheap, at any resting place. He will only try things if a mistake costs nothing.
- A boss gives something that remembers him: his attack as a weapon, his trick as a perk.
- Seed the chance and log it. Run 10,000 players in Python and look at the unlucky 5%: that is who writes the reviews.

## 5. As data
```
Perks.csv:   Name, Text, Trigger, Tag, Effect, Amount, Cooldown, Stacks
P_DodgeLoad, "A dodge reloads the weapon in your hand.", OnDodge, Dodge|Reload, Reload, 1, 4.0, 1
```
One row is one `UPrimaryDataAsset` or Data Table row, and the code knows triggers and effects, not perks. A new perk is then one line and no build. With GAS the effect is a `GameplayEffect` and the trigger an event by tag; without it two enums and a switch are enough for 30 perks.

The save holds names and amounts, never a pointer or the numbers themselves: they change with the next patch.

## 6. Guns that feel different
The layers of a shot are in `feel.md` 5, help for the pad in `feel.md` 2. For a game that lives on its guns, in addition:
- **Recoil is a pattern and not noise.** The first 5 to 8 shots always go the same way, so that he can learn to hold against it, then a little chance on top. Give back 70% when he lets go.
- For the mouse keep the pattern smaller than for the pad. Bungie reworked recoil for Destiny 2 on PC because a view that moves without the hand feels wrong there. [practice, press reports]
- **A weak spot has its own sound**, its own number colour and its own shape. All three, since one of them he will miss.
- Numbers over the head: rounded, the weak spot larger, blows within 0.1 s added up into one. With a switch to turn them off.
- Switching takes under 0.5 s and breaks off a reload. The reload itself gives the rounds at the click, not at the end of the clip.
- Every weapon in one sentence: which distance, which enemy, what it is bad at. One without the third part makes the rest superfluous.

## 7. Prove it
- [ ] Three robots with three builds through the same area: time, damage taken, rounds. Within 25% of each other, and by different roads.
- [ ] One without any perks gets through as well.
- [ ] The table of shots to kill has no perk that changes nothing.
- [ ] 10,000 simulated players: the time to the first find that changes something, for the middle one and for the unluckiest 5%.
- [ ] A person says in one sentence what his build does. If he reads out numbers, it has no rules.
