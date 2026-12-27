// The card's part by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test spoilt <n>     n made-up scenes with all there is to hang, shine and lie in one, half of them with numbers that are none, on a card
//                       that is not there: all is asked of a Vulkan of this file's own, which does what the calls say to lists in this
//                       program's memory (only when they are waited for), runs no program, and gives up where a call asks what the real
//                       one forbids: past the end of a list, unwritten, already let go of, two steps with no barrier between them
//   test fails <n>      each call that can go wrong goes wrong once, every n-th of them: no memory, a lost card, one that never answers.
//                       Always an answer in words, and nothing left behind
//   test words          no card, too old a driver, a call it does not have, too large a picture, a list too long, samples without end
//   test many <n>       n threads that ask for pictures at once, and the end of the program in the midst of it
//   test card           two pictures by the graphics card of this machine, if it has one that follows rays: which it says on stderr
// run: spoilt 60
// run: fails 7
// run: words
// run: card
// threads: many 4
// threads: spoilt 6
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include "gpu/in.h"
#if defined(__has_feature)
#if __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(address_sanitizer)
#define WATCHED 1
#endif
#endif

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static V3 some(uint32_t *s, float size) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = (real(s) - .5f) * size; return p; }
static V3 part(uint32_t *s) { return add(some(s, 1.f), v3(.5f, .5f, .5f)); }
static void must(bool is, const char *what) { if (!is) { fprintf(stderr, "not so: %s\n", what); printf("not so: %s\n", what); fflush(stdout); abort(); } }

