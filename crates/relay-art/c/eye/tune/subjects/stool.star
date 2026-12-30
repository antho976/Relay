UNIT, SIZE = .05, 1024
MATS = {"Oak": ["oak", "#9a6f45", "#6b4a2c", "#c79a68"], "Iron": ["iron", "#5a5a5c", "#3a3a3c", "#a8a8aa"]}
HAS = ["blotch", "wear", "dark", "even", "grain", "corners", "enters"]
def make(a, fault):
    bev, seg = (0, 48) if fault == "sharp" else (.004, 9) if fault == "corners" else (.004, 48)
    seat = solid.cyl(.17, .04, at=(0, 0, .45), seg=seg)
    a.add(seat if not bev else seat.bevel(bev), "Oak")
    legs = solid.tube([(.10, 0, .44), (.17, 0, 0)], .017, seg=8 if fault == "corners" else 24)
    if fault == "enters":
        body = solid.ball(.11, at=(0, 0, .46), seg=48)
        a.add(body, "Oak")
        a.add(solid.tube(path.spline([(0, 0, .5), (0, 0, .6), (.02, 0, .66), (.05, 0, .7)], 24), .03, seg=24), "Oak")
    a.add(legs.around(3), "Oak")
    a.add(solid.tube([(.145, 0, .15), (.145 * cos(radians(120)), .145 * sin(radians(120)), .15)], .009, seg=16).around(3), "Iron")
    for k in range(3):
        a.add(solid.cyl(.024, .008, at=(.112, 0, .425), seg=32).bevel(.002).around(3), "Iron")
