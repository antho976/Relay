//! What the panel beside a chat offers, and how: the tabs the person keeps in its strip, and the
//! pages they made of two or more tabs shown together, side by side or one over the other, each
//! with its share of the room as dragged. A tab alone is a page of one and needs nothing stored.
//! The window keeps them under `v5.panel` in the engine's settings; all of it is decided here,
//! tested without a window.
use serde_json::{Value, json};

/// A kind of tab. Another kind is one more variant and its row in `TABS`; the panel makes its view
/// (`Panel::make`), draws it (`Panel::view`) and says which chats have it (`Panel::has`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Tab {
    Design,
    Viewport,
    Changes,
    Agents,
    Files,
    Terminal,
    Phone,
}

/// Each tab, in the strip's order: its name, its icon and what it is stored as.
pub const TABS: &[(Tab, &str, &str, &str)] = &[
    (Tab::Design, "Design", "pen-tool", "design"),
    (Tab::Viewport, "Viewport", "file-asset", "viewport"),
    (Tab::Changes, "Changes", "git-branch", "changes"),
    (Tab::Agents, "Agents", "users", "agents"),
    (Tab::Files, "Files", "folder", "files"),
    (Tab::Terminal, "Terminal", "terminal", "terminal"),
    (Tab::Phone, "Phone", "smartphone", "phone"),
];

impl Tab {
    fn row(self) -> &'static (Tab, &'static str, &'static str, &'static str) {
        TABS.iter().find(|row| row.0 == self).expect("every tab has its row")
    }

    pub fn name(self) -> &'static str {
        self.row().1
    }

    pub fn glyph(self) -> &'static str {
        self.row().2
    }

    /// Its place in the strip, and its key's id.
    pub fn nth(self) -> usize {
        TABS.iter().position(|row| row.0 == self).unwrap_or_default()
    }

    fn stored(self) -> &'static str {
        self.row().3
    }

    /// A stored name read back; one this window does not know (a kind a later one added) is none.
    fn named(name: &str) -> Option<Tab> {
        TABS.iter().find(|row| row.3 == name).map(|row| row.0)
    }
}

/// What the strip shows: a tab alone, or a page the person made (by its id).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Key {
    Tab(Tab),
    Page(u64),
}

/// Two or more tabs shown together.
#[derive(Clone, Debug, PartialEq)]
pub struct Page {
    pub id: u64,
    /// The person's name for it; none until they give one, and it is named by its tabs.
    pub name: Option<String>,
    /// Its tabs, each once, in the order they were put on it: left to right, or top to bottom.
    pub tabs: Vec<Tab>,
    /// Each tab's share of the room, as dragged; they add up to 1.
    pub sizes: Vec<f32>,
    /// One over the other, rather than side by side.
    pub stacked: bool,
}

impl Page {
    /// What it is called: its name, else its tabs', "Terminal + Design".
    pub fn label(&self) -> String {
        self.name.clone().unwrap_or_else(|| self.tabs.iter().map(|tab| tab.name()).collect::<Vec<_>>().join(" + "))
    }

    /// The shares of the room of those of its tabs that are drawn (`present`, in the page's
    /// order): a tab the chat has not, or one in a window of its own, gives its share to the rest.
    pub fn shares(&self, present: &[Tab]) -> Vec<f32> {
        let sizes: Vec<f32> = present.iter().map(|tab| self.size(*tab)).collect();
        let sum: f32 = sizes.iter().sum();
        sizes.iter().map(|size| size / sum).collect()
    }

    fn size(&self, tab: Tab) -> f32 {
        self.tabs.iter().position(|on| *on == tab).map_or(0., |at| self.sizes[at])
    }
}

/// The person's choices for the panel, as stored under `v5.panel`.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Layout {
    /// The tabs left out of the strip. A page may still hold them.
    pub hidden: Vec<Tab>,
    /// The pages the person made, in the order they were made: after the tabs in the strip.
    pub pages: Vec<Page>,
}

/// The least share of a page's room a tab is given, in pixels.
pub const LEAST: f32 = 140.;

/// Equal shares for `count` tabs.
fn even(count: usize) -> Vec<f32> {
    vec![1. / count.max(1) as f32; count]
}