// ------------------------------------------------------------------ a card that is not there
typedef enum { K_ALL, K_OWN, K_SEMAPHORE, K_POOL, K_MEMORY, K_BUFFER, K_LAYOUT, K_SETS, K_BOTH, K_CACHE, K_CODE, K_PROGRAM, K_TREE, KINDS } Sort_;
typedef struct Buffer { struct Buffer *next, *prev; uint64_t size; VkBufferUsageFlags use; struct Memory *in; uint64_t from; } Buffer;
typedef struct Memory { uint64_t size; uint8_t *bytes; } Memory;
typedef struct { Buffer *in; uint64_t size; bool grown; } Tree;
typedef struct { uint32_t n; VkDescriptorType kinds[16]; } Layout;
typedef struct Sets { Layout as; Buffer *lists[16]; Tree *tree; struct Sets **at; } Sets;
typedef struct { char entry[32]; } Program;
typedef struct { enum { BARRIER, COPY, FILL, RUN, GROW } is; Buffer *from, *to; VkBufferCopy copy; const Sets *sets[2]; char entry[32]; uint32_t say[4], groups[3]; Tree *tree; uint64_t scratch, reads[4], reads_n[4]; } Step;
typedef struct { Step *p; size_t n, cap; uint64_t piece; bool open; Program *program; Sets *sets[2]; uint32_t say[4]; } Steps;
typedef struct { Steps *it; } Pool;
enum { NOTHING, NO_CARD, OLD, NO_CALL, SMALL_LISTS, ENDLESS, TOO_MANY };
static struct {
    pthread_mutex_t lock;
    int alive[KINDS], how;
    long calls, fail_at;            // of the calls that can go wrong, how many there were, and which does
    VkResult fails;
    bool stuck;
    uint64_t done, sent;
    Buffer *buffers;
    Steps waiting[64]; size_t n_waiting;
    uint32_t want, turns, steps_run, builds;
    uint64_t used;
} fake = {.lock = PTHREAD_MUTEX_INITIALIZER, .fail_at = -1};
static bool goes_wrong(VkResult *r) {
    pthread_mutex_lock(&fake.lock);
    bool is = fake.calls++ == fake.fail_at;
    pthread_mutex_unlock(&fake.lock);
    *r = is ? fake.fails : VK_SUCCESS;
    return is;
}
static void count(Sort_ k, int by) { pthread_mutex_lock(&fake.lock); fake.alive[k] += by; must(fake.alive[k] >= 0, "let go of twice"); pthread_mutex_unlock(&fake.lock); }
static void *made(Sort_ k, size_t bytes) { void *p = calloc(1, bytes); must(p, "memory"); count(k, 1); return p; }
#define WRONG VkResult r_; if (goes_wrong(&r_)) return r_ == VK_TIMEOUT ? VK_ERROR_OUT_OF_HOST_MEMORY : r_
#define MAKE(k, type, out) type *o_ = made(k, sizeof(type)); memcpy(out, &o_, sizeof o_)
static uint8_t *bytes_of(const Buffer *b) { must(b->in != NULL, "a list with no memory"); return b->in->bytes + b->from; }
/// Where an address of the card's is: this many bytes from there on are one list's, which may be used so.
static uint8_t *at_address(uint64_t at, uint64_t bytes, VkBufferUsageFlags use) {
    for (Buffer *b = fake.buffers; b; b = b->next) if (b->in && at >= (uint64_t)bytes_of(b) && at - (uint64_t)bytes_of(b) < b->size) {
        must(bytes <= b->size - (at - (uint64_t)bytes_of(b)), "an address with too little behind it");
        must((b->use & use) == use, "a list used for what it is not");
        return bytes_of(b) + (at - (uint64_t)bytes_of(b));
    }
    must(false, "an address of nothing");
    return NULL;
}
static uint32_t *counts_of(const Step *s) { return (uint32_t *)(void *)bytes_of(s->sets[1]->lists[6]); }
/// What the programs would do as far as the rest goes by it: how much is wanted, and what is left after a turn.
static void run(const Step *s) {
    fake.steps_run++;
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < s->sets[k]->as.n; i++) if (s->sets[k]->as.kinds[i] == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) (void)*(volatile uint8_t *)bytes_of(s->sets[k]->lists[i]);
    if (s->sets[0]->tree) must(s->sets[0]->tree->grown, "rays through a tree that never grew");
    if (!strcmp(s->entry, "wanting")) { uint32_t *c = counts_of(s); if (!s->say[1]) fake.turns = 0; if (fake.want && fake.turns < 2) { fake.turns++; c[0] = fake.want; c[2] = fake.turns == 1 ? 16 : 40; } }
    if (!strcmp(s->entry, "parted")) counts_of(s)[3] = s->say[2] * 3;
    if (!strcmp(s->entry, "paths") && !s->say[0]) counts_of(s)[3] = fake.how == ENDLESS ? s->say[2] : s->say[2] / 2;
    if (!strcmp(s->entry, "telling") && fake.how == TOO_MANY) ((uint32_t *)(void *)bytes_of(s->sets[1]->lists[3]))[3] = 1 << 30;
}
/// All that was sent up to there is done now.
static void done(uint64_t to) {
    size_t left = 0;
    for (size_t i = 0; i < fake.n_waiting; i++) {
        Steps *w = &fake.waiting[i];
        if (w->piece > to) { fake.waiting[left++] = *w; continue; }
        bool barrier = false;
        for (size_t j = 0; j < w->n; j++) {
            const Step *s = &w->p[j];
            if (s->is == BARRIER) { barrier = true; continue; }
            must(barrier, "a step with no barrier before it");
            barrier = false;
            if (s->is == COPY) memmove(bytes_of(s->to) + s->copy.dstOffset, bytes_of(s->from) + s->copy.srcOffset, s->copy.size);
            else if (s->is == FILL) memset(bytes_of(s->to), 0, s->to->size);
            else if (s->is == RUN) run(s);
            else {
                fake.builds++;
                barrier = true;          // several trees by one call
                for (int k = 0; k < 4; k++) if (s->reads_n[k]) { const uint8_t *p = at_address(s->reads[k], s->reads_n[k], VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR); uint32_t sum = 0; for (uint64_t b = 0; b < s->reads_n[k]; b++) sum += p[b]; if (sum == 1) fake.want += 0; }
                at_address(s->scratch, 64, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
                s->tree->grown = true;
                memset(bytes_of(s->tree->in), 7, s->tree->size);
            }
        }
        if (w->piece > fake.done) fake.done = w->piece;
        free(w->p);
    }
    fake.n_waiting = left;
}

#define F(ret, name, ...) static VKAPI_ATTR ret VKAPI_CALL f_##name(__VA_ARGS__)
#define NO (void)no
F(VkResult, EnumerateInstanceVersion, uint32_t *v) { *v = fake.how == OLD ? VK_API_VERSION_1_1 : VK_API_VERSION_1_4; return VK_SUCCESS; }
F(VkResult, CreateInstance, const VkInstanceCreateInfo *a, const VkAllocationCallbacks *no, VkInstance *o) { NO; WRONG; must(a->pApplicationInfo->apiVersion >= VK_API_VERSION_1_3, "a new enough Vulkan"); MAKE(K_ALL, int, o); return VK_SUCCESS; }
F(void, DestroyInstance, VkInstance i, const VkAllocationCallbacks *no) { NO; free(i); count(K_ALL, -1); for (int k = 0; k < KINDS; k++) must(!fake.alive[k], "something of the card's is still there at its end"); }
F(VkResult, EnumeratePhysicalDevices, VkInstance i, uint32_t *n, VkPhysicalDevice *o) { (void)i; WRONG; *n = fake.how != NO_CARD; if (*n) o[0] = (VkPhysicalDevice)(void *)&fake; return VK_SUCCESS; }
F(void, GetPhysicalDeviceProperties2, VkPhysicalDevice d, VkPhysicalDeviceProperties2 *p) {
    (void)d;
    p->properties = (VkPhysicalDeviceProperties){.apiVersion = VK_API_VERSION_1_4, .vendorID = 0x10de, .deviceID = 1, .deviceType = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU, .deviceName = "none"};
    p->properties.limits.maxPerStageDescriptorStorageBuffers = 64;
    p->properties.limits.maxStorageBufferRange = fake.how == SMALL_LISTS ? 1 << 18 : UINT32_MAX;
    for (VkBaseOutStructure *q = p->pNext; q; q = q->pNext) {
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES) ((VkPhysicalDeviceVulkan11Properties *)(void *)q)->maxMemoryAllocationSize = (uint64_t)4 << 30;
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES) ((VkPhysicalDeviceVulkan13Properties *)(void *)q)->maxBufferSize = (uint64_t)1 << 40;
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR) { VkPhysicalDeviceAccelerationStructurePropertiesKHR *t = (void *)q; t->minAccelerationStructureScratchOffsetAlignment = 128; t->maxInstanceCount = 1 << 24; t->maxPrimitiveCount = 1 << 29; }
    }
}
F(void, GetPhysicalDeviceFeatures2, VkPhysicalDevice d, VkPhysicalDeviceFeatures2 *p) {
    (void)d;
    p->features.robustBufferAccess = true;
    for (VkBaseOutStructure *q = p->pNext; q; q = q->pNext) {
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES) { VkPhysicalDeviceVulkan12Features *f = (void *)q; f->bufferDeviceAddress = f->timelineSemaphore = f->shaderInt8 = true; }
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR) ((VkPhysicalDeviceAccelerationStructureFeaturesKHR *)(void *)q)->accelerationStructure = true;
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR) ((VkPhysicalDeviceRayQueryFeaturesKHR *)(void *)q)->rayQuery = true;
        if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT) ((VkPhysicalDeviceRobustness2FeaturesEXT *)(void *)q)->robustBufferAccess2 = true;
    }
}
F(void, GetPhysicalDeviceMemoryProperties2, VkPhysicalDevice d, VkPhysicalDeviceMemoryProperties2 *p) {
    (void)d;
    p->memoryProperties = (VkPhysicalDeviceMemoryProperties){.memoryTypeCount = 3, .memoryHeapCount = 2, .memoryHeaps = {{(uint64_t)4 << 30, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT}, {(uint64_t)8 << 30, 0}},
        .memoryTypes = {{VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0}, {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 1}, {VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, 1}}};
    for (VkBaseOutStructure *q = p->pNext; q; q = q->pNext) if (q->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT) { VkPhysicalDeviceMemoryBudgetPropertiesEXT *b = (void *)q; b->heapBudget[0] = (uint64_t)3 << 30; b->heapUsage[0] = fake.used; }
}
F(void, GetPhysicalDeviceQueueFamilyProperties, VkPhysicalDevice d, uint32_t *n, VkQueueFamilyProperties *p) { (void)d; *n = 1; p[0] = (VkQueueFamilyProperties){.queueFlags = VK_QUEUE_COMPUTE_BIT, .queueCount = 1}; }
F(VkResult, EnumerateDeviceExtensionProperties, VkPhysicalDevice d, const char *l, uint32_t *n, VkExtensionProperties *p) {
    (void)d; (void)l;
    static const char *const all[] = {"VK_KHR_acceleration_structure", "VK_KHR_ray_query", "VK_KHR_deferred_host_operations", "VK_EXT_memory_budget", "VK_EXT_robustness2"};
    WRONG;
    if (p) for (int i = 0; i < 5; i++) { p[i] = (VkExtensionProperties){.specVersion = 1}; snprintf(p[i].extensionName, sizeof p[i].extensionName, "%s", all[i]); }
    *n = 5;
    return VK_SUCCESS;
}
F(VkResult, CreateDevice, VkPhysicalDevice d, const VkDeviceCreateInfo *a, const VkAllocationCallbacks *no, VkDevice *o) { (void)d; NO; WRONG; must(a->enabledExtensionCount == 5, "all that is needed is asked for"); MAKE(K_OWN, int, o); fake.done = fake.sent = 0; fake.stuck = false; return VK_SUCCESS; }
F(void, DestroyDevice, VkDevice d, const VkAllocationCallbacks *no) { NO; free(d); count(K_OWN, -1); must(!fake.n_waiting || fake.fails == VK_ERROR_DEVICE_LOST, "taken from under what it is at"); while (fake.n_waiting) free(fake.waiting[--fake.n_waiting].p); }
F(void, GetDeviceQueue, VkDevice d, uint32_t f, uint32_t i, VkQueue *o) { (void)f; (void)i; memcpy(o, &d, sizeof d); }
F(VkResult, DeviceWaitIdle, VkDevice d) { (void)d; done(UINT64_MAX); return VK_SUCCESS; }
F(VkResult, CreateSemaphore, VkDevice d, const VkSemaphoreCreateInfo *a, const VkAllocationCallbacks *no, VkSemaphore *o) { (void)d; (void)a; NO; WRONG; MAKE(K_SEMAPHORE, int, o); return VK_SUCCESS; }
F(void, DestroySemaphore, VkDevice d, VkSemaphore s, const VkAllocationCallbacks *no) { (void)d; NO; free(s); count(K_SEMAPHORE, -1); }
F(VkResult, WaitSemaphores, VkDevice d, const VkSemaphoreWaitInfo *a, uint64_t ns) {
    (void)d;
    must(ns < (uint64_t)60e9, "a wait without end");
    pthread_mutex_lock(&fake.lock);
    must(a->pValues[0] <= fake.sent, "a wait for what never comes");
    bool is = !fake.stuck && fake.calls++ == fake.fail_at;
    VkResult r = is ? fake.fails : fake.stuck ? VK_TIMEOUT : VK_SUCCESS;
    if (r == VK_TIMEOUT) fake.stuck = true;
    if (r == VK_SUCCESS) done(a->pValues[0]);
    pthread_mutex_unlock(&fake.lock);
    return r;
}
F(VkResult, GetSemaphoreCounterValue, VkDevice d, VkSemaphore s, uint64_t *o) { (void)d; (void)s; *o = fake.done; return VK_SUCCESS; }
F(VkResult, QueueSubmit, VkQueue q, uint32_t n, const VkSubmitInfo *a, VkFence no) {
    (void)q; (void)no;
    WRONG;
    pthread_mutex_lock(&fake.lock);
    const VkTimelineSemaphoreSubmitInfo *t = a->pNext;
    Steps *s;
    memcpy(&s, a->pCommandBuffers, sizeof s);
    must(n == 1 && !s->open && t->pWaitSemaphoreValues[0] == fake.sent && t->pSignalSemaphoreValues[0] == fake.sent + 1 && fake.n_waiting < 64, "work sent in its order");
    fake.sent++;
    fake.waiting[fake.n_waiting] = (Steps){.p = s->p, .n = s->n, .piece = fake.sent};
    fake.n_waiting++;
    s->p = NULL; s->n = s->cap = 0; s->piece = fake.sent;
    pthread_mutex_unlock(&fake.lock);
    return VK_SUCCESS;
}
F(VkResult, CreateCommandPool, VkDevice d, const VkCommandPoolCreateInfo *a, const VkAllocationCallbacks *no, VkCommandPool *o) { (void)d; (void)a; NO; WRONG; MAKE(K_POOL, Pool, o); return VK_SUCCESS; }
static void steps_gone(Steps *s) { if (s) free(s->p); free(s); }
F(void, DestroyCommandPool, VkDevice d, VkCommandPool p, const VkAllocationCallbacks *no) { (void)d; NO; Pool *q = (Pool *)(void *)p; steps_gone(q->it); free(q); count(K_POOL, -1); }
F(VkResult, ResetCommandPool, VkDevice d, VkCommandPool p, VkCommandPoolResetFlags f) { (void)d; (void)f; WRONG; Steps *s = ((Pool *)(void *)p)->it; must(s->piece <= fake.done, "steps written over while they are done"); s->n = 0; s->open = false; return VK_SUCCESS; }
F(VkResult, AllocateCommandBuffers, VkDevice d, const VkCommandBufferAllocateInfo *a, VkCommandBuffer *o) { (void)d; WRONG; Steps *s = calloc(1, sizeof *s); must(s, "memory"); ((Pool *)(void *)a->commandPool)->it = s; memcpy(o, &s, sizeof s); return VK_SUCCESS; }
F(VkResult, BeginCommandBuffer, VkCommandBuffer c, const VkCommandBufferBeginInfo *a) { (void)a; WRONG; ((Steps *)(void *)c)->open = true; return VK_SUCCESS; }
F(VkResult, EndCommandBuffer, VkCommandBuffer c) { WRONG; ((Steps *)(void *)c)->open = false; return VK_SUCCESS; }
static void put(VkCommandBuffer c, Step s) { Steps *w = (Steps *)(void *)c; must(w->open, "a step in what is not open"); if (w->n == w->cap) { w->cap = w->cap ? w->cap * 2 : 16; w->p = realloc(w->p, w->cap * sizeof s); must(w->p, "memory"); } w->p[w->n++] = s; }
F(VkResult, AllocateMemory, VkDevice d, const VkMemoryAllocateInfo *a, const VkAllocationCallbacks *no, VkDeviceMemory *o) {
    (void)d; NO; WRONG;
    MAKE(K_MEMORY, Memory, o);
    // As it comes: what nobody wrote is not to be read, and the checkers see it.
    must(!posix_memalign((void **)&o_->bytes, 4096, a->allocationSize), "memory");
    o_->size = a->allocationSize;
    if (!a->memoryTypeIndex) fake.used += o_->size;
    return VK_SUCCESS;
}
F(void, FreeMemory, VkDevice d, VkDeviceMemory p, const VkAllocationCallbacks *no) { (void)d; NO; Memory *m = (Memory *)(void *)p; for (Buffer *b = fake.buffers; b; b = b->next) must(b->in != m, "memory taken from under a list"); free(m->bytes); free(m); count(K_MEMORY, -1); }
F(VkResult, MapMemory, VkDevice d, VkDeviceMemory p, VkDeviceSize from, VkDeviceSize n, VkMemoryMapFlags f, void **o) { (void)d; (void)n; (void)f; WRONG; *o = ((Memory *)(void *)p)->bytes + from; return VK_SUCCESS; }
F(VkResult, CreateBuffer, VkDevice d, const VkBufferCreateInfo *a, const VkAllocationCallbacks *no, VkBuffer *o) { (void)d; NO; WRONG; must(a->size > 0, "a list of something"); MAKE(K_BUFFER, Buffer, o); *o_ = (Buffer){.next = fake.buffers, .size = a->size, .use = a->usage}; if (fake.buffers) fake.buffers->prev = o_; fake.buffers = o_; return VK_SUCCESS; }
F(void, DestroyBuffer, VkDevice d, VkBuffer p, const VkAllocationCallbacks *no) { (void)d; NO; Buffer *b = (Buffer *)(void *)p; if (b->prev) b->prev->next = b->next; else fake.buffers = b->next; if (b->next) b->next->prev = b->prev; free(b); count(K_BUFFER, -1); }
F(void, GetBufferMemoryRequirements, VkDevice d, VkBuffer p, VkMemoryRequirements *o) { (void)d; *o = (VkMemoryRequirements){.size = ((Buffer *)(void *)p)->size + 13, .alignment = 1024, .memoryTypeBits = 7}; }
F(VkResult, BindBufferMemory, VkDevice d, VkBuffer p, VkDeviceMemory m, VkDeviceSize from) {
    (void)d; WRONG;
    Buffer *b = (Buffer *)(void *)p;
    Memory *in = (Memory *)(void *)m;
    must(from % 1024 == 0 && from + b->size + 13 <= in->size, "a list within its memory, where it may begin");
    for (Buffer *o = fake.buffers; o; o = o->next) must(o->in != in || o->from >= from + b->size + 13 || from >= o->from + o->size, "two lists in one place");
    b->in = in; b->from = from;
    return VK_SUCCESS;
}
F(VkDeviceAddress, GetBufferDeviceAddress, VkDevice d, const VkBufferDeviceAddressInfo *a) { (void)d; const Buffer *b = (const Buffer *)(const void *)a->buffer; must(b->use & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, "a list with an address"); return (uint64_t)bytes_of(b); }
F(VkResult, CreateDescriptorSetLayout, VkDevice d, const VkDescriptorSetLayoutCreateInfo *a, const VkAllocationCallbacks *no, VkDescriptorSetLayout *o) { (void)d; NO; WRONG; must(a->bindingCount <= 16, "bindings"); MAKE(K_LAYOUT, Layout, o); o_->n = a->bindingCount; for (uint32_t i = 0; i < o_->n; i++) o_->kinds[i] = a->pBindings[i].descriptorType; return VK_SUCCESS; }
F(void, DestroyDescriptorSetLayout, VkDevice d, VkDescriptorSetLayout p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_LAYOUT, -1); }
F(VkResult, CreateDescriptorPool, VkDevice d, const VkDescriptorPoolCreateInfo *a, const VkAllocationCallbacks *no, VkDescriptorPool *o) { (void)d; (void)a; NO; WRONG; MAKE(K_SETS, Sets, o); return VK_SUCCESS; }
F(void, DestroyDescriptorPool, VkDevice d, VkDescriptorPool p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_SETS, -1); }
F(VkResult, AllocateDescriptorSets, VkDevice d, const VkDescriptorSetAllocateInfo *a, VkDescriptorSet *o) { (void)d; WRONG; ((Sets *)(void *)a->descriptorPool)->as = *(const Layout *)(const void *)a->pSetLayouts[0]; memcpy(o, &a->descriptorPool, sizeof *o); return VK_SUCCESS; }
F(void, UpdateDescriptorSets, VkDevice d, uint32_t n, const VkWriteDescriptorSet *w, uint32_t none, const VkCopyDescriptorSet *no) {
    (void)d; (void)none; NO;
    for (uint32_t i = 0; i < n; i++) {
        Sets *s = (Sets *)(void *)w[i].dstSet;
        must(w[i].dstBinding < s->as.n && s->as.kinds[w[i].dstBinding] == w[i].descriptorType, "a list where the program looks for one");
        if (w[i].descriptorType == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) { Buffer *b = (Buffer *)(void *)w[i].pBufferInfo->buffer; must(b && b->use & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "a list for programs"); s->lists[w[i].dstBinding] = b; }
        else { const VkWriteDescriptorSetAccelerationStructureKHR *t = w[i].pNext; s->tree = (Tree *)(void *)t->pAccelerationStructures[0]; }
    }
}
F(VkResult, CreatePipelineLayout, VkDevice d, const VkPipelineLayoutCreateInfo *a, const VkAllocationCallbacks *no, VkPipelineLayout *o) { (void)d; NO; WRONG; must(a->setLayoutCount == 2 && a->pPushConstantRanges[0].size == 16, "what a program is given"); MAKE(K_BOTH, int, o); return VK_SUCCESS; }
F(void, DestroyPipelineLayout, VkDevice d, VkPipelineLayout p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_BOTH, -1); }
F(VkResult, CreatePipelineCache, VkDevice d, const VkPipelineCacheCreateInfo *a, const VkAllocationCallbacks *no, VkPipelineCache *o) { (void)d; (void)a; NO; WRONG; MAKE(K_CACHE, int, o); return VK_SUCCESS; }
F(void, DestroyPipelineCache, VkDevice d, VkPipelineCache p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_CACHE, -1); }
F(VkResult, GetPipelineCacheData, VkDevice d, VkPipelineCache p, size_t *n, void *o) { (void)d; (void)p; WRONG; if (o) memset(o, 5, *n < 40 ? *n : 40); *n = 40; return VK_SUCCESS; }
F(VkResult, CreateShaderModule, VkDevice d, const VkShaderModuleCreateInfo *a, const VkAllocationCallbacks *no, VkShaderModule *o) { (void)d; NO; WRONG; must(a->codeSize > 20 && a->pCode[0] == 0x07230203, "a program"); MAKE(K_CODE, int, o); for (size_t i = 0; i < a->codeSize / 4; i++) *o_ ^= (int)a->pCode[i]; return VK_SUCCESS; }
F(void, DestroyShaderModule, VkDevice d, VkShaderModule p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_CODE, -1); }
F(VkResult, CreateComputePipelines, VkDevice d, VkPipelineCache c, uint32_t n, const VkComputePipelineCreateInfo *a, const VkAllocationCallbacks *no, VkPipeline *o) { (void)d; (void)c; NO; WRONG; must(n == 1 && a->stage.module && a->layout, "a program to be made"); MAKE(K_PROGRAM, Program, o); snprintf(o_->entry, sizeof o_->entry, "%s", a->stage.pName); return VK_SUCCESS; }
F(void, DestroyPipeline, VkDevice d, VkPipeline p, const VkAllocationCallbacks *no) { (void)d; NO; if (!p) return; free(p); count(K_PROGRAM, -1); }
F(void, CmdPipelineBarrier, VkCommandBuffer c, VkPipelineStageFlags a, VkPipelineStageFlags b, VkDependencyFlags f, uint32_t n, const VkMemoryBarrier *m, uint32_t x, const VkBufferMemoryBarrier *y, uint32_t z, const VkImageMemoryBarrier *i) { (void)a; (void)b; (void)f; (void)x; (void)y; (void)z; (void)i; must(n == 1 && m[0].srcAccessMask, "a barrier for all"); put(c, (Step){.is = BARRIER}); }
F(void, CmdBindPipeline, VkCommandBuffer c, VkPipelineBindPoint b, VkPipeline p) { (void)b; ((Steps *)(void *)c)->program = (Program *)(void *)p; }
F(void, CmdBindDescriptorSets, VkCommandBuffer c, VkPipelineBindPoint b, VkPipelineLayout l, uint32_t first, uint32_t n, const VkDescriptorSet *s, uint32_t k, const uint32_t *o) { (void)b; (void)l; (void)first; (void)k; (void)o; must(n == 2, "both groups"); for (int i = 0; i < 2; i++) memcpy(&((Steps *)(void *)c)->sets[i], &s[i], sizeof *s); }
F(void, CmdPushConstants, VkCommandBuffer c, VkPipelineLayout l, VkShaderStageFlags f, uint32_t at, uint32_t n, const void *p) { (void)l; (void)f; must(!at && n == 16, "four words"); memcpy(((Steps *)(void *)c)->say, p, 16); }
F(void, CmdDispatch, VkCommandBuffer c, uint32_t x, uint32_t y, uint32_t z) {
    Steps *w = (Steps *)(void *)c;
    Step s = {.is = RUN, .sets = {w->sets[0], w->sets[1]}, .groups = {x, y, z}};
    memcpy(s.entry, w->program->entry, sizeof s.entry);
    memcpy(s.say, w->say, sizeof s.say);
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < s.sets[k]->as.n; i++) must(s.sets[k]->as.kinds[i] == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER ? s.sets[k]->lists[i] != NULL : s.sets[k]->tree != NULL, "a program with all its lists");
    put(c, s);
}
F(void, CmdCopyBuffer, VkCommandBuffer c, VkBuffer a, VkBuffer b, uint32_t n, const VkBufferCopy *r) {
    Step s = {.is = COPY, .from = (Buffer *)(void *)a, .to = (Buffer *)(void *)b, .copy = *r};
    must(n == 1 && r->size && r->srcOffset + r->size <= s.from->size && r->dstOffset + r->size <= s.to->size, "a copy within both lists");
    must(s.from->use & VK_BUFFER_USAGE_TRANSFER_SRC_BIT && s.to->use & VK_BUFFER_USAGE_TRANSFER_DST_BIT, "lists that may be copied");
    put(c, s);
}
F(void, CmdFillBuffer, VkCommandBuffer c, VkBuffer b, VkDeviceSize at, VkDeviceSize n, uint32_t x) { must(!at && n == VK_WHOLE_SIZE && !x && ((Buffer *)(void *)b)->use & VK_BUFFER_USAGE_TRANSFER_DST_BIT, "a list to be cleared"); put(c, (Step){.is = FILL, .to = (Buffer *)(void *)b}); }
F(VkResult, CreateAccelerationStructureKHR, VkDevice d, const VkAccelerationStructureCreateInfoKHR *a, const VkAllocationCallbacks *no, VkAccelerationStructureKHR *o) { (void)d; NO; WRONG; MAKE(K_TREE, Tree, o); o_->in = (Buffer *)(void *)a->buffer; o_->size = a->size; must(a->size <= o_->in->size && o_->in->use & VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, "a tree within its list"); return VK_SUCCESS; }
F(void, DestroyAccelerationStructureKHR, VkDevice d, VkAccelerationStructureKHR p, const VkAllocationCallbacks *no) { (void)d; NO; free(p); count(K_TREE, -1); }
F(void, GetAccelerationStructureBuildSizesKHR, VkDevice d, VkAccelerationStructureBuildTypeKHR t, const VkAccelerationStructureBuildGeometryInfoKHR *a, const uint32_t *n, VkAccelerationStructureBuildSizesInfoKHR *o) {
    (void)d; (void)t;
    uint64_t all = 0;
    for (uint32_t i = 0; i < a->geometryCount; i++) all += n[i];
    o->accelerationStructureSize = 512 + all * 64;
    o->buildScratchSize = 100 + all * 16;
}
F(VkDeviceAddress, GetAccelerationStructureDeviceAddressKHR, VkDevice d, const VkAccelerationStructureDeviceAddressInfoKHR *a) { (void)d; return (uint64_t)a->accelerationStructure; }
F(void, CmdBuildAccelerationStructuresKHR, VkCommandBuffer c, uint32_t n, const VkAccelerationStructureBuildGeometryInfoKHR *a, const VkAccelerationStructureBuildRangeInfoKHR *const *r) {
    for (uint32_t i = 0; i < n; i++) {
        Step s = {.is = GROW, .tree = (Tree *)(void *)a[i].dstAccelerationStructure, .scratch = a[i].scratchData.deviceAddress};
        uint64_t all = 0;
        must(s.scratch % 128 == 0 && a[i].geometryCount <= 2, "room to grow in");
        for (uint32_t k = 0; k < a[i].geometryCount; k++) {
            const VkAccelerationStructureGeometryKHR *g = &a[i].pGeometries[k];
            uint64_t many = r[i][k].primitiveCount;
            all += many;
            if (g->geometryType == VK_GEOMETRY_TYPE_TRIANGLES_KHR) { s.reads[k * 2] = g->geometry.triangles.vertexData.deviceAddress; s.reads_n[k * 2] = (uint64_t)g->geometry.triangles.maxVertex * 12; s.reads[k * 2 + 1] = g->geometry.triangles.indexData.deviceAddress; s.reads_n[k * 2 + 1] = many * 12; }
            else if (g->geometryType == VK_GEOMETRY_TYPE_AABBS_KHR) { s.reads[k * 2] = g->geometry.aabbs.data.deviceAddress; s.reads_n[k * 2] = many * 32; }
            else { s.reads[0] = g->geometry.instances.data.deviceAddress; s.reads_n[0] = many * sizeof(VkAccelerationStructureInstanceKHR); }
        }
        must(512 + all * 64 <= s.tree->size, "more in a tree than it has room for");
        put(c, s);
    }
}
static PFN_vkVoidFunction own(const char *name);
static PFN_vkVoidFunction call(const char *name) {
    if (fake.how == NO_CALL && !strcmp(name, "vkCmdFillBuffer")) return NULL;
#define X(f) if (!strcmp(name, "vk" #f)) return (PFN_vkVoidFunction)f_##f;
    X(CreateInstance) X(EnumerateInstanceVersion)

#undef X
    return own(name);
}
static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL f_GetDeviceProcAddr(VkDevice d, const char *name) { (void)d; return call(name); }
static PFN_vkVoidFunction own(const char *name) {
#define X(f) if (!strcmp(name, "vk" #f)) return (PFN_vkVoidFunction)f_##f;
    VK_ALL(X) VK_OWN(X)
#undef X
    return NULL;
}
static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL f_GetInstanceProcAddr(VkInstance i, const char *name) { (void)i; return call(name); }
#define FAKE ((void (*)(void))f_GetInstanceProcAddr)
/// A new card of that kind, that goes wrong at that call.
static void open_fake(int how, long fail_at, VkResult fails) {
    gpu_through(FAKE);
    // One that never answered is left as it is, with all it had: of the last one, nobody takes note any more.
    pthread_mutex_lock(&fake.lock);
    if (fake.stuck) { memset(fake.alive, 0, sizeof fake.alive); while (fake.n_waiting) free(fake.waiting[--fake.n_waiting].p); fake.buffers = NULL; }
    fake.how = how; fake.calls = 0; fake.fail_at = fail_at; fake.fails = fails; fake.stuck = false; fake.used = 0; fake.steps_run = fake.builds = 0;
    pthread_mutex_unlock(&fake.lock);
}
static void nothing_left(void) { gpu_through(FAKE); for (int k = 0; k < KINDS && !fake.stuck; k++) must(!fake.alive[k], "all of it let go of"); }

