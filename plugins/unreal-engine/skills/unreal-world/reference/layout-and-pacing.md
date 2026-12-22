# Layout and pacing

Tags as in `SKILL.md`. Change the sizes to match your own body and camera before you use them.

## Get the sizes from the character, not from a table

Write these down first. Everything else follows.

| Ours | Value [tested] | What it decides |
|---|---|---|
| Capsule | 72 cm wide, 184 tall, 116 crouched | Doors, crawl spaces, what hides him |
| Camera | 2.5 m behind, 55 cm to the side, about 155 cm above the floor | Corridors, ceilings |
| Camera while aiming | 1.5 m behind | Fights in small rooms |
| Speed | crouch 1.5, walk 2.3, aim 1.7, sprint 5.0 m/s | Time and danger |
| Vault | obstacles 35 to 130 cm high, 135 cm of free floor behind | What counts as a barrier |
| Enemy | sees 14 m in a 110° cone, runs 3.8 m/s | Length of sight lines |

Make a test map: gaps in steps of 50 cm, ledges in steps of 25, ramps from 10 to 50°, doors from 100 to 250, cover from 80 to 200, each with its number on it. Play it again whenever the character changes.

**What you get if you set nothing** [source]: `ACharacter` has a capsule of 34 × 88 (176 cm tall), 600 cm/s, jump 420, step 45, crouched half height 40, slopes to about 45°. The 5.9 third-person template has 42 × 96, 500 cm/s, jump 500, camera at 400 cm.

### Jumps

`height = v² / (2g)`, `time = 2v / g`, `distance = time × speed`, with g = 980 × gravity scale. [calculated]

| Jump / speed | Height | Distance |
|---|---|---|
| 420 / 600 | 90 cm | 514 cm |
| 500 / 500 (template) | 128 cm | 510 cm |

A gap he should always make: 75 % of the distance. A ledge: 80 % of the height. Something he must never reach: 120 %, plus an invisible block. Fences and steep slopes need the same care as gaps.

**Published sizes disagree.** The Level Design Book gives 110 × 220 cm doors and 150 cm corridors for Unreal, with no separate numbers for third person. [practice] One open shooter wiki has doors of 125 × 237 cm. Developers say doors in third-person games are large because the camera must follow, and Gears doors are very large. [practice] We found no official metric sheet from Capcom, Epic or Naughty Dog. Test with your own camera.

### Sizes that follow

| Thing | Size | Note |
|---|---|---|
| Normal door | 120 × 220 cm | Body plus 24 cm on each side [tested] |
| Main way | About twice a side way | One metre of difference is hard to see [practice] |
| Corridor | 220 cm | 2.5 m boom collides at once when he turns. That is fine in a corridor, bad in a fight [judgement] |
| Squeeze | 90 to 120 cm, one only | Bring the camera close on purpose |
| Fighting room | At least 8 × 8 m with two exits | Less and the camera fights the walls [judgement] |
| Stairs | 16.5 cm steps passed, under the default navmesh step of 35 cm [tested] [source] | 30 to 35° is comfortable [practice] |
| Low cover | 100 to 125 cm | Uncharted 4: low 100 to 125, high from 175, not cover below 50 [practice] |
| Gap between covers | 3 to 6 m | One dash of about a second at sprint [calculated] |

**The crouch trap.** A crouched body of 116 cm sticks out above a 95 cm box. Enemies that trace to the head will see him, and the player will call it unfair. Make the box taller, lower the crouch, or test visibility at the chest. Choose one and test it.

**The half-height trap.** Anything between "step over" and "cover" is a question the player can't answer. Naughty Dog found a band like this for ledges in water, 25 to 75 cm, and kept it out of the level. [practice]

## Time

`seconds = route length / speed`. Then add what stops the player. Planning values, all [judgement]; replace them with measured ones after the first playtest:

| Beat | Seconds |
|---|---|
| Enter a new room and look | 10 to 20 |
| Search a small room | 30 to 60 |
| Read a short note | 10 to 15 |
| Sneak past one guard | 30 to 60 |
| A fight with three enemies | 60 to 90 |
| Solve a small lock (see, search, return) | 90 to 150 |
| Quiet after a fight | 30 to 45 |

A hundred metres of good route with six such beats gives about ten minutes. If the plan comes out short, add a reason to return, not another corridor.

## Fear and rest

Valve's published system for Left 4 Dead works in four states: build up until the players are stressed, hold the peak for 3 to 5 seconds, wait for the fight to fade, then stay calm for 30 to 45 seconds or until they have moved on. It says plainly that constant combat tires and long quiet bores. [practice] The remake of Dead Space mixes sound, light, fog and enemies from more than 1,200 events, and gives a break after each. [practice]

For a place built by hand:
- **Plan the curve per minute.** Write a number from 0 to 5 for each beat. After a 5 comes a 1.
- **Danger first by sound, then by trace, then by sight.** Give each one its own room.
- **Break a pattern once.** Two lockers are empty. The third is not. Not the first: then it's a rule, not a fright.
- **Let the player see the bad place early** from safety: a window, a balcony, a gap in a fence.
- **Don't scare in the same place twice** unless the second time is worse.
- **Rest must be real.** A safe room has warm light, its own sound, a door that closes, something to do, and no exceptions. Break the rule once in a whole game, at most. Place one after each loud beat or every 5 to 8 minutes. [judgement]

