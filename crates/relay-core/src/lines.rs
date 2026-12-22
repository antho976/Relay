//! Line diffs of two texts that are mostly the same, which is what an edit leaves.
//!
//! What both texts begin and end with is found by comparing bytes, and only what lies between is
//! split into lines and compared: one line changed in a 1 MiB file cost 8 ms when it was all split.
//! The comparing is `imara-diff`'s, which gix brings: Myers' as git does it, git's shortcuts for
//! texts that share little and its choice of where a change between equal lines is told included.

use gix::diff::blob::{Algorithm, Diff, InternedInput};
use std::fmt::Write as _;

/// Where the two texts stop being the same, as byte offsets at the starts of lines: both are
/// `old[..from]` first, and `old[old_to..]` is `new[new_to..]`.
struct Middle {
    from: usize,
    old_to: usize,
    new_to: usize,
}

/// Whether a line begins at `at`: after `\n`, or after a `\r` that no `\n` follows, the two ends
/// `similar` knows.
fn begins(text: &[u8], at: usize) -> bool {
    at == 0 || at == text.len() || text[at - 1] == b'\n' || (text[at - 1] == b'\r' && text[at] != b'\n')
}

fn middle(old: &[u8], new: &[u8]) -> Middle {
    let most = old.len().min(new.len());
    let mut from = same(old[..most].chunks(64), new[..most].chunks(64));
    from += old[from..most].iter().zip(&new[from..most]).take_while(|(a, b)| a == b).count();
    while !(begins(old, from) && begins(new, from)) {
        from -= 1;
    }
    let most = most - from;
    let (a, b) = (&old[old.len() - most..], &new[new.len() - most..]);
    let mut tail = same(a.rchunks(64), b.rchunks(64));
    tail += a[..most - tail].iter().rev().zip(b[..most - tail].iter().rev()).take_while(|(a, b)| a == b).count();
    while !(begins(old, old.len() - tail) && begins(new, new.len() - tail)) {
        tail -= 1;
    }
    Middle { from, old_to: old.len() - tail, new_to: new.len() - tail }
}

/// How many bytes the two run the same for, in whole pieces.
fn same<'a>(a: impl Iterator<Item = &'a [u8]>, b: impl Iterator<Item = &'a [u8]>) -> usize {
    a.zip(b).take_while(|(a, b)| a.len() == 64 && a == b).count() * 64
}

/// How many lines `text` is.
fn count(text: &[u8]) -> usize {
    let mut lines = memchr::memchr_iter(b'\n', text).count();
    lines += memchr::memchr_iter(b'\r', text).filter(|at| text.get(at + 1).is_some_and(|next| *next != b'\n')).count();
    lines + usize::from(text.last().is_some_and(|last| *last != b'\n'))
}

/// `text` in lines, each with its end.
fn split(text: &str) -> impl Iterator<Item = &str> {
    let bytes = text.as_bytes();
    let mut from = 0;
    let mut ends = memchr::memchr2_iter(b'\n', b'\r', bytes).map(|at| at + 1).filter(|at| begins(bytes, *at)).chain((!text.is_empty()).then_some(text.len()));
    std::iter::from_fn(move || {
        let to = ends.find(|to| *to > from)?;
        let line = &text[from..to];
        from = to;
        Some(line)
    })
}

fn compare<'a>(old: &'a str, new: &'a str) -> (InternedInput<&'a str>, Diff) {
    let mut input = InternedInput::default();
    input.update_before(split(old));
    input.update_after(split(new));
    let mut diff = Diff::compute(Algorithm::Myers, &input);
    diff.postprocess_lines(&input);
    (input, diff)
}

/// Lines `(removed, added)` between the two.
pub fn counts(old: &str, new: &str) -> (i64, i64) {
    let m = middle(old.as_bytes(), new.as_bytes());
    let (old, new) = (&old[m.from..m.old_to], &new[m.from..m.new_to]);
    if old.is_empty() || new.is_empty() {
        return (count(old.as_bytes()) as i64, count(new.as_bytes()) as i64);
    }
    let mut input = InternedInput::default();
    input.update_before(split(old));
    input.update_after(split(new));
    let diff = Diff::compute(Algorithm::Myers, &input);
    (i64::from(diff.count_removals()), i64::from(diff.count_additions()))
}

