//! What the last few asks made, kept: a thing's parts are asked for one by one, and all at the same time.

use std::sync::{Arc, Mutex, OnceLock};

type Slot<T> = Arc<OnceLock<Result<Arc<T>, String>>>;

pub struct Last<T> { most: usize, had: Mutex<Vec<(Vec<u8>, Slot<T>)>> }

impl<T: Send + Sync> Last<T> {
    pub const fn new(most: usize) -> Last<T> {
        Last { most, had: Mutex::new(Vec::new()) }
    }

    /// What `key` is of, made by the first who asks for it; the others wait for that.
    pub fn get(&self, key: &impl serde::Serialize, make: impl FnOnce() -> Result<T, String> + Send) -> Result<Arc<T>, String> {
        let key = serde_json::to_vec(key).map_err(|e| e.to_string())?;
        let slot = {
            let mut had = self.had.lock().unwrap_or_else(|e| e.into_inner());
            let at = had.iter().position(|h| h.0 == key);
            let own = at.map_or_else(|| (key, Slot::default()), |i| had.remove(i));
            had.insert(0, own);
            had.truncate(self.most);
            had[0].1.clone()
        };
        crate::threads::once_wide(&slot, || make().map(Arc::new)).clone()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use rayon::prelude::*;
    use std::sync::atomic::{AtomicUsize, Ordering};

    #[test]
    fn what_many_ask_for_at_once_is_made_once() {
        static LAST: Last<usize> = Last::new(2);
        let made = AtomicUsize::new(0);
        let get = |k: usize| LAST.get(&k, || { made.fetch_add(1, Ordering::Relaxed); Ok((0..2000usize).into_par_iter().map(|x| x % 7 * k).sum()) });
        let all: Vec<usize> = (0..64).into_par_iter().map(|_| *get(3).unwrap()).collect();
        assert!(all.iter().all(|x| *x == all[0]) && made.load(Ordering::Relaxed) == 1);
        // The one asked for longest ago goes first.
        for k in [4, 3, 5, 3] { get(k).unwrap(); }
        assert_eq!(made.load(Ordering::Relaxed), 3);
    }
}
