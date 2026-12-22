//! A map by id that its copies share: a design is copied at every edit tried on it and at every
//! word of a drawing under way, and each copy differs from the one before it by a few nodes. The
//! map is cut in 64, each part shared until one of its holders writes in it, so a copy costs 64
//! counts whatever the design holds, an edit copies one part, and what two copies differ in is
//! found without reading the parts they still share ([`Shards::differ`]).

use rustc_hash::{FxBuildHasher, FxHashMap};
use std::hash::BuildHasher;
use std::sync::Arc;

const PARTS: usize = 64;

type Part<V> = FxHashMap<Arc<str>, V>;

#[derive(Debug, Clone)]
pub struct Shards<V> {
    parts: [Option<Arc<Part<V>>>; PARTS],
    len: usize,
}

impl<V> Default for Shards<V> {
    fn default() -> Self {
        Shards { parts: [const { None }; PARTS], len: 0 }
    }
}

/// The part an id is in: bits the map inside it does not place it by.
fn part(id: &str) -> usize {
    (FxBuildHasher.hash_one(id) >> 40) as usize % PARTS
}

impl<V: PartialEq> PartialEq for Shards<V> {
    fn eq(&self, other: &Self) -> bool {
        self.len == other.len && self.iter().all(|(id, value)| other.get(id) == Some(value))
    }
}

impl<V> Shards<V> {
    pub fn len(&self) -> usize {
        self.len
    }

    pub fn is_empty(&self) -> bool {
        self.len == 0
    }

    pub fn get(&self, id: &str) -> Option<&V> {
        self.parts[part(id)].as_ref()?.get(id)
    }

    pub fn contains_key(&self, id: &str) -> bool {
        self.get(id).is_some()
    }

    pub fn iter(&self) -> impl Iterator<Item = (&str, &V)> {
        self.parts.iter().flatten().flat_map(|part| part.iter().map(|(id, value)| (&**id, value)))
    }
}

impl<V: Clone> Shards<V> {
    /// The value under `id` to change. A part other copies hold is copied only when it has `id`.
    pub fn get_mut(&mut self, id: &str) -> Option<&mut V> {
        let part = self.parts[part(id)].as_mut()?;
        if Arc::get_mut(part).is_none() && !part.contains_key(id) {
            return None;
        }
        Arc::make_mut(part).get_mut(id)
    }

    pub fn insert(&mut self, id: impl AsRef<str>, value: V) -> Option<V> {
        let id = id.as_ref();
        let part = Arc::make_mut(self.parts[part(id)].get_or_insert_default());
        // An id held already keeps its key: one allocation less for each edit of a node.
        if let Some(held) = part.get_mut(id) {
            return Some(std::mem::replace(held, value));
        }
        part.insert(id.into(), value);
        self.len += 1;
        None
    }

    pub fn remove(&mut self, id: &str) -> Option<V> {
        let part = self.parts[part(id)].as_mut()?;
        if !part.contains_key(id) {
            return None;
        }
        self.len -= 1;
        Arc::make_mut(part).remove(id)
    }
}

impl<V: Clone + Default> Shards<V> {
    /// The value under `id`, made empty when there is none.
    pub fn entry(&mut self, id: &str) -> &mut V {
        let part = Arc::make_mut(self.parts[part(id)].get_or_insert_default());
        if !part.contains_key(id) {
            part.insert(id.into(), V::default());
            self.len += 1;
        }
        part.get_mut(id).expect("just put there")
    }
}

impl<V> Shards<Arc<V>> {
    /// The ids whose value here is not the very one `other` holds, or that only one of them has.
    /// A value written again as it was counts as another.
    pub fn differ<'a>(&'a self, other: &'a Self) -> impl Iterator<Item = &'a str> {
        self.parts.iter().zip(&other.parts).filter(|(a, b)| match (a, b) {
            (Some(a), Some(b)) => !Arc::ptr_eq(a, b),
            (a, b) => a.is_some() || b.is_some(),
        }).flat_map(|(a, b)| {
            let (a, b) = (a.as_deref(), b.as_deref());
            let mine = a.into_iter().flatten().filter(move |(id, value)| !b.and_then(|b| b.get(*id)).is_some_and(|other| Arc::ptr_eq(value, other)));
            let theirs = b.into_iter().flatten().filter(move |(id, _)| !a.is_some_and(|a| a.contains_key(*id)));
            mine.chain(theirs).map(|(id, _)| &**id)
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn copies_share_until_one_is_written_and_say_what_differs() {
        let mut a: Shards<Arc<usize>> = Shards::default();
        for n in 0..500 {
            a.insert(format!("n-{n}"), Arc::new(n));
        }
        let before = a.clone();
        assert_eq!(a.differ(&before).count(), 0);
        *Arc::make_mut(a.get_mut("n-7").unwrap()) = 70;
        a.remove("n-9");
        a.insert("new", Arc::new(1));
        assert!(a.get_mut("nobody").is_none() && a.remove("nobody").is_none());
        let mut differ: Vec<&str> = a.differ(&before).collect();
        differ.sort_unstable();
        assert_eq!(differ, ["n-7", "n-9", "new"]);
        assert_eq!((before.get("n-7").map(|n| **n), a.get("n-7").map(|n| **n)), (Some(7), Some(70)));
        assert_eq!((before.len(), a.len(), a.iter().count()), (500, 500, 500));
    }
}
