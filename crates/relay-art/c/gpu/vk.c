// See vk.h.
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "gpu/vk.h"

/// Buffers up to this large share pieces of memory of this size; each begins at a multiple of UNIT in one.
enum { PIECE = 64 << 20, SMALL = 8 << 20, UNIT = 256, POST = 1 << 20 };
/// So much on its way to the card at once, and so much room trees are grown in at once: more goes one after another.
#define POSTED ((uint64_t)128 << 20)
#define GROWN ((uint64_t)256 << 20)
/// How long one short piece of work may take before the card is thought to be lost, and how long is waited for it at the end.
#define STUCK 20.
/// So many times as long for a driver that is all processor: it makes a program's own code when that first runs, a minute for the largest.
#define SOFT 30.
#define REST 5.

const char *vk_words(VkResult r) {
    switch ((int)r) {
        case VK_ERROR_OUT_OF_HOST_MEMORY: return "the program is out of memory";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "it ran out of memory";
        case VK_ERROR_DEVICE_LOST: return "it was lost";
        case VK_ERROR_INITIALIZATION_FAILED: return "it could not be made ready";
        case VK_ERROR_EXTENSION_NOT_PRESENT: return "it has not what was asked for";
        case VK_ERROR_FEATURE_NOT_PRESENT: return "it cannot do what was asked for";
        case VK_ERROR_TOO_MANY_OBJECTS: return "it has too many things already";
        case VK_ERROR_INCOMPATIBLE_DRIVER: return "its driver is of another kind";
        case VK_ERROR_INVALID_SHADER_NV: return "its driver took a program for broken";
        case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS: return "its memory is not where it was";
        case VK_ERROR_FRAGMENTATION: case VK_ERROR_FRAGMENTED_POOL: case VK_ERROR_OUT_OF_POOL_MEMORY: return "its memory is in too many pieces";
        default: return "it could not say what went wrong";
    }
}
bool vk_well(const Vk *v) { return !v->bad; }
void vk_fault(Vk *v, const char *how, ...) {
    if (v->bad) return;
    va_list a;
    va_start(a, how);
    vsnprintf(v->fault.why, sizeof v->fault.why, how, a);
    va_end(a);
    v->bad = true;
}
static bool ok(Vk *v, VkResult r) {
    if (r == VK_SUCCESS) return true;
    v->lost |= r == VK_ERROR_DEVICE_LOST;
    vk_fault(v, "%s (%d)", vk_words(r), (int)r);
    return false;
}

// ------------------------------------------------------------------ memory
void vk_memory(const Vk *v, uint64_t *whole, uint64_t *used) {
    VkPhysicalDeviceMemoryBudgetPropertiesEXT now = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 all = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = v->budgets ? &now : NULL};
    v->GetPhysicalDeviceMemoryProperties2(v->card, &all);
    const VkPhysicalDeviceMemoryProperties *p = &all.memoryProperties;
    *whole = (uint64_t)1 << 30;
    *used = 0;
    // Of like ones the last, as the Rust's `max_by_key`.
    int own = -1;
    for (uint32_t i = 0; i < p->memoryHeapCount; i++) if (p->memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT && (own < 0 || p->memoryHeaps[i].size >= p->memoryHeaps[own].size)) own = (int)i;
    if (own < 0) return;
    if (now.heapBudget[own]) { *whole = now.heapBudget[own]; *used = now.heapUsage[own]; } else *whole = p->memoryHeaps[own].size / 2;
}
/// Which kind of memory: one of `bits` that has all of `must` and as many of `wish` as there are, or -1.
static int type_of(const Vk *v, uint32_t bits, VkMemoryPropertyFlags must, VkMemoryPropertyFlags wish) {
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < v->memory.memoryTypeCount; i++) {
        VkMemoryPropertyFlags has = v->memory.memoryTypes[i].propertyFlags, want = pass ? must : must | wish;
        if (bits >> i & 1 && (has & want) == want) return (int)i;
    }
    return -1;
}
static bool piece_new(Vk *v, uint64_t bytes, uint32_t type, bool seen, bool own, uint32_t *at) {
    if (v->memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
        // More than is there is refused before it is taken from a game that runs.
        uint64_t whole, used;
        vk_memory(v, &whole, &used);
        if ((double)used + (double)bytes > (double)whole * .95) { ok(v, VK_ERROR_OUT_OF_DEVICE_MEMORY); return false; }
    }
    VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ask = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags, .allocationSize = bytes, .memoryTypeIndex = type};
    VkPiece p = {.type = type, .size = bytes, .own = own};
    if (!ok(v, v->AllocateMemory(v->own, &ask, NULL, &p.it))) return false;
    if (seen && !ok(v, v->MapMemory(v->own, p.it, 0, VK_WHOLE_SIZE, 0, &p.seen))) { v->FreeMemory(v->own, p.it, NULL); return false; }
    size_t i = 0;
    while (i < v->pieces.n && AT(v->pieces, i).it) i++;
    if (i == v->pieces.n) PUSH(&v->mem, v->pieces, (VkPiece){0});
    p.gaps = AT(v->pieces, i).gaps;
    p.gaps.n = 0;
    PUSH(&v->mem, p.gaps, (VkGap){0, (uint32_t)(bytes / UNIT)});
    AT(v->pieces, i) = p;
    *at = (uint32_t)i;
    return true;
}
/// Room in the first gap that has it, for something that begins at a multiple of `step`.
static bool gap_take(VkPiece *p, uint32_t many, uint32_t step, uint32_t *from, Mem *m) {
    for (size_t i = 0; i < p->gaps.n; i++) {
        VkGap g = AT(p->gaps, i);
        uint32_t at = (g.from + step - 1) / step * step, skip = at - g.from;
        if (g.many < skip || g.many - skip < many) continue;
        VkGap after = {at + many, g.many - skip - many};
        *from = at;
        if (skip && after.many) {
            PUSH(m, p->gaps, (VkGap){0});
            memmove(&AT(p->gaps, i) + 1, &AT(p->gaps, i), (p->gaps.n - 1 - i) * sizeof(VkGap));
            AT(p->gaps, i) = (VkGap){g.from, skip};
            AT(p->gaps, i + 1) = after;
        } else if (skip) AT(p->gaps, i) = (VkGap){g.from, skip};
        else if (after.many) AT(p->gaps, i) = after;
        else { memmove(&AT(p->gaps, i), &AT(p->gaps, i) + 1, (p->gaps.n - 1 - i) * sizeof(VkGap)); p->gaps.n--; }
        return true;
    }
    return false;
}
static void spot_give(Vk *v, VkSpot s) {
    VkPiece *p = &AT(v->pieces, s.piece);
    size_t i = 0;
    while (i < p->gaps.n && AT(p->gaps, i).from < s.from) i++;
    PUSH(&v->mem, p->gaps, (VkGap){0});
    VkGap *g = p->gaps.p;
    memmove(g + i + 1, g + i, (p->gaps.n - 1 - i) * sizeof *g);
    g[i] = (VkGap){s.from, s.many};
    if (i + 1 < p->gaps.n && g[i].from + g[i].many == g[i + 1].from) { g[i].many += g[i + 1].many; memmove(g + i + 1, g + i + 2, (p->gaps.n - i - 2) * sizeof *g); p->gaps.n--; }
    if (i > 0 && g[i - 1].from + g[i - 1].many == g[i].from) { g[i - 1].many += g[i].many; memmove(g + i, g + i + 1, (p->gaps.n - i - 1) * sizeof *g); p->gaps.n--; }
    if (p->gaps.n == 1 && g[0].many == p->size / UNIT) { v->FreeMemory(v->own, p->it, NULL); p->it = VK_NULL_HANDLE; }
}
static bool spot_for(Vk *v, const VkMemoryRequirements *need, int type, bool seen, VkSpot *out) {
    uint64_t bytes = (need->size + UNIT - 1) / UNIT * UNIT;
    uint32_t step = (uint32_t)((need->alignment + UNIT - 1) / UNIT);
    if (bytes / UNIT > UINT32_MAX) { ok(v, VK_ERROR_OUT_OF_DEVICE_MEMORY); return false; }
    *out = (VkSpot){.many = (uint32_t)(bytes / UNIT)};
    if (bytes <= SMALL) for (size_t i = 0; i < v->pieces.n; i++) {
        VkPiece *p = &AT(v->pieces, i);
        out->piece = (uint32_t)i;
        if (p->it && !p->own && p->type == (uint32_t)type && !p->seen == !seen && gap_take(p, out->many, step, &out->from, &v->mem)) return true;
    }
    if (!piece_new(v, bytes <= SMALL ? PIECE : bytes, (uint32_t)type, seen, bytes > SMALL, &out->piece)) return false;
    if (!gap_take(&AT(v->pieces, out->piece), out->many, 1, &out->from, &v->mem)) give_up("a new piece of memory without room");
    return true;
}

