# A new worktree, 2026-12-21

Every session gets a checkout of its own. `crates/relay-core/src/checkout_share.rs` clones the files the project's folder
already has unchanged (`FICLONE`), and git writes the rest.

Machine: a 4-core cloud machine, git 2.43, rust 1.99, dev profile, a btrfs folder on a loop device mounted `compress=zstd:1`
as the owner's `/home` is. The repository is this one: 4,632 files. Nothing else running, five of each, the files in memory.

| | before (`git worktree add`) | after | change |
|---|---:|---:|---:|
| made, every file in place | 1,068–1,257 ms | 184–205 ms | 6 times |
| its first `git status` | – | 73–81 ms | |
| bytes of its own, when it starts from what the folder has | 248 MB | 0 | |

The first of the day, with nothing in memory, took 1.7 s. On ext4 nothing can be shared, and git makes the checkout as it did.
A checkout of this repository was read at 107 ms on the owner's PC (2026-12-17), whose processor is faster: expect the
same step there, smaller.

```fish
env RELAY_SHARE_REPO=$PWD cargo test -p relay-core --test all -- the_time_a_worktree_takes --ignored --nocapture
```

makes and removes five worktrees of the repository it is run in.
