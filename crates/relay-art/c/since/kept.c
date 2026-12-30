// The versions of a recipe, or of a model's file, each as a small worktree of its own: .relay-art/snap/<recipe>/<number>/ holds the recipe and every file it was
// made of under their own paths, so a version is made again as anything is. What did not change from one to the next is one file with two names on the disk.
// snaps.json beside them says which there are. A version that has a name stays; of the others the last twelve do.
#include "since/in.h"
#include "other/blake3/blake3.h"
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

enum { UNNAMED = 12, NAMED = 40, FILES = 256 };
static const uint64_t LARGEST = (uint64_t)256 << 20, ALL = (uint64_t)1 << 30;       // of a file that is kept; of all the files of a recipe's versions
static const char TOML[] = "art.toml";

/// A name that can be a file's. What is not ASCII stays as it is.
const char *since_home(Mem *m, const char *rel) {
    Bytes b = {0};
    size_t n = strlen(rel);
    while (n >= 5 && !memcmp(rel + n - 5, ".star", 5)) n -= 5;
    for (size_t i = 0; i < n; i++) { const char c = rel[i]; PUSH(m, b, (uint8_t)((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c & 0x80 ? c : '_')); }
    return SAY(".relay-art/snap/%.*s", (int)b.n, b.n ? (const char *)b.p : "");
}
static const char *list_of(Mem *m, const char *rel) { return SAY("%s/snaps.json", since_home(m, rel)); }
static const char *text_of(Mem *m, const Json *j) { return j->kind == JSON_TEXT && !memchr(j->text, 0, j->n) ? SAY("%.*s", (int)j->n, j->text) : NULL; }
/// Of what somebody else wrote only paths that stay where they are: no folder above, none from the top; and nothing of git's own, which runs what lies there.
static bool stays(const char *p) {
    if (!*p || *p == '/') return false;
    for (const char *q = p; *q;) { const size_t n = strcspn(q, "/"); if ((n == 2 && !memcmp(q, "..", 2)) || (n == 4 && !strncasecmp(q, ".git", 4))) return false; q += n; while (*q == '/') q++; }
    return true;
}
static bool one_of(Mem *m, const Json *j, SinceVersion *out) {
    *out = (SinceVersion){.label = text_of(m, json_get(j, "label")), .said = json_get(j, "said")->kind == JSON_TRUE};
    const Json *l = json_get(j, "files");
    if (!json_u64(json_get(j, "id"), &out->id) || !out->id || l->kind != JSON_LIST || !l->n || l->n > FILES) return false;
    for (size_t i = 0; i < l->n; i++) {
        const Json *o = json_at(l, i);
        SinceFile f = {.path = text_of(m, json_at(o, 0)), .sum = text_of(m, json_at(o, 1)), .there = json_at(o, 3)->kind == JSON_TRUE};
        if (!f.path || !f.sum || !stays(f.path) || !json_u64(json_at(o, 2), &f.size)) return false;
        PUSH(m, out->files, f);
    }
    return true;
}
/// All that are in the list, of whatever file has this folder: `a/b.star` and `a_b.star` share one.
static bool all_of(Mem *m, const char *root, const char *rel, SinceVersions *out, const char **why) {
    Json j;
    bool is;
    *out = (SinceVersions){0};
    if (!folder_json(m, root, list_of(m, rel), true, &j, &is, why)) return false;
    // What an older version of the tool kept there, or somebody spoilt, is none.
    for (size_t i = 0; is && i < j.n; i++) { SinceVersion v; if (one_of(m, json_at(&j, i), &v)) PUSH(m, *out, v); }
    return true;
}
bool since_versions(Mem *m, const char *root, const char *rel, SinceVersions *out, const char **why) {
    SinceVersions all;
    *out = (SinceVersions){0};
    if (!all_of(m, root, rel, &all, why)) return false;
    for (size_t i = 0; i < all.n; i++) if (!strcmp(all.p[i].files.p[0].path, rel)) PUSH(m, *out, all.p[i]);
    return true;
}
bool since_same(const SinceFiles *a, const SinceFiles *b) {
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) if (strcmp(a->p[i].path, b->p[i].path) || strcmp(a->p[i].sum, b->p[i].sum)) return false;
    return true;
}
const char *since_titled(Mem *m, const SinceVersion *v) { return v->label ? SAY("%llu %s", (unsigned long long)v->id, v->label) : SAY("%llu", (unsigned long long)v->id); }
const char *since_listed(Mem *m, const SinceVersions *l, bool named) { const char *o = ""; for (size_t i = 0; i < l->n; i++) if (!named || l->p[i].label) o = SAY("%s%s%s", o, *o ? ", " : "", since_titled(m, &l->p[i])); return o; }
const SinceVersion *since_named(Mem *m, const SinceVersions *l, const char *name) {
    for (size_t i = l->n; i; i--) if (l->p[i - 1].label && !strcmp(l->p[i - 1].label, name)) return &l->p[i - 1];
    for (size_t i = l->n; i; i--) if (!strcmp(SAY("%llu", (unsigned long long)l->p[i - 1].id), name) || !strcmp(since_titled(m, &l->p[i - 1]), name)) return &l->p[i - 1];
    return NULL;
}
static const char *sum_of(Mem *m, const Bytes *b) {
    blake3_hasher h;
    uint8_t s[16];
    Bytes o = {0};
    blake3_hasher_init(&h);
    if (b->n) blake3_hasher_update(&h, b->p, b->n);
    blake3_hasher_finalize(&h, s, sizeof s);
    for (size_t i = 0; i < sizeof s; i++) { const char *x = SAY("%02x", s[i]); bytes_put(m, &o, x, 2); }
    return SAY("%.*s", (int)o.n, (const char *)o.p);
}
static bool write_all(Mem *m, const char *root, const char *rel, const SinceVersions *l, const char **why) {
    Doc *all = stuff_doc_list(m);
    for (size_t i = 0; i < l->n; i++) {
        const SinceVersion *v = &l->p[i];
        Doc *o = stuff_doc_object(m), *files = stuff_doc_list(m);
        stuff_doc_set(m, o, "id", stuff_doc_whole(m, v->id));
        if (v->label) stuff_doc_set(m, o, "label", stuff_doc_text(m, v->label));
        if (v->said) stuff_doc_set(m, o, "said", stuff_doc_true(m, true));
        for (size_t k = 0; k < v->files.n; k++) {
            const SinceFile *f = &v->files.p[k];
            Doc *x = stuff_doc_list(m);
            stuff_doc_add(m, x, stuff_doc_text(m, f->path));
            stuff_doc_add(m, x, stuff_doc_text(m, f->sum));
            stuff_doc_add(m, x, stuff_doc_whole(m, f->size));
            stuff_doc_add(m, x, stuff_doc_true(m, f->there));
            stuff_doc_add(m, files, x);
        }
        stuff_doc_set(m, o, "files", files);
        stuff_doc_add(m, all, o);
    }
    // They are nobody's business but this worktree's: a build must not show in `git status`. Who wants them there writes another text into it.
    static const char OWN[] = ".relay-art/snap/.gitignore";
    Bytes had;
    const char *no;
    if (!folder_read(m, root, OWN, &had, &no) && !folder_write(m, root, OWN, "*\n", 2, why)) return false;
    const Bytes b = folder_text(m, all);
    return folder_write(m, root, list_of(m, rel), b.p, b.n, why);
}
static const char *dir_of(Mem *m, const char *rel, const SinceVersion *v) { return SAY("%s/%llu", since_home(m, rel), (unsigned long long)v->id); }
/// Takes a version's files away, each by its name, and the folders that are empty then.
static void drop(Mem *m, const char *root, const char *rel, const SinceVersion *v) {
    const char *dir = dir_of(m, rel, v), *real, *why;
    for (size_t i = 0; i <= v->files.n; i++) {
        const char *p = i < v->files.n ? v->files.p[i].path : TOML;
        if (!folder_inside(m, root, SAY("%s/%s", dir, p), &real, &why)) continue;
        unlink(real);
        for (size_t n = strlen(p); n; n--) if (p[n - 1] == '/' && folder_inside(m, root, SAY("%s/%.*s", dir, (int)(n - 1), p), &real, &why)) rmdir(real);
    }
    if (folder_inside(m, root, dir, &real, &why)) rmdir(real);
}
static uint64_t bytes_of(const SinceVersions *l) {
    uint64_t all = 0;
    for (size_t i = 0; i < l->n; i++) for (size_t k = 0; k < l->p[i].files.n; k++) {
        const SinceFile *f = &l->p[i].files.p[k];
        bool had = !f->there;
        for (size_t q = 0; q < i && !had; q++) for (size_t w = 0; w < l->p[q].files.n && !had; w++) had = l->p[q].files.p[w].there && !strcmp(l->p[q].files.p[w].sum, f->sum);
        if (!had) all += f->size;
    }
    return all;
}
/// The oldest go that nobody named, but never the last two: this one and the one before.
static void thin(Mem *m, const char *root, const char *rel, SinceVersions *l) {
    for (;;) {
        size_t plain = 0, named = 0, at = l->n;
        for (size_t i = 0; i < l->n; i++) { if (l->p[i].label) named++; else plain++; }
        const bool full = bytes_of(l) > ALL;
        if (plain <= UNNAMED && named <= NAMED && !full) return;
        const bool of_named = named > NAMED;
        for (size_t i = 0; i + 2 < l->n && at == l->n; i++) if (of_named == (l->p[i].label != NULL)) at = i;
        if (at == l->n) return;
        drop(m, root, rel, &l->p[at]);
        for (size_t i = at; i + 1 < l->n; i++) l->p[i] = l->p[i + 1];
        l->n--;
    }
}
static bool files_now(Mem *m, const char *root, const BodyNames *names, SinceFiles *out, const char **why) {
    *out = (SinceFiles){0};
    for (size_t i = 0; i < names->n && out->n < FILES; i++) {
        SinceFile f = {.path = names->p[i], .sum = "none"};
        bool twice = !stays(f.path);
        for (size_t k = 0; k < out->n; k++) twice |= !strcmp(out->p[k].path, f.path);
        if (twice && i) continue;
        const char *no;
        Mem own;
        Bytes b;
        mem_open(&own);
        if (!twice && folder_read(&own, root, f.path, &b, &no)) { f.sum = sum_of(m, &b); f.size = b.n; f.there = b.n <= LARGEST; }
        else if (!i) { *why = twice ? SAY("%s: say it by its path in the worktree", f.path) : SAY("%s", no); mem_close(&own); return false; }
        mem_close(&own);
        PUSH(m, *out, f);
    }
    return true;
}
/// Puts today's file into a version: by another name for the one an older version has, or as a copy.
static bool store(Mem *m, const char *root, const char *rel, const SinceVersions *l, const SinceVersion *v, const SinceFile *f, const char **why) {
    const char *to = SAY("%s/%s", dir_of(m, rel, v), f->path), *into, *from, *no;
    if (folder_make(m, root, to, &into, &no) && folder_inside(m, root, to, &into, &no)) for (size_t i = l->n; i; i--) for (size_t k = 0; k < l->p[i - 1].files.n; k++) {
        const SinceFile *x = &l->p[i - 1].files.p[k];
        if (!x->there || strcmp(x->sum, f->sum) || !folder_inside(m, root, SAY("%s/%s", dir_of(m, rel, &l->p[i - 1]), x->path), &from, &no)) continue;
        // Whoever changed the old one by hand changed what it is a name of.
        struct stat s;
        if (stat(from, &s) || (uint64_t)s.st_size != f->size) continue;
        unlink(into);
        if (!link(from, into)) return true;
    }
    Mem own;
    Bytes b;
    mem_open(&own);
    bool ok = folder_read(&own, root, f->path, &b, &no);
    if (ok) ok = folder_write(&own, root, to, b.p, b.n, &no);
    if (!ok) *why = SAY("%s", no);
    mem_close(&own);
    return ok;
}
static bool keep_(Mem *m, const char *root, const char *rel, const SinceFiles *files, const char *label, bool said, SinceVersion *out, const char **why) {
    SinceVersions l;
    if (!all_of(m, root, rel, &l, why)) return false;
    size_t at = 0;
    while (at < l.n && !since_same(&l.p[at].files, files)) at++;
    SinceVersion v = {.files = *files};
    if (at < l.n) { v = l.p[at]; for (size_t i = at; i + 1 < l.n; i++) l.p[i] = l.p[i + 1]; l.n--; }
    else {
        for (size_t i = 0; i < l.n; i++) v.id = l.p[i].id > v.id ? l.p[i].id : v.id;
        v.id++;
        for (size_t i = 0; i < files->n; i++) if (files->p[i].there && !store(m, root, rel, &l, &v, &files->p[i], why)) { drop(m, root, rel, &v); return false; }
    }
    // A name is one version's: it goes along to the one that is called so now.
    if (label) { for (size_t i = 0; i < l.n; i++) if (l.p[i].label && !strcmp(l.p[i].label, label)) l.p[i].label = NULL; v.label = label; }
    v.said |= said;
    PUSH(m, l, v);
    thin(m, root, rel, &l);
    *out = v;
    return write_all(m, root, rel, &l, why);
}
bool since_keep(Mem *m, const char *root, const char *rel, const BodyNames *files, const char *label, bool said, SinceVersion *out, const char **why) {
    SinceFiles now;
    SinceVersions l;
    if (!files_now(m, root, files, &now, why) || !since_versions(m, root, rel, &l, why)) return false;
    // As it is after most calls: nothing is written.
    if (l.n) { *out = l.p[l.n - 1]; if (since_same(&out->files, &now) && (!said || out->said) && (!label || (out->label && !strcmp(out->label, label)))) return true; }
    int held;
    // Two at once: the second reads what the first wrote.
    if (!folder_hold(m, root, list_of(m, rel), &held, why)) return false;
    const bool ok = keep_(m, root, rel, &now, label, said, out, why);
    folder_let(held);
    return ok;
}
void since_note(const char *root, const char *rel, const BodyNames *files) {
    Mem own;
    SinceVersion v;
    const char *why;
    mem_open(&own);
    since_keep(&own, root, rel, files, NULL, false, &v, &why);
    mem_close(&own);
}
bool since_lies(Mem *m, const char *root, const char *rel, const SinceVersion *v, const char **dir, const char **why) {
    const char *at = dir_of(m, rel, v), *no;
    for (size_t i = 0; i < v->files.n; i++) {
        const SinceFile *f = &v->files.p[i];
        Mem own;
        Bytes b;
        if (!strcmp(f->sum, "none")) continue;
        if (!f->there) { *why = SAY("version %s cannot be made again: its %s was too large to keep (%llu MB)", since_titled(m, v), f->path, (unsigned long long)(f->size >> 20)); return false; }
        mem_open(&own);
        const bool is = folder_read(&own, root, SAY("%s/%s", at, f->path), &b, &no), same = is && !strcmp(sum_of(&own, &b), f->sum);
        mem_close(&own);
        if (!same) { *why = SAY("version %s cannot be made again: %s/%s %s", since_titled(m, v), at, f->path, is ? "was changed by hand" : "is gone"); return false; }
    }
    // Both are made under the rules of today.
    Bytes b;
    const char *real;
    if (folder_read(m, root, TOML, &b, &no)) { if (!folder_write(m, root, SAY("%s/%s", at, TOML), b.p, b.n, why)) return false; }
    else if (folder_inside(m, root, SAY("%s/%s", at, TOML), &real, &no)) unlink(real);
    return folder_inside(m, root, at, dir, why);
}
bool since_restore(Mem *m, const char *root, const char *rel, const SinceVersion *v, BodyNames *wrote, const char **why) {
    const char *dir, *no;
    // Nothing is written before all of it is known to be there.
    if (!since_lies(m, root, rel, v, &dir, why)) return false;
    for (size_t i = 0; i < v->files.n; i++) {
        const SinceFile *f = &v->files.p[i];
        Bytes b, was;
        if (!f->there) continue;
        if (!folder_read(m, root, SAY("%s/%s", dir_of(m, rel, v), f->path), &b, why)) return false;
        if (folder_read(m, root, f->path, &was, &no) && was.n == b.n && (!b.n || !memcmp(was.p, b.p, b.n))) continue;
        if (!folder_write(m, root, f->path, b.p, b.n, why)) return false;
        PUSH(m, *wrote, f->path);
    }
    return true;
}
