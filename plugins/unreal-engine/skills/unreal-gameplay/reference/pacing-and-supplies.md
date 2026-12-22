# Pacing, supplies, checkpoints, difficulty

## 1. The curve
Left 4 Dead's director is the best documented one [practice]:
- It guesses how tense each player is: up with damage taken and with enemies dying close by, down with time, but not while somebody is on him.
- Build up until the guess passes a line, hold 3 to 5 s, let the fight run out, then **30 to 45 s** with almost nothing. Then again.
- It changes **how often**, not how hard. Boss fights are left out of it.

Dead Space (2023) also moves light, steam and sounds, and counts how often a player has been through a peak, so that he does not go numb. [practice]

For a hand-made area of ten minutes, place it by hand and use the measure only to check:
- 3 peaks, each higher than the last. 40 to 50 % of the time quiet. [judgement]
- Two threats announced that don't come. One that comes without the usual announcement, and it is survivable.
- The worst sound plays while he does something that keeps his hands busy: a crank, a search, a lock.
- The quiet part needs a reason to move on, or it is only empty.

Tension from a log, to draw as a curve: add damage taken / 20, add 0.5 for each enemy hunting him, add 1 for a kill within 5 m; take 0.05 a second away while nobody hunts. Compare the shape with the one you planned. [judgement]

## 2. A worked area: ten minutes, eight enemies
Enemy 100 health, pistol 40 to the body (3 shots), head x 2.5 (1 shot). Player 100 health, hit 25, tell 0.65 s, one striker at a time, 1.2 s between strikes.

**Least number of rounds:** 8 x 3 = 24 body shots. Mikami's range of 1.5 to 2 times gives 36 to 48. Horror takes the low end: **36**.

What each group costs, from `fight_sim.py --set damage=40 windup=0.65 gap=1.2 attackers=1 rounds=14 --sweep enemies 1 2 3` (rounds fired, health lost by those who won):

| Group | New | Okay | Good |
|---|---|---|---|
| One | 6.3 rounds, 9 health | 4.0, 1 | 2.6, 0 |
| Two | 11.6, 31 | 7.9, 10 | 5.2, 1 |
| Three | 13.7, 43, and only 42 % win | 11.4, 20 | 7.8, 2 |
| **All: 1 + 1 + 2 + 1 + 3** | **44 rounds, 101 health** | **31, 33** | **21, 3** |

Now the ledger. "Okay" shoots everybody.

| Minute | What happens | Finds | Uses | Left |
|---|---|---|---|---|
| 0:00 | Starts | 6 | | 6 |
| 0:00 to 1:30 | Quiet. Sees one through a window | | | 6 |
| 1:30 to 2:30 | **Peak 1:** the first enemy, alone | 6 after it | 4 | 8 |
| 2:30 to 4:00 | Search, a threat that doesn't come | 6, healing 40 | | 14 |
| 4:00 to 5:00 | One with his back turned: can be left alone | 4 behind him | 4 | 14 |
| 5:00 to 6:30 | **Peak 2:** two, one comes late | | 8 | 6 |
| 6:30 to 7:30 | Quiet, checkpoint | 8 | | 14 |
| 7:30 to 8:00 | One, close, surprise | 6, healing 40 (hidden) | 4 | 16 |
| 8:00 to 9:15 | **Peak 3:** three and a way out | | 11 | 5 |
| 9:15 to 10:00 | Lets go: daylight, a voice | | | 5 |

Found 36, used 31. The okay player leaves with 5: he feels clever. The new one would need 44 and is 8 short: he has to walk past one, use the pipe or aim at heads. The good one has 15 over: that is what the next area counts on, so let him carry at most three magazines.

Rules behind the table:
- Find supplies **after** the peak that cost them, and before the next.
- Never let the count sit at zero for more than one encounter: at zero there is nothing to decide.
- One supply in three is hidden or costs a risk.
- Count what they really hold: log rounds and health at each checkpoint and put them next to this table.

## 3. Checkpoints and death
**What he keeps:** what he held at the save, but never less than a floor. Simulated, three enemies, 60 health, average player:
| Rounds at the save | 4 | 7 | 10 | 14 |
|---|---|---|---|---|
| Wins | 11 % | 42 % | 67 % | 92 % |

So the floor is **half his health and the rounds an average player fires in the next fight**, here 11. Half of them is not enough. Put the missing ones into the world right behind the save instead of into his pocket: it looks like luck.

- One save before each peak and after each long walk: at most 2 to 3 minutes lost, one minute is better.
- Never save while somebody hunts him. Wait until it is quiet for 5 s.
- From death to playing again: under 5 s. Time for one breath of sound, then go.
- Enemies killed before the save stay dead. Those after it come back in other places within their round, so it is not a script he learns by heart.
- After a death keep what he learned: opened doors, read notes, found maps.
- Test: load every save, log what he holds, run the loud robot 20 times from there.

## 4. Difficulty that bends
First the fixed table above, then small help nobody should notice. Resident Evil 4 (2023) is said by players who looked into its files to move between hidden ranks inside limits set by the chosen difficulty: 1 to 3 at the easiest, 4 to 7 on standard, 10 to 11 at the hardest, which changes the damage he takes. [practice, players' research, not Capcom]

Bend these, in this order [judgement]:
| Signal | Change | Limit |
|---|---|---|
| Rounds below half of the ledger | The next container holds 2 to 4 more | once for each container |
| Died twice in the same fight | Pause between strikes + 0.4 s; one enemy joins 10 s later | comes back after the fight |
| Died four times | Offer the easier setting, say it openly | once |
| No damage in three fights | One more may strike, notice 20 % faster | never shorter tells |

Never touch the length of a tell, the player's damage with no sign, or the number of enemies he has already counted. Switch it all off in robot runs, or you measure the help.

## 5. The first enemy teaches everything
1. **Seen before met:** through glass or a fence, for at least 10 s. He shows how he moves, stops, listens.
2. **Alone, with room**, and with one way to sneak, one to fight, one to leave.
3. Rounds: enough for two beginners, then take them away later.
4. His first tell is the longest in the game: 1 s. All later ones look the same and get shorter.
5. The first noise lesson costs nothing: something falls, he goes there, not to the player.
6. The first death comes after the rule was shown, never before.
7. No text if the place can say it. If a person asks "what now?", change the place, not the text.

Check by asking the person after the first enemy: what does it hear, what does it see, how do you get past it? Two right answers out of three is enough.

## 6. Time to kill
| | Shots to the body | From first to last shot | Feels like |
|---|---|---|---|
| Horror | 3, head 1 | 0.7 to 1.5 s | Each one is a decision |
| Horror action, a crowd | 2, or 1 and a kick | 0.4 to 0.8 s | Thinning them out |
| Armoured one | 6 to 8, or the weak spot | 4 to 8 s | A boss of a minute |

[judgement]. I found no official health and damage tables for Resident Evil, Gears or Halo, and the fan numbers disagree, so none are quoted. What is certain is how much small changes do: Halo 3's designers spent a whole talk on why the sniper's pause between shots went from 0.5 to 0.7 s. [practice]

Player: three to four light hits from full health, at least 1.7 s between the first and the last of them, whoever strikes.