// ------------------------------------------------------------------ made-up pictures
static SceneTables tables;
static Rgba pixels[64];
static Picture picture = {8, 8, pixels};
static uint8_t points[8 * 85];                  // a tile of 8 a side and its smaller copies
static const size_t sides[4] = {8, 4, 2, 1};
static const uint8_t *const copies[4] = {points, points + 512, points + 640, points + 672};
static const Rgba *const fines[4] = {pixels, pixels, pixels, pixels};
static float numbers[4096];
static Material glass;
static const float *some_floats(void) { return numbers; }
#define PLAIN(type) ((const type *)(const void *)numbers)
static void *mem_new(Mem *m, size_t bytes) { LIST(char, Chars_); Chars_ l = {0}; SIZED(m, l, bytes); memset(l.p, 0, bytes); return l.p; }
static bool open_cover(void *of, Mem *m, const Cover *c, GpuCover *o) {
    (void)of; (void)c;
    GpuCoat *k = mem_new(m, 2 * sizeof *k);
    for (int i = 0; i < 2; i++) k[i] = (GpuCoat){.tile = {4, sides, copies}, .high = i, .metres = 1. + i, .up = {.2, .9}, .height = {0., 1.}, .share = .5, .mean = {.1, .2, .3, .4}, .open = .5f};
    *o = (GpuCover){.seed = 3, .along = true, .is_wet = true, .wide = .1f, .wet = .4, .rain = 1., .coats = k, .n = 2};
    return true;
}
static bool open_water(void *of, Mem *m, const Water *w, GpuWater *o) { (void)of; (void)m; *o = (GpuWater){.falls = w->falls, .ripples = {4, sides, copies}, .white = {2, sides + 2, copies + 2}, .ripple = .1f, .metres = {1.f, 2.f}, .murk = {true, {{.1f, .2f, .3f}}}, .per = 2.f}; return true; }
static bool open_grain(void *of, const GrainAt *g, GpuGrain *o) { (void)of; (void)g; *o = (GpuGrain){.side = 8, .px = (const uint8_t (*)[4])(const void *)pixels, .metres = .5f, .strength = 1.f}; return true; }
static bool open_tile(void *of, uint32_t n, GpuFine *o) { (void)of; *o = (GpuFine){.size = {.1f, .2f}, .side = 8, .copies = 4, .px = fines}; return n < 60; }
static const GpuOpens opens = {NULL, open_cover, open_water, open_grain, open_tile};
static const Cover any_cover;
static const Water any_water, a_fall = {.falls = true};

