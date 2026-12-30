# relay-art: how near is the first rough version? (30 Dec 2026, art-c-review at 29d5bb59)

**Verdict.** Near: from own Python I made a bench vise, a potted fern and a fox with fur, eyes, bones and a clip, in one to three rounds and 42 to 130 seconds of machine time each, and the vise and the fox hold up near by. What is missing is trust more than power: the check hides faults it has found, far versions of a furred body are torn to pieces, and some remarks are false. All seven must haves are small or medium mends, unless Unreal 5.9 turns up more: I found no record of a whole model from `m.write()` opened there.

![vise, fern, fox](review-pictures/three-things.jpg)

| Area | State | Tried? |
|---|---|---|
| Own shapes: cut, join, thin, unwrap, bake, paint | works; own noise is slow | yes |
| Leaves and cards | works; shadows wrong in the quick picture | yes |
| Parts to one skin, own bones | works | yes |
| Person (ready body, own paint, hair, bones) | rough: no hand bones, no eyes of its own | yes |
| Fur | rough: good from 1 m, flaky near, 60 s for the fox | yes |
| Eyes | clear and mirroring in our pictures; socket and lids by hand | yes |
| Moves | own number arrays work; walks and poses by recipe only | arrays; rest read |
| Far versions | props and plants work, **furred bodies broken** | yes |
| Collision with openings | works: doorway, cup, ring, round hatch | yes |
| Pictures: quick 1 to 3 s, finished 6 to 23 s | works | yes |
| Telling faults | rough: some hidden, some false | yes |
| Refusing wrong input | works: most of 80 wrong calls name the mending | yes |
| Match with a photograph | works on a drawn one, camera within 1 degree | drawn only |
| Unreal 5.9 | unknown | no |

## Must have before the first version

1. **`m.check()` hides faults of everything with bones.** Small. A piece turned inside out is an ERROR without bones and silence with them, though the program found it. `check()` in `door/relay_art.py` leaves out one of its lists, `shape.findings`: read it too.
2. **Far versions of a furred body with bones fall apart.** Medium. Fur keeps its triangles and the skin pays: 16,000 became 1,745, then 757, full of holes, and nothing was said. See it with `m.write("SK_X.glb", far=[.5, .2])` ([picture](review-pictures/far-versions.jpg)). Without bones the sharing is fair; use that way. Face shapes are missing in far files too.
3. **Take `m.write()`'s files into Unreal 5.9.** Medium, large if much turns up. A prop, a plant, the fox with its clip, a face: size, axes, far versions, collision, sockets, loop. Nine of the 27 builders who answered have this in their first three.
4. **Say what is known or plain to see.** Small to medium. Silent in `m.check()`: pieces in the air (found, but filed under a "maybe" that Python never shows), an eye buried in its head, a bolt right through a panel, a cut-out that is empty everywhere, a cut that took nothing. My fox's eyes were buried at first; only the `look` tool said so.
5. **Stop the false words.** Medium. Met in one day: `foot` on a sound brick wall; `odd_one` on an animal lifting a paw; `tilted`, where one leaf tip hung below the pot; `light_painted` for a white chest; an ERROR `torn` on the tool's own fur, where I saw no gap; `metal_named` on painted iron. Mend or silence them, then count again on free models that were not used to set the limits.
6. **The quick picture gives leaf cards solid shadows.** Small. Dark slabs on every plant that the finished picture does not have ([picture](review-pictures/card-shadow.jpg)).
7. **A front door that opens.** Small. `m.look()` is `view`, not `look`: other options, no word of faults. The guide promises .npz for `view` and `check`; both answer "stream did not contain valid UTF-8". Asked for "my own mesh" it leads to eyes, not to the Python page. The page `edit` shows calls Python cannot make. The guide is full (59,998 of 60,000): pay with a generator page.

## Should improve soon

