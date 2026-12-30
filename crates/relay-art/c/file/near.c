// What to say of a file that is not there: the one that was meant, or what there is beside it.
#include "file/near.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

enum { LONGEST = 128, LOOKED = 4000, SHOWN = 6 };
/// How many letters are to be put in, left out, changed or turned round, large and small alike.
static size_t slips(const char *a, const char *b) {
    const size_t n = strlen(a), m = strlen(b);
    if (n > LONGEST || m > LONGEST) return SIZE_MAX;
    size_t rows[3][LONGEST + 1], *last = rows[0], *row = rows[1], *next = rows[2];
    for (size_t j = 0; j <= m; j++) row[j] = last[j] = j;
    for (size_t i = 0; i < n; i++) {
        next[0] = i + 1;
        for (size_t j = 0; j < m; j++) {
            const int x = tolower((unsigned char)a[i]), y = tolower((unsigned char)b[j]);
            size_t d = row[j] + (x != y);
            if (next[j] + 1 < d) d = next[j] + 1;
            if (row[j + 1] + 1 < d) d = row[j + 1] + 1;
            if (i && j && x == tolower((unsigned char)b[j - 1]) && tolower((unsigned char)a[i - 1]) == y && last[j - 1] + 1 < d) d = last[j - 1] + 1;
            next[j + 1] = d;
        }
        size_t *const was = last;
        last = row; row = next; next = was;
    }
    return row[m];
}
static const char *ending(const char *name) { const char *dot = strrchr(name, '.'); return dot && dot != name ? dot : ""; }
static bool alike(const char *a, const char *b) { while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; } return !*a && !*b; }
static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
const char *file_near(Mem *m, const char *path, const char *said) {
    LIST(char *, Names);
    Names all = {0};
    const char *cut = strrchr(path, '/'), *own = strrchr(said, '/');
    const size_t before = own ? (size_t)(own + 1 - said) : 0;
    const char *want = cut ? cut + 1 : path;
    size_t cap = 0;
    char *folder = mem_grow(m, NULL, &cap, strlen(path) + 2, 1), *o;
    struct stat s;
    if (!stat(path, &s) || !*want) return "";
    if (!cut) memcpy(folder, ".", 2);
    else { const size_t n = cut == path ? 1 : (size_t)(cut - path); memcpy(folder, path, n); folder[n] = 0; }
    enum { ROOM_ = 1024 };
    cap = 0;
    o = mem_grow(m, NULL, &cap, ROOM_, 1);
    *o = 0;
    DIR *d = opendir(folder);
    if (!d) {
        if (before > 1 && before < ROOM_ / 2) snprintf(o, ROOM_, ": there is no folder %.*s", (int)(before - 1), said);
        return o;
    }
    for (const struct dirent *e; all.n < LOOKED && (e = readdir(d));) {
        if (*e->d_name == '.' || strlen(e->d_name) > LONGEST) continue;
        size_t room = 0;
        char *name = mem_grow(m, NULL, &room, strlen(e->d_name) + 1, 1);
        memcpy(name, e->d_name, strlen(e->d_name) + 1);
        PUSH(m, all, name);
    }
    closedir(d);
    if (before > ROOM_ / 2) return o;
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_name);
    // The nearest name; of another ending only when all before it is the same.
    const char *best = NULL;
    size_t least = SIZE_MAX;
    const size_t stem = strlen(want) - strlen(ending(want));
    for (size_t i = 0; i < all.n; i++) {
        const char *name = AT(all, i);
        const bool same = alike(ending(name), ending(want)), twin = strlen(name) - strlen(ending(name)) == stem && !strncmp(name, want, stem);
        const size_t n = twin ? 1 : slips(name, want), most = stem < 3 ? 1 : (stem + 2) / 3;
        if ((!same && !twin) || n > most || n >= least) continue;
        best = name; least = n;
    }
    if (best) { snprintf(o, ROOM_, "; did you mean %.*s%s?", (int)before, said, best); return o; }
    size_t shown = 0, more = 0, at = 0;
    for (size_t i = 0; i < all.n; i++) {
        const char *name = AT(all, i);
        if (!alike(ending(name), ending(want))) continue;
        if (shown == SHOWN) { more++; continue; }
        const int n = snprintf(o + at, ROOM_ - at, "%s%s", shown ? ", " : before ? "; beside it there is " : "; there is ", name);
        if (n < 0 || (size_t)n >= ROOM_ - at) { o[at] = 0; break; }
        at += (size_t)n; shown++;
    }
    if (more && at < ROOM_ - 40) snprintf(o + at, ROOM_ - at, " and %zu more", more);
    return o;
}
