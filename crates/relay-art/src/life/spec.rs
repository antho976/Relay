//! `art_spec("life")`.

pub const SPEC: &str = r##"Birds, a fish, a spider and a bare skeleton, each from one line like f.beast("wolf"): boned, skinned and ready to paint and move.
f = Figure("SK_Crow")
f.beast("bird")                     # each word below may be left out
f.texture(tex.body(f, coat="crow"))
f.done()
f.clip("Flap", loop=True).fly("flap")

f.beast("bird" | "eagle" | "gull" | "robin" | "parrot", height=, bulk=1, neck=1, head=1, beak=1, hook=, wings=1, tail=1, legs=1, tris=22000, seed=1)
  Each its own body, size and coat: "bird" is a crow. The words are shares of its own usual; hook=1 is a parrot's, 0 a robin's.
  Made with its wings spread; every clip on its feet shuts them. coat= crow eagle gull robin parrot paints one as another.
  .fly("flap" | "glide" | "hover") loop=True   .fly("take_off" | "land") once   .walk(.25)   .turn(90)   .idle()   .strike("bite")
f.beast("fish", length=.5, bulk=1, head=1, fins=1, tail=1, feelers=1, tris=14000, seed=1)       coat= carp koi trout reef deep
  .swim("cruise" | "dart" | "hover") loop=True; speed= m/s. Its mouth and gills breathe. feelers=0: none at its mouth, as a trout or a reef fish.
f.beast("spider", height=.6, legs=8 | 6, bulk=1, spread=1, thick=1, fangs=1, hair=1, tris=32000, seed=1)   coat= brown black tarantula widow pale
  height: to the top of its back; a house spider is .01. .walk(.5) with turn=, way=, path=, start=, stop=, stand=, lift=, bob=, crouch=   .turn(90)   .idle()
  Each foot is put on one place and stays there while the body goes over it. No legs={} to give.
f.beast("skeleton", height=1.75, legs=1, arms=1, shoulders=1, hips=1, thick=1, tris=50000, seed=1)   coat= old clean mossy burnt
  On a person's bones: all of art_spec("acting") and art_spec("moving") moves it, and what is made for a human() of that height hangs on it.
coat may also be a colour, "#8a5a30": the rest is made from it. eyes=, rough=, seed= too. Fewer triangles: tris=, or done(lods=[.4, .15]).
Bodies of your own: wing_01_l, wing_02_l and _r on any body fly("flap"), legs or none; three legs or more that reach the floor walk() unnamed.
"##;