1. **Noise and spots by place, as arrays** (small to medium): 99 of the vise's 130 seconds were my own noise.
2. **An eye set into one's own head** (medium): open the skin round the ball, make lids. No page shows the Python call.
3. **Walk, pose, reach on own bones from Python** (medium).
4. **The 52 face shapes on own heads from Python** (medium); recipes have them.
5. **Fur** (large): 20 mm wants 140,000 triangles by the tool's own word; ear rims are still tufty; far fur needs fewer, wider strips.
6. **One road from a photo** (medium): the rough body's guesses never reach Python; lens and camera height of a single photo without a model are missing.
7. **See the collision and what costs triangles and memory** (small): built on art-c-cloud-75, not joined.
8. **Fingers and a person's bones** (small): refused for the tool's own standing body, with no way out named.
9. **Slips that get through** (small): fur 2 m long is made in 26 s with another warning; `smooth(-1)` shrinks a ball to nothing; a clip by bone name ends in `KeyError: 'move'`.
10. **Now beside before in one picture** (medium): at least nine builders wrote it by hand.

**Can wait:** Godot, web and phone files, four-sided meshes, feet that roll, .fbx roughness, tables over many models.
**Can be cut:** the guide's pages on ready things (weapons, armour, robots, rooms, crowds and so on), some 19,000 of 60,000 tokens; the code can stay frozen. `uv_waste` on the tool's own fur. `diff`, as `snap` does it. `eye`, `trace` and `brief` as tools of their own.
**Not checked:** Unreal, Godot, a graphics card, a real window, real photographs (no access here), gcc 15, Rust, days of use. Only I judged the pictures.
**Crashes and memory faults: none met** in 80 wrong calls and about 300 random ones, on the normal guarded build, not under the memory checkers. Not finished after 40 s: `m.rig()` on a mesh 20 km from the origin, `m.retopo(300)` 100 km away, `m.settled(on=[..], rough=True)` on 300 random triangles.

---

# The full list: every tool the way needs

From a wish or a photo to a file for Unreal. "Seen": I did it on today's program; "read": from code or reports; "said": a builder's word only. Numbers are builders. S, M, L: small, medium, large.

## 1. The start: a wish or a photo
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Camera from a photo and a model (`match`) | keep: 38 / 22 degrees, 50 mm came out 37.8 / 22.0, 51 | | | seen, drawn photo |
| Same on real photos | improve: 15 of 31 stay undecided, mostly cut-off things | M | HANDOVER-photos, 86, 61 | read |
| Lens and camera height from one photo, no model | add | M | brief, 86 | read |
| Rough body from pictures | improve: its guesses never reach Python (`told` is empty) | S | 61 | seen |
| Its cameras kept for `on_photo`, `drawn_to` | add | S | 61 | read |
| The thing's outline as an array | add | S | 61 | said |
| Grow part of a mesh to a shape on the photo | add; `drawn_to` bends outlines only | M | brief | read |
| Size known beforehand | keep: `check(size=)` works; name it on the first page | S | 79, 89 | seen |

## 2. Form
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Skin of an own field (`ra.surface`) | keep: 300,000 triangles in 11 s, most of it my own function | | | seen |
| Cut, join, blend, bevel, lathe, thread, text | keep; say that text `size` is the letter's height | S | 73 | seen |
| A cut that takes nothing | add a word | S | | seen |
| Many parts to one skin (`one_skin`) | keep; three parts at one spot leave a few sharp triangles | S | HANDOVER-onebody | seen, last part read |
| Faces and edges by name (`edit`) | improve: unusable from Python, or take its page out | M | 54 | seen |
| Thin walls (`thicken`) | keep: folds in tight bends, but `check` now says so | | 73 | seen |
| Aged stone (`weather`) | improve: a 20 cm ball comes back with 1.9 million triangles in 7 s | S | | seen |
| Places along a line or on a skin | add one helper: turn matrices for a curve | S | 73, 74 | said |
| Heaps, broken walls | keep | | 88 | seen, calls only |
| Cloth that falls | keep: 1 s for 3,000 triangles; end the ask on nonsense | S | | seen |