/// Shares as stored, made sound: one for each tab, each more than nothing, adding up to 1. What
/// cannot be read so (a share missing, or none at all) is even.
fn sound(sizes: &[f32], count: usize) -> Vec<f32> {
    if sizes.len() != count || sizes.iter().any(|size| !size.is_finite() || *size <= 0.) {
        return even(count);
    }
    let sum: f32 = sizes.iter().sum();
    sizes.iter().map(|size| size / sum).collect()
}

/// The layout as stored; what cannot be read is left out, and none at all is the default: every
/// tab in the strip and no page.
pub fn read(v5: &Value) -> Layout {
    let panel = &v5["panel"];
    let tabs = |list: &Value| {
        let mut tabs: Vec<Tab> = Vec::new();
        for tab in list.as_array().into_iter().flatten().filter_map(|name| Tab::named(name.as_str()?)) {
            if !tabs.contains(&tab) {
                tabs.push(tab);
            }
        }
        tabs
    };
    let pages = panel["pages"].as_array().into_iter().flatten().filter_map(|page| {
        let id = page["id"].as_u64()?;
        let named = page["tabs"].as_array()?;
        let sizes = page["sizes"].as_array().filter(|sizes| sizes.len() == named.len());
        // Each known tab with the share stored beside it: a tab a later window added gives its share up.
        let (mut tabs, mut shares) = (Vec::new(), Vec::new());
        for (at, tab) in named.iter().enumerate() {
            if let Some(tab) = tab.as_str().and_then(Tab::named).filter(|tab| !tabs.contains(tab)) {
                tabs.push(tab);
                shares.push(sizes.map_or(0., |sizes| sizes[at].as_f64().unwrap_or(0.) as f32));
            }
        }
        // A page whose tabs this window knows fewer than two of is none here.
        if tabs.len() < 2 {
            return None;
        }
        let name = page["name"].as_str().map(str::trim).filter(|name| !name.is_empty()).map(str::to_string);
        Some(Page { id, name, sizes: sound(&shares, tabs.len()), tabs, stacked: page["stacked"] == true })
    });
    let mut layout = Layout { hidden: tabs(&panel["hidden"]), pages: Vec::new() };
    for page in pages {
        if !layout.pages.iter().any(|kept| kept.id == page.id) {
            layout.pages.push(page);
        }
    }
    layout
}

impl Layout {
    /// What is stored under `v5.panel`: shares to a thousandth, which is finer than a pixel.
    pub fn stored(&self) -> Value {
        let pages: Vec<Value> = self.pages.iter().map(|page| {
            let sizes: Vec<f64> = page.sizes.iter().map(|size| (f64::from(*size) * 1000.).round() / 1000.).collect();
            let mut stored = json!({"id": page.id, "tabs": page.tabs.iter().map(|tab| tab.stored()).collect::<Vec<_>>(), "sizes": sizes});
            if let Some(name) = &page.name {
                stored["name"] = json!(name);
            }
            if page.stacked {
                stored["stacked"] = json!(true);
            }
            stored
        }).collect();
        json!({"hidden": self.hidden.iter().map(|tab| tab.stored()).collect::<Vec<_>>(), "pages": pages})
    }

    pub fn page(&self, id: u64) -> Option<&Page> {
        self.pages.iter().find(|page| page.id == id)
    }

    fn page_mut(&mut self, id: u64) -> Option<&mut Page> {
        self.pages.iter_mut().find(|page| page.id == id)
    }

    pub fn hidden(&self, tab: Tab) -> bool {
        self.hidden.contains(&tab)
    }

    /// The tabs `key` shows, in its order: none for a page that is gone.
    pub fn tabs(&self, key: Key) -> Vec<Tab> {
        match key {
            Key::Tab(tab) => vec![tab],
            Key::Page(id) => self.page(id).map(|page| page.tabs.clone()).unwrap_or_default(),
        }
    }

    /// What a key is called in the strip.
    pub fn label(&self, key: Key) -> String {
        match key {
            Key::Tab(tab) => tab.name().to_string(),
            Key::Page(id) => self.page(id).map(Page::label).unwrap_or_default(),
        }
    }

