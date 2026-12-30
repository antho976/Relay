// The programs the card runs, made of the shaders in gpu/glsl by its build.sh. One for a picture with other things in it differs from the first
// of its kind in a few words, which others.bin has. The driver makes them ready when a picture first needs them, and what it made may be kept
// in a folder.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "gpu/in.h"
#include "other/blake3/blake3.h"

#define A static _Alignas(4) const unsigned char
A f_paths[] = {
#embed "glsl/spirv/paths.spv"
};
A f_scouting[] = {
#embed "glsl/spirv/scouting.spv"
};
A f_parted[] = {
#embed "glsl/spirv/parted.spv"
};
A f_joined[] = {
#embed "glsl/spirv/joined.spv"
};
A f_kept[] = {
#embed "glsl/spirv/kept.spv"
};
A f_wanting[] = {
#embed "glsl/spirv/wanting.spv"
};
A f_telling[] = {
#embed "glsl/spirv/telling.spv"
};
A f_resolve[] = {
#embed "glsl/spirv/resolve.spv"
};
A f_settle[] = {
#embed "glsl/spirv/settle.spv"
};
A f_ready[] = {
#embed "glsl/spirv/ready.spv"
};
A f_over[] = {
#embed "glsl/spirv/over.spv"
};
A f_spread[] = {
#embed "glsl/spirv/spread.spv"
};
A f_graven[] = {
#embed "glsl/spirv/graven.spv"
};
A f_apart_from[] = {
#embed "glsl/spirv/apart_from.spv"
};
A f_near[] = {
#embed "glsl/spirv/near.spv"
};
A f_level[] = {
#embed "glsl/spirv/level.spv"
};
A f_given[] = {
#embed "glsl/spirv/given.spv"
};
A f_mist_around[] = {
#embed "glsl/spirv/mist_around.spv"
};
A f_mist_on[] = {
#embed "glsl/spirv/mist_on.spv"
};
A f_mist_eye[] = {
#embed "glsl/spirv/mist_eye.spv"
};
A f_mist_down[] = {
#embed "glsl/spirv/mist_down.spv"
};
A f_mist_even[] = {
#embed "glsl/spirv/mist_even.spv"
};
A f_goes_boxes[] = {
#embed "glsl/spirv/goes_boxes.spv"
};
A f_hair_boxes[] = {
#embed "glsl/spirv/hair_boxes.spv"
};
A f_far_down[] = {
#embed "glsl/spirv/far_down.spv"
};
A f_motes[] = {
#embed "glsl/spirv/motes.spv"
};
A f_relief[] = {
#embed "glsl/spirv/relief.spv"
};
A others[] = {
#embed "glsl/spirv/others.bin"
};
A from[] = {
#embed "glsl/spirv/from.txt"
};
static const struct { const unsigned char *p; size_t n; } whole_[PIPES] = {
    [PIPE_PATHS] = {f_paths, sizeof f_paths},
    [PIPE_SCOUTS] = {f_scouting, sizeof f_scouting},
    [PIPE_PARTED] = {f_parted, sizeof f_parted},
    [PIPE_JOINED] = {f_joined, sizeof f_joined},
    [PIPE_KEPT] = {f_kept, sizeof f_kept},
    [PIPE_WANTING] = {f_wanting, sizeof f_wanting},
    [PIPE_TELLING] = {f_telling, sizeof f_telling},
    [PIPE_RESOLVE] = {f_resolve, sizeof f_resolve},
    [PIPE_SETTLE] = {f_settle, sizeof f_settle},
    [PIPE_READY] = {f_ready, sizeof f_ready},
    [PIPE_OVER] = {f_over, sizeof f_over},
    [PIPE_SPREAD] = {f_spread, sizeof f_spread},
    [PIPE_GRAVEN] = {f_graven, sizeof f_graven},
    [PIPE_APART] = {f_apart_from, sizeof f_apart_from},
    [PIPE_NEAR] = {f_near, sizeof f_near},
    [PIPE_LEVEL] = {f_level, sizeof f_level},
    [PIPE_OUT] = {f_given, sizeof f_given},
    [PIPE_MIST_AROUND] = {f_mist_around, sizeof f_mist_around},
    [PIPE_MIST_ON] = {f_mist_on, sizeof f_mist_on},
    [PIPE_MIST_EYE] = {f_mist_eye, sizeof f_mist_eye},
    [PIPE_MIST_DOWN] = {f_mist_down, sizeof f_mist_down},
    [PIPE_MIST_EVEN] = {f_mist_even, sizeof f_mist_even},
    [PIPE_GOES_BOXES] = {f_goes_boxes, sizeof f_goes_boxes},
    [PIPE_HAIR_BOXES] = {f_hair_boxes, sizeof f_hair_boxes},
    [PIPE_FAR_DOWN] = {f_far_down, sizeof f_far_down},
    [PIPE_MOTES] = {f_motes, sizeof f_motes},
    [PIPE_RELIEF] = {f_relief, sizeof f_relief},
};
const GpuPipe gpu_pipes[PIPES] = {
    [PIPE_PATHS] = {"paths", 64, 50000.},
    [PIPE_SCOUTS] = {"scouting", 64, 2000.},
    [PIPE_PARTED] = {"parted", 64, 2000.},
    [PIPE_JOINED] = {"joined", 64, 2000.},
    [PIPE_KEPT] = {"kept", 64, 2000.},
    [PIPE_WANTING] = {"wanting", 64, 2000.},
    [PIPE_TELLING] = {"telling", 64, 2000.},
    [PIPE_RESOLVE] = {"resolve", 64, 2000.},
    [PIPE_SETTLE] = {"settle", 64, 2000.},
    [PIPE_READY] = {"ready", 64, 2000.},
    [PIPE_OVER] = {"over", 64, 2000.},
    [PIPE_SPREAD] = {"spread", 64, 2000.},
    [PIPE_GRAVEN] = {"graven", 64, 2000.},
    [PIPE_APART] = {"apart_from", 64, 2000.},
    [PIPE_NEAR] = {"near", 64, 2000.},
    [PIPE_LEVEL] = {"level", 64, 2000.},
    [PIPE_OUT] = {"given", 64, 2000.},
    [PIPE_MIST_AROUND] = {"mist_around", 8, 5.},
    [PIPE_MIST_ON] = {"mist_on", 8, 5.},
    [PIPE_MIST_EYE] = {"mist_eye", 16, 200.},
    [PIPE_MIST_DOWN] = {"mist_down", 64, 2000.},
    [PIPE_MIST_EVEN] = {"mist_even", 64, 2000.},
    [PIPE_GOES_BOXES] = {"goes_boxes", 64, 2000.},
    [PIPE_HAIR_BOXES] = {"hair_boxes", 64, 2000.},
    [PIPE_FAR_DOWN] = {"far_down", 64, 1000.},
    [PIPE_MOTES] = {"motes", 8, 200.},
    [PIPE_RELIEF] = {"relief", 64, 2000.},
};

