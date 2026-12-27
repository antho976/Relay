// What a target is given once more, file by file: `play <file or folder> ..`. Under it is any one target; for check.sh, and to look at a find
// under another checker than it was found with. A target that does not come back is stopped by whoever plays it.
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include "fuzz/fuzz.h"
#include "file/bytes.h"

static size_t many;
static void play(const char *path) {
    struct stat s;
    if (stat(path, &s)) { printf("no %s\n", path); exit(1); }
    if (S_ISDIR(s.st_mode)) {
        DIR *d = opendir(path);
        if (!d) exit(1);
        for (struct dirent *e; (e = readdir(d));) {
            char at[4096];
            if (e->d_name[0] == '.') continue;
            if (snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) exit(1);
            play(at);
        }
        closedir(d);
        return;
    }
    Mem m;
    mem_open(&m);
    Bytes b = {0};
    Wrong w;
    if (!file_load(&m, path, (size_t)1 << 28, &b, &w)) { printf("%s\n", w.why); exit(1); }
    // In room of just its size, so that one byte past it is seen.
    uint8_t *own = malloc(b.n ? b.n : 1);
    if (!own) exit(1);
    copy(own, b.p, b.n);
    fprintf(stderr, "%s\n", path);           // the last one said is the one that did it
    LLVMFuzzerTestOneInput(own, b.n);
    free(own);
    mem_close(&m);
    many++;
}
int main(int n, char **a) {
    for (int i = 1; i < n; i++) play(a[i]);
    printf("%zu played\n", many);
    return !many;
}