typedef enum { POSTS = VK_BACK + 1 } Post;
static VkRoom room_new(Vk *v, uint64_t bytes, int use) {
    VkRoom r = {.size = bytes};
    if (v->bad) return (VkRoom){0};
    if (!bytes || bytes > v->most_room) { vk_fault(v, "a list of %llu MB is larger than it holds", (unsigned long long)(bytes >> 20)); return (VkRoom){0}; }
    static const VkBufferUsageFlags uses[] = {
        [VK_LISTS] = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
        [VK_TREES] = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, [VK_BACK] = VK_BUFFER_USAGE_TRANSFER_DST_BIT, [POSTS] = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    static const VkMemoryPropertyFlags must[] = {[VK_LISTS] = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, [VK_TREES] = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        [VK_BACK] = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, [POSTS] = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT};
    VkBufferCreateInfo ask = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = bytes, .usage = uses[use]};
    if (!ok(v, v->CreateBuffer(v->own, &ask, NULL, &r.it))) return (VkRoom){0};
    VkMemoryRequirements need;
    v->GetBufferMemoryRequirements(v->own, r.it, &need);
    bool seen = use >= VK_BACK;
    // The processor reads fast only what it keeps copies of.
    int type = type_of(v, need.memoryTypeBits, must[use], use == VK_BACK ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0);
    if (type < 0) vk_fault(v, "it has no memory for that");
    if (type < 0 || !spot_for(v, &need, type, seen, &r.spot)) { v->DestroyBuffer(v->own, r.it, NULL); return (VkRoom){0}; }
    const VkPiece *p = &AT(v->pieces, r.spot.piece);
    uint64_t from = (uint64_t)r.spot.from * UNIT;
    if (!ok(v, v->BindBufferMemory(v->own, r.it, p->it, from))) { v->DestroyBuffer(v->own, r.it, NULL); spot_give(v, r.spot); return (VkRoom){0}; }
    if (seen) r.seen = (uint8_t *)p->seen + from;
    else r.at = v->GetBufferDeviceAddress(v->own, &(VkBufferDeviceAddressInfo){.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = r.it});
    return r;
}
VkRoom vk_room(Vk *v, uint64_t bytes, VkFor use) {
    VkRoom r = room_new(v, (bytes + 3) / 4 * 4, use);
    if (r.it && use == VK_LISTS) vk_clear(v, &r);
    if (r.seen) memset(r.seen, 0, r.size);
    return r;
}
static void room_gone(Vk *v, const VkRoom *r) { v->DestroyBuffer(v->own, r->it, NULL); spot_give(v, r->spot); }
void vk_let(Vk *v, VkRoom *r) { if (r->it) PUSH(&v->mem, v->gone, (VkGone){.what = VK_A_ROOM, .after = v->sent + 1, .room = *r}); *r = (VkRoom){0}; }
void vk_fell(Vk *v, VkTree *t) { if (t->it) PUSH(&v->mem, v->gone, (VkGone){.what = VK_A_TREE, .after = v->sent + 1, .room = t->room, .tree = t->it}); *t = (VkTree){0}; }