/// What asks nothing of the air is the same whether there is some or not, and the cleaning asks nothing at all.
uint32_t gpu_alike(Pipe p, uint32_t with) {
    switch (p) {
        case PIPE_RELIEF: return with & ~(uint32_t)(WITH_AIR | WITH_SKY | WITH_GLOWS);
        case PIPE_FAR_DOWN: return with & WITH_GOING;
        // Only an eye sees the sky as finely as its picture is.
        case PIPE_MIST_AROUND: case PIPE_MIST_ON: case PIPE_MIST_EYE: case PIPE_MOTES: return with & ~(uint32_t)WITH_SKY;
        case PIPE_GOES_BOXES: return WITH_GOING;
        case PIPE_MIST_DOWN: return with & WITH_AIR;
        case PIPE_PATHS: case PIPE_SCOUTS: return with;
        default: return 0;
    }
}
static uint32_t word(const unsigned char *p, size_t n, size_t i) {
    uint32_t w;
    if (i >= n / 4) give_up("programs that are not whole");
    memcpy(&w, p + i * 4, 4);
    return w;
}
Ids gpu_words(Mem *m, Pipe p, uint32_t with) {
    // Its own part of `others`, if it has one: which one it is nearest to, that one's own part, and so on to the whole one.
    size_t part[WITHS], n = 0;
    for (;;) {
        size_t found = 0;
        for (size_t i = 0; i < sizeof others / 4;) {
            uint32_t many = word(others, sizeof others, i + 3);
            if (word(others, sizeof others, i) == (uint32_t)p && word(others, sizeof others, i + 1) == with) found = i + 1;
            i += 4 + 2 * (size_t)many;
        }
        if (!found) break;
        SPOT(part, n++) = found - 1;
        with = word(others, sizeof others, found + 1);
    }
    Ids out = {0};
    SIZED(m, out, whole_[p].n / 4);
    memcpy(out.p, whole_[p].p, out.n * 4);
    while (n--) for (size_t i = part[n] + 4, k = word(others, sizeof others, part[n] + 3); k--; i += 2) AT(out, word(others, sizeof others, i)) = word(others, sizeof others, i + 1);
    return out;
}

