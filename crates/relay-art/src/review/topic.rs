//! `art_spec("review")`.

pub const REVIEW: &str = r##"Judging work before it is called done. With a reference picture the loop is:
  art_brief (what it must be) -> build -> art_match (what is not like the picture) -> mend the first two or three -> art_match again
  (it says what got better or worse) -> art_review (all that a player would see wrong) -> art_brief met={..} -> art_export.
Without one: art_brief, build, art_review. After any later edit: art_snap says what else moved.

art_match(path, asset?, reference="refs/knight.png")     PNG, JPEG or WebP; a sketch or painting on any ground
  Finds the subject, the camera (turn, tilt, roll, lens, from, to: art_render's camera takes them) and answers
  score     {all, shape, colour, detail, light} of 100. The same thing beside itself on a painted ground scores about 90.
  shape     "2. plate_r: its right side is 2.3 cm too far in"; "the reference has something 40 x 42 cm, mostly gold, by head"
  colour    by place: "chest: the reference 38% gold, yours 9%"     detail  "chest: the reference has 3.4 times the fine detail"
  widths_cm down the figure   since: what got better or worse than the last match of another build (against=id picks one, false none)
  unsure    read it first: a wrong cut or camera makes every number wrong. The picture's blue-green line is the cut.
  Say more when it is unsure: box=[x0,y0,x1,y1], polygon=[[x,y],..] or mask="m.png" for the subject; turn=, tilt=, lens= for the view;
  landmarks={"head_top":[x,y], "chin":.., "shoulder_l":.., "sole_r":..}: places in the reference (its pixels, or shares of 0 to 1).
  In a painted scene give these first: the subject is grown from them, and they hold the camera when the pose differs. Five or six do
  (head_top chin shoulder_l shoulder_r pelvis, and the wrists). They give proportions too ("neck 15% too long"). A body has head_top chin neck shoulder elbow
  wrist pelvis hip knee ankle sole (_l is ITS left, on your right from the front); any bone or part name does too.
  clip=, time=: the pose. mine="renders/x.png" instead of asset: two finished pictures.
art_trace(path, figure?, reference="refs/knight.png", joints={"head": [x, y], "upperarm_l": .., "hand_r": .., "pelvis+0,0,.1": ..}, lines={"collar": [[x, y], [x, y, "!"], ..]})
  Copies a design off the picture: lines you draw on it come back as places on the body, to give as they are to f.line, f.cord, f.panel,
  f.wear(pulls=) and at=. "!" is a corner. clip= time= the pose the picture is in. joints: four or more, the camera is found from them (off_px: how well);
  camera=(from an answer) keeps it for the next. on=["Suit"]: only what lies on that. from="upperarm_l": `points` too, metres from
  that joint, to cut a solid's outline. Trace on the body with its suit and helmet, before what hangs over them. Look at the picture it gives.
  Then one detail at a time beside the reference: art_render(name=.., crop=[left, top, wide, high], zoom=3, beside="refs/knight.png").
art_review(path, asset?, platform?="mobile"|"switch"|"console"|"pc", accept?)
  Every check there is, and: back_faces z_fight shading texel_uneven one_shine flat_paint never_seen buried (a plate half under its robe) real_size pivot_off lod_outline
  through and comes_off (parts against each other over the clips) melts one_tone (at game size) mirrored platform. At most ten findings,
  worst first: part, what is seen, the fix, `also` where else. stops: it is not done with that. One sheet: all sides, close where it is
  worst (numbered as the findings), and as small as in the game. LOOK at the sheet: no check knows what you meant.
art_brief(path, asset, set={"reference": "refs/x.png", "must": ["halo ring behind the head", "gold trim on the robe"],
          "size": [w, d, h], "tris": 60000, "clips": ["Walk"], "score": {"all": 70, "shape": 80}})   kept in art.brief.json, in git
  met={"halo": {"part": "halo"}}     a proof that is there and can be seen: part, material, bone, clip, or region (of the match: colour 60, detail 50)
  drop={"gold trim": "the owner wants plain cloth, said on Monday"}    stays listed. art_brief(path): how it stands.
  art_export writes nothing while the brief is unmet, as with a failing check; accept=[{"check": "brief", "of": "SK_X", "why": ..}] is said in your report.
art_snap(path, meant=["SM_Door"])     keeps what the recipe makes and says what changed since the last time; not_meant marks what you
  did not name. against="HEAD" | a label | an id; keep=false only looks. art_diff(a="art/x.star", b="HEAD" | "snap") is the look alone.
Measuring parts and bodies, art_query(path, q); parts by name (as added), material, "line 12", or "body":
  {"parts": "SK_X"}   name, material, triangles, size, place of each       {"sizes": "SK_X"}   landmarks, limbs, girths, heads tall
  {"fit": ["plate_l", "body"]}   min, median, max mm between them, the share sunk in, where     (clip, time: in that pose)
  {"sweep": ["plate_l", "breast"], "clip": "Walk"}   the least room over a clip and when      {"sym": "SK_X"}   left against right
  {"see": "belt", "turn": 30, "tilt": 10}   whether and how much of it is seen from there, and what is before it
```
f = Figure("SK_Guard")
f.human(height=1.8, tris=8000)
plate = solid.ball((.085, .1, .075), seg=24).cut(solid.box((.4, .4, .2), at=(0, 0, -.115)))
f.add(plate, "Gold", at="upperarm_l+.02,0,.03", bone="upperarm_l", both=True)
halo = solid.cyl(.2, .012, rot=(90, 0, 0), seg=48).cut(solid.cyl(.17, .1, rot=(90, 0, 0), seg=48))
f.add(halo, "Gold", at="head+0,.13,.12", bone="head")
f.done()
```
then art_brief("art/guard.star", "SK_Guard", set={"must": ["halo behind the head", "a plate on each shoulder"]}); art_review;
art_brief("art/guard.star", met={"halo": {"part": "halo"}, "plate": {"part": "plate"}}); art_export."##;
