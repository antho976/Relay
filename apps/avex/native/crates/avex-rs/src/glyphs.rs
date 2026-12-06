//! Avex's drawn icons: SVG path data on a 24-unit grid, stroked [`crate::draw::ICON_STROKE`] units
//! wide with round ends (`draw::raster_icon`). The same mechanism as Relay Code's generated
//! `glyphs.rs` (16-unit grid there), written by hand here.

pub struct Shape {
    pub d: &'static str,
    pub fill: bool,
    pub stroke: bool,
}

pub struct Glyph {
    pub shapes: &'static [Shape],
}

/// The grid every glyph is drawn on.
pub const GRID: f32 = 24.0;

const fn line(d: &'static str) -> Shape {
    Shape {
        d,
        fill: false,
        stroke: true,
    }
}

/// Every glyph's name (tests draw each).
pub const NAMES: [&str; 50] = [
    "wrench",
    "settings",
    "camera",
    "image",
    "dumbbell",
    "pulse",
    "academy",
    "person",
    "moon",
    "sun",
    "back",
    "arrow-left",
    "arrow-right",
    "trend-up",
    "trend-down",
    "chevron-down",
    "chevron-up",
    "skip",
    "check",
    "close",
    "note-edit",
    "note",
    "swap",
    "search",
    "machine",
    "body",
    "video",
    "chevron-right",
    "chevron-left",
    "history",
    "arrow-up",
    "arrow-down",
    "bell",
    "calendar",
    "clock",
    "target",
    "minus-circle",
    "eye-off",
    "gauge",
    "timer",
    "flame",
    "flag",
    "heart",
    "alarm",
    "export",
    "import",
    "trash",
    "phone",
    "palette",
    "contrast",
];

pub fn get(name: &str) -> &'static Glyph {
    match name {
        "dumbbell" => &DUMBBELL,
        "wrench" => &WRENCH,
        "settings" => &SETTINGS,
        "camera" => &CAMERA,
        "image" => &IMAGE,
        "pulse" => &PULSE,
        "academy" => &ACADEMY,
        "person" => &PERSON,
        "moon" => &MOON,
        "sun" => &SUN,
        "back" => &BACK,
        "arrow-left" => &ARROW_LEFT,
        "arrow-right" => &ARROW_RIGHT,
        "trend-up" => &TREND_UP,
        "trend-down" => &TREND_DOWN,
        "chevron-down" => &CHEVRON_DOWN,
        "chevron-up" => &CHEVRON_UP,
        "chevron-right" => &CHEVRON_RIGHT,
        "chevron-left" => &CHEVRON_LEFT,
        "skip" => &SKIP,
        "check" => &CHECK,
        "close" => &CLOSE,
        "note-edit" => &NOTE_EDIT,
        "note" => &NOTE,
        "swap" => &SWAP,
        "search" => &SEARCH,
        "machine" => &MACHINE,
        "body" => &BODY,
        "video" => &VIDEO,
        "history" => &HISTORY,
        "arrow-up" => &ARROW_UP,
        "arrow-down" => &ARROW_DOWN,
        "bell" => &BELL,
        "calendar" => &CALENDAR,
        "clock" => &CLOCK,
        "target" => &TARGET,
        "minus-circle" => &MINUS_CIRCLE,
        "eye-off" => &EYE_OFF,
        "gauge" => &GAUGE,
        "timer" => &TIMER,
        "flame" => &FLAME,
        "flag" => &FLAG,
        "heart" => &HEART,
        "alarm" => &ALARM,
        "export" => &EXPORT,
        "import" => &IMPORT,
        "trash" => &TRASH,
        "phone" => &PHONE,
        "palette" => &PALETTE,
        "contrast" => &CONTRAST,
        _ => &BOX,
    }
}