    /// The strip's keys for a chat that has the tabs `has` says: each tab it has that is not
    /// hidden, in their order, then the pages that hold one it has. The key `shown` is among them
    /// even when it is a hidden tab (the chat's agent pointed at a file of a hidden Files): in its
    /// place while it is in view.
    pub fn strip(&self, has: impl Fn(Tab) -> bool, shown: Key) -> Vec<Key> {
        let kept = |tab: Tab| has(tab) && (!self.hidden(tab) || shown == Key::Tab(tab));
        let mut keys: Vec<Key> = TABS.iter().map(|row| row.0).filter(|tab| kept(*tab)).map(Key::Tab).collect();
        keys.extend(self.pages.iter().filter(|page| page.tabs.iter().any(|tab| has(*tab))).map(|page| Key::Page(page.id)));
        keys
    }

    /// The page a chat's panel opens on: the one chosen when the chat has something on it
    /// (`holds`), else Changes, Design or Agents (which always holds the chat's own agent) when
    /// it is not hidden and holds something, else the first page of the person's that does, else
    /// Agents all the same.
    pub fn pick(&self, chosen: Key, holds: impl Fn(Tab) -> bool) -> Key {
        let holding = |key: &Key| self.tabs(*key).into_iter().any(&holds);
        let alone = [Tab::Changes, Tab::Design, Tab::Agents].into_iter().filter(|tab| !self.hidden(*tab)).map(Key::Tab);
        std::iter::once(chosen).chain(alone).chain(self.pages.iter().map(|page| Key::Page(page.id))).find(holding).unwrap_or(Key::Tab(Tab::Agents))
    }

    /// Where `tab` is shown when it is asked for (a file the chat's agent pointed at, a design
    /// opened from the Library): the page in view when it holds it, so a page is not left for
    /// one of its own tabs; else the tab alone, unless it is hidden; else the first page that
    /// holds it; else the tab alone all the same, its key in the strip while it is in view.
    pub fn place(&self, shown: Key, tab: Tab) -> Key {
        if self.tabs(shown).contains(&tab) {
            return shown;
        }
        if self.hidden(tab) && let Some(page) = self.pages.iter().find(|page| page.tabs.contains(&tab)) {
            return Key::Page(page.id);
        }
        Key::Tab(tab)
    }

    /// Hides `tab` from the strip, or shows it there again.
    pub fn hide(&mut self, tab: Tab, hidden: bool) {
        self.hidden.retain(|one| *one != tab);
        if hidden {
            self.hidden.push(tab);
        }
    }

    /// A page of `tabs` (two or more): the one that holds just those already, else a new one, `id`.
    pub fn make(&mut self, tabs: &[Tab], id: u64) -> Option<u64> {
        let mut unique: Vec<Tab> = Vec::new();
        for tab in tabs {
            if !unique.contains(tab) {
                unique.push(*tab);
            }
        }
        if unique.len() < 2 {
            return None;
        }
        let same = |page: &&Page| page.tabs.len() == unique.len() && unique.iter().all(|tab| page.tabs.contains(tab));
        if let Some(page) = self.pages.iter().find(same) {
            return Some(page.id);
        }
        let id = (id..).find(|id| self.page(*id).is_none()).unwrap_or(id);
        self.pages.push(Page { id, name: None, sizes: even(unique.len()), tabs: unique, stacked: false });
        Some(id)
    }

    /// Puts `tab` on a page, at its end, with an even share: the others give theirs as they stand.
    pub fn add(&mut self, id: u64, tab: Tab) {
        let Some(page) = self.page_mut(id).filter(|page| !page.tabs.contains(&tab)) else { return };
        let count = page.tabs.len() as f32;
        for size in &mut page.sizes {
            *size *= count / (count + 1.);
        }
        page.tabs.push(tab);
        page.sizes.push(1. / (count + 1.));
    }

    /// Takes `tab` off a page. A page left with one tab is no page: it goes, and that tab is what
    /// to show in its place.
    pub fn take(&mut self, id: u64, tab: Tab) -> Option<Tab> {
        let page = self.page_mut(id)?;
        let at = page.tabs.iter().position(|on| *on == tab)?;
        page.tabs.remove(at);
        page.sizes.remove(at);
        page.sizes = sound(&page.sizes, page.tabs.len());
        if page.tabs.len() >= 2 {
            return None;
        }
        let left = page.tabs.first().copied();
        self.remove(id);
        left
    }

    pub fn remove(&mut self, id: u64) {
        self.pages.retain(|page| page.id != id);
    }

