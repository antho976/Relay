//! One of many rows of different heights in a column that scrolls, built only where it shows.
//! A row out of view is a box as high as it was when last drawn, or as high as it is guessed to
//! be until it has been: laying out and painting a note's hundred lines at each key typed in one
//! of them was most of what the key cost. Rows not measured yet are, a few to a frame, so what
//! the scrollbar says of the column is right a moment after it opens.
use gpui::{AnyElement, App, AvailableSpace, Bounds, Element, ElementId, EntityId, GlobalElementId, InspectorElementId, LayoutId, Pixels, Style, Window, px, relative, size};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::rc::Rc;

/// Rows measured out of view at each frame until all are.
const AT_ONCE: usize = 6;

/// A row as last drawn, or only measured: how high, what it held, in how wide a window, and
/// whether it was in view.
#[derive(Clone, Copy)]
struct Known {
    high: Pixels,
    held: u64,
    room: Pixels,
    seen: bool,
}

/// What is known of each row of a column, by its entity.
#[derive(Clone, Default)]
pub struct Heights {
    of: Rc<RefCell<HashMap<EntityId, Known>>>,
    /// Rows this frame may still measure out of view.
    left: Rc<Cell<usize>>,
}

impl Heights {
    /// A frame begins: it may measure a few rows more.
    pub fn frame(&self) {
        self.left.set(AT_ONCE);
    }

    /// Nothing of the column was drawn yet.
    pub fn fresh(&self) -> bool {
        self.of.borrow().is_empty()
    }

    /// Forgets every row: another column is shown.
    pub fn clear(&self) {
        self.of.borrow_mut().clear();
    }
}

/// How a row stands before it is laid out.
pub struct Stands {
    /// How high it is guessed to be until it was measured.
    pub guess: Pixels,
    /// What it holds that its height comes from, beside its words: another number, and it is
    /// measured again.
    pub held: u64,
    /// Drawn wherever it is: the one the keys go to, which hears them only while it is drawn, and
    /// the first ones of a column just opened, which are in view.
    pub always: bool,
}

type Build = Box<dyn FnOnce(&mut Window, &mut App) -> AnyElement>;

/// A row, built by `build` when it is in view or near it.
pub struct Lazy {
    of: EntityId,
    heights: Heights,
    stands: Stands,
    build: Option<Build>,
}

pub fn lazy(of: EntityId, heights: &Heights, stands: Stands, build: impl FnOnce(&mut Window, &mut App) -> AnyElement + 'static) -> Lazy {
    Lazy { of, heights: heights.clone(), stands, build: Some(Box::new(build)) }
}

impl Element for Lazy {
    /// The row, when its height is taken in the same layout as the column's.
    type RequestLayoutState = Option<AnyElement>;
    /// The row, when it is drawn.
    type PrepaintState = Option<AnyElement>;

    fn id(&self) -> Option<ElementId> {
        None
    }

    fn source_location(&self) -> Option<&'static std::panic::Location<'static>> {
        None
    }

    fn request_layout(&mut self, _: Option<&GlobalElementId>, _: Option<&InspectorElementId>, window: &mut Window, cx: &mut App) -> (LayoutId, Option<AnyElement>) {
        let known = self.heights.of.borrow().get(&self.of).copied();
        // What can have changed its height since it was drawn: it takes its place with the height
        // it has now, not a frame later.
        let moved = known.is_some_and(|known| known.held != self.stands.held || (known.seen && known.room != window.viewport_size().width));
        if (self.stands.always || moved) && let Some(build) = self.build.take() {
            let mut row = build(window, cx);
            return (row.request_layout(window, cx), Some(row));
        }
        let high = known.map_or(self.stands.guess, |known| known.high);
        let style = Style { size: size(relative(1.).into(), high.into()), flex_shrink: 0., ..Default::default() };
        (window.request_layout(style, None, cx), None)
    }

    fn prepaint(&mut self, _: Option<&GlobalElementId>, _: Option<&InspectorElementId>, bounds: Bounds<Pixels>, laid: &mut Option<AnyElement>, window: &mut Window, cx: &mut App) -> Option<AnyElement> {
        let view = window.content_mask().bounds;
        let near = view.size.height / 2.;
        let seen = bounds.bottom() >= view.top() - near && bounds.top() <= view.bottom() + near;
        let known = Known { high: bounds.size.height, held: self.stands.held, room: window.viewport_size().width, seen };
        if let Some(mut row) = laid.take() {
            self.heights.of.borrow_mut().insert(self.of, known);
            row.prepaint(window, cx);
            return Some(row);
        }
        let before = self.heights.of.borrow().get(&self.of).copied();
        if !seen {
            if let Some(before) = before {
                self.heights.of.borrow_mut().insert(self.of, Known { seen, ..before });
                return None;
            }
            if self.heights.left.get() == 0 {
                window.request_animation_frame();
                return None;
            }
            self.heights.left.set(self.heights.left.get() - 1);
        }
        let mut row = (self.build.take()?)(window, cx);
        let high = row.layout_as_root(size(AvailableSpace::Definite(bounds.size.width), AvailableSpace::MinContent), window, cx).height;
        self.heights.of.borrow_mut().insert(self.of, Known { high, ..known });
        // What is under it is moved in the next frame.
        if (high - bounds.size.height).abs() >= px(0.5) {
            window.request_animation_frame();
        }
        if !seen {
            return None;
        }
        row.prepaint_at(bounds.origin, window, cx);
        Some(row)
    }

    fn paint(&mut self, _: Option<&GlobalElementId>, _: Option<&InspectorElementId>, _: Bounds<Pixels>, _: &mut Option<AnyElement>, row: &mut Option<AnyElement>, window: &mut Window, cx: &mut App) {
        if let Some(row) = row {
            row.paint(window, cx);
        }
    }
}