/// A month's page with its rings: the week's days.
const CALENDAR: Glyph = Glyph {
    shapes: &[line("M4.5 6h15a1 1 0 0 1 1 1v11.5a1 1 0 0 1-1 1h-15a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1z"), line("M3.5 10.5h17M8 3.5V8M16 3.5V8")],
};
/// A clock: how long a workout runs.
const CLOCK: Glyph = Glyph {
    shapes: &[line("M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z"), line("M12 7.5V12l3.2 2")],
};
/// A ring round a ring: the goal.
const TARGET: Glyph = Glyph {
    shapes: &[line("M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z"), line("M12 8.5a3.5 3.5 0 1 0 0 7a3.5 3.5 0 1 0 0-7z")],
};
/// A ring with a bar: what is left out of the plan.
const MINUS_CIRCLE: Glyph = Glyph {
    shapes: &[line("M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z"), line("M8 12h8")],
};
/// An eye struck through: the lifts hidden from swaps.
const EYE_OFF: Glyph = Glyph {
    shapes: &[line("M9.9 5.7A9.6 9.6 0 0 1 12 5.5c6 0 9.5 6.5 9.5 6.5a17 17 0 0 1-2.6 3.4M6.3 7.3A16.500 16.500 0 0 0 2.5 12s3.500 6.500 9.500 6.500a9.300 9.300 0 0 0 4.700-1.300"), line("M9.9 9.9a3 3 0 0 0 4.200 4.200"), line("M4 4l16 16")],
};
/// A dial and its needle: how hard a set felt.
const GAUGE: Glyph = Glyph {
    shapes: &[line("M4.600 17.500a8.500 8.500 0 1 1 14.800 0"), line("M12 13.500l4-5")],
};
/// A stopwatch: the rest between sets.
const TIMER: Glyph = Glyph {
    shapes: &[line("M12 6a7.500 7.500 0 1 0 0 15a7.500 7.500 0 1 0 0-15z"), line("M12 9.500v4M9.500 3h5")],
};
/// A flame: the warm-up.
const FLAME: Glyph = Glyph {
    shapes: &[line("M12 3c.5 3.500 5.500 5.500 5.500 11a5.500 5.500 0 0 1-11 0c0-2 .800-3.300 1.800-4.300c.400 1.500 1 2.300 1.900 2.600c-.600-3.300.300-6.400 1.800-9.300z")],
};
/// A flag on its pole: the week's cardio goal.
const FLAG: Glyph = Glyph {
    shapes: &[line("M5.500 21V4.500h12l-2.500 4 2.500 4h-12")],
};
/// A heart: the heart rate.
const HEART: Glyph = Glyph {
    shapes: &[line("M12 20s-7.500-4.600-7.500-10.200a4.200 4.200 0 0 1 7.500-2.500a4.200 4.200 0 0 1 7.500 2.500C19.500 15.400 12 20 12 20z")],
};
/// A clock with its two bells: alarms on time.
const ALARM: Glyph = Glyph {
    shapes: &[line("M12 6a7 7 0 1 0 0 14a7 7 0 1 0 0-14z"), line("M12 9.500V13l2.500 1.500M5.500 3.500L2.500 6.500M18.500 3.500l3 3")],
};
/// An arrow up out of a tray: write a file out.
const EXPORT: Glyph = Glyph {
    shapes: &[line("M12 15V4M7.500 8.500L12 4l4.500 4.500"), line("M4.500 14.500v4a1 1 0 0 0 1 1h13a1 1 0 0 0 1-1v-4")],
};
/// An arrow down into a tray: bring a file in.
const IMPORT: Glyph = Glyph {
    shapes: &[line("M12 4v11M7.500 10.500L12 15l4.500-4.500"), line("M4.500 14.500v4a1 1 0 0 0 1 1h13a1 1 0 0 0 1-1v-4")],
};
/// A bin: delete.
const TRASH: Glyph = Glyph {
    shapes: &[line("M4.500 6.500h15M9.500 6.500v-2h5v2"), line("M6.500 6.500l1 13h9l1-13M10 10.500v5.500M14 10.500v5.500")],
};
/// A phone: what the phone itself allows.
const PHONE: Glyph = Glyph {
    shapes: &[line("M8 3h8a1.500 1.500 0 0 1 1.500 1.500v15a1.500 1.500 0 0 1-1.500 1.500H8a1.500 1.500 0 0 1-1.500-1.500v-15A1.500 1.500 0 0 1 8 3z"), line("M11 18h2")],
};
/// A painter's board: the look.
const PALETTE: Glyph = Glyph {
    shapes: &[line("M12 3.500a8.500 8.500 0 1 0 0 17c1.400 0 2-1 2-2c0-1.700 1-2.500 2.500-2.500h1.500a2.500 2.500 0 0 0 2.500-2.500c0-5.500-3.800-10-8.500-10z"), line("M8 10.500h.010M12 7.500h.010M16 10.500h.010")],
};
/// A disc half filled: one colour or none (Monochrome).
const CONTRAST: Glyph = Glyph {
    shapes: &[line("M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z"), Shape { d: "M12 3.5a8.5 8.5 0 0 0 0 17z", fill: true, stroke: false }],
};
/// A clock with the arrow going back round it: History (Cardio's top bar).
const HISTORY: Glyph = Glyph {
    shapes: &[line("M3.5 12a8.5 8.5 0 1 0 2.5-6M3.5 4v4h4"), line("M12 7.5V12l3 2")],
};
/// Up and down arrows (a distance against last week, a pace against a month).
const ARROW_UP: Glyph = Glyph {
    shapes: &[line("M12 20V4.5M5 11l7-7 7 7")],
};
const ARROW_DOWN: Glyph = Glyph {
    shapes: &[line("M12 4v15.5M5 13l7 7 7-7")],
};
/// A bell with its clapper: Train's way into the notifications feed.
const BELL: Glyph = Glyph {
    shapes: &[line("M6 9a6 6 0 0 1 12 0c0 6.5 2.5 8 2.5 8h-17s2.5-1.5 2.5-8"), line("M10.2 20.5a2 2 0 0 0 3.6 0")],
};
/// Two plates each side of a bar, level, as the tab bar draws it.
const DUMBBELL: Glyph = Glyph {
    shapes: &[line("M3 9.5v5M6.5 7v10M17.5 7v10M21 9.5v5M6.5 12h11")],
};
/// An activity line.
const PULSE: Glyph = Glyph {
    shapes: &[line("M2.5 12h4l2.5-6 4.5 12 2.5-6h5.5")],
};
/// A mortarboard: the board, its tassel and the cap under it.
const ACADEMY: Glyph = Glyph {
    shapes: &[
        line("M12 5L2.5 9.5 12 14l9.5-4.5z"),
        line("M21.5 9.5v5"),
        line("M6.5 11.8v3.7c0 1.6 2.5 3 5.5 3s5.5-1.4 5.5-3v-3.7"),
    ],
};
/// A head and shoulders.
const PERSON: Glyph = Glyph {
    shapes: &[
        line("M8 7.5a4 4 0 1 0 8 0a4 4 0 1 0 -8 0z"),
        line("M4.5 21v-1.5a4.5 4.5 0 0 1 4.5-4.5h6a4.5 4.5 0 0 1 4.5 4.5V21"),
    ],
};
/// A crescent: a rest day.
/// A sun: a day of a holiday the owner set, the rest moon's sibling (never a missed day).
const SUN: Glyph = Glyph {
    shapes: &[line("M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8zM12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4")],
};
const MOON: Glyph = Glyph {
    shapes: &[line("M20 14.5A8 8 0 1 1 9.5 4a6.5 6.5 0 0 0 10.5 10.5z")],
};
/// A chevron pointing right (Kotlin `OpenIcons.ChevronRight`: "All-time trend ›").
const CHEVRON_RIGHT: Glyph = Glyph {
    shapes: &[line("M9 6l6 6-6 6")],
};
/// [`CHEVRON_RIGHT`] mirrored: Consistency's earlier month.
const CHEVRON_LEFT: Glyph = Glyph {
    shapes: &[line("M15 6l-6 6 6 6")],
};
/// A chevron pointing left: Back.
const BACK: Glyph = Glyph {
    shapes: &[line("M15 5l-7 7 7 7")],
};
/// An arrow pointing left (the workout bar's Back, Kotlin `OpenIcons.ArrowLeft`).
const ARROW_LEFT: Glyph = Glyph {
    shapes: &[line("M20 12H4.5M11 5l-7 7 7 7")],
};
/// An arrow pointing right ("Start lifting").
const ARROW_RIGHT: Glyph = Glyph {
    shapes: &[line("M4 12h15.5M13 5l7 7-7 7")],
};
/// Trending up (Material `TrendingUp`): a set that beat last time's.
const TREND_UP: Glyph = Glyph {
    shapes: &[line("M2.5 17.5l6.5-6.5 4 4 8-8M15.5 7h5.5v5.5")],
};
/// Trending down.
const TREND_DOWN: Glyph = Glyph {
    shapes: &[line("M2.5 6.5l6.5 6.5 4-4 8 8M15.5 17h5.5v-5.5")],
};
/// A caret pointing down (Up next, closed).
const CHEVRON_DOWN: Glyph = Glyph {
    shapes: &[line("M6 9l6 6 6-6")],
};
/// A caret pointing up (Up next, open).
const CHEVRON_UP: Glyph = Glyph {
    shapes: &[line("M6 15l6-6 6 6")],
};
/// Skip (Kotlin `TrainIcons.Skip`): a play mark and a bar.
const SKIP: Glyph = Glyph {
    shapes: &[line("M6 6l9 6-9 6zM18 6v12")],
};
/// VIDEO (Kotlin `TrainIcons.Video`): a play triangle inside the frame it plays in.
const VIDEO: Glyph = Glyph {
    shapes: &[
        line("M5.4 5.2h13.2a2.6 2.6 0 0 1 2.6 2.6v8.4a2.6 2.6 0 0 1 -2.6 2.6H5.4a2.6 2.6 0 0 1 -2.6 -2.6V7.8a2.6 2.6 0 0 1 2.6 -2.6z"),
        Shape { d: "M10.2 9.1L15.6 12L10.2 14.9Z", fill: true, stroke: false },
    ],
};
/// A tick.
const CHECK: Glyph = Glyph {
    shapes: &[line("M5 12.5l4.5 4.5L19 7.5")],
};
/// A cross.
const CLOSE: Glyph = Glyph {
    shapes: &[line("M6 6l12 12M18 6L6 18")],
};
/// Lines and a pencil (Material `EditNote`): the session note in the workout bar.
const NOTE_EDIT: Glyph = Glyph {
    shapes: &[
        line("M3 6.5h13M3 10.5h13M3 14.5h7"),
        line("M13 20.5v-2.2l5.6-5.6a1.55 1.55 0 0 1 2.2 2.2l-5.6 5.6z"),
    ],
};
/// A page with lines (Kotlin `TrainIcons.Note`): the lift's NOTE key.
const NOTE: Glyph = Glyph {
    shapes: &[line("M6 3.5h12v17H6z"), line("M9 8h6M9 12h6M9 16h4")],
};
/// Two arrows passing (Kotlin `TrainIcons.Swap`).
const SWAP: Glyph = Glyph {
    shapes: &[line("M4 9h15M15 5l4 4-4 4"), line("M20 15H5M9 11l-4 4 4 4")],
};
/// A lens: the add-exercise sheet's search.
const SEARCH: Glyph = Glyph {
    shapes: &[
        line("M4.5 10.5a6 6 0 1 0 12 0a6 6 0 1 0 -12 0z"),
        line("M15 15l5 5"),
    ],
};
/// A weight stack (Kotlin `ExerciseIcons` machine): the swap rows' badge for a plate lift.
const MACHINE: Glyph = Glyph {
    shapes: &[
        line("M8 4.5h8v15H8z"),
        line("M8 9h8M8 12.5h8M8 16h8M12 2.5v2"),
    ],
};
/// A stick figure (Kotlin `ExerciseIcons` bodyweight).
const BODY: Glyph = Glyph {
    shapes: &[
        line("M10.5 4.5a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0z"),
        line("M12 7v7M7.5 10h9M12 14l-3.5 6M12 14l3.5 6"),
    ],
};
/// What an unknown name draws: a box, plainly wrong.
const BOX: Glyph = Glyph {
    shapes: &[line("M5 5h14v14H5z")],
};

/// A spanner (Lucide's wrench): the Gear page.
const WRENCH: Glyph = Glyph {
    shapes: &[line(
        "M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z",
    )],
};
/// A cog: Settings. A ring and eight teeth.
const SETTINGS: Glyph = Glyph {
    shapes: &[
        line("M9 12a3 3 0 1 0 6 0a3 3 0 1 0 -6 0z"),
        line("M5.5 12a6.5 6.5 0 1 0 13 0a6.5 6.5 0 1 0 -13 0z"),
        line("M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"),
    ],
};
/// A camera: Take photo.
const CAMERA: Glyph = Glyph {
    shapes: &[
        line("M3 8.5a2 2 0 0 1 2-2h2.5l1.5-2.5h6l1.5 2.5H19a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"),
        line("M8.5 13a3.5 3.5 0 1 0 7 0a3.5 3.5 0 1 0 -7 0z"),
    ],
};
/// A framed picture: Import.
const IMAGE: Glyph = Glyph {
    shapes: &[
        line("M3 5h18v14H3z"),
        line("M3 16l5-5 4 4 3-3 6 6"),
        line("M15 8.5a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0z"),
    ],
};