// ------------------------------------------------------------------ work
/// Gives back what nobody uses any more.
static void sweep(Vk *v) {
    size_t left = 0;
    for (size_t i = 0; i < v->gone.n; i++) {
        VkGone g = AT(v->gone, i);
        if (g.after > v->done) { AT(v->gone, left++) = g; continue; }
        if (g.what == VK_A_TREE) v->DestroyAccelerationStructureKHR(v->own, g.tree, NULL);
        if (g.what == VK_A_POOL) v->DestroyDescriptorPool(v->own, g.pool, NULL);
        else room_gone(v, &g.room);
    }
    v->gone.n = left;
}
bool vk_wait(Vk *v, uint64_t piece, double seconds) {
    if (v->bad) return false;
    if (piece > v->sent) give_up("work that was never sent");
    if (piece > v->done) {
        if (v->soft) seconds *= SOFT;
        VkSemaphoreWaitInfo ask = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, .semaphoreCount = 1, .pSemaphores = &v->line, .pValues = &piece};
        VkResult r = v->WaitSemaphores(v->own, &ask, (uint64_t)(seconds * 1e9));
        // Not to be waited for again, nor to be given more: it is as good as lost.
        if (r == VK_TIMEOUT) { v->stuck = true; vk_fault(v, "it did not answer for %.0f s", seconds); return false; }
        if (!ok(v, r)) return false;
        v->done = piece;
    }
    sweep(v);
    return true;
}
/// The steps that are being written, begun if there are none yet.
static VkCommandBuffer steps(Vk *v) {
    if (v->bad) return VK_NULL_HANDLE;
    if (v->now < 0) {
        int i = (int)(v->sent % VK_TURNS);
        if (!vk_wait(v, v->turn[i].after, STUCK) || !ok(v, v->ResetCommandPool(v->own, v->turn[i].pool, 0))) return VK_NULL_HANDLE;
        if (!ok(v, v->BeginCommandBuffer(v->turn[i].it, &(VkCommandBufferBeginInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT}))) return VK_NULL_HANDLE;
        v->now = i;
    }
    VkMemoryBarrier all = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    v->CmdPipelineBarrier(v->turn[v->now].it, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &all, 0, NULL, 0, NULL);
    return v->turn[v->now].it;
}
uint64_t vk_send(Vk *v) {
    if (v->bad || v->now < 0) return v->sent;
    VkCommandBuffer it = v->turn[v->now].it;
    // What was written is there for the program to read once the piece is done.
    VkMemoryBarrier all = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    v->CmdPipelineBarrier(it, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &all, 0, NULL, 0, NULL);
    int now = v->now;
    v->now = -1;
    if (!ok(v, v->EndCommandBuffer(it))) return v->sent;
    uint64_t piece = v->sent + 1;
    VkTimelineSemaphoreSubmitInfo line = {.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO, .waitSemaphoreValueCount = 1, .pWaitSemaphoreValues = &v->sent, .signalSemaphoreValueCount = 1, .pSignalSemaphoreValues = &piece};
    VkPipelineStageFlags where = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo ask = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = &line, .waitSemaphoreCount = 1, .pWaitSemaphores = &v->line, .pWaitDstStageMask = &where, .commandBufferCount = 1, .pCommandBuffers = &it, .signalSemaphoreCount = 1, .pSignalSemaphores = &v->line};
    if (v->door) pthread_mutex_lock(v->door);
    bool shut = v->door && *v->shut;
    VkResult r = shut ? VK_SUCCESS : v->QueueSubmit(v->queue, 1, &ask, VK_NULL_HANDLE);
    if (!shut && r == VK_SUCCESS) v->sent = piece;
    if (v->door) pthread_mutex_unlock(v->door);
    if (shut) vk_fault(v, "the program ends");
    if (shut || !ok(v, r)) return v->sent;
    v->turn[now].after = piece;
    return piece;
}
static bool within_room(Vk *v, const VkRoom *r, uint64_t at, uint64_t bytes) {
    if (v->bad) return false;
    if (at % 4 || bytes % 4 || at > r->size || bytes > r->size - at) give_up("past the end of what lies on the card");
    return bytes > 0;
}
void vk_write(Vk *v, const VkRoom *to, uint64_t at, const void *from, uint64_t bytes) {
    const uint8_t *p = from;
    // Bytes that are no whole words: nought after them.
    uint8_t end[4] = {0};
    uint64_t rest = bytes % 4;
    if (!within_room(v, to, at, bytes + (rest ? 4 - rest : 0))) return;
    if (rest) memcpy(end, p + bytes - rest, rest);
    while (bytes) {
        uint64_t on = 0;
        VkPost *post = NULL;
        for (size_t i = 0; i < v->posts.n; i++) {
            VkPost *q = &AT(v->posts, i);
            if (q->after <= v->done && q->used) q->used = 0;
            on += q->used ? q->room.size : 0;
            if (!post && q->room.size - q->used >= (bytes < POST ? (bytes + 3) / 4 * 4 : POST)) post = q;
        }
        if (!post && on >= POSTED) { if (!vk_wait(v, vk_send(v), STUCK)) return; continue; }
        if (!post) {
            uint64_t want = bytes < POST ? POST : bytes > POSTED / 4 ? POSTED / 4 : (bytes + 3) / 4 * 4;
            VkRoom r = room_new(v, want, POSTS);
            if (!r.it) return;
            PUSH(&v->mem, v->posts, (VkPost){.room = r});
            post = &AT(v->posts, v->posts.n - 1);
        }
        uint64_t some = post->room.size - post->used;
        if (some > (bytes + 3) / 4 * 4) some = (bytes + 3) / 4 * 4;
        uint64_t own = some <= bytes ? some : bytes / 4 * 4;
        uint8_t *into = (uint8_t *)post->room.seen + post->used;
        copy(into, p, own);
        if (own < some) memcpy(into + own, end, 4);
        VkCommandBuffer it = steps(v);
        if (!it) return;
        v->CmdCopyBuffer(it, post->room.it, to->it, 1, &(VkBufferCopy){post->used, at, some});
        post->used += some;
        post->after = v->sent + 1;
        at += some;
        p += own;
        bytes -= own < some ? bytes : own;
    }
}
void vk_copy(Vk *v, const VkRoom *from, uint64_t a, const VkRoom *to, uint64_t b, uint64_t bytes) {
    if (!within_room(v, from, a, bytes) || !within_room(v, to, b, bytes)) return;
    VkCommandBuffer it = steps(v);
    if (it) v->CmdCopyBuffer(it, from->it, to->it, 1, &(VkBufferCopy){a, b, bytes});
}
void vk_clear(Vk *v, const VkRoom *r) { VkCommandBuffer it = steps(v); if (it) v->CmdFillBuffer(it, r->it, 0, VK_WHOLE_SIZE, 0); }
void vk_run(Vk *v, VkPipeline p, const VkGiven *g, const uint32_t say[4], const uint32_t groups[3]) {
    if (v->bad) return;
    if (!p || !g->sets[0] || !g->sets[1]) give_up("a program with nothing to work on");
    for (int k = 0; k < 3; k++) if (groups[k] > 65535) give_up("more groups than a card takes at once");
    VkCommandBuffer it = steps(v);
    if (!it) return;
    v->CmdBindPipeline(it, VK_PIPELINE_BIND_POINT_COMPUTE, p);
    v->CmdBindDescriptorSets(it, VK_PIPELINE_BIND_POINT_COMPUTE, g->as, 0, 2, g->sets, 0, NULL);
    v->CmdPushConstants(it, g->as, VK_SHADER_STAGE_COMPUTE_BIT, 0, 16, say);
    v->CmdDispatch(it, groups[0], groups[1], groups[2]);
}