static Mesh ball(Mem *m, uint32_t n, float r, bool open) {
    V3s at = {0};
    Tris t = {0};
    for (uint32_t y = 0; y <= n; y++) for (uint32_t x = 0; x < n; x++) {
        float a = (float)x / (float)n * TAU_F, b = (float)y / (float)n * PI_F;
        PUSH(m, at, v3(r * cosf(a) * sinf(b), r * sinf(a) * sinf(b), r * cosf(b)));
    }
    for (uint32_t y = open; y < n; y++) for (uint32_t x = 0; x < n; x++) {
        uint32_t a = y * n + x, b = y * n + (x + 1) % n;
        PUSH(m, t, ((Tri){{a, a + n, b}})); PUSH(m, t, ((Tri){{b, a + n, b + n}}));
    }
    return mesh_of_tris(m, at, t);
}
static void dress(Mem *mem, Mesh *m, uint32_t mats, uint32_t *s) {
    Data uv = {.kind = OF_V2, .v2 = {0}}, normal = {.kind = OF_V3, .v3 = {0}}, colour = {.kind = OF_RGBA8, .rgba = {0}}, mat = {.kind = OF_U32, .u32 = {0}};
    for (size_t c = 0; c < m->corners.n; c++) {
        V3 p = AT(m->at, AT(m->corners, c));
        PUSH(mem, uv.v2, ((V2){{p.c[0] * 2.f, p.c[2]}})); PUSH(mem, normal.v3, unit(p)); PUSH(mem, colour.rgba, ((Rgba){{(uint8_t)c, 9, 200, (uint8_t)(c % 3 ? 255 : 90)}}));
    }
    for (size_t f = 0; f < faces_of(m); f++) PUSH(mem, mat.u32, next(s) % (mats + 1));
    if (next(s) % 3) mesh_set(mem, m, "uv", BY_CORNER, &uv);
    if (next(s) % 3) mesh_set(mem, m, "normal", BY_CORNER, &normal);
    if (next(s) % 2) mesh_set(mem, m, "color", BY_CORNER, &colour);
    if (next(s) % 4) mesh_set(mem, m, "mat", BY_FACE, &mat);
}
static Material stuff(uint32_t kind, uint32_t *s) {
    Material a = material_plain();
    a.color = part(s); a.rough = real(s);
    switch (kind % 14) {
        case 1: a.metal = 1.f; a.wear = a.dirt = (MaybeV3){true, {{.5f, .4f, .3f}}}; a.tint = true; break;
        case 2: a.glass = 1.f; a.absorb = part(s); break;
        case 3: a = glass; break;
        case 4: a.glass = 1.f; a.thin = true; break;
        case 5: a.emit = mul(part(s), 5.f); break;
        case 6: a.soft = .05f; a.other = (MaybeV3){true, part(s)}; break;
        case 7: a.holes = HOLES_BLEND; a.alpha = .5f; a.over = .5f; break;
        case 8: a.holes = HOLES_CUT; a.cut = .5f; a.color_map = material_laid(&picture, 3.f); a.normal_map = a.orm_map = a.color_map; a.bump = 1.f; break;
        case 9: a.emit = mul(part(s), 20.f); a.emit_map = material_laid(&picture, 1.f); break;
        case 10: a.cover = &any_cover; break;
        case 11: a.water = next(s) % 2 ? &any_water : &a_fall; a.glass = 1.f; break;
        case 12: a.grain.of = &picture; a.grain.by = .7f; break;
        case 13: a.hair = true; a.strips = (Strips){.dense = .5f, .shine = .4f, .kind = HAIR_NONE}; break;
        default: a.coat = 1.f; a.sheen = part(s); break;
    }
    return a;
}
typedef struct { GpuJob job; Eye eye; Shot shot; World world; GpuAir air; Haze haze; Puff puff[2]; Cloud cloud; GpuCloud clouds[2]; GpuHair hair; GpuHairKind kind; Strips strips; Plate plate; GpuFar far; GpuGlows glows; Hangs motes[5]; } Set;
LIST(Mesh, Meshes);
static GpuPlaces places(size_t a, size_t b, size_t c) { return (GpuPlaces){{a, b, c}, {{-1.f, -1.f, -1.f}}, {{2.f, 2.f, 2.f}}}; }
static void in_the_air(Mem *m, Set *o, uint32_t *s) {
    if (next(s) % 2) {
        HazeLayers l = {0};
        for (uint32_t i = 0, n = 1 + next(s) % 8; i < n; i++) PUSH(m, l, ((HazeLayer){.thick = .1f, .color = part(s), .far = {i % 2, part(s)}, .lies = i % 3 == 0, .low = {0.f, 1.f}, .uneven = .5f, .billows = 1.f, .seed = i}));
        o->haze = (Haze){.reach = 4.f, .ahead = .4f, .layers = l, .sharp = {{0.f, 1.f, 0.f}}, .turns = {{0.f, 1.f, 0.f}}, .turned = 3.f};
        o->air.haze = &o->haze;
        o->air.places = places(5, 4, 3);
    }
    o->air.stir = (const Cell4 *)(const void *)numbers;
    o->air.stirs = 64;
    o->air.fine = .1f + real(s) * .3f;
    o->air.rounds = 1 + next(s) % 5;
    o->air.clouds = o->clouds;
    o->air.n = next(s) % 3;
    o->cloud = (Cloud){.n = {8, 8, 8}, .step = .1f, .thick = {(float *)numbers, 512, 512}, .blocks = {(float *)numbers, 8, 8}, .wide = {2, 2, 2}, .heat = {(float *)numbers, 512, 512}};
    for (size_t i = 0; i < o->air.n; i++) {
        o->puff[i] = (Puff){.cloud = &o->cloud, .size = 1.f, .thick = 2.f, .color = part(s), .glow = 1.f};
        bool burns = next(s) % 2;
        o->clouds[i] = (GpuCloud){.puff = &o->puff[i], .soft = numbers, .soft_n = {4, 4, 4}, .step = .1f, .eye = places(6, 6, 6), .coarse = places(3, 3, 3), .light = burns ? 0 : SIZE_MAX, .flame = PLAIN(uint32_t), .flames = 30};
    }
    if (o->air.haze || o->air.n) o->job.air = &o->air;
    if (next(s) % 3 == 0) {
        o->plate = (Plate){.n = {o->shot.size[0], o->shot.size[1]}};
        SIZED(m, o->plate.px, (size_t)o->shot.size[0] * o->shot.size[1]);
        for (size_t i = 0; i < o->plate.px.n; i++) o->plate.px.p[i] = part(s);
        o->job.plate = &o->plate;
        o->far = (GpuFar){.n = {6, 5, 4}, .shafts = next(s) % 2, .stir = o->air.stir, .stirs = 64, .spray = (const float (*)[5])(const void *)numbers, .sprays = next(s) % 3, .skies = (const V3 (*)[2])(const void *)numbers};
        if (next(s) % 2) o->job.far = &o->far;
    }
}
static void shining(Mem *m, Set *o, uint32_t *s) {
    size_t many = next(s) % 6, moments = next(s) % 2 ? 1 : 3;
    GpuLine *l = mem_new(m, (many * moments + 1) * sizeof *l);
    for (size_t i = 0; i < many * moments; i++) l[i] = (GpuLine){.at = {some(s, 1.f), some(s, 1.f)}, .r = {.01f, .02f}, .c = {part(s), part(s)}, .dot = i % 2, .hides = i % many == 1 ? .5f : 0.f};
    GpuNode *n = mem_new(m, sizeof *n);
    *n = (GpuNode){.lo = {{-1.f, -1.f, -1.f}}, .hi = {{1.f, 1.f, 1.f}}, .many = (uint32_t)many};
    uint32_t *order = mem_new(m, (many + 1) * 4);
    for (uint32_t i = 0; i < many; i++) order[i] = i;
    GpuBall *b = mem_new(m, 5 * sizeof *b);
    size_t balls = next(s) % 6;
    for (size_t i = 0; i < balls; i++) {
        b[i] = (GpuBall){.at = some(s, 1.f), .r = .2f, .reach = 1.5f, .kind = (GpuBallKind)i, .rims = 2, .skins = {{4, (const Cell4 *)(const void *)numbers, 16}, {8, (const Cell4 *)(const void *)numbers, 64}}, .noises = {{7, (const V3 *)(const void *)numbers, 256}}};
        if (i == GPU_SHIELD) { b[i].celled = true; b[i].side = 4; b[i].nears = 16; b[i].near = (const uint32_t (*)[3])(const void *)numbers; b[i].cells = 5; b[i].cell = (const Cell4 *)(const void *)numbers; }
        if (i == GPU_FLAME) { b[i].fire.wide = .1f; for (int k = 0; k < 3; k++) b[i].fire.n[k] = 3; b[i].fire.v = (const V3 *)(const void *)numbers; b[i].fire.many = 27; b[i].goes = v3(.1f, 0.f, 0.f); }
    }
    GpuMist *f = mem_new(m, sizeof *f);
    *f = (GpuMist){.step = .1f, .n = {4, 4, 4}, .heat = numbers, .many = 64, .glow = 2.f};
    GpuCast *c = mem_new(m, sizeof *c);
    *c = (GpuCast){.light = 0, .flame = PLAIN(uint32_t), .flames = 30, .wide = .1f, .n = {3, 3, 3}, .burns = (const V3 *)(const void *)numbers, .many = 27};
    GpuChar *h = mem_new(m, sizeof *h);
    *h = (GpuChar){.round = .3f, .high = 1.f, .block = .05f, .seed = 5, .by = 1.f};
    o->glows = (GpuGlows){.lines = l, .many = many, .moments = moments, .nodes = n, .n_nodes = many > 0, .order = order, .n_order = many, .balls = b, .n_balls = balls, .mists = f, .n_mists = next(s) % 2, .casts = c, .n_casts = next(s) % 2, .chars = h, .n_chars = next(s) % 2, .tiles = {1, 2, 3, 4}};
    o->job.glows = &o->glows;
}
static void combed(Mem *m, Set *o, uint32_t *s) {
    size_t n = next(s) % 4 ? 200 : 0;
    HairPart *p = mem_new(m, (n + 1) * sizeof *p);
    for (size_t i = 0; i < n; i++) p[i] = (HairPart){.a = some(s, 1.f), .b = some(s, 1.f), .r = .001f, .id = (uint32_t)(i / 10)};
    o->strips = (Strips){.dense = .5f, .shine = .4f, .kind = HAIR_NONE};
    o->kind = (GpuHairKind){.numbers = {.1f, .2f, .3f, 3.f}, .table = (const Cell4 *)(const void *)numbers, .many = 32};
    o->hair = (GpuHair){.parts = p, .n = n, .own = (const uint32_t (*)[3])(const void *)numbers, .strands = 20, .kinds = &o->kind, .n_kinds = 1, .named = &o->strips, .n_named = 1, .cell = .1f, .cells = {4, 4, 4}, .at = (const HairCell *)(const void *)numbers, .n_at = 64, .open = some_floats(), .n_open = 64};
    o->job.hair = &o->hair;
}
/// What is made up of any numbers at all (clouds, trees, hair, covers) can keep a real card at it without end, and then its driver stops it:
/// such a set is for the card that is not there. The real one gets what is `plain`: balls, lamps and a sky.
static bool plain;
/// `odd`: with what no recipe makes. `s` says all of it.
static void set(Mem *m, Set *o, uint32_t *s, bool odd) {
    *o = (Set){0};
    Things things[3] = {0};
    uint32_t n = 1 + next(s) % 4;
    bool moves = next(s) % 3 == 0;
    Meshes made = {0};
    SIZED(m, made, n);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t fine = 4 + next(s) % 9;
        float r = .2f + .4f * real(s);
        bool open = next(s) % 2;
        made.p[i] = ball(m, fine, r, open);
        Materials mats = {0};
        uint32_t many = next(s) % 4;
        for (uint32_t k = 0; k < many; k++) { uint32_t kind = next(s); Material a = stuff(plain ? kind % 3 : kind, s); PUSH(m, mats, a); }
        dress(m, &made.p[i], many, s);
        if (odd) for (int k = 0; k < 3; k++) {
            static const float bad[6] = {NAN, INFINITY, -INFINITY, 1e30f, -1e-38f, 0.f};
            size_t at = next(s) % made.p[i].at.n, axis = next(s) % 3;
            AT(made.p[i].at, at).c[axis] = bad[next(s) % 6];
        }
        Thing t = {.mesh = &made.p[i], .mats = mats, .seen = next(s) % 5 != 0, .subject = i > 0};
        V3 at = some(s, 1.6f);
        for (int k = 0; k < 3; k++) { t.xf.m[k][k] = odd && next(s) % 9 == 0 ? -1. : 1.; t.xf.m[k][3] = (double)at.c[k]; }
        if (i == 2) for (int k = 0; k < 5; k++) { Twin w = {.tint = {{255, 200, (uint8_t)(k * 50), 255}}}; V3 p = some(s, 2.f); for (int c = 0; c < 3; c++) { w.xf.m[c][c] = odd && k == 3 ? 0.f : .4f; w.xf.m[c][3] = p.c[c]; } PUSH(m, t.many, w); }
        for (int k = 0; k < 3; k++) { if (i == 1) t.xf.m[0][3] += .2; PUSH(m, things[k], t); }
    }
    for (int k = 0; k < (moves ? 3 : 1); k++) PUSH(m, o->job.moments, things[k]);
    Lamps lights = {0};
    float size[2] = {.5f, .8f};
    PUSH(m, lights, light_area(v3(1.f, -2.f, 2.f), v3(0.f, 0.f, 0.f), size, next(s) % 2, v3(60.f, 50.f, 40.f)));
    if (next(s) % 2) PUSH(m, lights, light_spot(v3(-2.f, -1.f, 2.f), v3(0.f, 0.f, 0.f), .05f, 40.f, .5f, v3(90.f, 90.f, 90.f)));
    if (next(s) % 2) PUSH(m, lights, light_sun(some(s, 1.f), 1.f, v3(1.f, 1.f, 1.f)));
    if (next(s) % 2) PUSH(m, lights, light_ball(some(s, 3.f), .1f, v3(9.f, 9.f, 9.f)));
    Sky sky = {.top = v3(.2f, .4f, .9f), .horizon = v3(.8f, .8f, .8f), .ground = v3(.1f, .1f, .1f), .fall = .5f};
    o->world = next(s) % 2 ? world_sky(m, &sky) : world_even(m, v3(.3f, .4f, .5f));
    View v = eye_view();
    v.turn = real(s) * 360.f; v.tilt = real(s) * 60.f; v.fstop = (MaybeF){next(s) % 2, 1.4f};
    V3 box[2] = {v3(-1.f, -1.f, -.6f), v3(1.f, 1.f, 1.f)};
    uint32_t px[2];
    for (int k = 0; k < 2; k++) px[k] = 8 + next(s) % 40;
    o->eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, .2f), 1.3f);
    o->shot = (Shot){.size = {px[0], px[1]}, .samples = 6 + next(s) % 20, .noise = .03f, .seed = 5, .rules = {.depth = 6, .clamp = 6.f, .world = true, .behind = {{.4f, .4f, .4f}}}, .exposure = 1.f, .clean = next(s) % 2};
    for (int i = 0; i < 5; i++) o->motes[i] = (Hangs){.at = some(s, 1.f), .far = 2.f, .from = o->eye.at, .way = o->eye.back, .which = (uint32_t)i, .lit = i % 2};
    GpuJob *j = &o->job;
    j->least = 1e-5f; j->tables = &tables; j->opens = &opens; j->lights = lights.p; j->n = lights.n; j->world = &o->world; j->catch_ = (Catch){next(s) % 2, -.7f, .3f}; j->eye = &o->eye; j->shot = &o->shot;
    j->pooled = next(s) % 2; j->reach = 1.5f; j->glow = next(s) % 2; j->motes = o->motes; j->n_motes = next(s) % 6; j->relief = next(s) % 2; j->span[0] = 1.f; j->span[1] = 4.f; j->pieces = next(s) % 2 ? 1. : .02; j->threads = 2;
    if (plain) return;
    in_the_air(m, o, s);
    if (next(s) % 2) shining(m, o, s);
    if (next(s) % 2) combed(m, o, s);
}
static uint64_t folded(uint64_t h, const void *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 0x100000001B3u; return h; }
/// Whether it was drawn; what came of it goes into `sum`.
static bool draw(uint32_t seed, bool odd, uint64_t *sum, Wrong *w) {
    Mem mem;
    mem_open(&mem);
    Set o;
    uint32_t s = seed;
    set(&mem, &o, &s, odd);
    GpuDone done_;
    bool is = gpu_film(&mem, &o.job, &done_, w);
    if (is) {
        const Film *f = &done_.film;
        size_t px = f->size[0] * f->size[1];
        must(f->light.n == px && f->clear.n == px && f->shade.n == px && f->subject.n == px && f->glow.n == (o.job.glow ? px : 0) && done_.motes.n == o.job.n_motes && done_.relief.normal.px.n == (o.job.relief ? px : 0), "a whole picture");
        *sum = folded(*sum, f->light.p, px * sizeof(V3)); *sum = folded(*sum, f->clear.p, px * 4); *sum = folded(*sum, f->subject.p, px * 4);
        *sum = folded(*sum, &f->noise, 4); *sum = folded(*sum, &f->mean, 4); *sum = folded(*sum, &done_.notes.n, sizeof done_.notes.n);
        for (size_t i = 0; i < done_.notes.n; i++) *sum = folded(*sum, done_.notes.p[i], strlen(done_.notes.p[i]));
    } else { must(w->why[0], "why not"); *sum = folded(*sum, w->why, strlen(w->why)); }
    mem_close(&mem);
    return is;
}
static void ready(void) {
    static Mem own;
    mem_open(&own);
    scene_tables(&tables);
    uint32_t s = 1;
    for (int i = 0; i < 64; i++) for (int k = 0; k < 4; k++) pixels[i].c[k] = (uint8_t)next(&s);
    for (size_t i = 0; i < sizeof points; i++) points[i] = (uint8_t)next(&s);
    for (int i = 0; i < 4096; i++) numbers[i] = real(&s);
    glass = material_plain();
    glass.glass = 1.f; glass.rough = .3f;
    material_ready(&own, &glass, 2);
}

