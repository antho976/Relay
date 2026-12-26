//! What `art_spec("rooms")` says.

pub const SPEC: &str = r#"Furniture and rooms, each piece one call: joined board by board, painted, with wear where hands and feet go.
A piece: room.<thing>(style, kind, ...)   style: medieval modern worn scifi
  room.chair     chair armchair stool bench office            room.sofa     n= seats
  room.table     dining round side coffee counter             room.desk     writing work (pedestals of drawers)
  room.shelf     bookcase wall rack; fill=0..1 books, jars    room.cupboard wardrobe cabinet drawers locker chest
  room.bed       double single bunk pallet; its head at +y, a blanket that fell on it (fill=0: none)
  room.lamp      table floor ceiling wall candle lantern      room.rug      woven plain round hide
  room.kitchen(style, units=[..])   a run of units .6 m wide with one worktop: base drawers sink stove tall fridge wall hood gap
    (medieval: a stove is a hearth, two side by side a wide one; a fridge is a larder, a hood a cupboard on the wall)
  room.things    banner curtain supper papers glassware bottles barrel bucket plant picture chains tank monitor straw casks (n=1|3)
                 menu slippers bedside view: what stands about; a view is a sheet to stand 5 m outside a window (garden, street, night, stars)
All take: size=(width, depth, height) m, n= seats, drawers, shelves, candles   open=0..1 doors and drawers   age=0..1 wear and dirt
  seed= the next one like it   color= its wood, paint or shell   cloth= its cloth   glow= what shines   detail="high"|"mid"|"low" triangles
Fronts look to -Y; the origin is on the floor in the middle. Wall lamps, wall shelves, pictures and chains hang on a wall at y = 0; a ceiling lamp from z = 0.
room.build(name, piece, at=(x, y, z, yaw) or a list of them, size=2048)   finishes it: SM_<name> stands still, and each door, drawer, lid or
  seat that moves is SM_<name>_<Door1>, its origin on its hinge or its middle, put with kind="Moves", axis= and turns= degrees or slides= metres.
  Painted, sparser versions for far away, simple collision. at=None: made, not put. .put(at, yaw) puts it again, .names are its assets, .at(at, yaw)
  is a list for render(of=..). parts=False: all one asset. lods=False, hulls=8. By hand: a.add(piece); a.texture(piece.paint()); a.done().
  A wall with a door in it, and curtains, by hand: a.done("mesh"). One hull round them would shut the way through; room.build() sees to that itself.
Rooms are of pieces that snap to a grid; inside measures are whole metres, walls stand outside them:
  room.wall(style, kind="solid"|"door"|"window", length=2, height=3, of=)   from x=0 along +X, its face at y=0 looking to -Y
    of= timber stone plaster panelled brick (plaster fallen off it) tile panel (scifi)   hole= which door or window it is cut for
  room.door(style, kind)   plank bars flush glazed slide      room.window(style, kind)   leaded barred casement sash slit
    put where their wall is, same yaw; the leaf, sash or casement is a part of its own
  room.floor(style, size=(2, 2), of=)   planks flagstone tile concrete deck     room.ceiling(style, size, of=)   beams stone plaster tile deck, at z=height
  room.corner(style, of=)   fills the corner outside. Yaw 0 is the north wall, -90 east (put at its north end), 180 south, 90 west.
room.whole(kind, size=(8, 6), seed=1)   "tavern" "bedroom" "cell" "laboratory" "office": all of it, furnished, lit, in the level, and three or four
  renders: <Kind>, its other half and two closer. name= another name, pictures=1024 smaller textures, detail=.
```
room.build("Table", room.table("medieval", "dining"), at=(0, 0, 0))
room.build("Chair", room.chair("medieval", seed=2), at=[(-.5, -.75, 0, 180), (.5, -.75, 0, 175), (0, .75, 0, 0)])
room.build("Wardrobe", room.cupboard("worn", "wardrobe", open=.3), at=(2.2, .6, 0))
render("Corner", light="soft", camera={"turn": 30, "tilt": 12})
room.whole("tavern")
```"#;