void vk_rest(Vk *v) {
    if (!vk_wait(v, vk_send(v), STUCK)) return;
    vk_let(v, &v->scratch);
    for (size_t i = 0; i < v->posts.n; i++) vk_let(v, &AT(v->posts, i).room);
    v->posts.n = 0;
    // Nothing was sent since: what was let go of just now is as free as the rest.
    for (size_t i = 0; i < v->gone.n; i++) AT(v->gone, i).after = v->done;
    sweep(v);
}

// ------------------------------------------------------------------ what programs are given
VkDescriptorSetLayout vk_layout(Vk *v, uint32_t n, bool tree) {
    VkDescriptorSetLayoutBinding all[16];
    VkDescriptorSetLayout out = VK_NULL_HANDLE;
    if (v->bad) return out;
    for (uint32_t i = 0; i < n; i++) SPOT(all, i) = (VkDescriptorSetLayoutBinding){.binding = i, .descriptorType = tree && i == 1 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    return ok(v, v->CreateDescriptorSetLayout(v->own, &(VkDescriptorSetLayoutCreateInfo){.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = n, .pBindings = all}, NULL, &out)) ? out : VK_NULL_HANDLE;
}
VkPipelineLayout vk_both(Vk *v, VkDescriptorSetLayout a, VkDescriptorSetLayout b) {
    VkPipelineLayout out = VK_NULL_HANDLE;
    if (v->bad) return out;
    VkPipelineLayoutCreateInfo ask = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 2, .pSetLayouts = (VkDescriptorSetLayout[]){a, b}, .pushConstantRangeCount = 1, .pPushConstantRanges = &(VkPushConstantRange){VK_SHADER_STAGE_COMPUTE_BIT, 0, 16}};
    return ok(v, v->CreatePipelineLayout(v->own, &ask, NULL, &out)) ? out : VK_NULL_HANDLE;
}
VkGroup vk_group(Vk *v, VkDescriptorSetLayout as, const VkRoom *rooms, uint32_t n, const VkAccelerationStructureKHR *tree) {
    VkGroup g = {0};
    if (v->bad) return g;
    for (uint32_t i = 0; i < n; i++) if (rooms[i].size > v->most_bound) { vk_fault(v, "a list of %llu MB is more than a program of it reads", (unsigned long long)(rooms[i].size >> 20)); return g; }
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, n}, {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1}};
    if (!ok(v, v->CreateDescriptorPool(v->own, &(VkDescriptorPoolCreateInfo){.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = tree ? 2 : 1, .pPoolSizes = sizes}, NULL, &g.pool))) return (VkGroup){0};
    if (!ok(v, v->AllocateDescriptorSets(v->own, &(VkDescriptorSetAllocateInfo){.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = g.pool, .descriptorSetCount = 1, .pSetLayouts = &as}, &g.it))) { v->DestroyDescriptorPool(v->own, g.pool, NULL); return (VkGroup){0}; }
    VkDescriptorBufferInfo all[16];
    VkWriteDescriptorSet to[17];
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; i++) {
        SPOT(all, i) = (VkDescriptorBufferInfo){rooms[i].it, 0, VK_WHOLE_SIZE};
        SPOT(to, m++) = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = g.it, .dstBinding = i + (tree && i > 0), .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &all[i]};
    }
    VkWriteDescriptorSetAccelerationStructureKHR one = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, .accelerationStructureCount = 1, .pAccelerationStructures = tree};
    if (tree) SPOT(to, m++) = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = &one, .dstSet = g.it, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR};
    v->UpdateDescriptorSets(v->own, m, to, 0, NULL);
    return g;
}
void vk_part(Vk *v, VkGroup *g) { if (g->pool) PUSH(&v->mem, v->gone, (VkGone){.what = VK_A_POOL, .after = v->sent + 1, .pool = g->pool}); *g = (VkGroup){0}; }

