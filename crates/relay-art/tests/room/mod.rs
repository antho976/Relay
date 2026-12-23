//! A folder of a test's own, gone when the test is: `/tmp` is memory on many machines.

use std::path::{Path, PathBuf};

pub struct Room(PathBuf);

impl Room {
    pub fn new(name: &str) -> Room {
        let d = std::env::temp_dir().join(format!("relay-art-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        Room(d.canonicalize().unwrap())
    }
}

impl std::ops::Deref for Room {
    type Target = Path;
    fn deref(&self) -> &Path {
        &self.0
    }
}

impl Drop for Room {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}