## 3. Light mesh, picture places, bake
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| `fewer`, `unwrap` | keep | | | seen |
| Many small equal pieces | keep: 2,000 leaves got as many pixels as the trunk; the old fault is gone | | 74, 75 | seen |
| `retopo` | improve: 19 s for the vise; say "bends or is a scan: this, else fewer" | S | 55 | seen, advice said |
| `bake` with own numbers | keep, the best part of the bench | | 80 | seen |
| Heavy against baked, in degrees by part | add | M | 84 | said |
| Equal parts share one painted place | can wait (`alike=`, built on 73) | M | 73 | read |

## 4. Paint
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Noise, cells, grain by place as arrays | add | S to M | 62, 80 | seen |
| Relief from heights (`dented`) | keep | | | seen |
| Program's own paint on own mesh (`painted`) | improve: cannot know hands or neighbouring parts | M | 58 | read |
| Colour table: pale blue-green | add one line, pay with another | S | brief | read |
| One mask shown alone on the shape | add | S | 58 | said |
| The 42 stuffs in numbers | keep, asked for only | | 85 (would cut most) | read |
| Weave and stitches at true size (`fine`) | keep | | | seen, call only |

## 5. Fur, hair, leaves
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Fur by numbers at each point | improve: 20 mm flaky at 40,000 and still at 60,000 | L | brief, HANDOVER-uefur | seen |
| Ear rims | improve: still tufty | M | brief | seen |
| Time | improve: 58 to 61 s for 600,000 hairs here; 100,000 take 1 s | M | | seen |
| Far fur, combed anew with fewer strips | add | M | 59 | seen that it is missing |
| "Skin shows through", as a share | add | M | 59 | said |
| Hair given the wrong way or 100 times too long | add a word | S | | seen |
| Two roads to fur (`coat`, `comb`) | cut one from the guide, later one from the code | L | 59 | read |
| Leaf cards with holes | keep | | | seen |
| Warning: the cut-out is wholly empty, or `cut=` without holes | add | S | brief | seen |

## 6. Eyes, face, person
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Clear eye | keep; say `ra.asset.eye(..)` and `hung()` on its page; its stuff is called "M_Door_Eye" in the maker's file | S | 77 | seen |
| Socket and lids round it | add | M | 77 | seen |
| "This part cannot be seen" | add to `check` | M | 74 | seen |
| 52 face shapes on own head | improve: from Python too | M | 83, 57 | read |
| Ready body as clay | keep: 10 s, a real face | | | seen |
| Clothes on own body from Python | improve: `cloth` falls, but wearing is a recipe's word | M | 77 | read |

## 7. Bones and moves
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| Own bones, soft weights (`Bones`, `hold`) | keep | | 56 | seen |
| Found bones (`rig`) | improve: a person gets two bones an arm, no hand | M | 56, 81 | seen |
| "This region goes with that bone" | add | M | 56 | said |
| Each joint bent, what tears | keep; joint names on the pictures | S | 56 | seen, names said |
| Walk, pose, reach, spring from Python | add | M | 57 | read |
| Feet that slide, jumps in the loop | keep, but show it in Python's `check` when a clip is there | S | 57, 82 | read |
| Film from a mesh in hand | improve: a mesh forgets its clips when read back | S | 57 | seen |

## 8. Look
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| `view` | improve: shadows of cards; writes over its last picture; `near=[x, y, z, wide]` works in `look` only | S | 75 | seen |
| `look` | improve: give it a call on the mesh, its words are the best there are | S | 62, 77 | seen |
| `render` | keep | | | seen |
| Two versions side by side | add | M | 54, 59, 61, 79, 81, 83, 84, 85, 87 | said |
| Each finding with a small picture | improve: `view overlay="faults"` exists, nobody finds it | S | 77 to 79, 82 | read |
| Own picture name used in two recipes | improve: the second still writes over the first; default names no longer do | S | 70, 60 | seen |

