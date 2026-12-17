# Acting with text-to-motion models

For the moves themselves: which model, how to write to it, how to choose and how to correct. Tags as in SKILL.md.

## Which model

Checked in December 2026. Licences change: read them again before you ship.

| Model | Card | Licence | Verdict |
|---|---|---|---|
| **Kimodo** (NVIDIA), SOMA weights 1.2 | about 17 GB with everything on the card, under 3 GB with the text encoder on the CPU [docs], confirmed on a 12 GB card next to other work [tested] | code Apache-2.0, weights NVIDIA Open Model License: may be used commercially, NVIDIA claims nothing on the output [docs] | **Use this.** Slow to encode a sentence, quick to make ten takes |
| Kimodo, SMPL-X weights | same | research and development only [docs] | Not for a game you sell |
| **ARDY** (NVIDIA) | text encoder alone about 14 GB, can go to the CPU [docs] | code Apache-2.0, weights NVIDIA Open Model License; needs the gated Llama 3 8B encoder [docs] | Makes motion on the fly with a 10 s memory, follows paths. Follows the text less well than Kimodo in its own test (77.9 against 82.1) [docs]. Try for long walks and crowds. Not tried by us |
| HY-Motion 1.0 (Tencent) | 24 to 26 GB, less with short, single takes [docs] | excludes the EU, the UK and South Korea, also for what you make with it; over 1 million users a month needs a separate licence [docs] | **Don't.** A game sold worldwide breaks it |
| Speech-to-gesture research models (EMAGE, GestureLSM, LiveGesture and others) | varies | often trained on research-only data or body models. We could not confirm a commercial licence for any | Interesting because they make hands and hit the beat. Not until a licence is clear |
| Unreal's AnimGen | trains on your own clips | engine licence | Experimental in 5.9. Needs a database of good clips. Not text-to-motion [source] |
| Epic's recorded clips (Game Animation Sample, over 500) | none | free for Unreal projects; check the listing | Walking, running, vaulting. No acting. Recorded by others: decide once whether your project accepts that |

No model in this table gives usable fingers. The free gift of most of them is the part agents can't do: weight, timing, overlap.

## Writing the sentence

The model was taught short descriptions of one person doing one thing. Write like that.

- Start with "A person" or "An old person". Not "a guard", not a name, not "he". [docs]
- One behaviour, at most two. Middle level of detail. [docs]
- Words it was taught: walking, gestures, everyday actions, simple use of things, fighting as in games, dance; moods tired, angry, happy, sad, scared, drunk, injured, stealthy, old, childlike. [docs] Put the mood into the sentence. That is where the acting comes from.
- Say what the **body** does, not what it means. "Leans back and folds the arms", not "is offended".
- Don't name the thing in the hand and expect a correct grip. Name the way the arm works: "holds something small in front of the chest with both hands".
- It knows no furniture. "Sits on a chair" gives some height. Move the take to fit yours.

| Bad | Why | Better |
|---|---|---|
| "He sits on the bed, strokes a small box with his thumb, closes it, then holds it to his chest." | four things, fingers, a story | "A sad person sits bent forward and looks down at something small in both hands." then "A sad person sits and slowly presses one hand to the chest." |
| "Then he stops." | doesn't stand alone | "A person walking slowly comes to a stop." |
| "A guard listens attentively." | no body in it | "A person stands with the weight on one leg, listening, and nods once." |
| "A person talks." | gives the average of all talking | "An angry person explains something, jabbing one hand downward." |
| "A person listens calmly." for 8 s | calm is read as still: 43% of the joints stood, one stop of 3.5 s [tested] | parts of 4 to 5 s with one small act each: "nods slowly and smiles a little", "leans back a little, tired" |

Target for calm people, from the take a person liked: about 25% still, never for more than 1 s. [tested]

## Long performances

1. Split the scene at the changes of intent, not at the lines. A person at a table for 40 s has perhaps five: eats, hears something, looks up, answers, goes back to eating.
2. One sentence per part, 4 to 8 s each, 10 s at most. [docs] Each repeats who and how: "A tired person sitting at a table looks up and to the left."
3. Generate them **in one run** as a chain. The model then makes the crossings itself. In Kimodo that is a list of texts and lengths, or on the command line one text with several sentences and `--duration "5.0 4.0 6.0"`. It spends a few frames at the start of each part on the crossing (5 by default), so put nothing important there. [docs]
4. If you generate parts apart, let each start from the last pose of the one before as its only pinned frame, and cut to it with dead blending.
5. Give two people in one scene their own chain, and let them answer each other: one starts to move 200 to 500 ms after the other did something. [judgement]
6. Walks drift off the floor after about 15 m from the start. [tested] Cut long ways into pieces.
7. "Walks" above about 200 cm/s turns into half a jog. [tested] Say "jogs" and time the clip to the real speed.

