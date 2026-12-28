// A card that is not there, for tests: all is asked of a Vulkan of this file's own, which does what the calls say to lists in this program's
// memory (only when they are waited for), runs no program, and gives up where a call asks what the real one forbids: past the end of a list,
// unwritten, already let go of, two steps with no barrier between them. One test.c takes it in whole; no part of the tool does.
//
//   open_fake(NOTHING, -1, VK_SUCCESS);  fake.want = 50;  ..  nothing_left();
#pragma once
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "gpu/in.h"

static void must(bool is, const char *what) { if (!is) { fprintf(stderr, "not so: %s\n", what); printf("not so: %s\n", what); fflush(stdout); abort(); } }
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
enum { NOTHING, NO_CARD, OLD, NO_CALL, SMALL_LISTS, ENDLESS, TOO_MANY, SMALL_GROUPS, FEW_THINGS };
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
    p->properties.limits.maxComputeWorkGroupInvocations = fake.how == SMALL_GROUPS ? 128 : 1024;
    p->properties.limits.maxStorageBufferRange = fake.how == SMALL_LISTS ? 1 << 18 : fake.how == FEW_THINGS ? 8 << 20 : UINT32_MAX;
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
            if (g->geometryType == VK_GEOMETRY_TYPE_TRIANGLES_KHR) { s.reads[k * 2] = g->geometry.triangles.vertexData.deviceAddress; s.reads_n[k * 2] = ((uint64_t)g->geometry.triangles.maxVertex + 1) * 12; s.reads[k * 2 + 1] = g->geometry.triangles.indexData.deviceAddress; s.reads_n[k * 2 + 1] = many * 12; }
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