// ------------------------------------------------------------------ kept from one run to the next
static pthread_mutex_t where = PTHREAD_MUTEX_INITIALIZER;
static char folder[4096];
void gpu_keep_in(const char *dir) {
    pthread_mutex_lock(&where);
    if (snprintf(folder, sizeof folder, "%s", dir ? dir : "") >= (int)sizeof folder) folder[0] = 0;
    pthread_mutex_unlock(&where);
}
static void cache_open(Vk *v, GpuPipes *p, Mem *m) {
    char path[4096 + 128];
    GpuKey k = gpu_key(from, sizeof from, NULL, 0);
    pthread_mutex_lock(&where);
    bool is = folder[0] != 0;
    int n = snprintf(path, sizeof path, "%s/card_%u_%u-%02x%02x%02x%02x%02x%02x%02x%02x", folder, v->vendor, v->model, k.b[0], k.b[1], k.b[2], k.b[3], k.b[4], k.b[5], k.b[6], k.b[7]);
    pthread_mutex_unlock(&where);
    if (!is || n <= 0 || n >= (int)sizeof path) return;
    bytes_put(m, &p->file, path, (size_t)n + 1);
    // Its first 32 bytes are the BLAKE3 of the rest: what is read is what was written, whole. Whose it is the driver looks.
    Mem own;
    mem_open(&own);
    Bytes b = {0};
    Wrong w;
    bool good = file_load(&own, path, (size_t)1 << 30, &b, &w) && b.n > 32;
    if (good) { GpuKey sum = gpu_key(b.p + 32, b.n - 32, NULL, 0); good = !memcmp(&sum, b.p, 32); }
    VkPipelineCacheCreateInfo ask = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, .initialDataSize = good ? b.n - 32 : 0, .pInitialData = good ? b.p + 32 : NULL};
    if (v->CreatePipelineCache(v->own, &ask, NULL, &p->cache) != VK_SUCCESS) p->cache = VK_NULL_HANDLE;
    mem_close(&own);
}
/// Those of other programs go, but for a few: another build of this may be running beside it.
static void older_gone(Mem *m, const char *file) {
    typedef struct { struct timespec at; char *path; } Old;
    LIST(Old, Olds);
    const char *name = strrchr(file, '/') + 1;
    Bytes dir = {0};
    bytes_put(m, &dir, file, (size_t)(name - file) - 1);
    PUSH(m, dir, (uint8_t)0);
    DIR *d = opendir((const char *)dir.p);
    if (!d) return;
    Olds all = {0};
    for (struct dirent *e; (e = readdir(d));) {
        if (strncmp(e->d_name, "card_", 5) || !strcmp(e->d_name, name)) continue;
        Bytes path = {0};
        bytes_put(m, &path, dir.p, dir.n - 1);
        PUSH(m, path, (uint8_t)'/');
        bytes_put(m, &path, e->d_name, strlen(e->d_name) + 1);
        struct stat s;
        if (!stat((const char *)path.p, &s) && S_ISREG(s.st_mode)) PUSH(m, all, (Old){file_used((const char *)path.p, &s), (char *)path.p});
    }
    closedir(d);
    for (size_t i = 0; i < all.n; i++) {
        size_t newer = 0;
        for (size_t j = 0; j < all.n; j++) {
            struct timespec a = all.p[j].at, b = all.p[i].at;
            newer += a.tv_sec != b.tv_sec ? a.tv_sec > b.tv_sec : a.tv_nsec != b.tv_nsec ? a.tv_nsec > b.tv_nsec : j < i;
        }
        if (newer >= 3) unlink(all.p[i].path);
    }
}
/// The folders a file lies in, made where they are not there.
static void in_folder(char *path) { for (char *c = path + 1; *c; c++) if (*c == '/') { *c = 0; (void)mkdir(path, 0777); *c = '/'; } }
void gpu_keep(const Vk *v, GpuPipes *p) {
    if (!p->new || !p->cache || !p->file.n || !vk_well(v)) return;
    p->new = false;
    Mem own;
    mem_open(&own);
    size_t n = 0;
    Bytes b = {0};
    Wrong w;
    if (v->GetPipelineCacheData(v->own, p->cache, &n, NULL) == VK_SUCCESS && n) {
        SIZED(&own, b, n + 32);
        if (v->GetPipelineCacheData(v->own, p->cache, &n, b.p + 32) == VK_SUCCESS && n <= b.n - 32) {
            GpuKey sum = gpu_key(b.p + 32, n, NULL, 0);
            memcpy(b.p, &sum, 32);
            older_gone(&own, (const char *)p->file.p);
            in_folder((char *)p->file.p);
            // That it cannot be written costs the next run its seconds and no more.
            (void)file_save((const char *)p->file.p, b.p, n + 32, &w);
        }
    }
    mem_close(&own);
}