// ------------------------------------------------------------------ trees
static VkAccelerationStructureGeometryKHR faces_as(const VkFaces *f) {
    VkAccelerationStructureGeometryKHR g = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR, .flags = f->solid ? VK_GEOMETRY_OPAQUE_BIT_KHR : VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR};
    if (f->boxes) {
        g.geometryType = VK_GEOMETRY_TYPE_AABBS_KHR;
        g.geometry.aabbs = (VkAccelerationStructureGeometryAabbsDataKHR){.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_AABBS_DATA_KHR, .data.deviceAddress = f->at, .stride = 32};
    } else {
        g.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        g.geometry.triangles = (VkAccelerationStructureGeometryTrianglesDataKHR){.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR, .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
            .vertexData.deviceAddress = f->at, .vertexStride = 12, .maxVertex = f->points ? f->points - 1 : 0, .indexType = VK_INDEX_TYPE_UINT32, .indexData.deviceAddress = f->corners};
    }
    return g;
}
static VkAccelerationStructureGeometryKHR puts_as(uint64_t at) {
    return (VkAccelerationStructureGeometryKHR){.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR, .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry.instances = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR, .data.deviceAddress = at}};
}
static VkAccelerationStructureBuildGeometryInfoKHR grown_as(bool over, const VkAccelerationStructureGeometryKHR *g, uint32_t n) {
    return (VkAccelerationStructureBuildGeometryInfoKHR){.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR, .type = over ? VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR, .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR, .geometryCount = n, .pGeometries = g};
}
VkTree vk_tree(Vk *v, const VkFaces *parts, uint32_t n, uint32_t many) {
    VkTree t = {.most = many};
    VkAccelerationStructureGeometryKHR g[2];
    uint32_t each[2] = {many};
    if (n > 2) give_up("a tree of more than two parts");
    if (v->bad) return (VkTree){0};
    for (uint32_t i = 0; i < n; i++) { g[i] = faces_as(&parts[i]); each[i] = parts[i].faces; }
    if (!n) g[0] = puts_as(0);
    uint64_t faces = (uint64_t)each[0] + each[1];
    if (faces > (n ? v->most_faces : v->most_trees)) { vk_fault(v, "%llu are more than one tree has room for", (unsigned long long)faces); return (VkTree){0}; }
    VkAccelerationStructureBuildGeometryInfoKHR ask = grown_as(!n, g, n ? n : 1);
    VkAccelerationStructureBuildSizesInfoKHR size = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    v->GetAccelerationStructureBuildSizesKHR(v->own, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &ask, each, &size);
    t.scratch = size.buildScratchSize;
    t.room = room_new(v, size.accelerationStructureSize, VK_TREES);
    if (!t.room.it) return (VkTree){0};
    VkAccelerationStructureCreateInfoKHR make = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR, .buffer = t.room.it, .size = size.accelerationStructureSize, .type = ask.type};
    if (!ok(v, v->CreateAccelerationStructureKHR(v->own, &make, NULL, &t.it))) { room_gone(v, &t.room); return (VkTree){0}; }
    t.at = v->GetAccelerationStructureDeviceAddressKHR(v->own, &(VkAccelerationStructureDeviceAddressInfoKHR){.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, .accelerationStructure = t.it});
    return t;
}
/// Room to grow trees in, as much as was ever needed until `vk_send`'s work with it is done.
static uint64_t scratch_for(Vk *v, uint64_t bytes) {
    if (v->scratch.size < bytes + v->step) { vk_let(v, &v->scratch); v->scratch = room_new(v, (bytes + v->step + 3) / 4 * 4, VK_LISTS); }
    return (v->scratch.at + v->step - 1) / v->step * v->step;
}
void vk_grow(Vk *v, const VkGrow *all, size_t n) {
    enum { ONCE = 256 };
    for (size_t from = 0; from < n && !v->bad;) {
        // As many side by side as fit the room there is for it, and one at least.
        uint64_t used = 0;
        size_t to = from;
        for (; to < n && to - from < ONCE; to++) {
            uint64_t more = (all[to].tree->scratch + v->step - 1) / v->step * v->step;
            if (to > from && used + more > GROWN) break;
            used += more;
        }
        uint64_t room = scratch_for(v, used);
        VkCommandBuffer it = steps(v);
        if (!it) return;
        VkAccelerationStructureGeometryKHR g[ONCE][2];
        VkAccelerationStructureBuildRangeInfoKHR r[ONCE][2];
        const VkAccelerationStructureBuildRangeInfoKHR *rp[ONCE];
        VkAccelerationStructureBuildGeometryInfoKHR ask[ONCE];
        for (size_t i = from; i < to; i++) {
            const VkGrow *w = &all[i];
            size_t k = i - from;
            if (!w->tree->it || w->n > 2) give_up("a tree with no room to grow in");
            for (uint32_t j = 0; j < w->n; j++) { SPOT(g, k)[j] = faces_as(&w->parts[j]); SPOT(r, k)[j] = (VkAccelerationStructureBuildRangeInfoKHR){.primitiveCount = w->parts[j].faces}; }
            SPOT(ask, k) = grown_as(false, SPOT(g, k), w->n);
            SPOT(ask, k).dstAccelerationStructure = w->tree->it;
            SPOT(ask, k).scratchData.deviceAddress = room;
            SPOT(rp, k) = SPOT(r, k);
            room += (w->tree->scratch + v->step - 1) / v->step * v->step;
        }
        v->CmdBuildAccelerationStructuresKHR(it, (uint32_t)(to - from), ask, rp);
        from = to;
    }
}
void vk_grow_over(Vk *v, const VkTree *t, const VkPuts *puts) {
    LIST(VkAccelerationStructureInstanceKHR, Insts);
    Mem own;
    Insts all = {0};
    if (v->bad) return;
    mem_open(&own);
    SIZED(&own, all, puts->n);
    all.n = 0;
    for (size_t i = 0; i < puts->n; i++) {
        const VkPut *p = &AT(*puts, i);
        if (!p->is) continue;
        VkAccelerationStructureInstanceKHR o = {.instanceCustomIndex = p->name & 0xffffff, .mask = p->mask, .accelerationStructureReference = p->tree};
        memcpy(o.transform.matrix, p->rows, sizeof p->rows);
        PUSH(&own, all, o);
    }
    if (all.n > t->most) give_up("more trees than the one over them has room for");
    VkRoom list = vk_room(v, (all.n ? all.n : 1) * sizeof *all.p, VK_LISTS);
    if (list.it) vk_write(v, &list, 0, all.p, all.n * sizeof *all.p);
    uint64_t room = scratch_for(v, t->scratch);
    VkCommandBuffer it = steps(v);
    if (it) {
        VkAccelerationStructureGeometryKHR g = puts_as(list.at);
        VkAccelerationStructureBuildGeometryInfoKHR ask = grown_as(true, &g, 1);
        VkAccelerationStructureBuildRangeInfoKHR r = {.primitiveCount = (uint32_t)all.n};
        const VkAccelerationStructureBuildRangeInfoKHR *rp = &r;
        ask.dstAccelerationStructure = t->it;
        ask.scratchData.deviceAddress = room;
        v->CmdBuildAccelerationStructuresKHR(it, 1, &ask, &rp);
    }
    vk_let(v, &list);
    mem_close(&own);
}