static void spoilt(uint32_t n) {
    uint64_t sum = 0;
    uint32_t well = 0;
    Wrong w;
    // With programs kept in a folder, and that folder's file spoilt now and then.
    char dir[] = "/tmp/gpu-test-XXXXXX", path[4096] = "", cmd[64];
    must(mkdtemp(dir) != NULL, "a folder");
    gpu_keep_in(dir);
    open_fake(NOTHING, -1, VK_SUCCESS);
    for (uint32_t i = 0; i < n; i++) {
        fake.want = i % 3 * 50;
        if (i % 10 == 9) { gpu_through(FAKE); nothing_left(); snprintf(cmd, sizeof cmd, "%s", dir); DIR *d = opendir(cmd); for (struct dirent *e; (e = readdir(d));) if (e->d_name[0] != '.') snprintf(path, sizeof path, "%s/%s", dir, e->d_name); closedir(d); must(path[0], "programs are kept"); FILE *f = fopen(path, i % 20 == 9 ? "w" : "r+"); must(f != NULL, "it opens"); fputs("spoilt", f); fclose(f); }
        well += draw(i * 7 + 1, i % 2, &sum, &w);
        if (getenv("SAY") && w.why[0]) fprintf(stderr, "%u: %s\n", i, w.why);
        w.why[0] = 0;
    }
    if (getenv("SAY")) fprintf(stderr, "%u programs run, %u trees grown\n", (unsigned)fake.steps_run, (unsigned)fake.builds);        // by how fast it went
    nothing_left();
    gpu_keep_in(NULL);
    remove(path); rmdir(dir);
    printf("%u of %u pictures drawn: %016llx\n", well, n, (unsigned long long)sum);
    must(well * 2 > n, "most are drawn");
}
static void fails(uint32_t every) {
    static const VkResult how[3] = {VK_ERROR_OUT_OF_DEVICE_MEMORY, VK_ERROR_DEVICE_LOST, VK_TIMEOUT};
    uint64_t sum = 0, which = 0;                 // which call it is hangs on how fast it goes, so what was said of it is not in the end's line
    uint32_t bad = 0, all = 0;
    for (uint32_t seed = 3; seed < 6; seed++) for (int k = 0; k < 3; k++) {
        Wrong w;
        open_fake(NOTHING, -1, VK_SUCCESS);
        fake.want = 50;
        must(draw(seed, false, &sum, &w), "it is drawn when nothing goes wrong");
        long calls = fake.calls;
        nothing_left();
        for (long at = (long)seed % every; at < calls; at += every) {
            open_fake(NOTHING, at, how[k]);
            w.why[0] = 0;
            bool is = draw(seed, false, &which, &w);
            all++;
            bad += !is;
            // The next picture is drawn by a card opened anew, or by the same one if no harm was done to it; the last says what was wrong.
            Wrong again;
            fake.fail_at = -1;
            if (!fake.stuck && !draw(seed, false, &which, &again) && !strstr(again.why, "graphics card")) must(false, again.why);
            nothing_left();
        }
    }
    if (getenv("SAY")) fprintf(stderr, "%u calls went wrong, %u pictures were for the processor then\n", all, bad);
    must(all > 50 && bad * 2 > all, "they do go wrong");
    printf("each call that can go wrong did, each in its turn, and all was let go of: %016llx\n", (unsigned long long)sum);
}
static bool never(void *of) { (void)of; return true; }
static void said(const char *what, const char *part_, bool is, const Wrong *w) { printf("%s: %s\n", what, is ? "drawn" : w->why); must(!is && strstr(w->why, part_), what); }
static void words(void) {
    Wrong w;
    uint64_t sum = 0;
    char name[256];
    open_fake(NO_CARD, -1, VK_SUCCESS); said("no card", "there is no graphics card", draw(3, false, &sum, &w), &w); said("its name", "there is no graphics card", gpu_name(name, &w), &w);
    open_fake(OLD, -1, VK_SUCCESS); said("an old driver", "there is no graphics card", draw(3, false, &sum, &w), &w);
    open_fake(NO_CALL, -1, VK_SUCCESS); said("one call less", "vkCmdFillBuffer", draw(3, false, &sum, &w), &w);
    open_fake(SMALL_LISTS, -1, VK_SUCCESS); said("small lists", "MB", draw(3, false, &sum, &w), &w);
    open_fake(ENDLESS, -1, VK_SUCCESS); fake.want = 50; said("samples without end", "no end", draw(3, false, &sum, &w), &w);
    open_fake(TOO_MANY, -1, VK_SUCCESS); fake.want = 0; said("more than asked", "more samples came", draw(3, false, &sum, &w), &w);
    open_fake(NOTHING, -1, VK_SUCCESS);
    Mem mem, *m = &mem;
    mem_open(m);
    for (int k = 0; k < 8; k++) {
        Set o;
        uint32_t s = 3;
        set(m, &o, &s, false);
        GpuDone d;
        const char *part_ = "";
        GpuOpens none = {0};
        Stop stop = {never, NULL};
        Things *mid = &o.job.moments.p[o.job.moments.n / 2];
        Thing *t = &mid->p[0];
        Material a = stuff(10, &s);
        switch (k) {
            case 0: o.shot.size[0] = 0; part_ = "no size"; break;
            case 1: o.shot.size[0] = o.shot.size[1] = 60000; part_ = "more pixels"; break;
            case 2: o.shot.size[0] = o.shot.size[1] = 12000; o.job.most = 64 << 20; part_ = "needs more than"; break;
            case 3: o.job.opens = &none; PUSH(m, t->mats, a); part_ = "not told of"; break;
            case 4: o.job.stop = &stop; part_ = "nobody waits"; break;
            case 5: o.air.n = 9; o.air.haze = NULL; o.job.air = &o.air; part_ = "more than 8 clouds"; break;
            case 6: { Twin w2 = {0}; w2.xf.m[0][0] = -1.f; w2.xf.m[1][1] = w2.xf.m[2][2] = 1.f; PUSH(m, t->many, w2); part_ = "mirrored"; break; }
            default: o.job.most = 1 << 20; part_ = "MB"; break;
        }
        bool is = gpu_film(m, &o.job, &d, &w);
        said("a picture it cannot draw", part_, is, &w);
    }
    mem_close(m);
    nothing_left();
    printf("each in its words\n");
}
static void *one(void *of) {
    uint64_t sum = 0;
    Wrong w;
    uint32_t i = (uint32_t)(uintptr_t)of;
    for (uint32_t k = 0; k < 4; k++) if (!draw(i * 4 + k, false, &sum, &w)) must(strstr(w.why, "program ends") || strstr(w.why, "it ") || strstr(w.why, "its "), w.why);
    return NULL;
}
static void many(uint32_t n) {
    pthread_t t[16];
    open_fake(NOTHING, -1, VK_SUCCESS);
    fake.want = 50;
    if (n > 16) n = 16;
    for (uint32_t i = 0; i < n; i++) must(!pthread_create(&t[i], NULL, one, (void *)(uintptr_t)(i + 1)), "a thread");
    usleep(400000);
    const char *was = gpu_rest();
    must(!strcmp(was, "let go of") || !strcmp(was, "not in use") || !strcmp(was, "at rest"), was);
    for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    uint64_t sum = 0;
    Wrong w;
    must(!draw(1, false, &sum, &w) && strstr(w.why, "the program ends"), "none is drawn after the end");
    for (int k = 0; k < KINDS; k++) must(!fake.alive[k], "all of it let go of");
    printf("%u threads, and an end\n", n);
}
static void card(void) {
#ifdef WATCHED
    fprintf(stderr, "the driver is not built for this checker, so the real card is not asked here: c/against.sh gpu does, with CHECK=1 for memory\n");
#else
    // One at a time: the other compiler's test may be at it.
    int lock = open(__FILE__, O_RDONLY);
    if (lock >= 0) flock(lock, LOCK_EX);
    char name[256];
    Wrong w;
    uint64_t sum[2] = {0};
    if (!gpu_name(name, &w)) { fprintf(stderr, "NOT TESTED on a card: %s\n", w.why); if (lock >= 0) close(lock); printf("the card, if there is one: see what was said of it\n"); return; }
    fprintf(stderr, "on %s\n", name);
    plain = true;
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < 2; i++) must(draw(40 + i, false, &sum[k], &w), w.why);
    must(sum[0] == sum[1], "the same picture is the same the second time");
    fprintf(stderr, "2 pictures, twice: %016llx\n", (unsigned long long)sum[0]);
    if (lock >= 0) close(lock);
#endif
    printf("the card, if there is one: see what was said of it\n");
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "spoilt";
    uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 20;
    ready();
    if (!strcmp(what, "spoilt")) spoilt(n);
    else if (!strcmp(what, "fails")) fails(n ? n : 1);
    else if (!strcmp(what, "words")) words();
    else if (!strcmp(what, "many")) many(n);
    else if (!strcmp(what, "card")) card();
    else return 2;
    return 0;
}