## 9. What is wrong
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| All lists reach Python | improve | S | | seen |
| Pieces in the air | improve: finds 5 among 3,005 stones in 0.2 s, but only as "maybe" | S | brief | seen |
| Part through part | improve: found when asked (`more=["into"]`), silent else; hard to stay quiet on rivets | M | 73, 75, 54 | seen |
| Six false remarks | improve | M | nearly all | seen |
| `"ok": true` beside `"failed": 1` | improve | S | 76, 89 | seen |
| Table one leg 5 mm short, inside out, wrong size, bad bake, holes | keep: all told rightly | | | seen |
| Unseen files for every limit | add as a trial | M | 79, 81, 82, 84 to 86 | said |
| Advice in recipe words on own meshes | improve; I met no such advice, only "line 4" of a script I never wrote | S | 61, 89 | partly |

## 10. Out to Unreal
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| `write` with sockets, collision, far files | keep for props and plants | | | seen, not in Unreal |
| Far files of furred bodies, shapes in them | improve | M | 72, 59 | seen |
| Collision drawn over the model | add: built on 75 | S | 75 | seen missing |
| Triangles and memory by part | add: built on 75 | S | 75 | seen missing |
| What the file lacks (`ready`) | keep; a second set of UVs is asked for on the fern and can only be had by recipe | S | 87 | seen |
| Fur and eyes in Unreal | need Relay's own importer to look right; say so where `write` is explained | S | HANDOVER-ueeyes, -uefur | read |
| Written files opened by other programs | add `m.write()` files to 72's bench (Blender, validator) | M | 72 | read |

## 11. The guide and the program
| Tool | What to do | Size | Who | Seen? |
|---|---|---|---|---|
| First page and Python page (some 1,800 tokens) | keep: they led me to nearly all I needed | | 80 | seen |
| Words asked for: "my own mesh", "eyelids" | improve | S | 76 | seen |
| .npz straight into `view` and `check` | improve, or take the promise out | S | 86, 89 | seen |
| Ten fresh makers with Python, one from a photo | add as a trial, after the must haves | M | 75, 76 | said |
| Asks that never end | improve: a limit, and stop when the asker has gone | M | | seen |
| Two builds, one running program answers for both | improve | S | 80, 83, 85 | said |
| `sh art/build.sh` as the brief has it | wrong word: it wants `bash` on Ubuntu | S | | seen |

## The six branches that are not joined
| Branch | Wanted for a first version? |
|---|---|
| 51, 52 ready starting shapes | no, as own code writes the shapes |
| 71 Godot | no; only its mend for two-coloured stone drawn too dark by `render` (read, not tried) |
| 73 thirty objects | in part: its mends of false remarks and early words, not its new calls. Its quick rays are not needed in Python: 20,000 took 0.1 s |
| 74 thirty creatures and plants | hardly: its paint for small pieces works here already; look whether its 39 false "loose ends" still come |
| 75 twenty strangers | yes: collision over the model and the cost by part. Its round hatch already stays open |

## Told earlier, and today
Crowds can be exported again (two people, 168 s, seen). Toon heads are right when painted (seen); unpainted eyes are still white. Pictures of one name still write over each other where the maker names them (seen).

## What the builders agree on
Unreal first; fewer false words; one clear front door for own code; pictures side by side. They also warn that their own numbers are kind: most limits were set on the same models they were counted on. I read 54 to 59, 61 to 63 and 71 to 75 in full, 76 to 87 and 89 in a shortened form, 88, 90 to 94 and 60 to 70 by their reports; of the older reports only what they say is left. Those are nearly all about the ready shapes, which stay frozen, and gave no new line here.