/// The unified diff of the two, three lines of context around each change, with no file header;
/// empty when they are the same.
pub fn unified(old: &str, new: &str) -> String {
    const CONTEXT: usize = 3;
    let m = middle(old.as_bytes(), new.as_bytes());
    if m.from == m.old_to && m.from == m.new_to {
        return String::new();
    }
    // The context the first and the last change show, put back.
    let mut from = m.from;
    for _ in 0..CONTEXT {
        from = line_before(old.as_bytes(), from);
    }
    let mut after = 0;
    for _ in 0..CONTEXT {
        after += line_after(&old.as_bytes()[m.old_to + after..]);
    }
    let before = count(&old.as_bytes()[..from]);
    let (input, diff) = compare(&old[from..m.old_to + after], &new[from..m.new_to + after]);
    let hunks: Vec<_> = diff.hunks().map(|hunk| (hunk.before.start as usize..hunk.before.end as usize, hunk.after.start as usize..hunk.after.end as usize)).collect();
    let mut out = String::with_capacity(4096);
    let old_line = |at: usize| input.interner[input.before[at]];
    let new_line = |at: usize| input.interner[input.after[at]];
    // Changes whose context would meet are told as one.
    for near in hunks.chunk_by(|a, b| b.0.start - a.0.end <= 2 * CONTEXT) {
        let (first, last) = (&near[0], &near[near.len() - 1]);
        let lead = first.0.start.min(CONTEXT);
        let (old_from, new_from) = (first.0.start - lead, first.1.start - lead);
        let trail = (input.before.len() - last.0.end).min(CONTEXT);
        let range = |start: usize, end: usize| match end - start {
            1 => (before + start + 1).to_string(),
            0 => format!("{},0", before + start),
            len => format!("{},{len}", before + start + 1),
        };
        let _ = writeln!(out, "@@ -{} +{} @@", range(old_from, last.0.end + trail), range(new_from, last.1.end + trail));
        let mut at = old_from;
        for (removed, added) in near {
            (at..removed.start).for_each(|at| tell(&mut out, ' ', old_line(at)));
            removed.clone().for_each(|at| tell(&mut out, '-', old_line(at)));
            added.clone().for_each(|at| tell(&mut out, '+', new_line(at)));
            at = removed.end;
        }
        (at..at + trail).for_each(|at| tell(&mut out, ' ', old_line(at)));
    }
    out
}

/// One line of a unified diff.
fn tell(out: &mut String, mark: char, line: &str) {
    out.push(mark);
    out.push_str(line);
    if !line.ends_with(['\n', '\r']) {
        out.push_str("\n\\ No newline at end of file\n");
    }
}

/// Where the line before the one that begins at `at` begins.
fn line_before(text: &[u8], at: usize) -> usize {
    (0..at).rev().find(|at| begins(text, *at)).unwrap_or(0)
}

/// How long the first line of `text` is, its end with it.
fn line_after(text: &[u8]) -> usize {
    (1..=text.len()).find(|at| begins(text, *at)).unwrap_or(0)
}

#[cfg(test)]
mod tests {
    use super::*;
    use similar::{ChangeTag, TextDiff};

    /// A small run of numbers that is the same every time.
    struct Dice(u64);
    impl Dice {
        fn roll(&mut self, sides: u64) -> u64 {
            self.0 ^= self.0 << 13;
            self.0 ^= self.0 >> 7;
            self.0 ^= self.0 << 17;
            self.0 % sides
        }
    }

    fn lines(dice: &mut Dice) -> Vec<String> {
        (0..dice.roll(40)).map(|_| {
            let odd = if dice.roll(4) == 0 { 6 } else { 3 };
            let end = ["\n", "\n", "\n", "\r\n", "\r", ""][dice.roll(odd) as usize];
            format!("{}{end}", ["", "a", "b", "é", "let x = 1;", "}"][dice.roll(6) as usize])
        }).collect()
    }