## Pinning

Constraints are for the few frames where the world decides: the first pose, a hand on a handle.

- Pinned frames must lie on a path that the sentence would take anyway. Measure it: `pins()` in `scripts/motion_check.py`. In three seated performances with hips and feet pinned at start, middle and end, the body turned 3 to 5 times faster exactly there. A standing performance with only its first pose pinned: 1.4 times at the start, calm at the end. [tested]
- Pin whole sets on few frames (both feet and hips), as the model was taught, not one toe on every frame. Fewer than 20 of each kind. [docs]
- Contradictions give artifacts: a sentence that wants to lean and hips that may not. [docs]
- For a seat: no pin. Generate the sitting sentence, take the middle hip height and place over the clip, and shift the whole take by one offset onto your chair. Then plant the feet with IK, loosely: a seated person moves the feet too.
- For a thing to grab: pin only the wrist **position** at the moment of the touch. With the turn pinned as well the elbow flies up. [tested]
- The strength is adjustable (two weights, text and constraint, 2 and 2 by default). [docs] If it jolts, lower the second one before you give up the pin. [judgement]
- Turn the model's own clean-up on (`post_processing=True`): it removes foot slide and meets the pins smoothly. [docs]

## Choosing a take

Takes are cheap machine time. A correction takes an hour and kills. So make more takes.

1. Machine: drop takes that jolt, creep, leave the floor, turn the wrong way or pass through the chair.
2. Sort the rest by **how near the needed contacts already are**, not by how calm they are. Sorting by "least jerk" picks the deadest take. Don't.
3. Make a frame sheet of the best six in one picture. Look for the one with an idea in it: a weight shift before the turn, a hand that does something nobody asked for.
4. Show three to a person as one film, side by side, numbered.
5. Keep the seeds and the losing takes. You need variants of the same move for the second time it appears.

## Correcting without killing

| Allowed | How |
|---|---|
| Move and turn the whole take | one constant offset |
| Meet a thing | two-bone IK, eased in over 8 to 15 frames before the touch and out again, under 15 cm |
| Other body proportions | retarget, then IK for feet and contacts only |
| Cut out a piece | keep its speed. Start in a fast moment, not in a rest |
| Change tempo | within a fifth. Better: say "slowly" and generate again |
| Posture all through the clip (more bent, more upright) | a constant extra turn on the spine, up to about 10 degrees |
| Look at someone | a layer at run time: eyes first, then a share for head, neck and upper back |

| Forbidden | What it does |
|---|---|
| Holding the hips still for the whole clip | kills the weight. Hip movement went from 0.28 cm to 0.01 in our seated clips [tested] |
| Replacing head, back or hands with typed-in curves | all three then run on one clock, and nothing under them answers |
| Slowing a short bit down to fill time | still joints rose from 34% to 91% [tested] |
| Playing backwards to close a loop | gravity runs backwards: hands fall up |
| Averaging takes | two lively takes make one dead one |
| Smoothing the whole clip | smooth only the 10 frames around a snap |

**The model doesn't know what he wears.** It acts with a slim, bare body. In a coat, our best talking take had hands and sleeves up to 14 cm inside the cloth, while the old stiff clip was clean. [tested] So:
1. Measure it for every take before you choose: pose the real clothes and the real hands, and take the depth of each hand and forearm point behind the nearest cloth.
2. Don't swap the take a person liked for a cleaner one. Ours was cleaner and was called bad.
3. Find one other resting place for each arm (a turn at the shoulder and the elbow) that clears the cloth, and let it in only while the hand rests, only as far as that moment needs. The gesture itself stays. Hand speed against the raw take then correlated 0.99.
4. The same turn held through the whole clip threw his hands above his shoulders at the gesture. Swinging the arm out frame by frame took 60 degrees and looked held.
5. 1 to 2 cm of contact is cloth being pressed. Don't chase it to zero.

Order: choose, move, cut, contacts, then fingers and layers. Measure after each step against the raw take. The step after which `still_%` jumps is the guilty one.

## Walks, idles, loops

- Make a walk loop by finding the two most equal moments 70 to 150 frames apart in a long take, then spread the small rest over the clip. A join that is under 2 degrees per joint is invisible. [judgement]
- Three different walks are enough to fill a crowd if they are out of step (a study, cited second hand) [practice]. Never give two people on screen the same clip at the same moment.
- An idle needs 20 to 40 s, or three clips of 8 to 10 s picked at random without repeating. A weight shift from one leg to the other is the best filler.
- Starts, stops and turns are moves too. Generate "A person standing starts to walk" and "A person walking comes to a stop". A walk faded in over an idle is the most common sign of a cheap game.