VkPipeline vk_program(const Vk *v, VkPipelineCache cache, VkPipelineLayout as, const uint32_t *words, size_t n, const char *entry, VkResult *what) {
    VkShaderModuleCreateInfo ask = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = n * 4, .pCode = words};
    VkShaderModule code;
    VkPipeline p = VK_NULL_HANDLE;
    if ((*what = v->CreateShaderModule(v->own, &ask, NULL, &code)) != VK_SUCCESS) return VK_NULL_HANDLE;
    VkComputePipelineCreateInfo make = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .layout = as, .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = code, .pName = entry}};
    *what = v->CreateComputePipelines(v->own, cache, 1, &make, NULL, &p);
    v->DestroyShaderModule(v->own, code, NULL);
    return *what == VK_SUCCESS ? p : VK_NULL_HANDLE;
}

// ------------------------------------------------------------------ opening and closing
/// What Vulkan's own checker has to say, where it is on (RELAY_ART_GPU_CHECK=1): each on stderr, for stdout is the answer's, and counted.
static _Atomic uint32_t faults_;
uint32_t vk_checked(void) { return faults_; }
static VKAPI_ATTR VkBool32 VKAPI_CALL checker_says(VkDebugUtilsMessageSeverityFlagBitsEXT how, VkDebugUtilsMessageTypeFlagsEXT kind, const VkDebugUtilsMessengerCallbackDataEXT *it, void *none) {
    (void)how; (void)kind; (void)none;
    // Of the same again and again the first few tell enough.
    if (faults_++ < 40) fprintf(stderr, "Vulkan's checker: %s\n", it->pMessage);
    return VK_FALSE;
}
static const char *const NEEDS[] = {"VK_KHR_acceleration_structure", "VK_KHR_ray_query", "VK_KHR_deferred_host_operations"};
enum { NEED = 3, MOST_CARDS = 32 };
/// What a card can do and is asked to.
typedef struct {
    VkPhysicalDeviceFeatures2 all;
    VkPhysicalDeviceVulkan12Features v12;
    VkPhysicalDeviceVulkan13Features v13;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR trees;
    VkPhysicalDeviceRayQueryFeaturesKHR rays;
    VkPhysicalDeviceRobustness2FeaturesEXT firm;
} Can;
static void can(Can *c, bool firm) {
    *c = (Can){.all = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &c->v12}, .v12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &c->v13},
        .v13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &c->trees}, .trees = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, .pNext = &c->rays},
        .rays = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, .pNext = firm ? &c->firm : NULL}, .firm = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT}};
}
static bool has(const VkExtensionProperties *p, uint32_t n, const char *name) { for (uint32_t i = 0; i < n; i++) if (!strcmp(p[i].extensionName, name)) return true; return false; }
/// Whether a card does all that is needed; `out`: what is asked of it.
static bool fits(Vk *v, VkPhysicalDevice card, Mem *m, Can *out, bool *budgets, bool *firm) {
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
    v->GetPhysicalDeviceProperties2(card, &p);
    // The programs are of SPIR-V 1.6, which came with it.
    if (p.properties.apiVersion < VK_API_VERSION_1_3) return false;
    LIST(VkExtensionProperties, Exts);
    Exts e = {0};
    uint32_t n = 0;
    if (v->EnumerateDeviceExtensionProperties(card, NULL, &n, NULL) != VK_SUCCESS) return false;
    SIZED(m, e, n);
    if (v->EnumerateDeviceExtensionProperties(card, NULL, &n, e.p) < VK_SUCCESS) return false;
    for (int i = 0; i < NEED; i++) if (!has(e.p, n, NEEDS[i])) return false;
    *budgets = has(e.p, n, "VK_EXT_memory_budget");
    *firm = has(e.p, n, "VK_EXT_robustness2");
    Can c;
    can(&c, *firm);
    v->GetPhysicalDeviceFeatures2(card, &c.all);
    *firm = *firm && c.firm.robustBufferAccess2 && c.all.features.robustBufferAccess;
    if (!c.v12.bufferDeviceAddress || !c.v12.timelineSemaphore || !c.v12.shaderInt8 || !c.trees.accelerationStructure || !c.rays.rayQuery) return false;
    // What the programs need of its limits past what every card has: 17 lists, and groups of 16 x 16.
    const VkPhysicalDeviceLimits *l = &p.properties.limits;
    if (l->maxPerStageDescriptorStorageBuffers < 17 || l->maxComputeWorkGroupInvocations < 256) return false;
    can(out, *firm);
    out->all.features.robustBufferAccess = c.all.features.robustBufferAccess;
    out->v12.bufferDeviceAddress = out->v12.timelineSemaphore = out->v12.shaderInt8 = out->trees.accelerationStructure = out->rays.rayQuery = VK_TRUE;
    out->firm.robustBufferAccess2 = *firm;
    return true;
}
static bool families(Vk *v, uint32_t *out) {
    VkQueueFamilyProperties q[16];
    uint32_t n = 16;
    v->GetPhysicalDeviceQueueFamilyProperties(v->card, &n, q);
    for (uint32_t i = 0; i < n; i++) if (q[i].queueFlags & VK_QUEUE_COMPUTE_BIT && q[i].queueCount) { *out = i; return true; }
    return false;
}
static uint64_t memory_of(Vk *v, VkPhysicalDevice card, bool budgets) {
    VkPhysicalDevice was = v->card;
    bool had = v->budgets;
    uint64_t whole, used;
    v->card = card;
    v->budgets = budgets;
    vk_memory(v, &whole, &used);
    v->card = was;
    v->budgets = had;
    return whole;
}
static bool find(Vk *v, bool any, Can *ask, bool *firm, Mem *m, Wrong *w) {
    VkPhysicalDevice cards[MOST_CARDS];
    uint32_t n = MOST_CARDS;
    if (v->EnumeratePhysicalDevices(v->all, &n, cards) < VK_SUCCESS) n = 0;
    bool there = false;
    uint64_t most = 0;
    for (uint32_t i = 0; i < n; i++) {
        VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        v->GetPhysicalDeviceProperties2(cards[i], &p);
        if (!any && p.properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) continue;
        there = true;
        Can c;
        bool budgets, f;
        if (!fits(v, cards[i], m, &c, &budgets, &f)) continue;
        uint64_t has = memory_of(v, cards[i], budgets);
        if (v->card && has <= most) continue;
        most = has;
        v->card = cards[i];
        v->budgets = budgets;
        *firm = f;
    }
    if (!there) return file_wrong(w, "there is no graphics card");
    if (!v->card) return file_wrong(w, "the graphics card follows no rays by itself (Vulkan's ray query)");
    // Filled in where it stays: it points into itself.
    bool b;
    return fits(v, v->card, m, ask, &b, firm) && families(v, &v->family) ? true : file_wrong(w, "the graphics card did not open: it takes no work");
}
static bool line_up(Vk *v) {
    VkSemaphoreTypeCreateInfo kind = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE};
    if (!ok(v, v->CreateSemaphore(v->own, &(VkSemaphoreCreateInfo){.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &kind}, NULL, &v->line))) return false;
    for (int i = 0; i < VK_TURNS; i++) {
        if (!ok(v, v->CreateCommandPool(v->own, &(VkCommandPoolCreateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = v->family}, NULL, &v->turn[i].pool))) return false;
        if (!ok(v, v->AllocateCommandBuffers(v->own, &(VkCommandBufferAllocateInfo){.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = v->turn[i].pool, .commandBufferCount = 1}, &v->turn[i].it))) return false;
    }
    return true;
}
bool vk_open(Vk *v, bool any, PFN_vkGetInstanceProcAddr start, Wrong *w) {
    *v = (Vk){.now = -1};
    mem_open(&v->mem);
    Mem own;
    mem_open(&own);
    // Its driver may keep threads and what they had: once it is open it is not taken from the program (RTLD_NODELETE).
    if (!start) {
        v->lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        void *at = v->lib ? dlsym(v->lib, "vkGetInstanceProcAddr") : NULL;
        if (!at) { file_wrong(w, "there is no graphics card"); goto no; }
        memcpy(&start, &at, sizeof at);
    }
    v->GetInstanceProcAddr = start;
    v->EnumerateInstanceVersion = (PFN_vkEnumerateInstanceVersion)v->GetInstanceProcAddr(NULL, "vkEnumerateInstanceVersion");
    v->CreateInstance = (PFN_vkCreateInstance)v->GetInstanceProcAddr(NULL, "vkCreateInstance");
    uint32_t version = 0;
    if (!v->CreateInstance || !v->EnumerateInstanceVersion || v->EnumerateInstanceVersion(&version) != VK_SUCCESS || version < VK_API_VERSION_1_3) { file_wrong(w, "there is no graphics card"); goto no; }
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "relay-art", .apiVersion = VK_API_VERSION_1_3};
    // The checker of what is asked of the card, where the tests want it and it is installed: of each call, and of what one step wrote and the
    // next one uses.
    const char *check = getenv("RELAY_ART_GPU_CHECK"), *layer = "VK_LAYER_KHRONOS_validation", *const said[] = {"VK_EXT_debug_utils", "VK_EXT_validation_features"};
    const bool checks = check && *check == '1';
    const VkValidationFeatureEnableEXT order = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT more = {.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT, .enabledValidationFeatureCount = 1, .pEnabledValidationFeatures = &order};
    VkDebugUtilsMessengerCreateInfoEXT tells = {.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT, .pNext = &more, .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT, .pfnUserCallback = checker_says};
    VkInstanceCreateInfo make = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pNext = checks ? &tells : NULL, .pApplicationInfo = &app, .enabledLayerCount = checks, .ppEnabledLayerNames = &layer, .enabledExtensionCount = checks ? 2 : 0, .ppEnabledExtensionNames = said};
    VkResult r = v->CreateInstance(&make, NULL, &v->all);
    if (r != VK_SUCCESS) { v->all = VK_NULL_HANDLE; file_wrong(w, r == VK_ERROR_LAYER_NOT_PRESENT ? "the layer that checks what is asked of the card is not installed" : "there is no graphics card"); goto no; }
