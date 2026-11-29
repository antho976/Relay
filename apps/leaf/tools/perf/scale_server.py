"""A scaled copy of the dev leaf-data for server-side runs: N works (ids 3..N, manga 1000+id, a copy
of base manga 4 or 26 through suwa_proxy.py), every third with a linked copy on another source
(manga 5000+id), and the kv table padded to KV rows with squeeze marks (`sq:<path>`, as a server
that re-encoded many pages has). Never touches the source copy.
  python3 scale_server.py SRC_DIR DST_DIR N KV
"""
import os, shutil, sqlite3, sys
src, dst, n, kv = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
assert not os.path.exists(dst), "destination exists"
os.makedirs(dst)
for d in ["covers", "thumbs", "recs"]:
    if os.path.isdir(os.path.join(src, d)):
        shutil.copytree(os.path.join(src, d), os.path.join(dst, d))
s = sqlite3.connect(f"file:{src}/leaf.db?mode=ro", uri=True)
t = sqlite3.connect(os.path.join(dst, "leaf.db"))
s.backup(t); s.close()
w = t.execute("SELECT id, title, manga_id, source, followed_at, latest, updated_at FROM work ORDER BY id").fetchall()
for i in range(3, n + 1):
    b = w[i % len(w)]
    t.execute("INSERT INTO work (id, title, manga_id, source, followed_at, latest, updated_at, checked_at, compared_at) VALUES (?,?,?,?,?,?,?,?,?)",
              (i, f"{b[1]} {i}", 1000 + i, b[3], b[4], b[5], b[6], 4102444800000, 4102444800000))
    if i % 3 == 0:
        t.execute("INSERT INTO link (work_id, manga_id, source) VALUES (?,?,?)", (i, 5000 + i, "MangaDex"))
have = t.execute("SELECT count(*) FROM kv").fetchone()[0]
t.executemany("INSERT OR IGNORE INTO kv (k, v) VALUES (?, '1')",
              ((f"sq:/data/downloads/mangas/Source/Series {j // 2000}/Chapter {j // 40}/{j % 40:03}.webp",) for j in range(max(0, kv - have))))
t.commit()
print(dict(works=t.execute("SELECT count(*) FROM work").fetchone()[0], links=t.execute("SELECT count(*) FROM link").fetchone()[0], kv=t.execute("SELECT count(*) FROM kv").fetchone()[0]))
