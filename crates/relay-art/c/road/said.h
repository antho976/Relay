#define LAND_(size, high, seed, res, streams, roads) "Land { size: " size ", high: " high ", kind: \"hills\", seed: " seed ", res: " res ", erode: 0.0, plan: None, pads: [], marks: Marks { streams: [" streams "], pools: [], paths: [], lake: None, roads: [" roads "] }, tris: 4000 }"
#define ROAD_(kind, at, width, walk, plots, high, bridge, find, style, seed) "Road { kind: \"" kind "\", at: [" at "], width: " width ", long: 0.0, walk: " walk ", plots: " plots ", high: " high ", bridge: \"" bridge "\", find: " find ", turn: 0.0, style: \"" style "\", seed: " seed " }"
#define BROOK_(at, width) "Stream { at: [" at "], width: " width ", depth: 0.6, falls: Some(0), stones: 0.0 }"
// Every kind and every bridge: a road with a gravel one that ends on it, a track, a path over rails, rails that branch, a wall, a fence through a stream.
LAND_("160.0", "8.0", "3", "185", BROOK_("[-80.0, 20.0], [-20.0, 8.0], [20.0, 16.0], [80.0, -4.0]", "5.0"),
    ROAD_("asphalt", "[-74.0, -40.0], [-20.0, -34.0], [12.0, -6.0], [26.0, 40.0], [12.0, 74.0]", "6.5", "0.0", "0.0", "0.0", "beam", "false", "", "1") ", "
    ROAD_("gravel", "[74.0, -46.0], [40.0, -26.0], [12.0, -6.0]", "4.0", "0.0", "0.0", "0.0", "wood", "false", "", "2") ", "
    ROAD_("track", "[-40.0, -36.0], [-46.0, 14.0], [-40.0, 66.0]", "2.6", "0.0", "0.0", "0.0", "wood", "false", "", "3") ", "
    ROAD_("rail", "[-78.0, -66.0], [78.0, -66.0]", "3.4", "0.0", "0.0", "0.0", "truss", "false", "", "4") ", "
    ROAD_("rail", "[-30.0, -65.0], [66.0, -40.0], [70.0, 60.0]", "3.4", "0.0", "0.0", "0.0", "truss", "false", "", "5") ", "
    ROAD_("path", "[-20.0, -34.0], [-14.0, -60.0], [-10.0, -76.0]", "1.4", "0.0", "0.0", "0.0", "none", "false", "", "6") ", "
    ROAD_("cobble", "[60.0, 72.0], [54.0, -50.0]", "5.0", "1.3", "8.0", "0.0", "stone", "false", "", "7") ", "
    ROAD_("gravel", "[-66.0, 72.0], [-66.0, -58.0]", "5.0", "0.0", "0.0", "0.0", "truss", "false", "", "8") ", "
    ROAD_("wall", "[34.0, -30.0], [32.0, -58.0]", "0.5", "0.0", "0.0", "1.2", "none", "false", "", "9") ", "
    ROAD_("fence", "[-14.0, -24.0], [6.0, 0.0], [6.0, 50.0]", "0.12", "0.0", "0.0", "1.15", "none", "false", "", "10")),
// One that finds its way, a wall that holds a river's bank, a street with a lane into it, a ring of a road and one of rails.
LAND_("160.0", "7.0", "11", "129", BROOK_("[-80.0, 0.0], [-24.0, 6.0], [24.0, -5.0], [80.0, 3.0]", "9.0"),
    ROAD_("bank", "[-48.0, 13.0], [-16.0, 14.0], [16.0, 6.0], [48.0, 9.0]", "0.7", "0.0", "0.0", "2.5", "none", "false", "", "1") ", "
    ROAD_("gravel", "[-70.0, -30.0], [70.0, 66.0]", "4.0", "0.0", "0.0", "0.0", "stone", "true", "", "2") ", "
    ROAD_("street", "[-72.0, -64.0], [0.0, -48.0], [72.0, -64.0]", "8.0", "2.0", "10.0", "0.0", "beam", "false", "", "3") ", "
    ROAD_("lane", "[0.0, -48.0], [4.0, -76.0]", "2.8", "0.0", "6.0", "0.0", "stone", "false", "", "4") ", "
    ROAD_("cobble", "[-60.0, 40.0], [-40.0, 30.0], [-28.0, 50.0], [-46.0, 66.0], [-60.0, 40.0]", "4.0", "0.0", "0.0", "0.0", "stone", "false", "", "5") ", "
    ROAD_("rail", "[20.0, -36.0], [60.0, -40.0], [66.0, -22.0], [30.0, -18.0], [20.0, -36.0]", "3.4", "0.0", "0.0", "0.0", "truss", "false", "", "6")),
// The towns, one by each plan, and a road that comes in.
LAND_("240.0", "8.0", "5", "193", BROOK_("[-116.0, -90.0], [-88.0, -20.0], [-104.0, 50.0], [-92.0, 116.0]", "6.0"),
    ROAD_("town", "[0.0, 0.0]", "150.0", "0.0", "12.0", "0.0", "none", "false", "old", "2") ", " ROAD_("asphalt", "[-116.0, -50.0], [-70.0, -20.0], [0.0, 0.0]", "6.5", "0.0", "0.0", "0.0", "stone", "false", "", "3")),
LAND_("240.0", "7.0", "8", "193", "", ROAD_("town", "[0.0, 0.0]", "160.0", "0.0", "12.0", "0.0", "none", "false", "grid", "3") ", " ROAD_("gravel", "[20.0, 116.0], [0.0, 0.0]", "4.0", "0.0", "0.0", "0.0", "wood", "false", "", "3")),
LAND_("240.0", "7.0", "8", "193", "", ROAD_("town", "[0.0, 0.0]", "150.0", "0.0", "12.0", "0.0", "none", "false", "village", "4")),
// A square alone, straight, round and old, with streets from three sides.
LAND_("120.0", "4.0", "2", "129", "", ROAD_("square", "[0.0, 0.0]", "26.0", "0.0", "12.0", "0.0", "none", "false", "round", "1") ", "
    ROAD_("street", "[-56.0, 4.0], [0.0, 0.0]", "7.0", "2.0", "12.0", "0.0", "beam", "false", "", "2") ", " ROAD_("cobble", "[0.0, 0.0], [50.0, 20.0]", "5.0", "1.3", "9.0", "0.0", "stone", "false", "", "3") ", " ROAD_("lane", "[0.0, 0.0], [6.0, -56.0]", "2.8", "0.0", "6.0", "0.0", "stone", "false", "", "4")),
#undef LAND_
#undef ROAD_
#undef BROOK_