#define X(f) if (!(v->f = (PFN_vk##f)v->GetInstanceProcAddr(v->all, "vk" #f))) { file_wrong(w, "the graphics card did not open: its driver has no vk%s", #f); goto no; }
    VK_ALL(X)
#undef X
    if (checks) {
        PFN_vkCreateDebugUtilsMessengerEXT listen = (PFN_vkCreateDebugUtilsMessengerEXT)v->GetInstanceProcAddr(v->all, "vkCreateDebugUtilsMessengerEXT");
        tells.pNext = NULL;
        if (!listen || listen(v->all, &tells, NULL, &v->checker) != VK_SUCCESS) { file_wrong(w, "the layer that checks what is asked of the card says nothing"); goto no; }
    }
    Can ask;
    bool firm = false;
    if (!find(v, any, &ask, &firm, &own, w)) goto no;
    VkPhysicalDeviceAccelerationStructurePropertiesKHR trees = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
    VkPhysicalDeviceVulkan13Properties p13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES, .pNext = &trees};
    VkPhysicalDeviceVulkan11Properties p11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES, .pNext = &p13};
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &p11};
    v->GetPhysicalDeviceProperties2(v->card, &p);
    memcpy(v->name, p.properties.deviceName, sizeof v->name);
    v->soft = p.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
    v->vendor = p.properties.vendorID;
    v->model = p.properties.deviceID;
    v->most_room = p13.maxBufferSize < p11.maxMemoryAllocationSize ? p13.maxBufferSize : p11.maxMemoryAllocationSize;
    if (v->vendor != 0x10de && v->most_room > INT32_MAX) v->most_room = INT32_MAX;
    v->most_bound = p.properties.limits.maxStorageBufferRange < INT32_MAX ? p.properties.limits.maxStorageBufferRange : INT32_MAX;
    v->step = trees.minAccelerationStructureScratchOffsetAlignment ? trees.minAccelerationStructureScratchOffsetAlignment : 1;
    v->most_trees = trees.maxInstanceCount < (1 << 24) ? (uint32_t)trees.maxInstanceCount : 1 << 24;
    v->most_faces = trees.maxPrimitiveCount < UINT32_MAX ? (uint32_t)trees.maxPrimitiveCount : UINT32_MAX;
    VkPhysicalDeviceMemoryProperties2 mem = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
    v->GetPhysicalDeviceMemoryProperties2(v->card, &mem);
    v->memory = mem.memoryProperties;
    const char *names[NEED + 2] = {NEEDS[0], NEEDS[1], NEEDS[2]};
    uint32_t n = NEED;
    if (v->budgets) names[n++] = "VK_EXT_memory_budget";
    if (firm) names[n++] = "VK_EXT_robustness2";
    float first = 1.f;
    VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = v->family, .queueCount = 1, .pQueuePriorities = &first};
    VkDeviceCreateInfo own_ = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &ask.all, .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue, .enabledExtensionCount = n, .ppEnabledExtensionNames = names};
    r = v->CreateDevice(v->card, &own_, NULL, &v->own);
    if (r != VK_SUCCESS) { v->own = VK_NULL_HANDLE; file_wrong(w, "the graphics card did not open: %s", vk_words(r)); goto no; }
    bool all = true;