    /// Names a page; an empty name gives it none, and its tabs name it.
    pub fn rename(&mut self, id: u64, name: &str) {
        let name = name.split_whitespace().collect::<Vec<_>>().join(" ");
        if let Some(page) = self.page_mut(id) {
            page.name = (!name.is_empty()).then_some(name);
        }
    }

    pub fn stack(&mut self, id: u64, stacked: bool) {
        if let Some(page) = self.page_mut(id) {
            page.stacked = stacked;
        }
    }

    /// The line after the `at`th of a page's tabs drawn (`present`) is dragged to `to`, a share of
    /// the room from its start: the two tabs either side of it share what they had between them
    /// anew, each keeping `least` at the least. The others, and those not drawn, keep theirs.
    /// Whether anything changed.
    pub fn resize(&mut self, id: u64, present: &[Tab], at: usize, to: f32, least: f32) -> bool {
        let Some(page) = self.page_mut(id) else { return false };
        if at + 1 >= present.len() || !to.is_finite() {
            return false;
        }
        let (Some(left), Some(right)) = (page.tabs.iter().position(|tab| *tab == present[at]), page.tabs.iter().position(|tab| *tab == present[at + 1])) else { return false };
        let shown: f32 = present.iter().map(|tab| page.size(*tab)).sum();
        let before: f32 = present[..at].iter().map(|tab| page.size(*tab)).sum::<f32>() / shown;
        let pair = (page.sizes[left] + page.sizes[right]) / shown;
        // Two tabs that cannot both have the least keep what they have.
        if pair < 2. * least {
            return false;
        }
        let share = (to - before).clamp(least, pair - least);
        let (new_left, new_right) = (share * shown, (pair - share) * shown);
        if (new_left - page.sizes[left]).abs() < 1e-6 {
            return false;
        }
        (page.sizes[left], page.sizes[right]) = (new_left, new_right);
        true
    }
}

/// Where the line after the `at`th of `count` tabs is dragged to, as a share of their room, for
/// a pointer at `along` pixels from the page's start, of `room` pixels with a line of `line`
/// pixels between each two tabs: the line's middle follows the pointer.
pub fn dragged_to(along: f32, room: f32, line: f32, at: usize, count: usize) -> f32 {
    let tabs = room - line * count.saturating_sub(1) as f32;
    (along - line * at as f32 - line / 2.) / tabs.max(1.)
}

#[cfg(test)]
mod tests {
    use super::*;
    use Tab::*;