    /// What `similar` says of the whole texts.
    fn whole(old: &str, new: &str) -> (i64, i64, String) {
        let diff = TextDiff::from_lines(old, new);
        let count = |tag| diff.iter_all_changes().filter(|c| c.tag() == tag).count() as i64;
        (count(ChangeTag::Delete), count(ChangeTag::Insert), diff.unified_diff().context_radius(3).to_string())
    }

    /// Apply a unified diff to `old`: what it says the new text is.
    fn applied(old: &str, unified: &str) -> String {
        let split = |text: &str| -> Vec<String> { TextDiff::from_lines(text, "").iter_all_changes().map(|c| c.value().to_string()).collect() };
        let (old, mut at, mut out) = (split(old), 0, String::new());
        let rows = split(unified);
        let mut i = 0;
        while i < rows.len() {
            if let Some(head) = rows[i].strip_prefix("@@ -") {
                let range = head.split(' ').next().unwrap();
                let (start, len) = range.split_once(',').map_or((range, 1), |(s, l)| (s, l.parse::<usize>().unwrap()));
                let start = start.parse::<usize>().unwrap() - usize::from(len > 0);
                old[at..start].iter().for_each(|line| out.push_str(line));
                at = start;
            } else if !rows[i].starts_with('\\') {
                let bare = rows.get(i + 1).is_some_and(|next| next.starts_with('\\'));
                let line = if bare { rows[i][1..].strip_suffix('\n').unwrap() } else { &rows[i][1..] };
                if !rows[i].starts_with('+') {
                    assert_eq!(old[at], line);
                    at += 1;
                }
                if !rows[i].starts_with('-') {
                    out.push_str(line);
                }
            }
            i += 1;
        }
        old[at..].iter().for_each(|line| out.push_str(line));
        out
    }

    #[test]
    fn a_diff_of_what_changed_is_the_diff_of_the_whole() {
        let mut dice = Dice(0x9e37_79b9_7f4a_7c15);
        let (mut same, mut least, mut told) = (0, 0, 0);
        for _ in 0..4000 {
            let old = lines(&mut dice);
            let mut new = old.clone();
            for _ in 0..dice.roll(4) {
                let at = dice.roll(new.len() as u64 + 1) as usize;
                match dice.roll(3) {
                    0 => { new.splice(at..at, lines(&mut dice).into_iter().take(3)); }
                    _ if at < new.len() => { new.remove(at); }
                    _ => {}
                }
            }
            let (old, new) = (old.concat(), new.concat());
            let (removed, added, text) = whole(&old, &new);
            let (ours_removed, ours_added) = counts(&old, &new);
            assert_eq!(ours_added - ours_removed, added - removed, "{old:?} {new:?}");
            (least, told) = (least + removed + added, told + ours_removed + ours_added);
            let ours = unified(&old, &new);
            // A lone \r ends a line for `similar` and not for a reader of its diff.
            let lone = |text: &str| text.replace("\r\n", "").contains('\r');
            if !lone(&old) && !lone(&new) {
                assert_eq!(applied(&old, &ours), new, "{old:?}\n{ours}");
            }
            same += usize::from(ours == text);
        }
        // Where lines repeat, a change is told where git tells it, one of two that say the same; and as git
        // does, a line found all over the file is not matched in the midst of others that are new.
        assert!(same >= 3500 && told * 100 <= least * 101, "{same} of 4000 are told as `similar` tells them, in {told} lines where {least} do");
    }

    #[test]
    fn the_ends_of_a_text_are_told_as_git_tells_them() {
        assert_eq!(unified("a\n", "a\n"), "");
        assert_eq!(unified("", "a\nb"), "@@ -0,0 +1,2 @@\n+a\n+b\n\\ No newline at end of file\n");
        assert_eq!(unified("a", "a\n"), "@@ -1 +1 @@\n-a\n\\ No newline at end of file\n+a\n");
        let old: String = (1..=20).map(|n| format!("{n}\n")).collect();
        assert_eq!(unified(&old, &old.replace("10\n", "ten\n")), "@@ -7,7 +7,7 @@\n 7\n 8\n 9\n-10\n+ten\n 11\n 12\n 13\n");
        assert_eq!(counts(&old, &old.replace("10\n", "ten\n")), (1, 1));
        assert_eq!(counts("a\r\nb", "a\r\nb\r\nc"), (1, 2));
    }
}