#define X(f) if (!(v->f = (PFN_vk##f)v->GetDeviceProcAddr(v->own, "vk" #f)) && all) { file_wrong(w, "the graphics card did not open: its driver has no vk%s", #f); all = false; }
    VK_OWN(X)
#undef X
    if (!all) goto no;
    v->GetDeviceQueue(v->own, v->family, 0, &v->queue);
    if (!line_up(v)) { file_wrong(w, "the graphics card did not open: %s", v->fault.why); goto no; }
    mem_close(&own);
    return true;
no:
    mem_close(&own);
    vk_close(v);
    return false;
}
void vk_close(Vk *v) {
    if (v->own && v->DestroyDevice) {
        // Steps that were never sent are sent no more. What it is still at is waited for; if that never ends all is left as it is, for
        // memory taken from under a program that runs is a fault of the whole card, the desktop's part of it too.
        bool idle = !v->line || v->lost;
        if (!idle) {
            VkSemaphoreWaitInfo ask = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO, .semaphoreCount = 1, .pSemaphores = &v->line, .pValues = &v->sent};
            VkResult r = v->WaitSemaphores(v->own, &ask, (uint64_t)(REST * 1e9));
            idle = r != VK_TIMEOUT;
        }
        if (!idle) { mem_close(&v->mem); *v = (Vk){.now = -1, .stuck = true}; return; }
        v->done = UINT64_MAX;
        sweep(v);
        if (v->scratch.it) room_gone(v, &v->scratch);
        for (size_t i = 0; i < v->posts.n; i++) room_gone(v, &AT(v->posts, i).room);
        for (int i = 0; i < VK_TURNS; i++) if (v->turn[i].pool) v->DestroyCommandPool(v->own, v->turn[i].pool, NULL);
        if (v->line) v->DestroySemaphore(v->own, v->line, NULL);
        // Whoever forgot to let go of something: its memory goes all the same.
        for (size_t i = 0; i < v->pieces.n; i++) if (AT(v->pieces, i).it) v->FreeMemory(v->own, AT(v->pieces, i).it, NULL);
        v->DestroyDevice(v->own, NULL);
    }
    PFN_vkDestroyDebugUtilsMessengerEXT deaf = v->checker ? (PFN_vkDestroyDebugUtilsMessengerEXT)v->GetInstanceProcAddr(v->all, "vkDestroyDebugUtilsMessengerEXT") : NULL;
    if (deaf) deaf(v->all, v->checker, NULL);
    if (v->all && v->DestroyInstance) v->DestroyInstance(v->all, NULL);
    if (v->lib) dlclose(v->lib);
    mem_close(&v->mem);
    *v = (Vk){.now = -1};
}