// ------------------------------------------------------------------ made ready
void gpu_pipes_open(Vk *v, GpuPipes *p, Mem *m) {
    *p = (GpuPipes){.scene = vk_layout(v, GPU_SCENE + 1, true), .film = vk_layout(v, GPU_FILM, false), .cleans = vk_layout(v, GPU_CLEANS, false)};
    p->paths = vk_both(v, p->scene, p->film);
    p->clean = vk_both(v, p->scene, p->cleans);
    if (vk_well(v)) cache_open(v, p, m);
}
void gpu_pipes_close(Vk *v, GpuPipes *p) {
    if (!v->own) return;
    for (int i = 0; i < PIPES; i++) for (int k = 0; k < WITHS; k++) if (p->made[i][k]) v->DestroyPipeline(v->own, p->made[i][k], NULL);
    if (p->cache) v->DestroyPipelineCache(v->own, p->cache, NULL);
    if (p->paths) v->DestroyPipelineLayout(v->own, p->paths, NULL);
    if (p->clean) v->DestroyPipelineLayout(v->own, p->clean, NULL);
    if (p->scene) v->DestroyDescriptorSetLayout(v->own, p->scene, NULL);
    if (p->film) v->DestroyDescriptorSetLayout(v->own, p->film, NULL);
    if (p->cleans) v->DestroyDescriptorSetLayout(v->own, p->cleans, NULL);
    *p = (GpuPipes){0};
}
typedef struct { const Vk *v; const GpuPipes *p; struct { Pipe pipe; uint32_t with; VkPipeline it; VkResult what; } all[PIPES]; } Making;
static void make(void *of, size_t from_, size_t to) {
    Making *w = of;
    for (size_t i = from_; i < to; i++) {
        __auto_type o = &SPOT(w->all, i);
        bool clean = o->pipe >= PIPE_RESOLVE && o->pipe <= PIPE_OUT;
        Mem own;
        mem_open(&own);
        Ids words = gpu_words(&own, o->pipe, o->with);
        o->it = vk_program(w->v, w->p->cache, clean ? w->p->clean : w->p->paths, words.p, words.n, gpu_pipes[o->pipe].entry, &o->what);
        mem_close(&own);
    }
}
void gpu_ready(Vk *v, GpuPipes *p, const Pipe *all, size_t n, uint32_t with, unsigned threads) {
    if (!vk_well(v)) return;
    Making w = {.v = v, .p = p};
    size_t m = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t k = gpu_alike(all[i], with);
        bool there = p->made[all[i]][k];
        for (size_t j = 0; j < m; j++) there |= w.all[j].pipe == all[i];
        if (there) continue;
        SPOT(w.all, m).pipe = all[i];
        SPOT(w.all, m++).with = k;
    }
    share(m, 1, threads, make, &w);
    for (size_t i = 0; i < m; i++) {
        if (!w.all[i].it) { vk_fault(v, "the program `%s` could not be made ready: %s", gpu_pipes[w.all[i].pipe].entry, vk_words(w.all[i].what)); continue; }
        p->made[w.all[i].pipe][w.all[i].with] = w.all[i].it;
        p->new = true;
    }
}
VkPipeline gpu_get(Vk *v, GpuPipes *p, Pipe pipe, uint32_t with) {
    gpu_ready(v, p, &pipe, 1, with, 1);
    return p->made[pipe][gpu_alike(pipe, with)];
}