    fn near(a: &[f32], b: &[f32]) -> bool {
        a.len() == b.len() && a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-4)
    }

    #[test]
    fn nothing_stored_is_every_tab_and_no_page() {
        let layout = read(&Value::Null);
        assert_eq!(layout, Layout::default());
        let keys = layout.strip(|_| true, Key::Tab(Changes));
        assert_eq!(keys, [Key::Tab(Design), Key::Tab(Viewport), Key::Tab(Changes), Key::Tab(Agents), Key::Tab(Files), Key::Tab(Terminal), Key::Tab(Phone)]);
        // A chat with no folder has no Changes, Files or Terminal.
        let keys = layout.strip(|tab| matches!(tab, Design | Agents), Key::Tab(Agents));
        assert_eq!(keys, [Key::Tab(Design), Key::Tab(Agents)]);
    }

    #[test]
    fn a_page_is_made_once_and_named_by_its_tabs() {
        let mut layout = Layout::default();
        assert_eq!(layout.make(&[Terminal], 5), None);
        assert_eq!(layout.make(&[Terminal, Terminal], 5), None);
        assert_eq!(layout.make(&[Terminal, Design], 5), Some(5));
        // The same tabs again, in another order: the page there is.
        assert_eq!(layout.make(&[Design, Terminal], 9), Some(5));
        // A new page's id is one no page has.
        assert_eq!(layout.make(&[Files, Design], 5), Some(6));
        let page = layout.page(5).unwrap();
        assert_eq!(page.label(), "Terminal + Design");
        assert!(near(&page.sizes, &[0.5, 0.5]));
        layout.rename(5, "  Build   and look ");
        assert_eq!(layout.label(Key::Page(5)), "Build and look");
        layout.rename(5, " ");
        assert_eq!(layout.label(Key::Page(5)), "Terminal + Design");
        let keys = layout.strip(|_| true, Key::Page(5));
        assert_eq!(keys[7..], [Key::Page(5), Key::Page(6)]);
    }

    #[test]
    fn a_tab_added_takes_an_even_share_and_a_page_of_one_goes() {
        let mut layout = Layout::default();
        let id = layout.make(&[Terminal, Design], 1).unwrap();
        layout.page_mut(id).unwrap().sizes = vec![0.25, 0.75];
        layout.add(id, Files);
        layout.add(id, Files);
        let page = layout.page(id).unwrap();
        assert_eq!(page.tabs, [Terminal, Design, Files]);
        assert!(near(&page.sizes, &[0.25 * 2. / 3., 0.75 * 2. / 3., 1. / 3.]));
        assert_eq!(layout.take(id, Agents), None);
        assert_eq!(layout.take(id, Design), None);
        // Terminal and Files keep their shares to each other: a sixth and a third, so a third and two.
        assert!(near(&layout.page(id).unwrap().sizes, &[1. / 3., 2. / 3.]));
        // Down to Files alone: the page goes, and Files is what shows in its place.
        assert_eq!(layout.take(id, Terminal), Some(Files));
        assert!(layout.pages.is_empty());
    }

    #[test]
    fn a_hidden_tab_leaves_the_strip_and_stays_on_its_pages() {
        let mut layout = Layout::default();
        layout.hide(Files, true);
        layout.hide(Files, true);
        assert_eq!(layout.hidden, [Files]);
        let id = layout.make(&[Files, Terminal], 1).unwrap();
        let keys = layout.strip(|_| true, Key::Tab(Agents));
        assert!(!keys.contains(&Key::Tab(Files)));
        assert!(keys.contains(&Key::Page(id)));
        // Shown all the same (the agent pointed at a file), it is in its place while in view.
        let keys = layout.strip(|_| true, Key::Tab(Files));
        assert_eq!(keys[4], Key::Tab(Files));
        // A page whose tabs the chat has none of is not offered.
        let keys = layout.strip(|tab| matches!(tab, Design | Agents), Key::Tab(Agents));
        assert_eq!(keys, [Key::Tab(Design), Key::Tab(Agents)]);
        layout.hide(Files, false);
        assert!(layout.hidden.is_empty());
    }

    #[test]
    fn what_is_asked_for_is_shown_where_it_is() {
        let mut layout = Layout::default();
        let page = Key::Page(layout.make(&[Terminal, Files], 1).unwrap());
        // On the page in view: it stays.
        assert_eq!(layout.place(page, Files), page);
        // Elsewhere, the tab alone.
        assert_eq!(layout.place(Key::Tab(Agents), Files), Key::Tab(Files));
        // Hidden, the page that holds it; with none, the tab alone all the same.
        layout.hide(Files, true);
        assert_eq!(layout.place(Key::Tab(Agents), Files), page);
        layout.hide(Changes, true);
        assert_eq!(layout.place(Key::Tab(Agents), Changes), Key::Tab(Changes));
    }

    #[test]
    fn a_chat_opens_on_the_chosen_page_when_it_holds_something() {
        let mut layout = Layout::default();
        let page = Key::Page(layout.make(&[Terminal, Design], 1).unwrap());
        let folder = |tab: Tab| tab != Changes;
        assert_eq!(layout.pick(page, folder), page);
        assert_eq!(layout.pick(Key::Tab(Changes), folder), Key::Tab(Design));
        // Nothing on Changes or Design: Agents, unless it is hidden; then a page that holds something.
        let little = |tab: Tab| matches!(tab, Agents | Terminal);
        assert_eq!(layout.pick(Key::Tab(Changes), little), Key::Tab(Agents));
        layout.hide(Agents, true);
        assert_eq!(layout.pick(Key::Tab(Changes), little), page);
        // A page that is gone holds nothing.
        layout.remove(1);
        assert_eq!(layout.pick(page, |tab| tab == Agents), Key::Tab(Agents));
    }

    #[test]
    fn a_line_dragged_shares_the_two_tabs_room_anew() {
        let mut layout = Layout::default();
        let id = layout.make(&[Terminal, Design, Files], 1).unwrap();
        let all = [Terminal, Design, Files];
        // The line after Terminal to 0.5: Design gives Terminal what it took, Files keeps its third.
        assert!(layout.resize(id, &all, 0, 0.5, 0.1));
        assert!(near(&layout.page(id).unwrap().sizes, &[0.5, 1. / 6., 1. / 3.]));
        // Too far: Design keeps the least.
        assert!(layout.resize(id, &all, 0, 0.9, 0.1));
        assert!(near(&layout.page(id).unwrap().sizes, &[2. / 3. - 0.1, 0.1, 1. / 3.]));
        assert!(!layout.resize(id, &all, 0, 0.9, 0.1), "the same place changes nothing");
        assert!(!layout.resize(id, &all, 2, 0.5, 0.1), "there is no line after the last");
        // With Design not drawn, the line between Terminal and Files is in their room alone; Design keeps its share.
        let drawn = [Terminal, Files];
        let page = layout.page(id).unwrap().clone();
        assert!(near(&page.shares(&drawn), &[(2. / 3. - 0.1) / (1. - 0.1), (1. / 3.) / 0.9]));
        assert!(layout.resize(id, &drawn, 0, 0.5, 0.1));
        let sizes = &layout.page(id).unwrap().sizes;
        assert!(near(sizes, &[0.45, 0.1, 0.45]));
        assert!(near(&layout.page(id).unwrap().shares(&drawn), &[0.5, 0.5]));
    }

    #[test]
    fn the_pointer_is_the_line_middle() {
        // 1,000 pixels, two tabs, a line of 10: the middle of the room is 0.5.
        assert!((dragged_to(500., 1000., 10., 0, 2) - 0.5).abs() < 1e-4);
        // Three tabs: the second line's middle at 2/3 of the tabs' room past the two lines before it.
        let to = dragged_to(980. * 2. / 3. + 15., 1000., 10., 1, 3);
        assert!((to - 2. / 3.).abs() < 1e-4);
    }

    #[test]
    fn what_is_stored_reads_back_and_what_is_not_is_left_out() {
        let mut layout = Layout::default();
        layout.hide(Agents, true);
        let id = layout.make(&[Terminal, Design], 7).unwrap();
        layout.resize(id, &[Terminal, Design], 0, 0.3, 0.1);
        layout.rename(id, "Build");
        layout.stack(id, true);
        let stored = layout.stored();
        assert_eq!(stored, json!({"hidden": ["agents"], "pages": [{"id": 7, "tabs": ["terminal", "design"], "sizes": [0.3, 0.7], "name": "Build", "stacked": true}]}));
        let back = read(&json!({"panel": stored}));
        assert_eq!((back.hidden.clone(), back.pages[0].tabs.clone(), back.pages[0].label(), back.pages[0].stacked), (vec![Agents], vec![Terminal, Design], "Build".to_string(), true));
        assert!(near(&back.pages[0].sizes, &[0.3, 0.7]));
        assert_eq!(back.stored(), stored);
        // A tab a later window added, shares that do not fit, a page of one, the same id twice.
        let odd = json!({"panel": {"hidden": ["printer", "files", "files", 3], "pages": [
            {"id": 1, "tabs": ["terminal", "printer", "design"], "sizes": [0.2, 0.3, 0.5]},
            {"id": 2, "tabs": ["design", "printer"]},
            {"id": 1, "tabs": ["files", "agents"]},
            {"tabs": ["files", "agents"]},
            {"id": 3, "tabs": ["files", "agents", "files"], "sizes": [0, 1], "name": "  "},
            {"id": 4, "tabs": ["files", "agents"], "sizes": [1, "x"]},
        ]}});
        let layout = read(&odd);
        assert_eq!(layout.hidden, [Files]);
        assert_eq!(layout.pages.iter().map(|page| page.id).collect::<Vec<_>>(), [1, 3, 4]);
        assert_eq!(layout.pages[0].tabs, [Terminal, Design]);
        assert!(near(&layout.pages[0].sizes, &[0.2 / 0.7, 0.5 / 0.7]));
        assert!(near(&layout.pages[1].sizes, &[0.5, 0.5]));
        assert!(near(&layout.pages[2].sizes, &[0.5, 0.5]));
        assert_eq!(layout.pages[1].name, None);
        assert_eq!(read(&json!({"panel": "nonsense"})), Layout::default());
    }
}