## Locks, keys and loops

1. The player sees the lock, and what is behind it looks good.
2. The key is in another direction, through a new danger.
3. Taking the key changes the place.
4. The way back is shorter, or different, or worse.
5. The lock opens a shortcut to a place he knows.

Rules:
- One key for one to three locks, and the lock must show which key it takes.
- Draw locks and keys as a graph. Check by machine that each key can be reached without the lock it opens. Include the order "player does everything wrong".
- Never lock the player in without ammunition he can find there.
- A bolt on the far side is the cheapest shortcut, and players understand it at once.
- In a place of ten minutes use one real lock and one shortcut. Three locks is a puzzle box. [judgement]

Don't copy a famous map. We could not find a primary source from Capcom that gives room counts or distances for a lock.

## Guiding without markers

The real view is about 40° to each side. What matters must lie inside it when he comes through the door. In a larger place add one big shape per region that can be seen from most of it.

In this order of strength: movement, then light, then contrast, then lines, then colour. [judgement]

- **One warm or odd-coloured light per decision**, and it always means the same thing. In our test area three working lamps in a dark street carried the whole route. [tested]
- **Frame the goal in the doorway** before it. Stand in each door with the real camera and look.
- **Vertical things show exits.** Players don't look up. Naughty Dog marked exits with shapes that rise from the floor, and with light. [practice]
- **Sound pulls around corners** where light can't: a radio, a dripping pipe, a loose shutter.
- Paint on ledges works and looks cheap. Use a worn edge, a rag, a broken railing.
- **Dark places must be a choice.** If a dark corner holds nothing, the player learns not to look. Put loot in one of three.

## Fights

A Halo encounter is enter, plan, do, in about thirty seconds, again and again in different spaces. [practice] Bungie's slides list what a fighting space needs: connected spaces, a killing zone, ground the enemy holds, conditions for retreat, and a place to fall back to and defend. They also name subtle behaviour as something to avoid, because players don't see it. [practice]

For a room with three to five enemies:
- **Entry**: cover at the door, on the side that suits the shooting shoulder. [practice] From there the player sees most of the room and at least one enemy who hasn't noticed him.
- **Front**: one clear line between the two sides. Enemies defend their half.
- **Flank**: one way round, longer, partly hidden, that comes out beside the enemy and not behind the last one.
- **Retreat**: the door he came through stays open, and the room behind it has cover.
- **No dead ends** in the player's half. A third-person player backs away without looking.
- **Sight lines**: break them at about the enemy's sight range. For ours, 10 to 14 m.
- **Height**: one spot worth reaching, with a price (noise, one way up).
- **Loot** behind the enemy's line, so the player has to advance.

Epic's designers drew Gears maps as a simple figure eight or an H, and preferred low cover to tall cover. [practice, for multiplayer] Cover that all has the same height and sits on a grid looks like a game. Use real things: a counter, a car, a low wall.

## Loot

- Small things on the route, good things one risk away, the best behind a lock.
- Put a thing where a person would leave it. Pills at the bed, shells in the drawer under the till.
- Count bullets against enemies in the data file: rounds in the place, times hit rate, against shots needed. Horror sits slightly below enough to kill everyone. [judgement]
- The first item of a kind lies in good light with nothing dangerous near.

## Teaching without text

Show it safe, ask for it easy, then ask for it under pressure. A low wall the player must vault alone, then one between him and a guard, then one while he is chased. Three uses inside the first three minutes. [judgement]

## A worked plan

An invented example: a closed swimming bath. Ten minutes, about 100 m of main route, two ways through.

| # | Beat | Tension | Teaches |
|---|---|---|---|
| 1 | Entrance hall. Behind glass he sees the pool and, across it, the lit exit. The glass door is chained from inside | 1 | Where to go |
| 2 | Ticket office. A drawer, a first item, a coat still wet | 2 | Search, take |
| 3 | Something drips, then stops. Choice: changing rooms, or the service stairs | 3 | Two ways |
| 4 | One enemy with his back turned, between the benches | 3 | Sneak or strike |
| 5 | Showers. Steam, one failing lamp, cubicles | 4 | Hide |
| 6 | Staff room. Warm lamp, kettle, medicine | 1 | Rest |
| 7 | Balcony over the pool. Several enemies, the chain, the exit | 3 | Plan |
| 8 | The pool floor: a fight, or a way round behind the stands | 5 | All of it |
| 9 | He takes off the chain. The hall again, but the lights are out | 2 | The loop |
| 10 | Through the exit. The door falls shut behind him | 1 | End |

## Playing it grey

Ask the person only three things: where did you think you had to go, when were you bored, when did you feel cheated. Write down where they stopped and turned round. Don't explain anything while they play. If they ask, the level failed, not the person.

Change one thing between sessions. Keep the numbers (time per beat, deaths, shots left) from a log that the game writes, not from memory.
